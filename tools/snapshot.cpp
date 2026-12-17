// Dev tool: renders the drONE / drONE FX editors with live audio running into PNGs (for the manual).
#include "shared/ProcessorBase.h"
#include "shared/DroneEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>

using Setup = std::function<void (drone::ProcessorBase&)>;
using UiSetup = std::function<void (drone::ProcessorBase&, drone::DroneEditor&)>;

static juce::File makeTestSample()
{
    // a short "field recording": filtered noise wind + a bowed glass tone, so the waveform shows structure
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
        const float v = 0.5f * env * (std::sin (6.2832f * 523.0f * t) + 0.4f * std::sin (6.2832f * 1311.0f * t))
                        + lp * 2.5f * (0.5f + 0.5f * std::sin (t * 2.1f));
        b.setSample (0, i, v * 0.7f); b.setSample (1, i, v * 0.7f);
    }
    juce::WavAudioFormat wav;
    if (auto os = f.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (b, 0, n); }
    return f;
}

static void save (const juce::Image& img, const juce::File& out)
{
    out.deleteFile();
    if (auto os = out.createOutputStream()) { juce::PNGImageFormat png; png.writeImageToStream (img, *os); }
    std::printf ("wrote %s\n", out.getFileName().toRawUTF8());
}

static bool gKeepSkin = false;
static drone::Series gSeries = drone::Series::Analog;
static float gScale = std::getenv ("SCALE") ? (float) std::atof (std::getenv ("SCALE")) : 1.0f;   // picture scale
static std::function<float (double)> gInput;
static std::function<void (int, juce::MidiBuffer&)> gMidi;   // optional MIDI per 512-sample block               // optional FX input signal (seconds -> sample)
static std::function<void (drone::ProcessorBase&, drone::DroneEditor&)> gPost;   // runs after the audio, before the picture
static void shoot (bool synth, int program, const juce::File& out, const juce::String& page = {},
                   Setup setup = {}, UiSetup ui = {}, bool night = false, juce::Rectangle<int> crop = {}, bool menu = false)
{
    if (! gKeepSkin) drone::DroneEditor::setNightSetting (night);
    drone::ProcessorBase p (synth, false, gSeries);
    p.setPlayConfigDetails (synth ? 0 : 2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.setCurrentProgram (program);
    if (setup) setup (p);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& de = *dynamic_cast<drone::DroneEditor*> (ed.get());
    ed->setVisible (true);
    if (page.isNotEmpty()) de.showPage (page);
    if (ui && ! menu) ui (p, de);
    juce::AudioBuffer<float> buf (2, 512);
    for (int frame = 0; frame < 140; ++frame)
    {
        for (int k = 0; k < 3; ++k)
        {
            juce::MidiBuffer midi;
            if (gMidi) gMidi (frame * 3 + k, midi);
            else if (synth && frame == 0 && k == 0) for (int n : { 48, 55, 62, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            buf.clear();
            if (! synth)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 512; ++i)
                    {
                        const float t = (float) (frame * 1536 + k * 512 + i);
                        if (gInput) { buf.setSample (ch, i, gInput ((double) t / 48000.0)); continue; }
                        buf.setSample (ch, i, (std::sin (t * 0.0257f) + 0.5f * std::sin (t * 0.0386f)) * 0.25f * (0.6f + 0.4f * std::sin (t * 0.00005f)));
                    }
            p.processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    }
    if (gPost) { gPost (p, de); juce::MessageManager::getInstance()->runDispatchLoopUntil (300); }
    if (ui && menu) ui (p, de);   // menus are built synchronously; shoot before the menu timer can dismiss it
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, gScale);
    if (menu) juce::PopupMenu::dismissAllActiveMenus();
    if (! crop.isEmpty()) img = img.getClippedImage (crop);
    save (img, out);
}

static void clickButton (juce::Component& root, const juce::String& text)
{
    for (auto* c : root.getChildren())
    {
        if (auto* b = dynamic_cast<juce::TextButton*> (c); b && b->getButtonText() == text) { b->triggerClick(); return; }
        clickButton (*c, text);
    }
}

static drone::Knob* findKnob (juce::Component& c, const juce::String& id)
{
    for (auto* ch : c.getChildren())
    {
        if (auto* k = dynamic_cast<drone::Knob*> (ch); k && k->paramId == id && k->isVisible()) return k;
        if (auto* f = findKnob (*ch, id)) return f;
    }
    return nullptr;
}

static void setP (drone::ProcessorBase& p, const char* id, float plain)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argc > 1 ? argv[1] : "/tmp");
    const auto smp = makeTestSample();
    auto lfoOnCutoff = [] (drone::ProcessorBase& p) { p.addModRoute (1, "cutoff", 0.45f); p.addModRoute (2, "gSize", -0.4f); setP (p, "lfo1Rate", 0.35f); };

    // overview day + night
    shoot (true, 7, dir.getChildFile ("01_drONE_day.png"), {}, lfoOnCutoff);
    shoot (true, 7, dir.getChildFile ("02_drONE_night.png"), {}, lfoOnCutoff, {}, true);
    auto keyShots = [dir]
    {   // key detector: an A minor melody with chords, tuned to A4 = 436 Hz, played into drONE FX
        gInput = [] (double t)
        {
            static const int seq[][4] { { 45, 57, 60, 64 }, { 69, 0, 0, 0 }, { 71, 0, 0, 0 }, { 72, 0, 0, 0 }, { 50, 62, 65, 69 }, { 74, 0, 0, 0 }, { 72, 0, 0, 0 },
                                        { 71, 0, 0, 0 }, { 52, 64, 68, 71 }, { 76, 0, 0, 0 }, { 74, 0, 0, 0 }, { 72, 0, 0, 0 }, { 45, 60, 64, 69 }, { 69, 0, 0, 0 } };
            const double step = 0.32; const int idx = (int) (t / step) % 14; const double tt = std::fmod (t, step);
            double v = 0;
            for (int m : seq[idx]) if (m > 0)
            {
                const double f = 436.0 * std::pow (2.0, (m - 69) / 12.0);
                for (int h = 1; h <= 5; ++h) v += 0.12 / h * std::sin (6.283185307 * f * h * t);
            }
            return (float) (v * std::exp (-2.0 * tt));
        };
        shoot (false, 2, dir.getChildFile ("24_key_detector.png"), "KEY", [] (drone::ProcessorBase& p) { p.setKeyDetect (true); });
        gPost = [] (drone::ProcessorBase& p, drone::DroneEditor& e) { p.sendKeyToPitchmap(); e.showPage ("PITCHMAP"); };
        shoot (false, 2, dir.getChildFile ("25_key_sent_pitchmap.png"), "KEY", [] (drone::ProcessorBase& p) { p.setKeyDetect (true); });
        gPost = nullptr; gInput = nullptr;
    };
    if (std::getenv ("KEYONLY")) { keyShots(); return 0; }
    if (std::getenv ("SERIES"))
    {   // the Ink (day + night) and Mythic panels: drONE, drONE FX and both Lite versions
        gKeepSkin = true;
        struct Look { drone::Series s; int skin; const char* tag; };
        for (auto look : { Look { drone::Series::Ink, 0, "ink_day" }, Look { drone::Series::Ink, 1, "ink_night" }, Look { drone::Series::Mythic, 0, "mythic" } })
        {
            if (std::getenv ("ONLY") && juce::String (std::getenv ("ONLY")) != look.tag) continue;
            gSeries = drone::currentSeries() = look.s;
            drone::DroneEditor::setSkinSetting (true, look.skin); drone::DroneEditor::setSkinSetting (false, look.skin);
            const juce::String t (look.tag);
            shoot (true, 7, dir.getChildFile ("series_" + t + "_synth.png"), {}, lfoOnCutoff);
            shoot (true, 7, dir.getChildFile ("series_" + t + "_library.png"), {}, {}, [] (drone::ProcessorBase&, drone::DroneEditor& e) { e.openBrowser(); });
            if (look.s == drone::Series::Ink)
                shoot (true, 7, dir.getChildFile ("series_" + t + "_dropdown.png"), {}, {}, [] (drone::ProcessorBase&, drone::DroneEditor& e) { e.openDropdown(); });
            if (std::getenv ("PAGES"))
                for (auto pg : { "SUB/NOISE", "SAMPLE", "AMP ENV", "ARP/VOICE", "HARMONY", "FORMANT", "PITCHMAP", "SPECTRAL", "SPACE", "TAPE", "KEY", "LFO", "MATRIX", "MACROS" })
                    shoot (true, 7, dir.getChildFile ("series_" + t + "_page_" + juce::String (pg).removeCharacters ("/ ") + ".png"), pg, {}, {}, false, { 0, 455, 960, 210 });
            if (std::getenv ("SYNTHONLY")) continue;
            shoot (false, 2, dir.getChildFile ("series_" + t + "_fx.png"));
            for (int synth = 1; synth >= 0; --synth)
            {
                drone::ProcessorBase p (synth == 1, true, look.s);
                p.setPlayConfigDetails (synth ? 0 : 2, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512);
                if (auto* prm = p.apvts.getParameter ("drone")) prm->setValueNotifyingHost (0.6f);
                std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true);
                juce::AudioBuffer<float> buf (2, 512);
                for (int fr = 0; fr < 60; ++fr)
                {
                    juce::MidiBuffer midi;
                    if (synth && fr == 0) for (int n : { 48, 55, 62, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
                    buf.clear(); p.processBlock (buf, midi);
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
                }
                save (ed->createComponentSnapshot (ed->getLocalBounds(), true, gScale), dir.getChildFile ("series_" + t + (synth ? "_lite.png" : "_fx_lite.png")));
            }
        }
        gSeries = drone::currentSeries() = drone::Series::Analog;
        gKeepSkin = false;
        return 0;
    }
    if (std::getenv ("LITE"))
    {
        for (int synth = 1; synth >= 0; --synth)
            for (float amt : { 0.15f, 0.85f })
            {
                drone::ProcessorBase p (synth == 1, true);
                p.setPlayConfigDetails (synth ? 0 : 2, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512);
                if (auto* prm = p.apvts.getParameter ("drone")) prm->setValueNotifyingHost (amt);
                std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setVisible (true);
                juce::AudioBuffer<float> buf (2, 512);
                for (int fr = 0; fr < 60; ++fr)
                {
                    juce::MidiBuffer midi;
                    if (synth && fr == 0) for (int n : { 48, 55, 62, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
                    buf.clear(); p.processBlock (buf, midi);
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
                }
                save (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f),
                      dir.getChildFile (juce::String (synth ? "lite_synth_" : "lite_fx_") + juce::String ((int) (amt * 100)) + ".png"));
            }
        return 0;
    }
    auto foldShots = [dir, lfoOnCutoff]
    {
        auto fold = [] (int mask) { return [mask] (drone::ProcessorBase& p) { p.apvts.state.setProperty ("uiCollapsed", mask, nullptr); }; };
        shoot (true, 7, dir.getChildFile ("26_fold_keyboard.png"), {}, fold (1 << 4));
        shoot (true, 7, dir.getChildFile ("27_fold_scope_pages_keys.png"), {}, fold ((1 << 1) | (1 << 3) | (1 << 4)));
        shoot (true, 7, dir.getChildFile ("28_fold_pages_only.png"), "AMP ENV", fold ((1 << 0) | (1 << 1) | (1 << 2) | (1 << 4)));
        shoot (false, 2, dir.getChildFile ("29_fx_fold_scope.png"), {}, fold (1 << 0));
        juce::ignoreUnused (lfoOnCutoff);
    };
    auto synthKey = [dir]
    {   // the instrument listens to itself: a D dorian melody with chords played from MIDI
        gMidi = [] (int block, juce::MidiBuffer& m)
        {
            static const int seq[][4] { { 38, 50, 57, 62 }, { 62, 0, 0, 0 }, { 64, 0, 0, 0 }, { 65, 0, 0, 0 }, { 43, 55, 59, 62 }, { 67, 0, 0, 0 }, { 69, 0, 0, 0 },
                                        { 71, 0, 0, 0 }, { 41, 53, 57, 60 }, { 72, 0, 0, 0 }, { 69, 0, 0, 0 }, { 65, 0, 0, 0 }, { 38, 50, 57, 65 }, { 62, 0, 0, 0 } };
            const int per = 14;    // blocks per step (~150 ms)
            if (block % per != 0) return;
            const int st = (block / per) % 14, prev = (st + 13) % 14;
            if (block > 0) for (int n : seq[prev]) if (n > 0) m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            for (int n : seq[st]) if (n > 0) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 1);
        };
        shoot (true, 18, dir.getChildFile ("30_synth_key_detector.png"), "KEY", [] (drone::ProcessorBase& p) { p.setKeyDetect (true); });
        gMidi = nullptr;
    };
    if (std::getenv ("FOLDONLY")) { foldShots(); synthKey(); return 0; }
    if (std::getenv ("QUICK")) { drone::DroneEditor::setNightSetting (false); return 0; }
    if (std::getenv ("SKINS"))
    {
        gKeepSkin = true;
        for (int i = 0; i < (int) drone::skins().size(); ++i)
        {
            drone::DroneEditor::setSkinSetting (true, i); drone::DroneEditor::setSkinSetting (false, i);
            const juce::String n = juce::String (i) + "_" + drone::skins()[(size_t) i].name;
            shoot (true, 7, dir.getChildFile ("skin_synth_" + n + ".png"), {}, lfoOnCutoff);
            shoot (false, 2, dir.getChildFile ("skin_fx_" + n + ".png"));
        }
        gKeepSkin = false;
        drone::DroneEditor::setNightSetting (false);
        return 0;
    }
    shoot (false, 2, dir.getChildFile ("03_drONE_FX_day.png"));
    shoot (false, 2, dir.getChildFile ("04_drONE_FX_night.png"), {}, {}, {}, true);
    // modulation
    shoot (true, 7, dir.getChildFile ("05_lfo.png"), "LFO", lfoOnCutoff);
    shoot (true, 7, dir.getChildFile ("06_matrix.png"), "MATRIX", lfoOnCutoff);
    shoot (true, 7, dir.getChildFile ("07_macros.png"), "MACROS", [] (drone::ProcessorBase& p) { setP (p, "macro1", 0.7f); setP (p, "macro2", 0.45f); });
    shoot (true, 7, dir.getChildFile ("08_modring_closeup.png"), {}, [] (drone::ProcessorBase& p)
           { p.addModRoute (1, "cutoff", 0.45f); p.addModRoute (5, "waveA", 0.35f); setP (p, "macro1", 0.8f); },
           {}, false, { 640, 40, 320, 300 });
    // knob menu (MIDI learn / modulate with)
    shoot (true, 7, dir.getChildFile ("09_knob_menu.png"), {}, {}, [] (drone::ProcessorBase&, drone::DroneEditor& e)
           { if (auto* k = findKnob (e, "cutoff")) k->showMenu(); }, false, { 0, 40, 480, 460 }, true);
    shoot (true, 7, dir.getChildFile ("10_midi_learn.png"), {}, [] (drone::ProcessorBase& p) { p.startMidiLearn ("cutoff"); },
           [] (drone::ProcessorBase&, drone::DroneEditor& e) { e.setInfo ("MIDI Learn", "Move a knob or fader on your MIDI controller to assign it to TONE."); },
           false, { 0, 40, 420, 330 });
    // presets, undo, A/B, dice
    {
        auto fav = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("drONE/favorites.txt");
        fav.getParentDirectory().createDirectory();
        fav.replaceWithText ("Synth|Monolith\nSynth|Cathedral Halo\nSynth|Dust Choir\nSynth|Northern Lights\n");
    }
    shoot (true, 7, dir.getChildFile ("11_preset_browser.png"), {}, {}, [] (drone::ProcessorBase&, drone::DroneEditor& e) { e.openBrowser(); });
    shoot (true, 7, dir.getChildFile ("11b_dice_locks.png"), {}, [] (drone::ProcessorBase& p) { p.setWindowLock ("TEXTURE", { "gSize", "harmony", "shimmer", "mix", "releaseEnv" }, true); p.setWindowLock ("OSC B", { "waveB", "levelB", "octB", "semiB", "unisonB", "detuneB" }, true); },
           [] (drone::ProcessorBase&, drone::DroneEditor& e) { clickButton (e, "LOCKS"); }, false, { 520, 0, 440, 300 }, true);
    shoot (true, 7, dir.getChildFile ("12_topbar.png"), {}, [] (drone::ProcessorBase& p) { p.setWindowLock ("TEXTURE", { "gSize", "harmony", "shimmer", "mix", "releaseEnv" }, true); p.setWindowLock ("OSC B", { "waveB", "levelB", "octB", "semiB", "unisonB", "detuneB" }, true); },
           {}, false, { 0, 0, 960, 40 });
    // sample import
    shoot (true, 7, dir.getChildFile ("13_sample.png"), "SAMPLE", [smp] (drone::ProcessorBase& p) { p.loadAudioFile (smp); setP (p, "smpStart", 0.2f); });
    shoot (false, 2, dir.getChildFile ("14_fx_capture.png"), "CAPTURE", [smp] (drone::ProcessorBase& p) { p.loadAudioFile (smp); });
    // sound sections
    shoot (true, 7, dir.getChildFile ("15_tape.png"), "TAPE", [] (drone::ProcessorBase& p)
           { setP (p, "tapeWow", 0.4f); setP (p, "tapeSat", 0.2f); setP (p, "tapeHiss", 0.2f); setP (p, "tapeCrackle", 0.3f); setP (p, "bypTape", 0); });
    shoot (true, 7, dir.getChildFile ("16_echo.png"), "ECHO", [] (drone::ProcessorBase& p) { setP (p, "echoMix", 0.35f); setP (p, "echoSync", 1); });
    shoot (true, 7, dir.getChildFile ("17_space.png"), "SPACE", [] (drone::ProcessorBase& p) { setP (p, "spaceType", 1); setP (p, "duck", 0.4f); });
    shoot (false, 2, dir.getChildFile ("18_fx_space_duck.png"), "SPACE", [] (drone::ProcessorBase& p) { setP (p, "duckSrc", 1); setP (p, "duck", 0.6f); });
    shoot (true, 13, dir.getChildFile ("19_spectral_freeze.png"), "SPECTRAL", [] (drone::ProcessorBase& p) { setP (p, "specFreeze", 1); });
    shoot (true, 7, dir.getChildFile ("20_arp_voice.png"), "ARP/VOICE", [] (drone::ProcessorBase& p)
           { setP (p, "arpOn", 1); setP (p, "chordMode", 2); setP (p, "voiceMode", 2); setP (p, "glide", 0.12f); });
    shoot (true, 7, dir.getChildFile ("21_infobar.png"), {}, {}, [] (drone::ProcessorBase&, drone::DroneEditor& e)
           { e.setInfo ("Grain size", "Length of each grain. Short = grainy texture, long = smooth pads."); }, false, { 0, 776, 960, 22 });
    keyShots();
    shoot (true, 7, dir.getChildFile ("22_night_matrix.png"), "MATRIX", lfoOnCutoff, {}, true);
    shoot (false, 9, dir.getChildFile ("23_fx_pitchmap_night.png"), "PITCHMAP", {}, {}, true);
    drone::DroneEditor::setNightSetting (false);
    return 0;
}
