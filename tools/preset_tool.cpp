// drONE offline preset tool (no JUCE):
//  - renders every factory preset (synth: held chord, FX: pluck input)
//  - checks for NaN/Inf, measures RMS/peak, suggests "out" trim for ≈ -18 dBFS RMS
//  - optional: writes a WAV per preset (pass a directory as argv[1])
#include "dsp/Limiter.h"
#include "shared/ParamDefs.h"
#include "shared/FactoryPresets.h"
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <string>

using namespace drone;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), data = n * 4;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (data);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { L[i], R[i] }) { int16_t s = (int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

struct Result { double rmsDb, peak; long bad; double cpu; double inDb; float limDb; };

static Result run (const PresetDef& pr, bool synth, const char* wavDir, float outOverride, bool useOverride)
{
    std::map<std::string, float> vals;
    for (auto& d : paramDefs()) vals[d.id] = d.def;
    for (auto& kv : pr.values) vals[kv.first] = kv.second;
    if (useOverride) vals["out"] = outOverride;
    auto get = [&] (const char* id) { return vals[id]; };

    const int sr = 48000, block = 256, secs = 10;
    nw::DroneEngine eng; eng.prepare (sr, block);
    nw::Limiter lim; lim.prepare (sr);   // the plug-ins' output limiter (fixed ceiling)
    nw::DroneSynth syn; syn.prepare (sr);
    nw::DroneParams dp; nw::SynthParams sp;
    readParams (get, synth, dp, &sp);

    std::vector<float> L (block), R (block), dL (block), dR (block), oL, oR;
    std::vector<float> delayL ((size_t) eng.getLatencySamples(), 0.0f), delayR = delayL; size_t dpos = 0;
    nw::Rng rng; float ph = 0, env = 0, f = 220; long t = 0;
    double ss = 0, peak = 0, best = 0, inSS = 0, inBest = 0; long cnt = 0, bad = 0;
    float minLim = 1.0f;
    const float notes[] = { 220.f, 261.6f, 329.6f, 392.f, 440.f };
    if (synth) { syn.noteOn (48, 0.8f); syn.noteOn (55, 0.8f); syn.noteOn (63, 0.8f); }

    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < sr * secs / block; ++b)
    {
        std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
        if (synth)
        {
            if (t >= sr * 6 && t < sr * 6 + block) syn.allNotesOff();
            syn.render (L.data(), R.data(), block, sp);
        }
        else
        {
            for (int i = 0; i < block; ++i, ++t)
            {
                if (t % (sr * 7 / 10) == 0) { f = notes[(int) (rng.next01() * 5) % 5]; env = 0.4f; }
                env *= 0.99985f; ph += f / sr; ph -= std::floor (ph);
                L[(size_t) i] = R[(size_t) i] = (ph * 2 - 1) * env;
            }
            t -= block;
        }
        t += block;
        dL = L; dR = R;
        for (int i = 0; i < block; ++i) inSS += dL[(size_t) i] * dL[(size_t) i];
        eng.process (L.data(), R.data(), block, dp);
        if (! synth)
        {   // FX: latency-compensated equal-power dry/wet (ONE)
            const float one = get ("one");
            const float w = std::sin (one * nw::kPi * 0.5f), d = std::cos (one * nw::kPi * 0.5f);
            for (int i = 0; i < block; ++i)
            {
                const float xl = delayL[dpos], xr = delayR[dpos];
                delayL[dpos] = dL[(size_t) i]; delayR[dpos] = dR[(size_t) i]; dpos = (dpos + 1) % delayL.size();
                L[(size_t) i] = nw::DroneEngine::softClip (L[(size_t) i] * w + xl * d);
                R[(size_t) i] = nw::DroneEngine::softClip (R[(size_t) i] * w + xr * d);
            }
        }
        lim.process (L.data(), R.data(), block);
        minLim = std::min (minLim, lim.takeMinGain());
        for (int i = 0; i < block; ++i)
        {
            for (float v : { L[(size_t) i], R[(size_t) i] })
            {
                if (! std::isfinite (v)) ++bad;
                peak = std::max (peak, (double) std::abs (v));
                ss += v * v;
            }
            if (++cnt == sr) { best = std::max (best, ss / (2.0 * sr)); inBest = std::max (inBest, inSS / sr); ss = 0; inSS = 0; cnt = 0; }
            if (wavDir) { oL.push_back (L[(size_t) i]); oR.push_back (R[(size_t) i]); }
        }
    }
    const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs;
    if (wavDir) writeWav (std::string (wavDir) + "/" + (synth ? "synth_" : "fx_") + pr.name + ".wav", oL, oR, sr);
    if (peak > (double) nw::Limiter::ceiling() + 1.0e-6) ++bad;   // nothing may pass the output ceiling
    return { 10.0 * std::log10 (best + 1e-12), peak, bad, cpu, 10.0 * std::log10 (inBest + 1e-12), 20.0f * std::log10 (minLim) };
}

int main (int argc, char** argv)
{
    const char* wavDir = argc > 1 ? argv[1] : nullptr;
    const double target = -16.0;
    long totalBad = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        const bool synth = pass == 0;
        std::printf ("\n=== %s presets ===\n", synth ? "drONE" : "drONE FX");
        for (auto& pr : synth ? synthPresets() : fxPresets())
        {
            float out = 0; for (auto& kv : pr.values) if (std::string (kv.first) == "out") out = kv.second;
            const Result a = run (pr, synth, nullptr, 0.0f, true);           // measure at 0 dB
            const double tgt = synth ? target : a.inDb;   // FX: match the input's loudest second
            const float trim = (float) std::clamp (tgt - a.rmsDb, -24.0, 12.0);
            if (std::getenv ("PRESET_CSV"))
            {   // machine-readable loudness trims for tools/gen_presets.py (one render per preset)
                const bool drop = a.bad > 0 || a.rmsDb < -50.0 || (tgt - a.rmsDb) > 12.0 || (tgt - a.rmsDb) < -24.0 || a.cpu > 0.8;
                if (drop) std::printf ("%s\t%s\tdrop\t%.1f dB, NaN %ld, %.0f%% RT\n", synth ? "synth" : "fx", pr.name, a.rmsDb, a.bad, a.cpu * 100.0);
                else      std::printf ("%s\t%s\t%.1f\n", synth ? "synth" : "fx", pr.name, trim);
                std::fflush (stdout);
                totalBad += 0;
                continue;
            }
            const Result r = run (pr, synth, wavDir, out, false);           // as stored
            totalBad += a.bad + r.bad;
            std::printf ("%-20s %-9s raw %6.1f dB | stored %6.1f dB peak %.2f lim %5.1f dB | suggest out %+5.1f | NaN/over %ld | %.0f%% RT\n",
                         pr.name, pr.category, a.rmsDb, r.rmsDb, r.peak, r.limDb, trim, a.bad + r.bad, r.cpu * 100.0);
        }
    }
    return totalBad == 0 ? 0 : 1;
}
