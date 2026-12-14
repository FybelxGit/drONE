#pragma once
// Tape echo: stereo delay (up to 2.5 s) with saturating, darkening feedback loop and wow.
// The wet signal can be ducked by a per-sample gain (input or sidechain envelope).
#include "Filters.h"
#include <array>

namespace nw
{
struct EchoParams
{
    float mix = 0.0f;        // 0..1
    float timeMs = 375.0f;   // already resolved from sync by the host side
    float feedback = 0.45f;  // 0..0.95
    float tone = 0.5f;       // 0 dark .. 1 bright
    float wow = 0.3f;
};

class TapeEcho
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        size = 1; while (size < (int) (sr * 2.6f)) size <<= 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        wp = 0; timeS = 0; ph = 0;
        for (auto& f : lp) f.reset();
        for (auto& f : hp) f.reset();
    }

    /** duck: optional per-sample wet gain (nullptr = 1). */
    void process (float* L, float* R, int n, const EchoParams& p, const float* duck) noexcept
    {
        if (p.mix < 0.001f) { timeS = p.timeMs * 0.001f * sr; return; }
        const float target = std::clamp (p.timeMs, 10.0f, 2500.0f) * 0.001f * sr;
        if (timeS <= 0) timeS = target;
        const float cut = 800.0f * std::pow (15.0f, p.tone);
        for (int c = 0; c < 2; ++c) { lp[c].set (cut, 0.1f, sr); hp[c].set (90.0f, 0.1f, sr); }
        const float fb = std::clamp (p.feedback, 0.0f, 0.95f);
        const float wet = std::sin (p.mix * kPi * 0.5f), dry = 1.0f - p.mix * 0.35f;
        const int mask = size - 1;
        for (int i = 0; i < n; ++i)
        {
            timeS += (target - timeS) * 0.00015f;           // tape-like pitch glide when the time changes
            ph += kTwoPi * 0.7f / sr; if (ph > kTwoPi) ph -= kTwoPi;
            const float d0 = timeS * (1.0f + p.wow * 0.004f * std::sin (ph));
            float out[2];
            for (int c = 0; c < 2; ++c)
            {
                const float d = d0 * (c == 0 ? 1.0f : 1.013f);   // slight stereo offset
                const float rp = (float) wp - d; const int ri = (int) std::floor (rp); const float fr = rp - (float) ri;
                const auto& b = buf[(size_t) c];
                out[c] = b[(size_t) (ri & mask)] + (b[(size_t) ((ri + 1) & mask)] - b[(size_t) (ri & mask)]) * fr;
            }
            const float inL = L[i], inR = R[i];
            for (int c = 0; c < 2; ++c)
            {
                const float in = c == 0 ? inL : inR;
                float x = in + out[c] * fb;
                x = std::tanh (hp[c].hp (lp[c].lp (x)) * 1.2f) / 1.2f;
                buf[(size_t) c][(size_t) wp] = x;
            }
            wp = (wp + 1) & mask;
            const float dg = duck ? duck[i] : 1.0f;
            L[i] = inL * dry + out[0] * wet * dg;
            R[i] = inR * dry + out[1] * wet * dg;
        }
    }

private:
    float sr = 48000.0f, timeS = 0, ph = 0;
    int size = 1, wp = 0;
    std::array<std::vector<float>, 2> buf;
    SVF lp[2], hp[2];
};
} // namespace nw
