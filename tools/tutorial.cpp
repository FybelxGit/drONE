// Dev tool: plays a scripted tutorial through real drONE / drONE FX instances.
// Input: script.json (from tools/tutorial_script.py). Output per frame: the visible editor at 2x
// (view/NNNNN.jpg) + a JSON with control positions (for cursor / highlights), and master.wav.
#include "shared/ProcessorBase.h"
#include "shared/DroneEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 48000.0, FPS = 30.0, BPM = 84.0;
static constexpr int SPF = 1600;

struct Head : juce::AudioPlayHead
{
    double t = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (BPM); p.setIsPlaying (true); p.setPpqPosition (t * BPM / 60.0); p.setTimeInSeconds (t);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

struct Inst
{
    std::unique_ptr<drone::ProcessorBase> p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    juce::MidiBuffer pending;
    std::vector<int> held;
    Inst (bool synth, Head& h)
    {
        p = std::make_unique<drone::ProcessorBase> (synth);
        p->setPlayConfigDetails (synth ? 0 : 2, 2, SR, SPF);
        p->setPlayHead (&h);
        p->prepareToPlay (SR, SPF);
    }
    drone::DroneEditor& editor()
    {
        if (! ed) { ed.reset (p->createEditor()); ed->setVisible (true); }
        return *dynamic_cast<drone::DroneEditor*> (ed.get());
    }
    void set (const juce::String& id, float plain)
    {
        if (auto* prm = p->apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    }
    float get (const juce::String& id)
    {
        if (auto* prm = p->apvts.getParameter (id)) return prm->convertFrom0to1 (prm->getValue());
        return 0.0f;
    }
};

static void collect (juce::Component& ed, juce::Component& c, juce::Array<juce::var>& knobs, juce::Array<juce::var>& buttons, juce::Array<juce::var>& combos)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible()) continue;
        if (auto* k = dynamic_cast<drone::Knob*> (ch))
        {
            const auto sb = k->slider.getBounds().toFloat();
            const auto cpt = ed.getLocalPoint (k, juce::Point<float> (sb.getCentreX(), sb.getY() + sb.getWidth() * 0.5f));
            const auto edge = ed.getLocalPoint (k, juce::Point<float> (sb.getCentreX() + (float) k->getKnobSize() * 0.5f, sb.getY() + sb.getWidth() * 0.5f));
            auto* o = new juce::DynamicObject();
            o->setProperty ("id", k->paramId); o->setProperty ("x", cpt.x); o->setProperty ("y", cpt.y); o->setProperty ("r", edge.x - cpt.x);
            knobs.add (juce::var (o));
            continue;
        }
        if (auto* b = dynamic_cast<juce::Button*> (ch))
        {
            const auto r = ed.getLocalArea (b, b->getLocalBounds()).toFloat();
            auto* o = new juce::DynamicObject();
            o->setProperty ("text", b->getButtonText()); o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
            buttons.add (juce::var (o));
            continue;
        }
        if (auto* cb = dynamic_cast<juce::ComboBox*> (ch))
        {
            const auto r = ed.getLocalArea (cb, cb->getLocalBounds()).toFloat();
            auto* o = new juce::DynamicObject();
            o->setProperty ("text", cb->getText()); o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
            combos.add (juce::var (o));
        }
        collect (ed, *ch, knobs, buttons, combos);
    }
}

static void writeScene (juce::Component& ed, const juce::File& f)
{
    juce::Array<juce::var> knobs, buttons, combos;
    collect (ed, ed, knobs, buttons, combos);
    auto* root = new juce::DynamicObject();
    root->setProperty ("knobs", knobs); root->setProperty ("buttons", buttons); root->setProperty ("combos", combos);
    root->setProperty ("w", ed.getWidth()); root->setProperty ("h", ed.getHeight());
    f.replaceWithText (juce::JSON::toString (juce::var (root), true));
}

