// Dev tool for the second visualizer (tools/viz2.py): plays a short arrangement through real drONE,
// drONE FX and both Lite versions and writes, for every video frame a shot needs:
//  - out/<kind>/NNNNN.jpg + .json   the editor artwork (export mode: no knob bodies / keys / cables)
//                                   and every knob, button, key, module and rail for the 3D model
//  - out/logo/NNNNN.png            the drONE logo turning to dust (intro and end)
//  - out/master.wav                the music (plugin sounds only)
// kinds: synth, fx, slite, flite
#include "shared/ProcessorBase.h"
#include "shared/DroneEditor.h"
#include "shared/LiteEditor.h"
#include "shared/DustLogo.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 48000.0, FPS = 30.0, BPM = 72.0, TOTAL = 48.0;
static constexpr int SPF = 1600;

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
    Inst (bool synth, bool lite, Head& h)
    {
        p = std::make_unique<drone::ProcessorBase> (synth, lite);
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
    void preset (const char* name)
    {
        for (int i = 0; i < p->getNumPrograms(); ++i)
            if (p->getProgramName (i).endsWith (name)) { p->setCurrentProgram (i); return; }
        std::printf ("no preset %s\n", name);
    }
    void run (juce::AudioBuffer<float>& b) { p->processBlock (b, pending); pending.clear(); }
};

// ---------------------------------------------------------------------------- 3D export
static juce::MidiKeyboardState* gKeyState = nullptr;
static juce::var rectVar (juce::Rectangle<float> r)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
    return juce::var (o);
}
static void collect (juce::Component& ed, juce::Component& c, juce::DynamicObject& out, juce::Array<juce::var>& knobs,
                     juce::Array<juce::var>& buttons, juce::Array<juce::var>& secs, juce::Array<juce::var>& rails)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible() && dynamic_cast<juce::MidiKeyboardComponent*> (ch) == nullptr) continue;   // keys are hidden in export mode
        const auto id = ch->getComponentID();
        if (id.startsWith ("sec:"))
        {
            auto v = rectVar (ed.getLocalArea (ch, ch->getLocalBounds()).toFloat());
            v.getDynamicObject()->setProperty ("name", id.fromFirstOccurrenceOf (":", false, false));
            v.getDynamicObject()->setProperty ("dx", ch->getX()); v.getDynamicObject()->setProperty ("dy", ch->getY());
            v.getDynamicObject()->setProperty ("dw", ch->getWidth()); v.getDynamicObject()->setProperty ("dh", ch->getHeight());
            secs.add (v);
        }
        if (id == "rail") { rails.add (rectVar (ed.getLocalArea (ch, ch->getLocalBounds()).toFloat())); continue; }
        auto addKnob = [&] (juce::Slider& s, juce::Component& owner, float size, const juce::String& kind, const juce::String& pid)
        {
            const auto sb = s.getBounds().toFloat();
            const juce::Point<float> lc (sb.getCentreX(), sb.getY() + sb.getWidth() * 0.5f);
            const auto cpt = ed.getLocalPoint (&owner, lc);
            const auto cpt2 = ed.getLocalPoint (&owner, lc.translated (size, 0));
            const float pos = (float) s.valueToProportionOfLength (s.getValue());
            auto* o = new juce::DynamicObject();
            o->setProperty ("x", cpt.x); o->setProperty ("y", cpt.y); o->setProperty ("size", cpt.getDistanceFrom (cpt2));
            o->setProperty ("kind", kind);
            o->setProperty ("angle", juce::MathConstants<float>::pi * (1.25f + 1.5f * pos));
            o->setProperty ("id", pid);
            knobs.add (juce::var (o));
        };
        if (auto* k = dynamic_cast<drone::Knob*> (ch)) { addKnob (k->slider, *k, (float) k->getKnobSize() - 6.0f, k->getKind(), k->paramId); continue; }
        if (id == "liteKnob") { auto* s = dynamic_cast<juce::Slider*> (ch); addKnob (*s, *ch->getParentComponent(), 150.0f, "scope", "drone"); continue; }
        if (auto* b = dynamic_cast<juce::Button*> (ch))
        {
            auto v = rectVar (ed.getLocalArea (b, b->getLocalBounds()).toFloat());
            v.getDynamicObject()->setProperty ("down", b->getToggleState());
            v.getDynamicObject()->setProperty ("toggle", b->getClickingTogglesState());
            v.getDynamicObject()->setProperty ("style", b->getProperties().getWithDefault ("style", "").toString());
            buttons.add (v);
            continue;
        }
        if (auto* kb = dynamic_cast<juce::MidiKeyboardComponent*> (ch))
        {
            juce::Array<juce::var> keys;
            for (int n = kb->getRangeStart(); n <= kb->getRangeEnd(); ++n)
            {
                auto v = rectVar (ed.getLocalArea (kb, kb->getRectangleForKey (n).toNearestInt()).toFloat());
                v.getDynamicObject()->setProperty ("n", n);
                v.getDynamicObject()->setProperty ("black", juce::MidiMessage::isMidiNoteBlack (n));
                v.getDynamicObject()->setProperty ("down", gKeyState != nullptr && gKeyState->isNoteOnForChannels (0xffff, n));
                keys.add (v);
            }
            out.setProperty ("keys", keys);
            continue;
        }
        collect (ed, *ch, out, knobs, buttons, secs, rails);
    }
}
static void writeScene (juce::Component& ed, const juce::File& f, int mask, int skin)
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> knobs, buttons, secs, rails;
    collect (ed, ed, *root, knobs, buttons, secs, rails);
    root->setProperty ("knobs", knobs); root->setProperty ("buttons", buttons);
    root->setProperty ("sections", secs); root->setProperty ("rails", rails);
    root->setProperty ("w", ed.getWidth()); root->setProperty ("h", ed.getHeight());
    root->setProperty ("mask", mask); root->setProperty ("skin", skin);
    f.replaceWithText (juce::JSON::toString (juce::var (root), true));
}

