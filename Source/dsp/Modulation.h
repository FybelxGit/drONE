#pragma once
// Modulation sources: tempo-syncable LFOs, smooth random, (envelope followers live in the engine).
#include "DspUtil.h"

namespace nw
{
inline const float* lfoDivisionBeats()
{   // 4 bars … 1/16 (in quarter notes)
    static const float b[] { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    return b;
}

struct Lfo
{
    float phase = 0, value = 0, sh = 0, shPrev = 0, shNext = 0;
    Rng rng;

    /** shape: 0 sine, 1 triangle, 2 saw, 3 square, 4 sample&hold, 5 smooth random. Returns -1..1 */
    float advance (int n, float sr, int shape, float rateHz, bool sync, int div, double ppq, double bpm, bool playing) noexcept
    {
        const float beats = lfoDivisionBeats()[std::clamp (div, 0, 6)];
        const float prev = phase;
        if (sync && playing) { phase = (float) std::fmod (ppq / beats, 1.0); if (phase < 0) phase += 1.0f; }
        else
        {
            const float hz = sync ? (float) (bpm / 60.0) / beats : rateHz;
            phase += hz * (float) n / sr;
            phase -= std::floor (phase);
        }
        if (phase < prev)   // wrapped: new random targets
        {
            shPrev = shNext; shNext = rng.bipolar(); sh = rng.bipolar();
        }
        switch (shape)
        {
            case 0: value = std::sin (kTwoPi * phase); break;
            case 1: value = 1.0f - 4.0f * std::abs (phase - 0.5f); break;
            case 2: value = 1.0f - 2.0f * phase; break;
            case 3: value = phase < 0.5f ? 1.0f : -1.0f; break;
            case 4: value = sh; break;
            default: { const float t = phase * phase * (3 - 2 * phase); value = shPrev + (shNext - shPrev) * t; break; }
        }
        return value;
    }
};

/** Smooth random walk (bipolar). */
struct RandomSource
{
    float value = 0, target = 0, timer = 0;
    Rng rng;
    float advance (int n, float sr, float rateHz, float smooth) noexcept
    {
        timer -= (float) n / sr;
        if (timer <= 0) { target = rng.bipolar(); timer = 1.0f / std::max (0.01f, rateHz); }
        const float c = 1.0f - std::exp (-(float) n / (sr * (0.002f + smooth * 0.6f / std::max (0.05f, rateHz))));
        value += (target - value) * c;
        return value;
    }
};
} // namespace nw
