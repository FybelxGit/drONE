#pragma once
// Topology-preserving-transform state variable filter (Zavalishin / Simper).
#include "DspUtil.h"

namespace nw
{
struct SVF
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1.4f, ic1 = 0, ic2 = 0;

    /** reso 0..1 → Q 0.5..~25 */
    void set (float fc, float reso, float sr) noexcept
    {
        fc = std::clamp (fc, 15.0f, sr * 0.46f);
        const float g = std::tan (kPi * fc / sr);
        k = 2.0f - 1.92f * std::clamp (reso, 0.0f, 1.0f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0; }

    inline void tick (float v0, float& lo, float& bp, float& hi) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lo = v2; bp = v1; hi = v0 - k * v1 - v2;
    }
    inline float lp (float x) noexcept { float l, b, h; tick (x, l, b, h); return l; }
    inline float hp (float x) noexcept { float l, b, h; tick (x, l, b, h); return h; }
};
} // namespace nw
