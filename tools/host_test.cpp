// drONE host test: loads the built VST3s like a DAW would and stress-tests them.
// Build target: drone_host_test (needs JUCE_PLUGINHOST_VST3). Usage: drone_host_test <plugin.vst3> [...]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdlib>

static int failures = 0;

/** Parameters the VST3 wrapper adds for the host (bypass, program list, MIDI-CC emulation): not plugin state. */
static bool isHostParam (juce::AudioProcessorParameter& p)
{
    const auto n = p.getName (64);
    return n == "Bypass" || n == "Program" || n.startsWith ("MIDI CC");
}
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::printf ("  FAIL: %s\n", msg); } } while (0)

static double runBlocks (juce::AudioPluginInstance& p, double sr, int block, double seconds, bool synth, long& bad)
{
    p.setPlayConfigDetails (synth ? 0 : 2, 2, sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (2, block);
    juce::Random rnd (1);
    double ss = 0; long n = 0;
    const int blocks = (int) (seconds * sr / block);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (synth && b == 0) for (int note : { 48, 55, 63 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 3);
        if (synth && b == blocks / 2) for (int note : { 48, 55, 63 }) midi.addEvent (juce::MidiMessage::noteOff (1, note), block / 2);
        if (synth && b == blocks / 4) midi.addEvent (juce::MidiMessage::pitchWheel (1, 12000), 0);
        buf.clear();
        if (! synth)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    buf.setSample (ch, i, (b % 40 < 3) ? (rnd.nextFloat() * 2 - 1) * 0.5f : 0.0f);
        p.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
            {
                const float v = buf.getSample (ch, i);
                if (! std::isfinite (v) || std::abs (v) > 4.0f) ++bad;
                ss += (double) v * v; ++n;
            }
    }
    p.releaseResources();
    return 10.0 * std::log10 (ss / juce::jmax (1L, n) + 1e-12);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioPluginFormatManager fm;
    fm.addDefaultFormats();
    juce::VST3PluginFormat vst3;

    for (int a = 1; a < argc; ++a)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        vst3.findAllTypesForFile (found, argv[a]);
        std::printf ("\n=== %s (%d type)\n", argv[a], found.size());
        CHECK (found.size() == 1, "plugin not found in bundle");
        if (found.isEmpty()) continue;
        const auto& d = *found[0];
        std::printf ("  name: %s | vendor: %s | instrument: %d | category: %s\n",
                     d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(), (int) d.isInstrument, d.category.toRawUTF8());
        juce::String err;
        auto inst = fm.createPluginInstance (d, 48000.0, 512, err);
        CHECK (inst != nullptr, ("instantiate: " + err).toRawUTF8());
        if (! inst) continue;
        const bool synth = d.isInstrument;
        std::printf ("  params: %d | programs: %d | latency: %d | tail: %.0f s\n",
                     inst->getParameters().size(), inst->getNumPrograms(), inst->getLatencySamples(), inst->getTailLengthSeconds());

        long bad = 0;
        // every factory program at 48k/512
        for (int pr = 0; pr < inst->getNumPrograms(); ++pr)
        {
            inst->setCurrentProgram (pr);
            // large libraries (drONE ~600, drONE FX ~400 programs): a shorter run per program keeps CI fast
            const double db = runBlocks (*inst, 48000.0, 512, inst->getNumPrograms() > 100 ? 1.5 : 4.0, synth, bad);
            if (inst->getNumPrograms() <= 100 || db <= -60.0) std::printf ("  [%3d] %-32s %6.1f dB RMS\n", pr, inst->getProgramName (pr).toRawUTF8(), db);
            CHECK (db > -60.0, "program is silent");
        }
        // odd block sizes and sample rates
        for (auto cfg : { std::pair<double,int> { 44100.0, 64 }, { 96000.0, 1024 }, { 48000.0, 333 }, { 44100.0, 4096 } })
        {
            runBlocks (*inst, cfg.first, cfg.second, 2.0, synth, bad);
            std::printf ("  ok: %.0f Hz / %d samples\n", cfg.first, cfg.second);
        }
        CHECK (bad == 0, "non-finite or exploding samples");
        std::printf ("  bad samples: %ld\n", bad);

        // random automation burst
        juce::Random rnd (7);
        for (int k = 0; k < 200; ++k)
            for (auto* prm : inst->getParameters())
                if (! isHostParam (*prm)) prm->setValue (rnd.nextFloat());
        bad = 0; runBlocks (*inst, 48000.0, 256, 3.0, synth, bad);
        CHECK (bad == 0, "random parameters produced bad samples");
        std::printf ("  random-parameter stress: %ld bad samples\n", bad);

        // state round trip
        inst->setCurrentProgram (2);
        juce::MemoryBlock st; inst->getStateInformation (st);
        std::vector<float> before; for (auto* prm : inst->getParameters()) before.push_back (prm->getValue());
        inst->setCurrentProgram (0);
        inst->setStateInformation (st.getData(), (int) st.getSize());
        int diff = 0, i = 0;
        for (auto* prm : inst->getParameters())
        {
            const bool changed = std::abs (prm->getValue() - before[(size_t) i++]) > 1e-4f;
            // the VST3 wrapper's own "Program" list parameter legitimately follows setCurrentProgram()
            if (changed && ! isHostParam (*prm)) { ++diff; std::printf ("  changed: %s\n", prm->getName (64).toRawUTF8()); }
        }
        CHECK (diff == 0, "state round trip changed parameters");
        std::printf ("  state round trip: %d differences (%zu bytes)\n", diff, st.getSize());

        // live screenshot: audio running, timers ticking (optional, set DRONE_SNAPSHOT_DIR)
        if (auto* dir = std::getenv ("DRONE_SNAPSHOT_DIR"))
        {
            inst->setCurrentProgram (synth ? 7 : 2);
            inst->setPlayConfigDetails (synth ? 0 : 2, 2, 48000.0, 512);
            inst->prepareToPlay (48000.0, 512);
            std::printf ("  creating editor for snapshot\n"); std::fflush (stdout);
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            std::printf ("  editor created\n"); std::fflush (stdout);
            ed->setVisible (true);
            juce::AudioBuffer<float> buf (2, 512); juce::Random r2 (3);
            for (int frame = 0; frame < 150; ++frame)
            {
                for (int k = 0; k < 3; ++k)
                {
                    juce::MidiBuffer midi;
                    if (synth && frame == 0 && k == 0) for (int note : { 48, 55, 62, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                    buf.clear();
                    if (! synth) for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i)
                        buf.setSample (ch, i, std::sin ((float) (frame * 1536 + k * 512 + i) * 0.02f) * (((frame / 12) % 2) ? 0.4f : 0.05f) + (r2.nextFloat() - 0.5f) * 0.02f);
                    inst->processBlock (buf, midi);
                }
                if (! juce::MessageManager::getInstance()->runDispatchLoopUntil (32)) { std::printf ("  dispatch loop stopped at frame %d\n", frame); break; }
            }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File f (juce::String (dir) + "/" + d.name.removeCharacters (" ") + ".png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) { juce::PNGImageFormat png; png.writeImageToStream (img, *os); }
            std::printf ("  snapshot: %s\n", f.getFullPathName().toRawUTF8());
            inst->editorBeingDeleted (ed.get());
            ed.reset();
            inst->releaseResources();
        }

        // editor
        if (auto* ed = inst->createEditorIfNeeded())
        {
            std::printf ("  editor: %d x %d, resizable %d\n", ed->getWidth(), ed->getHeight(), (int) ed->isResizable());
            const bool liteEd = ed->getWidth() == 520;
            CHECK (liteEd ? ed->getHeight() == 400
                          : (ed->getWidth() == 960 && ed->getHeight() == (synth ? 798 : (inst->getName().contains ("Ink") ? 682 : 670))), "unexpected editor size");
            ed->setSize (1440, synth ? 1140 : 948);
            CHECK (ed->getWidth() == 1440, "resize failed");
            delete ed;
        }
        else CHECK (false, "no editor");
    }
    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
