#include "FileOps.h"
#include "ProcessorBase.h"
#include <cmath>

namespace drone::fileops
{
namespace
{
std::unique_ptr<juce::FileChooser> chooser;   // one dialog at a time; must outlive the async callback

juce::File baseFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("drONE"); }

juce::File rendersFolder()
{
    auto d = baseFolder().getChildFile ("Renders");
    d.createDirectory();
    return d;
}

juce::String safeName (juce::String s)
{
    s = juce::File::createLegalFileName (s.trim());
    return s.isEmpty() ? juce::String ("drONE") : s;
}

juce::String noteName (int midi)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (n[midi % 12]) + juce::String (midi / 12 - 1);
}

//==============================================================================
/** Shows the progress window and runs renderOffline on a background thread. */
class RenderJob : public juce::ThreadWithProgressWindow
{
public:
    RenderJob (ProcessorBase& src, RenderSettings s, Report r, juce::Component* centre)
        : juce::ThreadWithProgressWindow ("Rendering drONE", true, true, 10000, "Cancel", centre),
          proc (src), settings (std::move (s)), report (std::move (r))
    {
        setStatusMessage ("Preparing...");
    }

    void run() override
    {
        ok = renderOffline (proc, settings, [this] (double p, const juce::String& msg)
        {
            setProgress (p);
            if (msg.isNotEmpty()) setStatusMessage (msg);
            return ! threadShouldExit();
        }, error, seconds);
    }

    void threadComplete (bool userPressedCancel) override
    {
        if (userPressedCancel || ! ok)
            report ("Render", userPressedCancel ? juce::String ("Render cancelled.") : ("Render failed: " + error));
        else
        {
            report ("Render", "Saved " + settings.output.getFileName() + "  (" + juce::String (seconds, 1) + " s)");
            settings.output.revealToUser();
        }
        delete this;
    }

private:
    ProcessorBase& proc;
    RenderSettings settings;
    Report report;
    bool ok = false;
    double seconds = 0.0;
    juce::String error;
};

void startRender (ProcessorBase& p, RenderSettings s, juce::Component& parent, Report report)
{
    (new RenderJob (p, std::move (s), report, &parent))->launchThread();
}

/** asks for the output file, then renders */
void chooseOutputAndRender (ProcessorBase& p, RenderSettings s, const juce::String& suggestedName, juce::Component& parent, Report report)
{
    chooser = std::make_unique<juce::FileChooser> ("Save the rendered drone as WAV", rendersFolder().getChildFile (safeName (suggestedName) + ".wav"), "*.wav");
    juce::Component::SafePointer<juce::Component> safe (&parent);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [&p, s, safe, report] (const juce::FileChooser& fc) mutable
    {
        auto f = fc.getResult();
        if (f == juce::File() || safe == nullptr) return;
        s.output = f.withFileExtension ("wav");
        startRender (p, s, *safe, report);
    });
}

juce::AlertWindow* makeDialog (juce::Component& parent, const juce::String& title, const juce::String& text)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon, &parent);
    w->setLookAndFeel (&parent.getLookAndFeel());
    return w;
}
} // namespace