static juce::File makeTestSample()
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Glass Bowl Field Rec.wav");
    if (f.existsAsFile()) return f;
    const int sr = 48000, n = sr * 4;
    juce::AudioBuffer<float> b (2, n);
    juce::Random r (9); float lp = 0;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) sr;
        lp += 0.02f * (r.nextFloat() * 2 - 1 - lp);
        const float env = std::min (1.0f, t * 2.0f) * std::exp (-0.35f * t);
        const float v = 0.5f * env * (std::sin (6.2832f * 523.0f * t) + 0.4f * std::sin (6.2832f * 1311.0f * t)) + lp * 2.5f * (0.5f + 0.5f * std::sin (t * 2.1f));
        b.setSample (0, i, v * 0.7f); b.setSample (1, i, v * 0.7f);
    }
    juce::WavAudioFormat wav;
    if (auto os = f.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (b, 0, n); }
    return f;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File script (argv[1]), out (argv[2]);
    out.createDirectory(); out.getChildFile ("view").createDirectory();
    const auto js = juce::JSON::parse (script);
    const double total = (double) js["duration"];
    auto events = *js["events"].getArray();
    std::sort (events.begin(), events.end(), [] (const juce::var& a, const juce::var& b) { return (double) a["t"] < (double) b["t"]; });
    auto views = *js["views"].getArray();    // [ { t0, t1, inst } ]

    drone::DroneEditor::setSkinSetting (true, 0); drone::DroneEditor::setSkinSetting (false, 2);
    Head head;
    Inst S (true, head), F (false, head);
    S.editor(); F.editor();
    const auto sample = makeTestSample();

    struct Ramp { Inst* in; juce::String id; float a, b; double t0, t1; };
    std::vector<Ramp> ramps;
    const int frames = (int) (total * FPS);
    juce::AudioBuffer<float> master (2, frames * SPF); master.clear();
    juce::AudioBuffer<float> bs (2, SPF), bf (2, SPF);
    juce::JPEGImageFormat jpg; jpg.setQuality (0.92f);
    size_t ev = 0;
    float fxMix = 0.0f;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();

    for (int f = 0; f < frames; ++f)
    {
        const double t = f / FPS;
        head.t = t;
        // which editor is on screen
        juce::String view = "synth";
        for (auto& v : views) if (t >= (double) v["t0"] && t < (double) v["t1"]) view = v["inst"].toString();

        while (ev < events.size() && (double) events[ev]["t"] <= t)
        {
            const juce::var e = events[ev++];
            const auto type = e["type"].toString();
            Inst& in = e["inst"].toString() == "fx" ? F : S;
            auto& ed = in.editor();
            if (type == "program") in.p->setCurrentProgram ((int) e["n"]);
            else if (type == "param") in.set (e["id"].toString(), (float) e["v"]);
            else if (type == "ramp") ramps.push_back ({ &in, e["id"].toString(), e.hasProperty ("from") ? (float) e["from"] : in.get (e["id"].toString()), (float) e["to"], t, t + (double) e["dur"] });
            else if (type == "page") ed.showPage (e["name"].toString());
            else if (type == "browser") { if ((bool) e["open"]) ed.openBrowser(); else ed.closeBrowser(); }
            else if (type == "load") in.p->presets.load ((int) e["n"]);
            else if (type == "ab") in.p->switchAB ((int) e["slot"]);
            else if (type == "copyab") in.p->copyABToOther();
            else if (type == "undo") in.p->undo.undo();
            else if (type == "redo") in.p->undo.redo();
            else if (type == "txn") in.p->undo.beginNewTransaction();
            else if (type == "dice") in.p->randomise();
            else if (type == "lock")
            {   // older scripts number the windows; map them to window names
                static const char* names[] { "SOURCE", "FILT ENV", "TEXTURE", "SPECTRAL", "SPACE", "LFO" };
                const juce::String w = e.hasProperty ("w") ? e["w"].toString() : juce::String (names[juce::jlimit (0, 5, (int) e["n"])]);
                juce::StringArray ids;
                for (auto& wi : ed.windowList()) if (wi.first == w) ids = wi.second;
                in.p->setWindowLock (w, ids, (bool) e["on"]);
            }
            else if (type == "fold") ed.setFoldMask ((int) e["mask"]);
            else if (type == "skin") ed.applySkin ((int) e["n"]);
            else if (type == "on") { for (auto& n : *e["n"].getArray()) { in.pending.addEvent (juce::MidiMessage::noteOn (1, (int) n, (juce::uint8) (int) e.getProperty ("vel", 96)), 0); in.held.push_back ((int) n); } }
            else if (type == "off") { for (int n : in.held) in.pending.addEvent (juce::MidiMessage::noteOff (1, n), 0); in.held.clear(); }
            else if (type == "sample") in.p->loadAudioFile (sample);
            else if (type == "learn") in.p->startMidiLearn (e["id"].toString());
            else if (type == "learncc") { in.pending.addEvent (juce::MidiMessage::controllerEvent (1, (int) e["cc"], (int) e["v"]), 0); }
            else if (type == "mod") in.p->addModRoute ((int) e["src"], e["id"].toString(), (float) e["amt"]);
            else if (type == "keydetect") in.p->setKeyDetect ((bool) e["on"]);
            else if (type == "sendkey") in.p->sendKeyToPitchmap();
            else if (type == "info") ed.setInfo (e["title"].toString(), e["text"].toString());
        }
        for (auto it = ramps.begin(); it != ramps.end();)
        {
            const float k = (float) juce::jlimit (0.0, 1.0, (t - it->t0) / juce::jmax (1e-3, it->t1 - it->t0));
            const float e = k * k * (3 - 2 * k);
            it->in->set (it->id, it->a + (it->b - it->a) * e);
            if (t >= it->t1) it = ramps.erase (it); else ++it;
        }

        // audio: the instrument always plays; drONE FX processes it while FX is on screen
        bs.clear();
        S.p->processBlock (bs, S.pending); S.pending.clear();
        const float target = view == "fx" ? 1.0f : 0.0f;
        fxMix += (target - fxMix) * 0.15f;
        for (int ch = 0; ch < 2; ++ch) bf.copyFrom (ch, 0, bs, ch, 0, SPF);
        if (fxMix > 0.01f || view == "fx") { F.p->processBlock (bf, F.pending); F.pending.clear(); }
        for (int ch = 0; ch < 2; ++ch)
        {
            master.addFrom (ch, f * SPF, bs, ch, 0, SPF, 1.0f - fxMix);
            master.addFrom (ch, f * SPF, bf, ch, 0, SPF, fxMix);
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
        auto& vis = view == "fx" ? F.editor() : S.editor();
        const auto name = juce::String (f).paddedLeft ('0', 5);
        auto img = vis.createComponentSnapshot (vis.getLocalBounds(), true, 2.0f);
        auto file = out.getChildFile ("view").getChildFile (name + ".jpg"); file.deleteFile();
        if (auto os = file.createOutputStream()) jpg.writeImageToStream (img, *os);
        writeScene (vis, out.getChildFile ("view").getChildFile (name + ".json"));
        if (f % 150 == 0) { std::printf ("t=%5.1f s (%.0f s)\n", t, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0); std::fflush (stdout); }
    }
    master.applyGain (0.6f);
    juce::WavAudioFormat wav;
    auto wf = out.getChildFile ("master.wav"); wf.deleteFile();
    if (auto os = wf.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), SR, 2, 32, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (master, 0, master.getNumSamples()); }
    std::printf ("peak %.3f\n", master.getMagnitude (0, master.getNumSamples()));
    S.ed.reset(); F.ed.reset();
    drone::DroneEditor::setSkinSetting (true, 0); drone::DroneEditor::setSkinSetting (false, 2);
    return 0;
}
