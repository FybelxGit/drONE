// Offline tests for the feature modules: tape, echo, reverb types, spectral freeze, ducking,
// mono/legato/glide, sample oscillator, arpeggiator + chords, LFOs.
#include "dsp/DroneEngine.h"
#include "dsp/DroneSynth.h"
#include "dsp/Arp.h"
#include "dsp/Modulation.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { ++fails; std::printf ("  FAIL: %s\n", m); } else std::printf ("  ok: %s\n", m); } while (0)

static float zeroCrossFreq (const std::vector<float>& x, float sr)
{
    int zc = 0; for (size_t i = 1; i < x.size(); ++i) if (x[i - 1] < 0 && x[i] >= 0) ++zc;
    return (float) zc * sr / (float) x.size();
}
static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v) || std::abs (v) > 8) return false; return true; }
static float rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return (float) std::sqrt (s / (double) (b - a)); }

int main()
{
    const float sr = 48000; const int B = 256;
    std::printf ("TAPE\n");
    for (int os : { 1, 2, 4 })
    {
        nw::TapeFX t; t.prepare (sr); nw::TapeParams p; p.wow = 0.6f; p.flutter = 0.6f; p.sat = 0.9f; p.hiss = 0.5f; p.crackle = 0.8f; p.age = 0.5f; p.oversampling = os;
        std::vector<float> L (B), R (B), out; float ph = 0;
        for (int b = 0; b < 400; ++b) { for (int i = 0; i < B; ++i) { L[i] = R[i] = 0.8f * std::sin (ph); ph += 2 * 3.14159f * 220 / sr; } t.process (L.data(), R.data(), B, p); out.insert (out.end(), L.begin(), L.end()); }
        char m[64]; std::snprintf (m, 64, "tape all-on, %dx oversampling finite", os); CHECK (finite (out), m);
    }
    std::printf ("ECHO\n");
    {
        nw::TapeEcho e; e.prepare (sr); nw::EchoParams p; p.mix = 1; p.timeMs = 250; p.feedback = 0.5f; p.wow = 0;
        std::vector<float> L (B), R (B), out;
        for (int b = 0; b < 200; ++b) { std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); if (b == 0) L[0] = R[0] = 1.0f; e.process (L.data(), R.data(), B, p, nullptr); out.insert (out.end(), L.begin(), L.end()); }
        size_t pk = 1000; float best = 0; for (size_t i = 1000; i < out.size() / 2; ++i) if (std::abs (out[i]) > best) { best = std::abs (out[i]); pk = i; }
        std::printf ("  first repeat at %.1f ms\n", pk / sr * 1000);
        CHECK (std::abs (pk / sr * 1000 - 250) < 6, "echo repeat at 250 ms");
        CHECK (finite (out), "echo finite");
    }
    std::printf ("SPACE TYPES + DUCK\n");
    for (int ty = 0; ty < 4; ++ty)
    {
        nw::ShimmerFDN v; v.prepare (sr); nw::ReverbParams p; p.mix = 1; p.type = ty; p.decayS = 4;
        std::vector<float> L (B), R (B), oL (B), oR (B), out;
        for (int b = 0; b < 600; ++b) { std::fill (L.begin(), L.end(), 0.0f); R = L; if (b == 0) L[0] = R[0] = 1.0f; v.process (L.data(), R.data(), oL.data(), oR.data(), B, p); out.insert (out.end(), oL.begin(), oL.end()); }
        const char* nm[] { "hall", "plate", "room", "cathedral" };
        char m[64]; std::snprintf (m, 64, "%s finite, tail rms %.4f", nm[ty], rms (out, 48000, 96000)); CHECK (finite (out), m);
    }
    {
        nw::DroneEngine en; en.prepare (sr, B); nw::DroneParams p; p.verb.mix = 1; p.duck = 1; p.duckSrc = 1;
        std::vector<float> L (B), R (B), sc (B, 0.7f), out, outNoDuck;
        for (int pass = 0; pass < 2; ++pass)
        {
            nw::DroneEngine e2; e2.prepare (sr, B); float ph = 0;
            for (int b = 0; b < 300; ++b) { for (int i = 0; i < B; ++i) { L[i] = R[i] = 0.3f * std::sin (ph); ph += 0.05f; }
                e2.process (L.data(), R.data(), B, p, pass == 0 ? sc.data() : nullptr, pass == 0 ? sc.data() : nullptr);
                (pass == 0 ? out : outNoDuck).insert ((pass == 0 ? out : outNoDuck).end(), L.begin(), L.end()); }
            p.duckSrc = 1;
        }
        std::printf ("  sidechain-ducked rms %.4f vs input-ducked %.4f\n", rms (out, 20000, 70000), rms (outNoDuck, 20000, 70000));
        CHECK (rms (out, 20000, 70000) < rms (outNoDuck, 20000, 70000), "sidechain ducks the wet signal");
    }
    std::printf ("SPECTRAL FREEZE\n");
    {
        nw::SpectralProcessor s; s.prepare (sr); nw::SpectralParams p; p.threshDb = -90; p.rangeDb = 0; p.motion = 0; p.tame = 0;
        std::vector<float> L (B), R (B), oL (B), oR (B), out; float ph = 0;
        for (int b = 0; b < 600; ++b)
        {
            p.freeze = b >= 150;
            for (int i = 0; i < B; ++i) { L[i] = R[i] = b < 160 ? 0.4f * std::sin (ph) : 0.0f; ph += 2 * 3.14159f * 330 / sr; }
            s.process (L.data(), R.data(), oL.data(), oR.data(), B, p); out.insert (out.end(), oL.begin(), oL.end());
        }
        const float tail = rms (out, 400 * B, 600 * B);
        std::printf ("  rms long after input stopped: %.4f\n", tail);
        CHECK (tail > 0.05f && finite (out), "freeze sustains the spectrum");
    }
    std::printf ("SYNTH VOICE MODES + SAMPLE OSC\n");
    {
        auto pitchOf = [&] (int mode, float glide, std::vector<int> notes, int renderBlocks)
        {
            nw::DroneSynth syn; syn.prepare (sr); nw::SynthParams p; p.waveA = 0; p.levelB = 0; p.sub = 0; p.noise = 0; p.unisonA = 1; p.cutoff = 18000; p.oscDrift = 0;
            p.attack = 0.001f; p.voiceMode = mode; p.glide = glide; syn.setMode (mode, glide);
            for (int n : notes) syn.noteOn (n, 0.8f);
            std::vector<float> L (B), R (B), out;
            for (int b = 0; b < renderBlocks; ++b) { std::fill (L.begin(), L.end(), 0.0f); R = L; syn.render (L.data(), R.data(), B, p); out.insert (out.end(), L.begin(), L.end()); }
            return std::make_pair (zeroCrossFreq (std::vector<float> (out.end() - 9600, out.end()), sr), syn.activeVoices());
        };
        auto [fMono, vMono] = pitchOf (1, 0.0f, { 57, 69 }, 100);
        std::printf ("  mono: last note A4 -> %.1f Hz, voices %d\n", fMono, vMono);
        CHECK (std::abs (fMono - 440) < 6 && vMono == 1, "mono plays only the last note");
        auto [fPoly, vPoly] = pitchOf (0, 0.0f, { 57, 69 }, 100);
        CHECK (vPoly == 2, "poly keeps both voices");
        // glide: shortly after the second note the pitch is still between the two notes
        nw::DroneSynth syn; syn.prepare (sr); nw::SynthParams p; p.waveA = 0; p.levelB = 0; p.sub = 0; p.noise = 0; p.unisonA = 1; p.cutoff = 18000; p.oscDrift = 0;
        p.voiceMode = 2; p.glide = 1.0f; p.attack = 0.001f; syn.setMode (2, 1.0f); syn.noteOn (57, 0.8f);
        std::vector<float> L (B), R (B), out;
        for (int b = 0; b < 40; ++b) { std::fill (L.begin(), L.end(), 0.0f); R = L; syn.render (L.data(), R.data(), B, p); }
        syn.noteOn (69, 0.8f);
        for (int b = 0; b < 30; ++b) { std::fill (L.begin(), L.end(), 0.0f); R = L; syn.render (L.data(), R.data(), B, p); out.insert (out.end(), L.begin(), L.end()); }
        const float mid = zeroCrossFreq (std::vector<float> (out.end() - 4800, out.end()), sr);
        std::printf ("  legato glide 220 -> 440 Hz, after 0.16 s: %.1f Hz\n", mid);
        CHECK (mid > 235 && mid < 430, "glide moves the pitch continuously");
        // sample oscillator: 1 s sine at 261.63 Hz (C4), root 60, play note 72 -> 523 Hz
        nw::SampleData sd; sd.rate = 44100;
        for (int i = 0; i < 44100; ++i) { const float v = 0.5f * std::sin (2 * 3.14159265f * 261.63f * (float) i / 44100.0f); sd.L.push_back (v); sd.R.push_back (v); }
        nw::DroneSynth s2; s2.prepare (sr); nw::SynthParams q; q.levelA = 0; q.levelB = 0; q.sub = 0; q.noise = 0; q.cutoff = 18000; q.smpLevel = 1; q.smpRoot = 60; q.attack = 0.001f; q.oscDrift = 0;
        s2.setSample (&sd); s2.noteOn (72, 0.9f);
        std::vector<float> o2;
        for (int b = 0; b < 100; ++b) { std::fill (L.begin(), L.end(), 0.0f); R = L; s2.render (L.data(), R.data(), B, q); o2.insert (o2.end(), L.begin(), L.end()); }
        const float fs = zeroCrossFreq (std::vector<float> (o2.end() - 9600, o2.end()), sr);
        std::printf ("  sample root C4 played at C5: %.1f Hz (expect 523)\n", fs);
        CHECK (std::abs (fs - 523.3f) < 8, "sample oscillator follows the keyboard (with loop)");
    }
    std::printf ("ARP + CHORD\n");
    {
        std::vector<nw::NoteEvt> in { { 0, 60, 0.8f, true } }, out;
        nw::expandChords (in, 3);   // major
        CHECK (in.size() == 3 && in[1].note == 64 && in[2].note == 67, "chord mode: C -> C E G");
        nw::Arp arp; nw::ArpParams ap; ap.on = true; ap.mode = 0; ap.stepBeats = 0.25f; ap.octaves = 2; ap.gate = 0.5f;
        std::vector<int> seq; int offs = 0;
        double ppq = 0; const double bpm = 120;
        for (int b = 0; b < 200; ++b)
        {
            arp.process (b == 0 ? in : std::vector<nw::NoteEvt> {}, out, B, sr, ppq, bpm, true, ap);
            for (auto& e : out) { if (e.on) seq.push_back (e.note); else ++offs; }
            ppq += B / sr * bpm / 60.0;
        }
        std::printf ("  arp (1/16 @120 BPM, 2 oct, up): %zu notes in %.2f s, first: ", seq.size(), 200.0 * B / sr);
        for (size_t i = 0; i < std::min<size_t> (8, seq.size()); ++i) std::printf ("%d ", seq[i]); std::printf ("\n");
        const double expected = 200.0 * B / sr * (bpm / 60.0) / 0.25;
        CHECK (std::abs ((double) seq.size() - expected) <= 2 && seq.size() > 6 && seq[0] == 60 && seq[3] == 72, "arp steps in time, up over 2 octaves");
        CHECK (offs >= (int) seq.size() - 1, "every arp note gets a note-off (gate)");
    }
    std::printf ("LFO\n");
    {
        nw::Lfo l; float mn = 9, mx = -9;
        for (int i = 0; i < 1000; ++i) { const float v = l.advance (64, sr, 0, 3.0f, false, 4, 0, 120, false); mn = std::min (mn, v); mx = std::max (mx, v); }
        CHECK (mn < -0.95f && mx > 0.95f, "sine LFO spans -1..1");
        nw::Lfo s; s.advance (1, sr, 2, 1, true, 4, 2.25, 120, true);   // 1/4 sync, ppq 2.25 -> phase 0.25
        CHECK (std::abs (s.phase - 0.25f) < 1e-3f, "synced LFO follows host position");
    }
    std::printf ("\n%s (%d failures)\n", fails == 0 ? "ALL FEATURE TESTS PASSED" : "FAILURES", fails);
    return fails == 0 ? 0 : 1;
}
