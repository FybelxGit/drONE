// Dev tool: a short film of drONE Ink in use. Plays real drONE Ink / drONE Ink FX instances, renders the editor
// for every video frame and notes where the mouse is and what is happening:
//   out/master.wav        the sound
//   out/frames/NNNNN.jpg  the editor (scale 1.3)
//   out/frames/NNNNN.txt  "plugin x y pressed|caption|subcaption"  (x, y in editor pixels at scale 1)
// tools/design/ink_demo_comp.py puts this together into the video.
#include "shared/ProcessorBase.h"
#include "shared/DroneEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 48000.0, FPS = 30.0;
// SCORE=live: the short film of the living ink (rest, sound, notes, a knob, new presets, night)
static const bool kLive = std::getenv ("SCORE") != nullptr && juce::String (std::getenv ("SCORE")) == "live";
static const double TOTAL = kLive ? 40.0 : 48.0;
static constexpr int SPF = 1600;
static constexpr float SCALE = 1.3f;
static double gT = 0.0;

struct Head : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (70.0); p.setIsPlaying (true); p.setTimeInSeconds (gT); p.setPpqPosition (gT * 70.0 / 60.0);
        return p;
    }
};

struct Inst
{
    std::unique_ptr<drone::ProcessorBase> p;
    juce::MidiBuffer pending;
    std::vector<int> held;
    Inst (bool synth, Head& h)
    {
        p = std::make_unique<drone::ProcessorBase> (synth, false, drone::Series::Ink);
        p->setPlayConfigDetails (synth ? 0 : 2, 2, SR, SPF);
        p->setPlayHead (&h);
        p->prepareToPlay (SR, SPF);
    }
    void on (std::initializer_list<int> notes, int vel = 92) { for (int n : notes) { pending.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) vel), 0); held.push_back (n); } }
    void off (int n) { pending.addEvent (juce::MidiMessage::noteOff (1, n), 0); held.erase (std::remove (held.begin(), held.end(), n), held.end()); }
    void allOff() { for (int n : held) pending.addEvent (juce::MidiMessage::noteOff (1, n), 0); held.clear(); }
    float get (const char* id) { auto* prm = p->apvts.getParameter (id); return prm ? prm->convertFrom0to1 (prm->getValue()) : 0.0f; }
    void set (const char* id, float plain) { if (auto* prm = p->apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain)); }
    void setNorm (const char* id, float v) { if (auto* prm = p->apvts.getParameter (id)) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); }
    float norm (const char* id) { auto* prm = p->apvts.getParameter (id); return prm ? prm->getValue() : 0.0f; }
    void run (juce::AudioBuffer<float>& b) { p->processBlock (b, pending); pending.clear(); }
};

static void clickButton (juce::Component& root, const juce::String& text)
{
    for (auto* c : root.getChildren())
    {
        if (auto* b = dynamic_cast<juce::TextButton*> (c); b && b->getButtonText() == text) { b->triggerClick(); return; }
        clickButton (*c, text);
    }
}

static bool visibleIn (juce::Component* c, juce::Component& ed)
{   // isShowing() needs a desktop window; the demo editor has none
    for (; c != nullptr && c != &ed; c = c->getParentComponent()) if (! c->isVisible()) return false;
    return c == &ed;
}

static juce::Component* findKnob (juce::Component& root, const juce::String& id, juce::Component& ed)
{   // the knob on the face (the pages may show the same parameter again)
    for (auto* c : root.getChildren())
    {
        if (auto* k = dynamic_cast<drone::Knob*> (c); k && k->paramId == id && visibleIn (k, ed) && ed.getLocalArea (k, k->getLocalBounds()).getY() < 440) return k;
        if (auto* f = findKnob (*c, id, ed)) return f;
    }
    return nullptr;
}

static juce::Point<float> knobCentre (juce::Component& ed, const juce::String& id)
{
    if (auto* k = dynamic_cast<drone::Knob*> (findKnob (ed, id, ed)))
    {
        const auto sb = k->slider.getBounds().toFloat();
        return ed.getLocalPoint (k, juce::Point<float> (sb.getCentreX(), sb.getY() + sb.getWidth() * 0.5f));
    }
    return { 480, 300 };
}

