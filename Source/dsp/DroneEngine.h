#pragma once
// drONE texture chain (shared by instrument and FX):
// in → Capture/Freeze → Granular + Harmonizer → Spectral (formant/gate/freeze) → Tape Echo → Space
//    → Tape/Lo-Fi → Pitchmap (warp, freq shift, key/scale quantise) → HPF/LPF → output gain → soft clip
// The Pitchmap is the last pitch stage on purpose: echo wow, reverb modulation and tape wow/flutter come before it,
// so the key set on the PITCHMAP page is the key that comes out.
// Echo and Space wet signals can be ducked by the input or a sidechain envelope.
#include "GranularEngine.h"
#include "SpectralProcessor.h"
#include "ShimmerFDN.h"
#include "TapeEcho.h"
#include "TapeFX.h"
#include "Filters.h"

namespace nw
{
struct DroneParams
{
    GranularParams gran;
    SpectralParams spec;
    ReverbParams   verb;
    EchoParams     echo;
    TapeParams     tape;
    float duck = 0.0f;     // 0..1
    int   duckSrc = 0;     // 0 input, 1 sidechain
    float hpfHz = 20.0f, lpfHz = 20000.0f;
    float outGainDb = 0.0f;
};

/** Peak-ish envelope follower, output 0..1 (≈ -40 dBFS … 0 dBFS). */
struct EnvFollower
{
    float env = 0, att = 0, rel = 0;
    void prepare (float sr) { att = 1.0f - std::exp (-1.0f / (0.005f * sr)); rel = 1.0f - std::exp (-1.0f / (0.25f * sr)); env = 0; }
    inline float tick (float x) noexcept
    {
        const float a = std::abs (x);
        env += (a - env) * (a > env ? att : rel);
        return std::clamp (1.0f + 20.0f * std::log10 (env + 1e-6f) / 40.0f, 0.0f, 1.0f);
    }
};

class DroneEngine
{
public:
    static constexpr int kScope = 2048;

    void prepare (double sampleRate, int maxBlock)
    {
        sr = (float) sampleRate;
        granular.prepare (sampleRate);
        spectral.prepare (sampleRate);
        pitchmap.prepare (sampleRate);
        pmMix = 0.0f; pmActive = false;
        reverb.prepare (sampleRate);
        echo.prepare (sampleRate);
        tape.prepare (sampleRate);
        for (auto& b : scratch) b.assign ((size_t) maxBlock, 0.0f);
        duckBuf.assign ((size_t) maxBlock, 1.0f);
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
        inEnv.prepare (sr); scEnv.prepare (sr);
        scope.fill (0.0f);
    }

    /** the Pitchmap stage adds its FFT latency only while it is in use */
    int getLatencySamples() const noexcept { return spectral.getLatencySamples() + (pmActive ? pitchmap.getLatencySamples() : 0); }
    GranularEngine& getGranular() noexcept { return granular; }
    const GranularEngine& getGranular() const noexcept { return granular; }
    SpectralProcessor& getSpectral() noexcept { return spectral; }
    const SpectralProcessor& getSpectral() const noexcept { return spectral; }
    float getInputEnv() const noexcept { return lastInEnv; }
    float getSidechainEnv() const noexcept { return lastScEnv; }

