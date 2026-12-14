// Dev tool: plays a short arrangement through real drONE / drONE FX instances and writes
//  - out/master.wav       the mix (only plugin sounds)
//  - out/synth/NNNNN.jpg  the drONE editor at 2x for every video frame it is needed
//  - out/fx/NNNNN.jpg     the drONE FX editor at 2x
// The compositor (tools/trailer_comp.py) puts these into 3D.
#include "shared/ProcessorBase.h"
#include "shared/DroneEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 48000.0, FPS = 30.0, BPM = 80.0, TOTAL = 56.0;
static constexpr int SPF = 1600;   // samples per frame

struct Head : juce::AudioPlayHead
{
    double t = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (BPM); p.setIsPlaying (true);
        p.setPpqPosition (t * BPM / 60.0); p.setTimeInSeconds (t);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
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
        p = std::make_unique<drone::ProcessorBase> (synth);
        p->setPlayConfigDetails (synth ? 0 : 2, 2, SR, SPF);
        p->setPlayHead (&h);
        p->prepareToPlay (SR, SPF);
    }
    void on (std::initializer_list<int> notes, int vel = 92) { for (int n : notes) { pending.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) vel), 0); held.push_back (n); } }
    void allOff() { for (int n : held) pending.addEvent (juce::MidiMessage::noteOff (1, n), 0); held.clear(); }
    void set (const char* id, float plain)
    {
        if (auto* prm = p->apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    }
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

// ---------------------------------------------------------------------------- 3D export
static juce::MidiKeyboardState* gKeyState = nullptr;
static void collect (juce::Component& ed, juce::Component& c, juce::DynamicObject& out, juce::Array<juce::var>& knobs, juce::Array<juce::var>& buttons)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible() && dynamic_cast<juce::MidiKeyboardComponent*> (ch) == nullptr) continue;
        if (auto* k = dynamic_cast<drone::Knob*> (ch))
        {
            const auto sb = k->slider.getBounds().toFloat();
            const auto cpt = ed.getLocalPoint (k, juce::Point<float> (sb.getCentreX(), sb.getY() + sb.getWidth() * 0.5f));
            const float pos = (float) k->slider.valueToProportionOfLength (k->slider.getValue());
            auto* o = new juce::DynamicObject();
            o->setProperty ("x", cpt.x); o->setProperty ("y", cpt.y); o->setProperty ("size", k->getKnobSize());
            o->setProperty ("kind", k->getKind());
            o->setProperty ("angle", juce::MathConstants<float>::pi * (1.25f + 1.5f * pos));
            o->setProperty ("id", k->paramId);
            knobs.add (juce::var (o));
            continue;
        }
        if (auto* b = dynamic_cast<juce::Button*> (ch))
        {
            const auto r = ed.getLocalArea (b, b->getLocalBounds()).toFloat();
            auto* o = new juce::DynamicObject();
            o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
            o->setProperty ("down", b->getToggleState());
            o->setProperty ("style", b->getProperties().getWithDefault ("style", "").toString());
            buttons.add (juce::var (o));
            continue;
        }
        if (auto* kb = dynamic_cast<juce::MidiKeyboardComponent*> (ch))
        {
            juce::Array<juce::var> keys;
            for (int n = kb->getRangeStart(); n <= kb->getRangeEnd(); ++n)
            {
                const auto r = ed.getLocalArea (kb, kb->getRectangleForKey (n).toNearestInt()).toFloat();
                auto* o = new juce::DynamicObject();
                o->setProperty ("n", n); o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
                o->setProperty ("black", juce::MidiMessage::isMidiNoteBlack (n));
                o->setProperty ("down", gKeyState != nullptr && gKeyState->isNoteOnForChannels (0xffff, n));
                keys.add (juce::var (o));
            }
            out.setProperty ("keys", keys);
            continue;
        }
        collect (ed, *ch, out, knobs, buttons);
    }
}

static void writeScene (juce::Component& ed, const juce::File& f)
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> knobs, buttons;
    collect (ed, ed, *root, knobs, buttons);
    root->setProperty ("knobs", knobs); root->setProperty ("buttons", buttons);
    root->setProperty ("w", ed.getWidth()); root->setProperty ("h", ed.getHeight());
    root->setProperty ("night", drone::nightSkin());
    f.replaceWithText (juce::JSON::toString (juce::var (root), true));
}