static float ease (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3 - 2 * x); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "/tmp/inkdemo");
    out.getChildFile ("frames").createDirectory();
    drone::currentSeries() = drone::Series::Ink;
    drone::DroneEditor::setSkinSetting (true, 0); drone::DroneEditor::setSkinSetting (false, 0);
    drone::artClock() = [] { return gT; };

    Head head;
    Inst A (true, head), FX (false, head);
    auto byName = [] (Inst& in, const juce::String& n)
    {
        auto& e = in.p->presets.getEntries();
        for (int i = 0; i < e.size(); ++i) if (e[i].name == n) return i;
        return 0;
    };
    std::unique_ptr<juce::AudioProcessorEditor> ed (A.p->createEditor());
    ed->setVisible (true);
    auto* cur = ed.get();          // the editor on screen (synth, later FX)
    bool onFx = false;

    const int frames = (int) (TOTAL * FPS);
    juce::AudioBuffer<float> master (2, frames * SPF); master.clear();
    juce::AudioBuffer<float> ba (2, SPF), bf (2, SPF);
    juce::JPEGImageFormat jpg; jpg.setQuality (0.93f);

    // the presets of the film (factory names); fall back to fixed numbers if one is renamed
    const int p1 = byName (A, "Amber Fields"), p2 = byName (A, "Cathedral Halo"), p3 = byName (A, "Glass Choir"), p4 = byName (A, "Velvet Horizon");
    juce::String caption, sub;
    juce::Point<float> mouse { 600, 600 }; bool pressed = false;
    juce::Point<float> mouseFrom = mouse, mouseTo = mouse; double moveStart = 0, moveEnd = 0;
    auto moveTo = [&] (juce::Point<float> p, double t, double dur) { mouseFrom = mouse; mouseTo = p; moveStart = t; moveEnd = t + dur; };
    struct Tweak { const char* id; double t0, t1; float from, to; };
    std::vector<Tweak> tweaks;
    auto tweak = [&] (const char* id, double t0, double dur, float to) { tweaks.push_back ({ id, t0, t0 + dur, -1.0f, to }); };
    const auto t0 = juce::Time::getMillisecondCounterHiRes();

    for (int f = 0; f < frames; ++f)
    {
        const double t = f / FPS;
        gT = t;
        auto at = [&] (double s) { return f == (int) std::lround (s * FPS); };
        auto& de = *dynamic_cast<drone::DroneEditor*> (cur);

        // ---------------------------------------------------------------- score
        if (kLive)
        {
            if (at (0.0))
            {
                A.p->presets.load (p1);
                caption = "Even at rest the ink lives"; sub = "nothing is played: the ink flows, the grass below glitches, the numbers keep counting";
                moveTo ({ 900, 700 }, 0.0, 0.1);
            }
            if (at (4.5)) { caption = "Sketched frames"; sub = "four sketches in the same style take turns at a steady tempo, never touching a control"; moveTo ({ 245, 250 }, 4.5, 0.9); }
            if (at (9.0)) { A.on ({ 48, 55, 62, 63, 70 }, 80); caption = "It breathes with the sound"; sub = "swells and darkens with the level"; }
            if (at (14.0)) { A.allOff(); caption = "Notes land as drops"; sub = "a quick splash, then they soak into the paper"; }
            {
                static const int mel[] { 67, 70, 74, 72, 75, 79 };
                for (int i = 0; i < 6; ++i)
                    if (at (14.2 + i * 0.8)) { A.allOff(); A.on ({ mel[i], mel[i] - 12 }, 96); }
                if (at (19.0)) { A.allOff(); A.on ({ 48, 55, 60, 62, 67 }, 80); }
            }
            if (at (19.2)) { caption = "Turn a knob: the ink flows"; sub = "into its new shape, no steps, no jumps"; moveTo (knobCentre (de, "cutoff"), 19.2, 0.7); }
            if (at (20.0)) { pressed = true; tweak ("cutoff", 20.0, 2.6, 0.95f); }
            if (at (22.8)) { pressed = false; moveTo (knobCentre (de, "mix"), 22.8, 0.6); }
            if (at (23.5)) { pressed = true; tweak ("mix", 23.5, 2.6, 0.95f); }
            if (at (26.3)) { pressed = false; sub = "while it is wet it moves more"; moveTo ({ 600, 330 }, 26.3, 0.8); }
            if (at (28.0)) { caption = "A new preset soaks in"; sub = "from the middle outwards"; moveTo ({ 680, 27 }, 28.0, 0.6); }
            {
                const int seq[] { p2, p3 };
                for (int i = 0; i < 2; ++i)
                    if (at (29.0 + i * 3.0)) { pressed = true; A.allOff(); A.p->presets.load (seq[i]); A.on ({ 50 + i * 2, 57 + i * 2, 64 + i * 2, 69 + i * 2 }, 84); }
                for (int i = 0; i < 2; ++i) if (at (29.2 + i * 3.0)) pressed = false;
            }
            if (at (34.6)) { caption = "Day and night"; sub = "the ink keeps moving on black paper"; moveTo ({ 890, 787 }, 34.6, 0.7); }
            if (at (35.4)) { pressed = true; clickButton (*cur, "NIGHT"); }
            if (at (35.6)) pressed = false;
            if (at (38.5)) A.allOff();
        }
        else
        {
            if (at (0.0))
            {
                A.p->presets.load (p1);
                A.on ({ 48, 55, 62, 63, 70 }, 80);
                caption = "Every preset prints its own sound"; sub = "the print breathes with the level";
                moveTo ({ 560, 640 }, 0.0, 0.1);
            }
            if (at (6.0))
            {   // single notes: each leaves a drop (the last three stay)
                A.allOff();
                caption = "Notes leave drops"; sub = "the last three, mirrored, fading";
            }
            {
                static const int mel[] { 67, 70, 74, 72, 75, 79, 77, 74 };
                for (int i = 0; i < 8; ++i)
                    if (at (6.0 + i * 0.75)) { A.allOff(); A.on ({ mel[i], mel[i] - 12 }, 96); }
                if (at (12.0)) { A.allOff(); A.on ({ 48, 55, 60, 62, 67 }, 80); }
            }
            // live changes: the print is wet while the sound changes
            if (at (12.5)) { caption = "Turn a knob: the print changes"; sub = "TONE: brighter = more ragged edges"; moveTo (knobCentre (de, "cutoff"), 12.5, 0.8); }
            if (at (13.4)) { pressed = true; tweak ("cutoff", 13.4, 2.2, 0.92f); }
            if (at (15.8)) { pressed = false; sub = "SPACE: spatter and bleeding ink"; moveTo (knobCentre (de, "mix"), 15.8, 0.8); }
            if (at (16.7)) { pressed = true; tweak ("mix", 16.7, 2.2, 0.95f); }
            if (at (19.1)) { pressed = false; sub = "GRAIN: the size of the blots"; moveTo (knobCentre (de, "gSize"), 19.1, 0.7); }
            if (at (19.9)) { pressed = true; tweak ("gSize", 19.9, 2.0, 0.15f); }
            if (at (22.1)) { pressed = false; sub = "HARMONY: echoed contours"; moveTo (knobCentre (de, "harmony"), 22.1, 0.6); }
            if (at (22.8)) { pressed = true; tweak ("harmony", 22.8, 1.8, 0.9f); }
            if (at (24.8)) { pressed = false; sub = "RELEASE: drips run down"; moveTo (knobCentre (de, "releaseEnv"), 24.8, 0.7); }
            if (at (25.6)) { pressed = true; tweak ("releaseEnv", 25.6, 1.8, 0.95f); }
            if (at (27.6)) { pressed = false; caption = "Still wet until it is saved"; sub = "the print is soft while the sound changes"; moveTo ({ 600, 330 }, 27.6, 0.8); }
            // next presets: each one its own print
            if (at (30.0)) { caption = "Next preset, new print"; sub = ""; moveTo ({ 650, 27 }, 30.0, 0.7); }
            {
                const int seq[] { p2, p3, p4 };
                for (int i = 0; i < 3; ++i)
                    if (at (31.0 + i * 1.8)) { pressed = true; A.allOff(); A.p->presets.load (seq[i]); A.on ({ 50 + i * 2, 57 + i * 2, 64 + i * 2, 69 + i * 2 }, 84); }
                for (int i = 0; i < 3; ++i) if (at (31.25 + i * 1.8)) pressed = false;
            }
            // night
            if (at (36.4)) { caption = "Day and night"; sub = "one key switches the paper"; moveTo ({ 890, 787 }, 36.4, 0.8); }
            if (at (37.3)) { pressed = true; clickButton (*cur, "NIGHT"); }
            if (at (37.5)) pressed = false;
            // drONE Ink FX
            if (at (41.5))
            {
                caption = "drONE Ink FX"; sub = "the print listens to what comes in";
                A.allOff(); A.p->presets.load (p1);
                drone::DroneEditor::setSkinSetting (false, 0);
                FX.p->setCurrentProgram (6);
                ed.reset (FX.p->createEditor()); ed->setVisible (true); cur = ed.get(); onFx = true;
                moveTo ({ 700, 600 }, 41.5, 0.1);
            }
            {
                static const int mel[] { 72, 75, 79, 82, 79, 77, 75, 74, 72 };
                for (int i = 0; i < 9; ++i)
                    if (at (41.6 + i * 0.6)) { A.allOff(); A.on ({ mel[i] }, 104); }
                if (at (47.0)) A.allOff();
            }

        }

        // ---------------------------------------------------------------- knob moves and mouse
        for (auto& tw : tweaks)
            if (t >= tw.t0 && t <= tw.t1 + 0.05)
            {
                if (tw.from < 0.0f) tw.from = A.norm (tw.id);
                A.setNorm (tw.id, tw.from + (tw.to - tw.from) * ease ((float) ((t - tw.t0) / (tw.t1 - tw.t0))));
                if (! onFx) mouse = knobCentre (de, tw.id).translated (0, -18.0f * ease ((float) ((t - tw.t0) / (tw.t1 - tw.t0))) * (tw.to > tw.from ? 1.0f : -1.0f));
            }
        if (t >= moveStart && t <= moveEnd + 0.04)
        {
            const float k = ease ((float) ((t - moveStart) / juce::jmax (0.01, moveEnd - moveStart)));
            mouse = mouseFrom + (mouseTo - mouseFrom) * k;
        }

        // ---------------------------------------------------------------- audio
        ba.clear();
        A.run (ba);
        if (onFx)
        {
            for (int ch = 0; ch < 2; ++ch) bf.copyFrom (ch, 0, ba, ch, 0, SPF);
            FX.run (bf);
            for (int ch = 0; ch < 2; ++ch) master.addFrom (ch, f * SPF, bf, ch, 0, SPF, 0.9f);
        }
        else
            for (int ch = 0; ch < 2; ++ch) master.addFrom (ch, f * SPF, ba, ch, 0, SPF, 1.0f);

        // ---------------------------------------------------------------- picture
        juce::MessageManager::getInstance()->runDispatchLoopUntil (45);   // the panel's timers (art, meters)
        const auto name = juce::String (f).paddedLeft ('0', 5);
        auto img = cur->createComponentSnapshot (cur->getLocalBounds(), true, SCALE);
        const auto jf = out.getChildFile ("frames").getChildFile (name + ".jpg");
        jf.deleteFile();
        if (auto os = jf.createOutputStream()) jpg.writeImageToStream (img, *os);
        out.getChildFile ("frames").getChildFile (name + ".txt").replaceWithText (
            juce::String (onFx ? "fx" : "synth") + " " + juce::String (mouse.x, 1) + " " + juce::String (mouse.y, 1) + " " + (pressed ? "1" : "0")
            + "|" + caption + "|" + sub);
        if (f % 60 == 0) { std::printf ("t=%4.1f s  (%.0f s elapsed)\n", t, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0); std::fflush (stdout); }
    }

    // ---------------------------------------------------------------- sound
    float peak = master.getMagnitude (0, master.getNumSamples());
    if (peak > 0.0f) master.applyGain (0.89f / peak);
    juce::WavAudioFormat wav;
    const auto wf = out.getChildFile ("master.wav");
    wf.deleteFile();
    if (auto os = wf.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.release(), SR, 2, 24, {}, 0)))
            w->writeFromAudioSampleBuffer (master, 0, master.getNumSamples());
    std::printf ("done\n");
    return 0;
}
