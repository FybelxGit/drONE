#pragma once
// Tape / Lo-Fi stage: wow & flutter (modulated delay), oversampled tape saturation,
// age (bandwidth loss), tape hiss and vinyl crackle. All amounts at 0 = transparent.
#include "Filters.h"
#include <array>

namespace nw
{
struct TapeParams
{
    float wow = 0, flutter = 0, sat = 0, hiss = 0, crackle = 0, age = 0;
    int oversampling = 2;   // 1, 2 or 4
    bool bypass = false;
};

/** 4th-order Butterworth low-pass (two biquads), used as anti-imaging / anti-aliasing filter. */
struct Lowpass4
{
    struct BQ { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
                inline float tick (float x) noexcept { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
    BQ s[2];
    void set (float fc, float fs)
    {
        const float q[2] { 0.5412f, 1.3066f };
        const float w = std::tan (kPi * std::min (fc, fs * 0.49f) / fs);
        for (int i = 0; i < 2; ++i)
        {
            const float n = 1.0f / (1.0f + w / q[i] + w * w);
            s[i].b0 = w * w * n; s[i].b1 = 2.0f * s[i].b0; s[i].b2 = s[i].b0;
            s[i].a1 = 2.0f * (w * w - 1.0f) * n; s[i].a2 = (1.0f - w / q[i] + w * w) * n;
        }
    }
    void reset() { for (auto& b : s) b.z1 = b.z2 = 0; }
    inline float tick (float x) noexcept { return s[1].tick (s[0].tick (x)); }
};

class TapeFX
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& d : delay) d.assign (4096, 0.0f);
        wp = 0; ph1 = 0; ph2 = 0; drift = 0; driftT = 0;
        setOversampling (2);
        for (auto& f : ageLp) f.reset();
        for (auto& f : ageHp) f.reset();
        for (auto& f : hissHp) f.reset();
        crackEnv = 0; crackBp.reset();
    }

    void process (float* L, float* R, int n, const TapeParams& p) noexcept
    {
        if (p.bypass) return;
        if (p.oversampling != os) setOversampling (p.oversampling);
        const bool any = p.wow > 0.001f || p.flutter > 0.001f || p.sat > 0.001f || p.hiss > 0.001f || p.crackle > 0.001f || p.age > 0.001f;
        if (! any) return;
        const float lpHz = 20000.0f * std::pow (0.12f, p.age), hpHz = 20.0f + p.age * 140.0f;
        for (int c = 0; c < 2; ++c) { ageLp[c].set (lpHz, 0.05f, sr); ageHp[c].set (hpHz, 0.05f, sr); hissHp[c].set (2500.0f, 0.1f, sr); }
        crackBp.set (1800.0f, 0.6f, sr);
        const float drive = 1.0f + p.sat * 9.0f, bias = 0.12f * p.sat, norm = 1.0f / std::tanh (drive);
        float* io[2] { L, R };

        for (int i = 0; i < n; ++i)
        {
            // wow (slow, drifting) + flutter (fast)
            if (--driftT <= 0) { driftT = (int) (sr * (0.3f + rng.next01())); driftTarget = rng.bipolar(); }
            drift += (driftTarget - drift) * 0.0002f;
            ph1 += kTwoPi * (0.45f + drift * 0.15f) / sr; if (ph1 > kTwoPi) ph1 -= kTwoPi;
            ph2 += kTwoPi * 6.8f / sr;                    if (ph2 > kTwoPi) ph2 -= kTwoPi;
            const float mod = p.wow * 0.0035f * sr * (0.5f + 0.5f * std::sin (ph1)) + p.flutter * 0.00025f * sr * (0.5f + 0.5f * std::sin (ph2));
            for (int c = 0; c < 2; ++c)
            {
                float x = io[c][i];
                if (p.wow > 0.001f || p.flutter > 0.001f)
                {
                    delay[(size_t) c][(size_t) wp] = x;
                    const float d = 2.0f + mod + (c == 1 ? p.wow * 8.0f : 0.0f);
                    const float rp = (float) wp - d; const int ri = (int) std::floor (rp); const float fr = rp - (float) ri;
                    x = delay[(size_t) c][(size_t) (ri & 4095)] + (delay[(size_t) c][(size_t) ((ri + 1) & 4095)] - delay[(size_t) c][(size_t) (ri & 4095)]) * fr;
                }
                if (p.sat > 0.001f)
                {   // oversampled asymmetric tanh saturation
                    float y = 0.0f;
                    for (int k = 0; k < os; ++k)
                    {
                        float u = up[c].tick (k == 0 ? x * (float) os : 0.0f);
                        u = (std::tanh (drive * u + bias) - std::tanh (bias)) * norm;
                        const float dn = down[c].tick (u);
                        if (k == 0) y = dn;
                    }
                    x = x + (y - x) * std::min (1.0f, p.sat * 1.5f);
                }
                if (p.age > 0.001f) x = ageHp[c].hp (ageLp[c].lp (x));
                if (p.hiss > 0.001f) x += hissHp[c].hp (rng.bipolar()) * p.hiss * 0.02f;
                io[c][i] = x;
            }
            wp = (wp + 1) & 4095;
            if (p.crackle > 0.001f)
            {
                if (rng.next01() < p.crackle * 24.0f / sr) crackEnv = (0.3f + 0.7f * rng.next01()) * p.crackle * 0.25f;
                const float cr = crackBp.lp (rng.bipolar() * crackEnv);
                crackEnv *= 0.96f;
                L[i] += cr; R[i] += cr * 0.8f;
            }
        }
    }

private:
    void setOversampling (int f)
    {
        os = f <= 1 ? 1 : (f >= 4 ? 4 : 2);
        for (int c = 0; c < 2; ++c) { up[c].set (sr * 0.45f, sr * (float) os); down[c].set (sr * 0.45f, sr * (float) os); up[c].reset(); down[c].reset(); }
    }

    float sr = 48000.0f;
    int os = 2, wp = 0, driftT = 0;
    float ph1 = 0, ph2 = 0, drift = 0, driftTarget = 0, crackEnv = 0;
    std::array<std::vector<float>, 2> delay;
    Lowpass4 up[2], down[2];
    SVF ageLp[2], ageHp[2], hissHp[2], crackBp;
    Rng rng;
};
} // namespace nw