    /** In-place stereo processing; n <= maxBlock. scL/scR: optional sidechain. */
    void process (float* L, float* R, int n, const DroneParams& p, const float* scL = nullptr, const float* scR = nullptr) noexcept
    {
        // envelopes + duck gain (computed on the dry input / sidechain)
        float* duck = duckBuf.data();
        for (int i = 0; i < n; ++i)
        {
            const float e = inEnv.tick (0.5f * (L[i] + R[i]));
            const float s = scL ? scEnv.tick (0.5f * (scL[i] + (scR ? scR[i] : scL[i]))) : scEnv.tick (0.0f);
            lastInEnv = e; lastScEnv = s;
            const float src = (p.duckSrc == 1 && scL) ? s : e;
            duck[i] = 1.0f - std::clamp (p.duck, 0.0f, 1.0f) * src * 0.92f;
        }
        const bool useDuck = p.duck > 0.001f;

        float* aL = scratch[0].data(); float* aR = scratch[1].data();
        float* bL = scratch[2].data(); float* bR = scratch[3].data();
        granular.process (L, R, aL, aR, n, p.gran);
        SpectralParams sp = p.spec;            // formant / gate / freeze here, pitch mapping at the very end
        sp.tuneAmt = 0.0f; sp.shiftHz = 0.0f; sp.warp = 1.0f;
        spectral.process (aL, aR, bL, bR, n, sp);
        echo.process (bL, bR, n, p.echo, useDuck ? duck : nullptr);
        reverb.process (bL, bR, L, R, n, p.verb, useDuck ? duck : nullptr);
        tape.process (L, R, n, p.tape);

        // ---- Pitchmap: last pitch-changing stage
        {
            SpectralParams pm;
            pm.fftIndex = p.spec.fftIndex;
            pm.tuneAmt = p.spec.tuneAmt; pm.tuneKey = p.spec.tuneKey; pm.tuneMask = p.spec.tuneMask; pm.tuneRef = p.spec.tuneRef;
            pm.tuneFormant = p.spec.tuneFormant; pm.shiftHz = p.spec.shiftHz; pm.warp = p.spec.warp;
            pm.rangeDb = 0.0f; pm.tame = 0.0f; pm.motion = 0.0f; pm.blur = 0.0f; pm.freeze = false;   // no gate here
            const bool want = ! p.spec.bypass
                              && (pm.tuneAmt > 0.001f || std::abs (pm.shiftHz) > 0.5f || std::abs (pm.warp - 1.0f) > 0.002f);
            pitchmap.process (L, R, aL, aR, n, pm);   // always fed, so switching it on has no gap
            if (want || pmMix > 0.0f)
            {
                const float step = 1.0f / (0.03f * sr);   // 30 ms crossfade when it is switched on or off
                for (int i = 0; i < n; ++i)
                {
                    pmMix = want ? std::min (1.0f, pmMix + step) : std::max (0.0f, pmMix - step);
                    L[i] += (aL[i] - L[i]) * pmMix;
                    R[i] += (aR[i] - R[i]) * pmMix;
                }
            }
            pmActive = want;
        }

        const bool useHp = p.hpfHz > 21.0f, useLp = p.lpfHz < 19500.0f;
        if (useHp) { hp[0].set (p.hpfHz, 0.1f, sr); hp[1].set (p.hpfHz, 0.1f, sr); }
        if (useLp) { lp[0].set (p.lpfHz, 0.1f, sr); lp[1].set (p.lpfHz, 0.1f, sr); }
        const float g = std::pow (10.0f, p.outGainDb / 20.0f);
        uint32_t w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            if (useHp) { l = hp[0].hp (l); r = hp[1].hp (r); }
            if (useLp) { l = lp[0].lp (l); r = lp[1].lp (r); }
            L[i] = softClip (l * g);
            R[i] = softClip (r * g);
            scope[(size_t) (w++ % kScope)] = 0.5f * (L[i] + R[i]);
        }
        scopeWrite.store (w, std::memory_order_release);
    }

    void readScope (float* dst, int n) const noexcept
    {
        const uint32_t w = scopeWrite.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) dst[i] = scope[(size_t) ((w - (uint32_t) n + (uint32_t) i) % kScope)];
    }

    static float softClip (float x) noexcept
    {
        constexpr float t = 0.8f;
        const float ax = std::abs (x);
        if (ax <= t) return x;
        const float y = t + (1.0f - t) * std::tanh ((ax - t) / (1.0f - t));
        return x < 0 ? -y : y;
    }

private:
    float sr = 48000.0f, lastInEnv = 0, lastScEnv = 0;
    GranularEngine granular;
    SpectralProcessor spectral, pitchmap;
    float pmMix = 0.0f;
    bool pmActive = false;
    ShimmerFDN reverb;
    TapeEcho echo;
    TapeFX tape;
    SVF hp[2], lp[2];
    EnvFollower inEnv, scEnv;
    std::vector<float> scratch[4], duckBuf;
    std::array<float, kScope> scope {};
    std::atomic<uint32_t> scopeWrite { 0 };
};
} // namespace nw
