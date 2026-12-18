// Tests preset sharing (export, import, packs, wrong-plugin protection) and the WAV render, without a UI.
// usage: drone_fileops_test <work dir>
#include "dsp/KeyDetector.h"
#include "dsp/Limiter.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "shared/ProcessorBase.h"
#include "shared/FileOps.h"
#include "shared/SeriesArt.h"
#include "shared/InkPanels.h"
#include "shared/DroneEditor.h"
#include <cstdio>

using namespace drone;
static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static int findPreset (PresetManager& pm, const juce::String& name)
{
    for (int i = 0; i < pm.getEntries().size(); ++i) if (pm.getEntries()[i].name == name) return i;
    return -1;
}

static void wavInfo (const juce::File& f, double& seconds, float& peakDb, int& bits, double& sr)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    seconds = 0; peakDb = -200; bits = 0; sr = 0;
    if (! r) return;
    seconds = (double) r->lengthInSamples / r->sampleRate; bits = (int) r->bitsPerSample; sr = r->sampleRate;
    juce::Range<float> ranges[2];
    r->readMaxLevels (0, r->lengthInSamples, ranges, 2);
    const float pk = std::max ({ std::abs (ranges[0].getStart()), std::abs (ranges[0].getEnd()), std::abs (ranges[1].getStart()), std::abs (ranges[1].getEnd()) });
    peakDb = juce::Decibels::gainToDecibels (pk, -200.0f);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File work (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getChildFile ("fileops-test").getFullPathName());
    work.deleteRecursively(); work.createDirectory();

    ProcessorBase synth (true), fx (false);
    auto& ps = synth.presets; auto& pf = fx.presets;
    // keep the user's own presets out of the way
    const auto userS = ps.getUserFolder(), userF = pf.getUserFolder();
    const auto backupS = work.getChildFile ("backupS"), backupF = work.getChildFile ("backupF");
    userS.copyDirectoryTo (backupS); userF.copyDirectoryTo (backupF);
    for (auto& f : userS.findChildFiles (juce::File::findFiles, false, "*.drone")) f.deleteFile();
    for (auto& f : userF.findChildFiles (juce::File::findFiles, false, "*.drone")) f.deleteFile();
    ps.rescan(); pf.rescan();

    // ---- export
    ps.load (findPreset (ps, "Monolith"));
    const auto mono = work.getChildFile ("Monolith.drone");
    check (ps.exportTo (mono), "export synth preset to a file");
    auto xml = juce::XmlDocument::parse (mono);
    check (xml && xml->getStringAttribute ("plugin") == "drONE", "file is tagged plugin=\"drONE\"");
    check (xml && ! xml->hasAttribute ("samplePath"), "no local sample path in the shared file");

    // ---- wrong plug-in
    juce::StringArray skipped;
    auto done = pf.importFiles ({ mono }, &skipped);
    check (done.isEmpty() && skipped.size() == 1, "drONE FX refuses a drONE preset");

    // ---- import into the instrument
    ps.load (findPreset (ps, "Init"));
    const float initCut = synth.apvts.getRawParameterValue ("cutoff")->load();
    done = ps.importFiles ({ mono });
    check (done.size() == 1 && done[0] == "Monolith", "import adds the preset to User");
    check (ps.getCurrentName() == "Monolith" && std::abs (synth.apvts.getRawParameterValue ("cutoff")->load() - 600.0f) < 1.0f && initCut != 600.0f,
           "the imported preset is loaded (cutoff 600 Hz)");
    done = ps.importFiles ({ mono });
    check (done.size() == 1 && userS.findChildFiles (juce::File::findFiles, false, "*.drone").size() == 1, "importing the same file twice keeps one copy");

    // ---- older file without tag: decided by its parameters
    {
        auto legacy = synth.apvts.copyState(); legacy.setProperty ("presetName", "Old One", nullptr);
        auto lx = legacy.createXml(); lx->writeTo (work.getChildFile ("Old One.drone"));
        auto fxState = fx.apvts.copyState(); fxState.setProperty ("presetName", "Old FX", nullptr);
        auto fxl = fxState.createXml(); fxl->writeTo (work.getChildFile ("Old FX.drone"));
        skipped.clear();
        done = ps.importFiles ({ work.getChildFile ("Old One.drone"), work.getChildFile ("Old FX.drone") }, &skipped);
        check (done.size() == 1 && done[0] == "Old One" && skipped.size() == 1, "untagged files: instrument takes its own, skips the FX one");
        skipped.clear();
        done = pf.importFiles ({ work.getChildFile ("Old One.drone"), work.getChildFile ("Old FX.drone") }, &skipped);
        check (done.size() == 1 && done[0] == "Old FX" && skipped.size() == 1, "untagged files: FX takes its own, skips the instrument one");
    }

    // ---- packs
    ps.load (findPreset (ps, "Glass Choir")); ps.saveUser ("My Glass");
    const auto pack = work.getChildFile ("pack.zip");
    const int packed = ps.exportPack (pack);
    check (packed == 3 && pack.getSize() > 0, "pack with all user presets (" + juce::String (packed) + ")");
    for (auto& f : userS.findChildFiles (juce::File::findFiles, false, "*.drone")) f.deleteFile();
    ps.rescan();
    done = ps.importFiles ({ pack });
    check (done.size() == 3 && findPreset (ps, "My Glass") >= 0, "importing the pack restores all of them");
    skipped.clear();
    done = pf.importFiles ({ pack }, &skipped);
    check (done.isEmpty() && skipped.size() == 3, "drONE FX skips every preset of a drONE pack");

    // ---- render: instrument
    ps.load (findPreset (ps, "Monolith"));
    fileops::RenderSettings rs;
    rs.seconds = 20; rs.notes = { 36, 43 }; rs.output = work.getChildFile ("render synth.wav");
    juce::String err; double secs = 0; int calls = 0;
    auto prog = [&calls] (double, const juce::String&) { ++calls; return true; };
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    bool ok = fileops::renderOffline (synth, rs, prog, err, secs);
    const auto t1 = juce::Time::getMillisecondCounterHiRes();
    double len; float pk; int bits; double sr;
    wavInfo (rs.output, len, pk, bits, sr);
    check (ok, "render drONE (" + err + ")");
    check (std::abs (len - 20.0) < 0.01 && bits == 24 && sr == 48000.0, "20.0 s, 24 bit, 48 kHz (got " + juce::String (len, 2) + " s, " + juce::String (bits) + " bit)");
    check (pk > -1.2f && pk < -0.8f, "normalised to -1 dBFS (peak " + juce::String (pk, 2) + " dB)");
    check (! rs.output.getSiblingFile (".drone-render-tmp.wav").exists(), "temporary file removed");
    std::printf ("      render speed: %.1fx realtime, %d progress calls\n", 20000.0 / (t1 - t0), calls);

    rs.normalise = false; rs.output = work.getChildFile ("render synth raw.wav"); rs.sampleRate = 44100;
    ok = fileops::renderOffline (synth, rs, prog, err, secs);
    wavInfo (rs.output, len, pk, bits, sr);
    check (ok && sr == 44100.0 && pk < 0.0f && pk > -40.0f, "keep level at 44.1 kHz (peak " + juce::String (pk, 1) + " dB)");

    // cancel
    rs.output = work.getChildFile ("cancelled.wav");
    ok = fileops::renderOffline (synth, rs, [] (double p, const juce::String&) { return p < 0.3; }, err, secs);
    check (! ok && err == "cancelled" && ! rs.output.exists(), "cancel leaves no file");

    // ---- render: effect, from an audio file
    {
        const auto in = work.getChildFile ("tone.wav");
        juce::WavAudioFormat wf;
        std::unique_ptr<juce::OutputStream> os (in.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> w (wf.createWriterFor (os.get(), 44100, 2, 24, {}, 0)); os.release();
        juce::AudioBuffer<float> b (2, 44100 * 3);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.4f * std::sin (6.2831853f * 196.0f * (float) i / 44100.0f)), b.setSample (1, i, b.getSample (0, i));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    pf.load (findPreset (pf, pf.getEntries()[3].name));
    fileops::RenderSettings rf;
    rf.input = work.getChildFile ("tone.wav"); rf.seconds = 10; rf.output = work.getChildFile ("render fx.wav");
    ok = fileops::renderOffline (fx, rf, prog, err, secs);
    wavInfo (rf.output, len, pk, bits, sr);
    check (ok && std::abs (len - 13.0) < 0.01 && sr == 44100.0, "drONE FX: 3 s file + 10 s tail = " + juce::String (len, 2) + " s at the file's rate");
    rf.input = work.getChildFile ("Monolith.drone");
    ok = fileops::renderOffline (fx, rf, prog, err, secs);
    check (! ok && err.contains ("audio"), "drONE FX: a non-audio file is refused (" + err + ")");

    // ---- STOP key: a ringing drone (long release + reverb) is silent right after panic()
    {
        ps.load (findPreset (ps, "Monolith"));
        synth.setRateAndBufferSizeDetails (48000.0, 512);
        synth.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        for (int i = 0; i < 200; ++i) { buf.clear(); synth.processBlock (buf, midi); midi.clear(); }
        midi.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
        buf.clear(); synth.processBlock (buf, midi); midi.clear();
        buf.clear(); synth.processBlock (buf, midi);
        const float ringing = buf.getMagnitude (0, 512);
        synth.panic();
        float after = 0.0f;
        for (int i = 0; i < 4; ++i) { buf.clear(); synth.processBlock (buf, midi); after = std::max (after, buf.getMagnitude (0, 512)); }
        check (ringing > 0.01f && after < 1.0e-4f, "STOP: tail " + juce::String (juce::Decibels::gainToDecibels (ringing), 1) + " dB -> "
                                                     + juce::String (juce::Decibels::gainToDecibels (after, -200.0f), 1) + " dB");
        midi.addEvent (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 100), 0);
        float again = 0.0f;
        for (int i = 0; i < 60; ++i) { buf.clear(); synth.processBlock (buf, midi); midi.clear(); again = std::max (again, buf.getMagnitude (0, 512)); }
        check (again > 0.01f, "plays normally after STOP");
        synth.releaseResources();
    }

    // ---- auto key listens to the OUTPUT: play C-E-G with only osc B on (+7 st) -> the sound is G major
    {
        synth.apvts.replaceState (ProcessorBase (true).apvts.copyState());
        auto setP = [&] (const char* id, float v) { auto* p = synth.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setP ("levelA", 0.0f); setP ("levelB", 1.0f); setP ("semiB", 7.0f); setP ("octB", 0.0f); setP ("sub", 0.0f);
        setP ("harmony", 0.0f); setP ("shimmer", 0.0f);
        synth.setRateAndBufferSizeDetails (48000.0, 512);
        synth.prepareToPlay (48000.0, 512);
        synth.setKeyDetect (true);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        for (int n : { 60, 64, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
        for (int i = 0; i < 94 * 8; ++i) { buf.clear(); synth.processBlock (buf, midi); midi.clear(); if (i % 8 == 0) juce::Thread::sleep (2); }
        juce::Thread::sleep (300);
        auto& kd = synth.keyDetector();
        const int key = kd.resultKey.load(), sc = kd.resultScale.load();
        static const char* nm[] { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
        const juce::String got = key < 0 ? juce::String ("none") : juce::String (nm[key]) + " " + nw::KeyDetector::scaleName (sc);
        check (key == 7 || (key == 4 && sc != 0), "auto key hears the output: keys C-E-G, sound +7 st -> " + got + " (G major or E minor expected)");
        synth.setKeyDetect (false);
        synth.releaseResources();
    }

    // ---- Pitchmap is the last pitch stage: heavy tape wow before it must not pull the note off the grid
    {
        auto pitchSpread = [&] (bool pitchmapOn, double& meanHz)
        {
            ProcessorBase s (true);
            auto setP = [&] (const char* id, float v) { auto* p = s.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
            setP ("levelB", 0.0f); setP ("sub", 0.0f); setP ("unisonA", 1.0f); setP ("detuneA", 0.0f); setP ("waveA", 0.0f);
            setP ("harmony", 0.0f); setP ("shimmer", 0.0f); setP ("mix", 0.0f); setP ("echoMix", 0.0f); setP ("oscDrift", 0.0f);
            setP ("tapeWow", 1.0f); setP ("tapeFlutter", 1.0f);
            setP ("tuneAmt", pitchmapOn ? 1.0f : 0.0f); setP ("tuneRef", 432.0f); setP ("tuneScale", 0.0f); setP ("tuneKey", 0.0f);
            const double sr = 48000.0; s.setRateAndBufferSizeDetails (sr, 512); s.prepareToPlay (sr, 512);
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);   // A4
            std::vector<float> out;
            for (int i = 0; i < 94 * 8; ++i) { buf.clear(); s.processBlock (buf, midi); midi.clear(); if (i > 94 * 2) out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 512); }
            std::vector<double> f;
            const int N = 8192;
            for (size_t st = 0; st + N < out.size(); st += 4096)
            {
                double best = 0, bestHz = 0;
                for (double hz = 400.0; hz <= 470.0; hz += 0.25)
                {
                    double re = 0, im = 0, w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
                    for (int k = 0; k < N; ++k) { const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * k / N); re += out[st + (size_t) k] * win * std::cos (w * k); im += out[st + (size_t) k] * win * std::sin (w * k); }
                    if (re * re + im * im > best) { best = re * re + im * im; bestHz = hz; }
                }
                f.push_back (bestHz);
            }
            // share of frames that sit on the expected pitch (within 5 cents)
            const double target = pitchmapOn ? 432.0 : 440.0;
            int hit = 0; double m = 0;
            for (double x : f) { m += x; if (std::abs (1200.0 * std::log2 (x / target)) < 5.0) ++hit; }
            meanHz = m / (double) f.size(); s.releaseResources();
            return 100.0 * hit / (double) f.size();
        };
        double m0, m1;
        const double off = pitchSpread (false, m0), on = pitchSpread (true, m1);
        check (on > 85.0 && on > off + 20.0 && std::abs (m1 - 432.0) < 2.0,
               "Pitchmap is last: with heavy tape wow " + juce::String (juce::roundToInt (on)) + " % of the time exactly on the grid (A4 = 432), without it "
               + juce::String (juce::roundToInt (off)) + " % on 440");
    }

    // ---- drONE FX: largest FFT + Pitchmap -> two FFT stages of latency, dry path must follow without overrunning
    {
        ProcessorBase f (false);
        auto setP = [&] (const char* id, float v) { auto* p = f.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setP ("fftSize", 3.0f); setP ("tuneAmt", 1.0f); setP ("one", 0.5f);
        f.setRateAndBufferSizeDetails (48000.0, 512); f.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; bool finite = true;
        for (int i = 0; i < 200; ++i)
        {
            for (int k = 0; k < 512; ++k) buf.setSample (0, k, 0.3f * std::sin (0.05f * (float) (i * 512 + k))), buf.setSample (1, k, buf.getSample (0, k));
            f.processBlock (buf, midi);
            for (int k = 0; k < 512; ++k) finite &= std::isfinite (buf.getSample (0, k));
        }
        const int limLat = (int) std::lround (48000.0 * 0.0015);
        check (f.getLatencySamples() == 6144 + limLat && finite, "drONE FX latency with 4096 FFT + Pitchmap: " + juce::String (f.getLatencySamples()) + " samples (2 x 3072 + limiter " + juce::String (limLat) + ")");
        f.releaseResources();
    }

    // ---- output limiter: nothing above the fixed ceiling, quiet audio passes untouched
    {
        const float ceil = nw::Limiter::ceiling();
        nw::Limiter lim; lim.prepare (48000.0);
        const int la = lim.getLatencySamples();
        juce::Random rnd (7);
        std::vector<float> inL (48000 * 4), inR (inL.size());
        for (size_t i = 0; i < inL.size(); ++i)
        {   // quiet tone, then bursts up to +18 dBFS with single-sample spikes
            const float loud = (i > 48000 && i < 96000) || (i > 130000 && i < 140000) ? 8.0f : 0.3f;
            inL[i] = loud * std::sin ((float) i * 0.031f) + (loud > 1.0f && rnd.nextInt (500) == 0 ? (rnd.nextFloat() * 16.0f - 8.0f) : 0.0f);
            inR[i] = 0.5f * inL[i] + 0.3f * std::sin ((float) i * 0.017f);
        }
        auto L = inL, R = inR;
        for (size_t o = 0; o < L.size(); o += 128) lim.process (L.data() + o, R.data() + o, (int) std::min<size_t> (128, L.size() - o));
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max ({ pk, std::abs (L[i]), std::abs (R[i]) });
        float diff = 0;   // first quiet second (before any spike can be in the look-ahead) passes unchanged, delayed
        for (int i = la; i < 40000; ++i) diff = std::max (diff, std::abs (L[(size_t) i] - inL[(size_t) (i - la)]));
        check (pk <= ceil + 1.0e-7f, "limiter: +18 dBFS bursts and spikes -> peak " + juce::String (juce::Decibels::gainToDecibels (pk), 2) + " dBFS (ceiling -1)");

        // whole plug-in: loudest settings, several notes, output gain up
        ProcessorBase s (true);
        s.presets.load (findPreset (s.presets, "Monolith"));
        auto setP = [&] (const char* id, float v) { auto* p = s.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setP ("out", s.apvts.getParameterRange ("out").end);
        s.setRateAndBufferSizeDetails (48000.0, 512); s.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        for (int n : { 36, 43, 48, 55, 60, 64, 67, 72 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 127), 0);
        float spk = 0;
        for (int i = 0; i < 94 * 5; ++i) { buf.clear(); s.processBlock (buf, midi); midi.clear(); spk = std::max ({ spk, buf.getMagnitude (0, 0, 512), buf.getMagnitude (1, 0, 512) }); }
        check (spk <= ceil + 1.0e-7f && s.takeLimiterGain() < 1.0f, "drONE at full output with 8 notes -> peak " + juce::String (juce::Decibels::gainToDecibels (spk), 2) + " dBFS");
        s.releaseResources();
        juce::ignoreUnused (diff);
        check (diff < 1.0e-6f, "limiter leaves quiet audio untouched (max diff " + juce::String (diff, 8) + ")");
    }

    // ---- dice locks + copy / paste between two instances
    {
        ProcessorBase a (true), b (true);
        auto val = [] (ProcessorBase& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
        const juce::StringArray oscB { "waveB", "levelB", "octB", "semiB", "unisonB", "detuneB" };
        a.setWindowLock ("OSC B", oscB, true);
        float before[6]; for (int i = 0; i < 6; ++i) before[i] = val (a, oscB[i].toRawUTF8());
        const float cut0 = val (a, "cutoff");
        bool changed = false, kept = true;
        for (int r = 0; r < 10; ++r)
        {
            a.randomise();
            for (int i = 0; i < 6; ++i) kept &= val (a, oscB[i].toRawUTF8()) == before[i];
            changed |= val (a, "cutoff") != cut0;
        }
        check (kept && changed, "dice: locked OSC B keeps its settings, the rest changes");
        check (a.isWindowLocked ("OSC B") && a.lockedWindows().size() == 1, "lock is part of the session state");
        a.presets.load (findPreset (a.presets, "Monolith"));
        ProcessorBase ref (true); ref.presets.load (findPreset (ref.presets, "Monolith"));
        bool presetSet = true; for (int i = 0; i < 6; ++i) presetSet &= val (a, oscB[i].toRawUTF8()) == val (ref, oscB[i].toRawUTF8());
        check (presetSet && a.isWindowLocked ("OSC B"), "choosing a preset still sets a locked window (lock stays on)");
        auto state = a.apvts.copyState(); ProcessorBase c (true); c.apvts.replaceState (state);
        check (c.isWindowLocked ("OSC B"), "locks come back with the project");

        a.randomise();
        const auto txt = a.copySettings ("PITCHMAP", { "tuneAmt", "tuneRef", "shiftHz", "warp", "tuneKey", "tuneScale", "tuneFormant" });
        juce::String w;
        const int n = b.pasteSettings (txt, w);
        bool same = true; for (auto* id : { "tuneAmt", "tuneRef", "shiftHz", "warp", "tuneKey", "tuneScale", "tuneFormant" }) same &= std::abs (val (a, id) - val (b, id)) < 1.0e-3f;
        check (n == 7 && w == "PITCHMAP" && same, "copy PITCHMAP from one drONE, paste into another (" + juce::String (n) + " settings)");
        ProcessorBase f (false);
        const int nf = f.pasteSettings (txt, w);
        check (nf == 7, "drONE FX takes the PITCHMAP settings of a drONE too");
        check (b.pasteSettings ("hello", w) == 0, "random clipboard text is ignored");
        const auto all = a.copySettings ("ALL", {});
        check (b.pasteSettings (all, w) > 100 && std::abs (val (a, "cutoff") - val (b, "cutoff")) < 1.0e-2f, "copy / paste the whole sound");
    }

    // ---- UI: the preset browser with its IMPORT key, as a picture to look at
    for (auto* pr : { &synth, &fx })
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (pr->createEditor());
        ed->setVisible (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        if (auto* de = dynamic_cast<DroneEditor*> (ed.get()))
        {
            de->openBrowser();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
            juce::PNGImageFormat png; auto f = work.getChildFile (pr->synth ? "ui_browser_synth.png" : "ui_browser_fx.png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            check (f.getSize() > 0, "browser snapshot " + f.getFileName());
        }
    }

    // ---- the three series: names, artwork, editors
    {
        check (productName (Series::Analog, true, false) == "drONE Analog" && productName (Series::Ink, false, true) == "drONE Ink FX Lite"
               && productName (Series::Mythic, false, false) == "drONE Mythic FX", "series product names");
        check (seriesImage ("ink_synth_day").getWidth() == 1920 && seriesImage ("myth_fx").getHeight() == 1340 && seriesImage ("ink_lite_night").isValid(),
               "series backgrounds are embedded");
        check (seriesTypeface (true, false) != nullptr && seriesTypeface (false, true) != nullptr, "series type faces are embedded");
        PrintDNA d; d.bright = 0.7f; d.space = 0.6f; d.grain = 0.4f; d.harmony = 0.5f; d.release = 0.8f;
        auto coverage = [] (const juce::Image& im, bool& mirrored)
        {
            juce::Image::BitmapData bd (im, juce::Image::BitmapData::readOnly);
            int ink = 0, sym = 0, tot = 0;
            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    const auto a = bd.getPixelColour (x, y).getAlpha();
                    if (a > 128) ++ink;
                    const int mx = 2 * (im.getWidth() / 2) - x;
                    if (mx >= 0 && mx < im.getWidth()) { ++tot; if ((a > 128) == (bd.getPixelColour (mx, y).getAlpha() > 128)) ++sym; }
                }
            mirrored = sym > tot * 98 / 100;
            return (float) ink / (float) (im.getWidth() * im.getHeight());
        };
        const auto p1 = renderInkPrint (d, printSeed ("Mire Light"), 240, 180, juce::Colours::black);
        const auto p2 = renderInkPrint (d, printSeed ("Mire Light"), 240, 180, juce::Colours::black);
        const auto p3 = renderInkPrint (d, printSeed ("Glass Rain"), 240, 180, juce::Colours::black);
        bool mir = false;
        const float cov = coverage (p1, mir);
        int same = 0, differ = 0;
        {
            juce::Image::BitmapData a (p1, juce::Image::BitmapData::readOnly), b (p2, juce::Image::BitmapData::readOnly), c (p3, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < 180; ++y) for (int x = 0; x < 240; ++x)
            {
                if (a.getPixelColour (x, y) == b.getPixelColour (x, y)) ++same;
                if ((a.getPixelColour (x, y).getAlpha() > 128) != (c.getPixelColour (x, y).getAlpha() > 128)) ++differ;
            }
        }
        check (same == 240 * 180 && differ > 240 * 180 / 20, "ink print: same preset = same print, other preset = other print");
        check (mir && cov > 0.08f && cov < 0.45f, "ink print is mirrored, " + juce::String (cov * 100.0f, 1) + " % ink");
        check (! Sigil (7).path ({ 100, 100 }, 200, 120, 1, 1, 1).isEmpty(), "sigil path");
        {   // the library computes a preset's DNA without loading it: must match the DNA after loading
            ProcessorBase pr (true, false, Series::Ink);
            float worst = 0.0f; juce::String worstName;
            for (int e : { 7, 30, 120, 300 })
            {
                const auto& en = pr.presets.getEntries()[e];
                const auto pre = presetDNA (pr.apvts, true, pr.presets.factory()[(size_t) en.factoryIndex].values);
                pr.presets.load (e);
                const auto now = printDNA (pr.apvts, true);
                const float d = pre.distance (now);
                if (d > worst) { worst = d; worstName = en.name; }
            }
            {   // the Ink library: families cover every factory preset, likeness of a preset to itself is 100 %
                InkPresetData dd (pr);
                int inFamilies = 0;
                for (auto& f : dd.categories()) inFamilies += dd.count (f);
                int factory = 0;
                for (auto& en : pr.presets.getEntries()) if (en.factoryIndex >= 0) ++factory;
                check (inFamilies == factory && dd.count ("All") == pr.presets.getEntries().size(), "Ink library families hold all " + juce::String (factory) + " factory presets");
                check (InkPresetData::alike (dd.dna (7), dd.dna (7)) > 0.999f, "a preset is 100 % alike itself");
            }
            check (worst < 0.01f, "library DNA = DNA after loading (worst " + juce::String (worst, 3) + " " + worstName + ")");
            currentSeries() = Series::Analog;
        }
        for (auto look : { Series::Ink, Series::Mythic })
            for (int kind = 0; kind < 4; ++kind)
            {
                ProcessorBase pr (kind % 2 == 0, kind >= 2, look);
                pr.setPlayConfigDetails (pr.synth ? 0 : 2, 2, 48000.0, 512); pr.prepareToPlay (48000.0, 512);
                std::unique_ptr<juce::AudioProcessorEditor> ed (pr.createEditor());
                ed->setVisible (true);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                check (img.isValid() && pr.getName() == productName (look, pr.synth, pr.lite), "editor of " + pr.getName());
                if (look == Series::Ink && ! pr.lite)
                    if (auto* de = dynamic_cast<DroneEditor*> (ed.get()); de != nullptr && de->life() != nullptr)
                    {   // the sketched frames move, but never into a knob, label, key or title
                        const auto clash = de->life()->frameClash();
                        check (de->life()->numFrameSides() == 8 && clash.isEmpty(), pr.getName() + ": sketched frames keep clear " + clash);
                    }
            }
        currentSeries() = Series::Analog;
    }

    // ---- restore the user's presets
    for (auto& f : userS.findChildFiles (juce::File::findFiles, false, "*.drone")) f.deleteFile();
    for (auto& f : userF.findChildFiles (juce::File::findFiles, false, "*.drone")) f.deleteFile();
    backupS.copyDirectoryTo (userS); backupF.copyDirectoryTo (userF);

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