static float ease (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3 - 2 * x); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "/tmp/trailer");
    out.getChildFile ("synth").createDirectory(); out.getChildFile ("fx").createDirectory();
    drone::DroneEditor::setNightSetting (false);
    const bool export3d = std::getenv ("EXPORT3D") != nullptr;
    drone::exportMode() = export3d;

    Head head;
    Inst A (true, head), B (true, head), FX (false, head);
    gKeyState = &A.p->keyboardState;
    std::unique_ptr<juce::AudioProcessorEditor> edA, edFX;
    edA.reset (A.p->createEditor()); edA->setVisible (true);
    auto& deA = *dynamic_cast<drone::DroneEditor*> (edA.get());

    const int frames = (int) (TOTAL * FPS);
    juce::AudioBuffer<float> master (2, frames * SPF); master.clear();
    juce::AudioBuffer<float> ba (2, SPF), bb (2, SPF), bf (2, SPF);
    juce::JPEGImageFormat jpg; jpg.setQuality (0.92f);
    auto saveJpg = [&jpg] (juce::Component& c, const juce::File& f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        f.deleteFile();
        if (auto os = f.createOutputStream()) jpg.writeImageToStream (img, *os);
    };

    const double bar = 240.0 / BPM;   // 3 s
    auto atBar = [bar] (double b) { return (int) std::lround (b * bar * FPS); };
    float fxMix = 0.0f;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    const bool audioOnly = std::getenv ("AUDIO_ONLY") != nullptr;

    for (int f = 0; f < frames; ++f)
    {
        const double t = f / FPS;
        head.t = t;
        // ---------------------------------------------------------------- score
        if (f == 0)
        {
            A.p->setCurrentProgram (3);  B.p->setCurrentProgram (10);     // Velvet Horizon + Om
            A.set ("macro1", 0.05f);
            A.on ({ 48, 55, 62, 63, 70 }, 84);                           // Cm9
            B.on ({ 36 }, 70);
        }
        if (f == atBar (4))
        {
            A.allOff(); B.allOff();
            A.p->setCurrentProgram (2);  B.p->setCurrentProgram (21);     // Glass Choir + Low Orbit
            deA.showPage ("MACROS");
        }
        {   // bars 4..7: one chord per bar
            static const std::vector<std::vector<int>> ch { { 56, 60, 63, 67, 70 }, { 55, 58, 63, 67, 70 }, { 53, 56, 60, 63, 67 }, { 58, 63, 65, 70, 72 } };
            static const int bass[] { 32, 31, 29, 34 };
            for (int i = 0; i < 4; ++i) if (f == atBar (4 + i)) { A.allOff(); B.allOff(); A.on (std::initializer_list<int>()); for (int n : ch[(size_t) i]) A.on ({ n }, 88); B.on ({ bass[i] }, 96); }
        }
        if (f == atBar (6)) deA.showPage ("GRAIN");
        if (f == atBar (8))
        {
            A.allOff();
            A.p->setCurrentProgram (18);                                   // Celesta Fog
            A.set ("arpOn", 1); A.set ("arpMode", 2); A.set ("arpRate", 5); A.set ("arpOct", 2);
            deA.showPage ("ARP/VOICE");
        }
        {   // bars 8..10: single keys, chord mode builds the chords, arp plays them
            static const int root[] { 60, 56, 58 };
            static const int mode[] { 4, 3, 5 };                           // Minor, Major, Sus2
            static const int bass[] { 36, 32, 34 };
            for (int i = 0; i < 3; ++i)
                if (f == atBar (8 + i)) { A.allOff(); B.allOff(); A.set ("chordMode", (float) mode[i]); A.on ({ root[i] }, 100); B.on ({ bass[i] }, 92); }
        }
        if (f == atBar (11))
        {
            A.allOff(); B.allOff();
            A.p->setCurrentProgram (11);  B.p->setCurrentProgram (10);    // Infinite One + Om
            A.on ({ 48, 55, 60, 62, 67, 70 }, 90); B.on ({ 36 }, 80);
            deA.showPage ("SPECTRAL");
            clickButton (deA, "NIGHT");
        }
        if (f == atBar (11) + 4) deA.showPage ("SPECTRAL");   // the skin switch rebuilds the panel
        if (f == atBar (12) + 15) A.set ("specFreeze", 1);
        if (f == atBar (14) - 6)
        {   // back to the day panel before the FX shot; then open drONE FX
            clickButton (deA, "DAY");
        }
        if (f == atBar (14))
        {
            A.allOff(); B.allOff();
            A.p->setCurrentProgram (17);  B.p->setCurrentProgram (3);     // Frozen Bells -> FX, Velvet Horizon pad
            FX.p->setCurrentProgram (6);                                   // Shimmer Heaven
            FX.set ("tapeWow", 0.35f); FX.set ("tapeSat", 0.25f); FX.set ("tapeHiss", 0.12f); FX.set ("bypTape", 0);
            edFX.reset (FX.p->createEditor()); edFX->setVisible (true);
            dynamic_cast<drone::DroneEditor*> (edFX.get())->showPage ("TAPE");
            B.on ({ 44, 51, 55, 60 }, 60);
        }
        {   // bars 14..15: melody into drONE FX
            static const int mel[] { 72, 75, 79, 82, 79, 77, 75, 74 };
            for (int i = 0; i < 8; ++i)
                if (f == atBar (14) + (int) std::lround (i * bar * 0.25 * FPS)) { A.allOff(); A.on ({ mel[i] }, 96); }
        }
        if (f == atBar (16))
        {   // final chord, both through FX, then release into the tail
            A.allOff(); B.allOff();
            A.on ({ 60, 63, 67, 74 }, 90); B.on ({ 36, 43, 48 }, 70);
        }
        if (f == atBar (17)) { A.allOff(); B.allOff(); }

        // ---------------------------------------------------------------- automation
        if (t < 12) A.set ("macro1", 0.05f + 0.85f * ease ((float) t / 11.0f));
        if (t >= 12 && t < 18) A.set ("macro4", 0.75f * std::sin ((float) (t - 12) / 6.0f * juce::MathConstants<float>::pi));
        if (t >= 12 && t < 24) A.set ("macro2", 0.2f + 0.6f * ease ((float) (t - 12) / 10.0f));
        if (t >= 18 && t < 24) { A.set ("gSize", 520 - 380 * ease ((float) (t - 18) / 5.0f)); A.set ("harmony", 0.3f + 0.6f * ease ((float) (t - 18) / 5.0f)); }
        if (t >= 24 && t < 33) A.set ("cutoff", 900 + 3200 * ease ((float) (t - 24) / 8.0f));
        if (t >= 36 && t < 42) A.set ("macro3", 0.6f * ease ((float) (t - 36) / 5.0f));
        if (t >= 42) { fxMix = std::min (1.0f, fxMix + 1.0f / 12.0f); FX.set ("macro1", 0.3f + 0.5f * ease ((float) (t - 42) / 8.0f)); }

        // ---------------------------------------------------------------- audio
        ba.clear(); bb.clear();
        A.run (ba); B.run (bb);
        for (int ch = 0; ch < 2; ++ch)
        {
            bf.copyFrom (ch, 0, ba, ch, 0, SPF);
            bf.addFrom (ch, 0, bb, ch, 0, SPF, t >= 48 ? 0.7f : 0.0f);
        }
        if (t >= 41.5) FX.run (bf);
        const float gA = (t >= 24 && t < 33) ? 0.42f : (t >= 33 && t < 42 ? 0.75f : 1.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            master.addFrom (ch, f * SPF, ba, ch, 0, SPF, (1.0f - fxMix) * gA);
            master.addFrom (ch, f * SPF, bb, ch, 0, SPF, t >= 48 ? 0.3f : 0.8f);
            if (t >= 41.5) master.addFrom (ch, f * SPF, bf, ch, 0, SPF, fxMix * 0.5f);
        }

        // ---------------------------------------------------------------- pictures
        if (audioOnly) continue;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
        const auto name = juce::String (f).paddedLeft ('0', 5) + ".jpg";
        const auto jname = juce::String (f).paddedLeft ('0', 5) + ".json";
        if (t < 42.2 || t >= 47.8) { saveJpg (*edA, out.getChildFile ("synth").getChildFile (name)); if (export3d) writeScene (*edA, out.getChildFile ("synth").getChildFile (jname)); }
        if (edFX && t >= 41.8) { saveJpg (*edFX, out.getChildFile ("fx").getChildFile (name)); if (export3d) writeScene (*edFX, out.getChildFile ("fx").getChildFile (jname)); }
        if (f % 60 == 0) { std::printf ("t=%4.1f s  (%.0f s elapsed)\n", t, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0); std::fflush (stdout); }
    }

    juce::WavAudioFormat wav;
    master.applyGain (0.62f);
    auto wf = out.getChildFile ("master.wav"); wf.deleteFile();
    if (auto os = wf.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), SR, 2, 32, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (master, 0, master.getNumSamples()); }
    std::printf ("peak %.3f\n", master.getMagnitude (0, master.getNumSamples()));
    edFX.reset(); edA.reset();
    drone::DroneEditor::setNightSetting (false);
    return 0;
}