static float ease (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3 - 2 * x); }
static bool in (double t, double a, double b) { return t >= a && t < b; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "/tmp/viz2");
    const bool audioOnly = std::getenv ("AUDIO_ONLY") != nullptr;
    const bool logoOnly = std::getenv ("LOGO_ONLY") != nullptr;
    for (auto* d : { "synth", "fx", "slite", "flite", "logo" }) out.getChildFile (d).createDirectory();
    drone::DroneEditor::setNightSetting (false);
    drone::DroneEditor::setSkinSetting (true, 0);
    drone::DroneEditor::setSkinSetting (false, 2);
    drone::exportMode() = true;

    Head head;
    Inst A (true, false, head), B (true, false, head), FX (false, false, head), SL (true, true, head), FL (false, true, head);
    gKeyState = &A.p->keyboardState;
    std::unique_ptr<juce::AudioProcessorEditor> edA, edFX, edSL, edFL;
    if (! audioOnly && ! logoOnly)
    {
        edA.reset (A.p->createEditor()); edA->setVisible (true);
        edFX.reset (FX.p->createEditor()); edFX->setVisible (true);
        edSL.reset (SL.p->createEditor()); edSL->setVisible (true);
        edFL.reset (FL.p->createEditor()); edFL->setVisible (true);
    }
    auto* deA = dynamic_cast<drone::DroneEditor*> (edA.get());
    auto* deFX = dynamic_cast<drone::DroneEditor*> (edFX.get());

    const int frames = (int) (TOTAL * FPS);
    juce::AudioBuffer<float> master (2, frames * SPF); master.clear();
    juce::AudioBuffer<float> ba (2, SPF), bb (2, SPF), bf (2, SPF), bs (2, SPF), bl (2, SPF);
    juce::JPEGImageFormat jpg; jpg.setQuality (0.92f);
    auto saveJpg = [&jpg] (juce::Component& c, const juce::File& f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        f.deleteFile();
        if (auto os = f.createOutputStream()) jpg.writeImageToStream (img, *os);
    };
    juce::PNGImageFormat png;
    drone::DustLogo logo (190.0f, false, juce::Colours::white, 2.0f);

    const double bar = 240.0 / BPM;   // 3.33 s
    static const std::vector<std::vector<int>> chords { { 48, 55, 62, 63, 70 }, { 44, 51, 55, 60, 67 }, { 51, 55, 58, 63, 70 }, { 46, 53, 58, 60, 65 } };
    static const int bass[] { 36, 32, 39, 34 };
    int lastBar = -1, mask = 0, skin = 0;
    static const int skinOrder[] { 1, 3, 4, 5, 6, 2, 0 };
    const auto t0 = juce::Time::getMillisecondCounterHiRes();

    for (int f = 0; f < frames; ++f)
    {
        const double t = f / FPS;
        head.t = t;
        // ------------------------------------------------------------ score
        if (f == 0)
        {
            A.preset ("Cathedral Halo"); B.preset ("Fog Bass");
            FX.preset ("Endless Hall"); SL.p->setCurrentProgram (0); FL.p->setCurrentProgram (0);
            SL.set ("drone", 0.1f); FL.set ("drone", 0.1f);
            if (deA) deA->showPage ("GRAIN");
            if (deFX) deFX->showPage ("SPACE");
        }
        const int b = (int) (t / bar);
        if (b != lastBar)
        {
            lastBar = b;
            const int c = b % 4;
            A.allOff(); B.allOff(); SL.allOff();
            if (t < 30.0 || t >= 39.0)
            {
                for (int n : chords[(size_t) c]) A.on ({ n }, 84);
                B.on ({ bass[c] }, 80);
            }
            if (t >= 35.0) { for (int n : chords[(size_t) c]) SL.on ({ n }, 84); }
            if (t >= 30.0 && t < 39.0) B.on ({ bass[c] }, 70);
        }
        // bars 9..11: the FX shot, a plucked melody through drONE FX
        if (t >= 30.0 && t < 36.0)
        {
            static const int mel[] { 72, 75, 79, 82, 79, 77, 75, 74, 70, 72, 75, 79 };
            const int step = (int) ((t - 30.0) / (bar * 0.25));
            static int lastStep = -1;
            if (step != lastStep && step < 12) { lastStep = step; A.allOff(); A.on ({ mel[step] }, 96); }
            if (f == (int) (30.0 * FPS)) { A.preset ("Glass Pluck"); A.set ("one", 0.2f); }
        }
        if (f == (int) (39.0 * FPS)) A.preset ("Dusk Choir");

        // ------------------------------------------------------------ automation (moving knobs)
        if (in (t, 4.5, 19.5))
        {
            const float k = (float) ((t - 4.5) / 15.0);
            A.set ("one", 0.45f + 0.4f * ease (k));
            A.set ("cutoff", 1600.0f + 2600.0f * std::sin (k * 3.1416f));
            A.set ("harmony", 0.4f + 0.4f * ease (k * 1.3f));
            A.set ("shimmer", 0.3f + 0.4f * ease ((k - 0.2f) * 2.0f));
            A.set ("gSize", 650.0f - 300.0f * ease (k));
            A.set ("detuneA", 10.0f + 18.0f * ease (k));
        }
        if (in (t, 30.0, 36.0)) { const float k = (float) ((t - 30.0) / 6.0); FX.set ("one", 0.35f + 0.5f * ease (k)); FX.set ("decay", 20.0f + 25.0f * k); FX.set ("shimmer", 0.2f + 0.5f * ease (k)); }
        if (in (t, 35.0, 40.0)) { const float k = ease ((float) ((t - 35.5) / 4.0)); SL.set ("drone", 0.05f + 0.9f * k); FL.set ("drone", 0.05f + 0.9f * k); }

        // ------------------------------------------------------------ editor states
        if (deA)
        {
            if (in (t, 19.5, 25.5))
            {   // skins: one every 0.8 s
                const int i = juce::jlimit (0, 6, (int) ((t - 19.7) / 0.8));
                if (t >= 19.7 && skinOrder[i] != skin) { skin = skinOrder[i]; deA->applySkin (skin); deA->showPage ("GRAIN"); }
            }
            int want = 0;
            if (in (t, 26.0, 29.6))
            {
                static const int steps[] { 1 << 4, (1 << 4) | (1 << 3), (1 << 4) | (1 << 3) | 1, (1 << 4) | (1 << 3) | 1 | (1 << 2) };
                want = steps[juce::jlimit (0, 3, (int) ((t - 26.0) / 0.9))];
            }
            if (want != mask) { mask = want; deA->setFoldMask (mask); }
        }

        // ------------------------------------------------------------ audio
        for (auto* bfp : { &ba, &bb, &bf, &bs, &bl }) bfp->clear();
        A.run (ba); B.run (bb); SL.run (bs);
        const bool fxOn = in (t, 29.8, 39.5);
        if (fxOn || t >= 39.0) { bf.makeCopyOf (ba); FX.run (bf); }
        bl.makeCopyOf (bb); FL.run (bl);
        const float wA = fxOn ? 0.0f : 1.0f, wF = fxOn ? 0.9f : (t >= 39.0 ? 0.35f : 0.0f);
        const float wS = t >= 35.0 ? 0.75f : 0.0f, wB = t >= 35.0 && t < 39.0 ? 0.0f : 0.6f, wL = t >= 35.0 && t < 39.0 ? 0.6f : 0.0f;
        for (int ch = 0; ch < 2; ++ch)
        {
            master.addFrom (ch, f * SPF, ba, ch, 0, SPF, wA * 0.8f);
            master.addFrom (ch, f * SPF, bf, ch, 0, SPF, wF);
            master.addFrom (ch, f * SPF, bb, ch, 0, SPF, wB);
            master.addFrom (ch, f * SPF, bs, ch, 0, SPF, wS);
            master.addFrom (ch, f * SPF, bl, ch, 0, SPF, wL);
        }
        if (audioOnly) continue;

        // ------------------------------------------------------------ pictures
        const auto name = juce::String (f).paddedLeft ('0', 5);
        if (t < 5.2 || t >= 43.5)
        {   // the logo: complete, then it turns to dust from left to right
            juce::Image img (juce::Image::SingleChannel, 1920, 1080, true);
            {
                juce::Graphics g (img);
                const double tl = t < 5.2 ? t : t - 43.5 + 1.2;
                const float amount = t < 5.2 ? 0.42f * ease ((float) ((t - 1.7) / 2.6)) : 0.0f + 0.42f * ease ((float) ((t - 44.6) / 2.2));
                logo.draw (g, { 960.0f - logo.getWidth() * 0.5f - 40.0f, 540.0f - 95.0f }, amount, std::max (0.0, tl - 1.0));
            }
            auto fl = out.getChildFile ("logo").getChildFile (name + ".png"); fl.deleteFile();
            if (auto os = fl.createOutputStream()) png.writeImageToStream (img, *os);
        }
        if (logoOnly) continue;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (8);
        auto shoot = [&] (juce::AudioProcessorEditor& e, const char* kind, int m, int sk)
        {
            saveJpg (e, out.getChildFile (kind).getChildFile (name + ".jpg"));
            writeScene (e, out.getChildFile (kind).getChildFile (name + ".json"), m, sk);
        };
        if (in (t, 4.8, 30.8) || t >= 39.2) shoot (*edA, "synth", mask, skin);
        if (in (t, 30.2, 35.8) || t >= 39.2) shoot (*edFX, "fx", 0, 2);
        if (t >= 35.2) { shoot (*edSL, "slite", 0, 0); shoot (*edFL, "flite", 0, 2); }
        if (const char* fa = std::getenv ("FULLUI_AT"); fa != nullptr && f == juce::String (fa).getIntValue())
        {   // the same frame once more as the real plugin draws it (knob bodies, keys, cables), then stop
            const auto full = out.getChildFile ("fullui"); full.createDirectory();
            const float sc = juce::String (std::getenv ("FULLUI_SCALE") ? std::getenv ("FULLUI_SCALE") : "2").getFloatValue();
            auto shot = [&full, &jpg, sc] (juce::Component& c, const juce::String& n)
            {
                auto img = c.createComponentSnapshot (c.getLocalBounds(), true, sc);
                auto fl = full.getChildFile (n + ".jpg"); fl.deleteFile();
                if (auto os = fl.createOutputStream()) jpg.writeImageToStream (img, *os);
            };
            // the export frame at the same scale (its scope is the settled one), then the full UI
            shot (*edA, "synth_decal"); shot (*edFX, "fx_decal");
            drone::exportMode() = false;
            if (deA) { deA->applySkin (drone::DroneEditor::skinSetting (true)); deA->showPage ("GRAIN"); deA->setFoldMask (mask); }
            if (deFX) { deFX->applySkin (drone::DroneEditor::skinSetting (false)); deFX->showPage ("SPACE"); }
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            for (auto* e : { edA.get(), edFX.get(), edSL.get(), edFL.get() }) if (e) e->repaint();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            shot (*edA, "synth"); shot (*edFX, "fx"); shot (*edSL, "slite"); shot (*edFL, "flite");
            edFL.reset(); edSL.reset(); edFX.reset(); edA.reset();
            return 0;
        }
        if (f % 60 == 0) { std::printf ("t=%4.1f s  (%.0f s elapsed)\n", t, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0); std::fflush (stdout); }
    }

    juce::WavAudioFormat wav;
    const float pk = master.getMagnitude (0, master.getNumSamples());
    master.applyGain (pk > 0 ? 0.7f / pk : 1.0f);
    // fade out the last 3 s
    for (int ch = 0; ch < 2; ++ch)
        master.applyGainRamp (ch, (int) ((TOTAL - 3.0) * SR), (int) (3.0 * SR), 1.0f, 0.0f);
    auto wf = out.getChildFile ("master.wav"); wf.deleteFile();
    if (auto os = wf.createOutputStream())
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), SR, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (master, 0, master.getNumSamples()); }
    std::printf ("peak before normalise %.3f\n", pk);
    if (deA) deA->setFoldMask (0);
    edFL.reset(); edSL.reset(); edFX.reset(); edA.reset();
    drone::DroneEditor::setSkinSetting (true, 0);
    drone::DroneEditor::setNightSetting (false);
    return 0;
}