//==============================================================================
bool renderOffline (ProcessorBase& src, const RenderSettings& settings, std::function<bool (double, const juce::String&)> progress,
                    juce::String& error, double& secondsRendered)
{
    const bool synth = src.synth;
    // a private instance with the same sound, so the live plug-in keeps playing undisturbed
    std::unique_ptr<ProcessorBase> offline;
    struct Release { std::unique_ptr<ProcessorBase>& o; ~Release() { if (o) { const juce::MessageManagerLock mml; o.reset(); } } } release { offline };
    {
        // the processor touches message-thread objects (apvts listeners, sample loading) while it is built
        const juce::MessageManagerLock mml;
        offline = std::make_unique<ProcessorBase> (synth, false);
        juce::MemoryBlock mb;
        src.getStateInformation (mb);
        offline->setStateInformation (mb.getData(), (int) mb.getSize());
        const juce::File sp (src.apvts.state.getProperty ("samplePath").toString());
        if (synth && sp.existsAsFile()) offline->loadAudioFile (sp);
    }

    juce::AudioFormatManager formats;
    std::unique_ptr<juce::AudioFormatReader> reader;
    double sr = settings.sampleRate;
    if (! synth)
    {
        formats.registerBasicFormats();
        reader.reset (formats.createReaderFor (settings.input));
        if (reader == nullptr) { error = "this file could not be read as audio"; return false; }
        sr = reader->sampleRate;
    }

    const int bs = 512;
    auto* p = offline.get();
    p->setNonRealtime (true);
    p->setRateAndBufferSizeDetails (sr, bs);
    p->prepareToPlay (sr, bs);

    const juce::int64 inLen = reader != nullptr ? reader->lengthInSamples : 0;
    const juce::int64 total = synth ? (juce::int64) (settings.seconds * sr) : inLen + (juce::int64) (settings.seconds * sr);
    if (total <= 0) { error = "nothing to render"; return false; }
    if (synth && settings.notes.empty()) { error = "no note to play"; return false; }
    secondsRendered = (double) total / sr;
    const juce::int64 releaseAt = synth ? total - (juce::int64) (std::min (15.0, settings.seconds * 0.25) * sr) : total;
    const juce::int64 fadeLen = juce::jmax<juce::int64> (1, (juce::int64) (std::min (3.0, secondsRendered * 0.1) * sr));

    // pass 1: render into a float WAV next to the target, measure the peak
    const auto temp = settings.output.getSiblingFile (".drone-render-tmp.wav");
    struct TempGone { juce::File f; ~TempGone() { f.deleteFile(); } } tempGone { temp };
    temp.deleteFile();
    juce::WavAudioFormat wav;
    float peak = 0.0f;
    {
        std::unique_ptr<juce::OutputStream> os (temp.createOutputStream());
        if (os == nullptr) { error = "cannot write to " + temp.getParentDirectory().getFullPathName(); return false; }
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 32, {}, 0));
        if (w == nullptr) { error = "cannot create a WAV writer"; return false; }
        os.release();

        juce::AudioBuffer<float> buf (2, bs);
        juce::MidiBuffer midi;
        for (juce::int64 pos = 0; pos < total; pos += bs)
        {
            const int n = (int) std::min<juce::int64> (bs, total - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            midi.clear();
            if (synth)
            {
                if (pos == 0)
                    for (int note : settings.notes) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                if (releaseAt >= pos && releaseAt < pos + n)
                    for (int note : settings.notes) midi.addEvent (juce::MidiMessage::noteOff (1, note), (int) (releaseAt - pos));
            }
            else if (pos < inLen)
                reader->read (&buf, 0, (int) std::min<juce::int64> (n, inLen - pos), pos, true, true);
            p->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
            {
                auto* d = buf.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    float v = std::isfinite (d[i]) ? d[i] : 0.0f;
                    const juce::int64 left = total - (pos + i);
                    if (left < fadeLen) v *= (float) left / (float) fadeLen;
                    d[i] = v;
                    peak = std::max (peak, std::abs (v));
                }
            }
            w->writeFromAudioSampleBuffer (buf, 0, n);
            if ((pos / bs) % 32 == 0
                && ! progress (0.92 * (double) (pos + n) / (double) total,
                               "Rendering " + juce::String ((double) (pos + n) / sr, 0) + " / " + juce::String (secondsRendered, 0) + " s"))
            { error = "cancelled"; return false; }
        }
    }
    { const juce::MessageManagerLock mml; offline.reset(); }
    if (peak <= 1.0e-6f) { error = "the result is silent (no sound with these settings)"; return false; }

    // pass 2: normalise (peak -1 dBFS) or just keep it below clipping, write 24 bit
    progress (0.92, "Writing " + settings.output.getFileName());
    const float gain = settings.normalise ? juce::Decibels::decibelsToGain (-1.0f) / peak : (peak > 1.0f ? 1.0f / peak : 1.0f);
    std::unique_ptr<juce::AudioFormatReader> in (wav.createReaderFor (temp.createInputStream().release(), true));
    if (in == nullptr) { error = "cannot read the temporary file"; return false; }
    const auto out = settings.output;
    out.deleteFile();
    std::unique_ptr<juce::OutputStream> os (out.createOutputStream());
    if (os == nullptr) { error = "cannot write " + out.getFullPathName(); return false; }
    {
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (w == nullptr) { error = "cannot create a WAV writer"; return false; }
        os.release();
        juce::AudioBuffer<float> buf (2, 65536);
        for (juce::int64 pos = 0; pos < total; pos += buf.getNumSamples())
        {
            const int n = (int) std::min<juce::int64> (buf.getNumSamples(), total - pos);
            in->read (&buf, 0, n, pos, true, true);
            buf.applyGain (0, n, gain);
            w->writeFromAudioSampleBuffer (buf, 0, n);
            if (! progress (0.92 + 0.08 * (double) (pos + n) / (double) total, {})) { error = "cancelled"; w.reset(); out.deleteFile(); return false; }
        }
    }
    return true;
}

//==============================================================================
void exportPreset (ProcessorBase& p, juce::Component&, Report report)
{
    const auto name = safeName (p.presets.getCurrentName());
    chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (name + ".drone"), "*.drone");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [&p, report] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("drone");
        if (p.presets.exportTo (f)) report ("Preset", "Exported " + f.getFileName() + ". Send it to anyone with " + p.presets.pluginTag() + ".");
        else report ("Preset", "Could not write " + f.getFullPathName());
    });
}

void importPresetFiles (ProcessorBase& p, const juce::StringArray& paths, Report report)
{
    juce::Array<juce::File> files;
    for (auto& s : paths) files.add (juce::File (s));
    juce::StringArray skipped;
    const auto done = p.presets.importFiles (files, &skipped);
    juce::String msg;
    if (done.size() == 1) msg = "Imported " + done[0] + " (now in your User presets).";
    else if (done.size() > 1) msg = "Imported " + juce::String (done.size()) + " presets into User, loaded " + done[0] + ".";
    else msg = "No preset for " + p.presets.pluginTag() + " found in that file.";
    if (! skipped.isEmpty()) msg << "  Skipped " << skipped.size() << " (made for the other plug-in or not a preset).";
    report ("Preset", msg);
}

void importPresets (ProcessorBase& p, juce::Component&, Report report)
{
    chooser = std::make_unique<juce::FileChooser> ("Import presets (.drone files or a .zip pack)", juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.drone;*.zip");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [&p, report] (const juce::FileChooser& fc)
    {
        juce::StringArray paths;
        for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
        if (! paths.isEmpty()) importPresetFiles (p, paths, report);
    });
}

void exportPack (ProcessorBase& p, juce::Component&, Report report)
{
    const auto n = p.presets.getUserFolder().findChildFiles (juce::File::findFiles, false, "*.drone").size();
    if (n == 0) { report ("Preset", "There are no user presets yet. Save one with SAVE first."); return; }
    const auto name = juce::String (p.synth ? "drONE" : "drONE FX") + " Presets";
    chooser = std::make_unique<juce::FileChooser> ("Export all user presets as a pack", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (name + ".zip"), "*.zip");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [&p, report] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("zip");
        const int written = p.presets.exportPack (f);
        if (written > 0) { report ("Preset", "Exported " + juce::String (written) + " presets to " + f.getFileName() + "."); f.revealToUser(); }
        else report ("Preset", "Could not write " + f.getFullPathName());
    });
}

void openUserFolder (ProcessorBase& p)
{
    auto d = p.presets.getUserFolder();
    if (auto first = d.findChildFiles (juce::File::findFiles, false, "*.drone"); ! first.isEmpty()) first[0].revealToUser();
    else d.startAsProcess();
}

//==============================================================================
void renderToWav (ProcessorBase& p, juce::Component& parent, Report report)
{
    juce::Component::SafePointer<juce::Component> safe (&parent);
    if (p.synth)
    {
        auto* w = makeDialog (parent, "Render drone to WAV",
                              "Holds a note with the current sound and records it, including the release tail.");
        w->addComboBox ("len", { "30 seconds", "1 minute", "2 minutes", "3 minutes", "5 minutes", "10 minutes" }, "Length");
        juce::StringArray notes;
        for (int m = 24; m <= 72; ++m) notes.add (noteName (m));
        w->addComboBox ("note", notes, "Root note");
        w->addComboBox ("chord", { "Single note", "Root + fifth", "Root + octave", "Minor triad", "Major triad", "Notes held on the keyboard" }, "Notes");
        w->addComboBox ("norm", { "Normalise to -1 dB", "Keep level" }, "Level");
        w->addComboBox ("sr", { "48 kHz", "44.1 kHz", "96 kHz" }, "Sample rate");
        w->getComboBoxComponent ("len")->setSelectedItemIndex (2);
        w->getComboBoxComponent ("note")->setSelectedItemIndex (12);   // C2
        w->getComboBoxComponent ("chord")->setSelectedItemIndex (0);
        w->getComboBoxComponent ("norm")->setSelectedItemIndex (0);
        w->getComboBoxComponent ("sr")->setSelectedItemIndex (0);
        w->addButton ("Render", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([&p, w, safe, report] (int r)
        {
            if (r != 1 || safe == nullptr) return;
            static const double lens[] = { 30, 60, 120, 180, 300, 600 };
            static const double rates[] = { 48000, 44100, 96000 };
            RenderSettings s;
            s.seconds = lens[juce::jlimit (0, 5, w->getComboBoxComponent ("len")->getSelectedItemIndex())];
            s.sampleRate = rates[juce::jlimit (0, 2, w->getComboBoxComponent ("sr")->getSelectedItemIndex())];
            s.normalise = w->getComboBoxComponent ("norm")->getSelectedItemIndex() == 0;
            const int root = 24 + juce::jmax (0, w->getComboBoxComponent ("note")->getSelectedItemIndex());
            switch (w->getComboBoxComponent ("chord")->getSelectedItemIndex())
            {
                case 1: s.notes = { root, root + 7 }; break;
                case 2: s.notes = { root, root + 12 }; break;
                case 3: s.notes = { root, root + 3, root + 7 }; break;
                case 4: s.notes = { root, root + 4, root + 7 }; break;
                case 5:
                    for (int m = 0; m < 128; ++m) if (p.keyboardState.isNoteOn (1, m)) s.notes.push_back (m);
                    if (s.notes.empty()) s.notes = { root };
                    break;
                default: s.notes = { root }; break;
            }
            const auto name = p.presets.getCurrentName() + " - " + noteName (s.notes.front()) + " - " + juce::String ((int) s.seconds) + "s";
            chooseOutputAndRender (p, s, name, *safe, report);
        }), true);
        return;
    }

    // drONE FX: choose the audio to process first
    chooser = std::make_unique<juce::FileChooser> ("Choose an audio file to run through drONE FX",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [&p, safe, report] (const juce::FileChooser& fc)
    {
        const auto in = fc.getResult();
        if (in == juce::File() || safe == nullptr) return;
        auto* w = makeDialog (*safe, "Process audio file to WAV", "Runs " + in.getFileName() + " through drONE FX with the current sound.");
        w->addComboBox ("tail", { "10 seconds", "20 seconds", "30 seconds", "60 seconds" }, "Tail after the file");
        w->addComboBox ("norm", { "Normalise to -1 dB", "Keep level" }, "Level");
        w->getComboBoxComponent ("tail")->setSelectedItemIndex (1);
        w->getComboBoxComponent ("norm")->setSelectedItemIndex (0);
        w->addButton ("Render", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([&p, w, safe, report, in] (int r)
        {
            if (r != 1 || safe == nullptr) return;
            static const double tails[] = { 10, 20, 30, 60 };
            RenderSettings s;
            s.input = in;
            s.seconds = tails[juce::jlimit (0, 3, w->getComboBoxComponent ("tail")->getSelectedItemIndex())];
            s.normalise = w->getComboBoxComponent ("norm")->getSelectedItemIndex() == 0;
            chooseOutputAndRender (p, s, in.getFileNameWithoutExtension() + " - " + p.presets.getCurrentName(), *safe, report);
        }), true);
    });
}

//==============================================================================
void showMenu (ProcessorBase& p, juce::Component& anchor, std::function<void()> askSave, Report report)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Preset");
    m.addItem (1, "Save as user preset...");
    m.addItem (2, "Export this preset (.drone file)...");
    m.addItem (3, "Import presets (.drone or .zip pack)...");
    m.addItem (4, "Export all user presets as pack (.zip)...");
    m.addItem (5, "Show user preset folder");
    m.addSectionHeader ("Audio");
    m.addItem (6, p.synth ? "Render drone to WAV..." : "Process audio file to WAV...");
    juce::Component::SafePointer<juce::Component> safe (&anchor);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor), [&p, safe, askSave, report] (int r)
    {
        if (safe == nullptr) return;
        juce::Component* parent = safe->findParentComponentOfClass<juce::AudioProcessorEditor>();
        if (parent == nullptr) parent = safe->getTopLevelComponent();
        switch (r)
        {
            case 1: if (askSave) askSave(); break;
            case 2: exportPreset (p, *parent, report); break;
            case 3: importPresets (p, *parent, report); break;
            case 4: exportPack (p, *parent, report); break;
            case 5: openUserFolder (p); break;
            case 6: renderToWav (p, *parent, report); break;
            default: break;
        }
    });
}
} // namespace drone::fileops
