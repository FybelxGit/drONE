#pragma once
// Output brickwall limiter: the last stage of both plug-ins. No sample ever leaves drONE above the fixed ceiling.
//
// Look-ahead design: for every input sample the gain it needs (ceiling / peak) is computed, released slowly,
// held as a minimum over the look-ahead window and then smoothed with a box filter of the same length, while
// the audio is delayed by that window. Because each smoothed gain is an average of values that are all <= the
// gain the delayed sample needs, the gain is always low enough in time (no overshoot), and it ramps down
// smoothly over the look-ahead instead of clicking. A final clamp catches float rounding.
#include <algorithm>
#include <cmath>
#include <vector>

namespace nw
{
class Limiter
{
public:
    static constexpr float kCeilingDb = -1.0f;   // fixed ceiling, dBFS sample peak

    static float ceiling() noexcept { return std::pow (10.0f, kCeilingDb / 20.0f); }

    void prepare (double sampleRate)
    {
        la = std::max (8, (int) std::lround (sampleRate * 0.0015));   // 1.5 ms look-ahead
        rel = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.12));  // 120 ms release
        ceil = ceiling();
        dL.assign ((size_t) la + 1, 0.0f); dR = dL;
        hold.assign ((size_t) la + 1, 1.0f);
        box.assign ((size_t) la, 1.0f);
        boxSum = (double) la;
        pos = 0; hpos = 0; bpos = 0; released = 1.0f; minGain = 1.0f;
    }

    int getLatencySamples() const noexcept { return la; }
    /** lowest gain since the last call (1 = no limiting), for a meter */
    float takeMinGain() noexcept { const float g = minGain; minGain = 1.0f; return g; }

    void process (float* L, float* R, int n) noexcept
    {
        const int D = la + 1;
        for (int i = 0; i < n; ++i)
        {
            const float pk = std::max (std::abs (L[i]), std::abs (R[i]));
            const float need = pk > ceil ? ceil / pk : 1.0f;
            released = need < released ? need : released + (need - released) * rel;

            hold[(size_t) hpos] = released;                       // minimum over the last la+1 samples
            if (++hpos >= D) hpos = 0;
            float h = 1.0f;
            for (float v : hold) h = std::min (h, v);

            boxSum += (double) h - (double) box[(size_t) bpos];  // box average over la samples
            box[(size_t) bpos] = h;
            if (++bpos >= la) bpos = 0;
            const float g = std::min (1.0f, (float) (boxSum / (double) la));

            // audio delayed by la samples
            const float xl = dL[(size_t) pos], xr = dR[(size_t) pos];
            dL[(size_t) pos] = L[i]; dR[(size_t) pos] = R[i];
            if (++pos >= la) pos = 0;

            L[i] = std::clamp (xl * g, -ceil, ceil);
            R[i] = std::clamp (xr * g, -ceil, ceil);
            minGain = std::min (minGain, g);
        }
    }

private:
    int la = 72, pos = 0, hpos = 0, bpos = 0;
    float rel = 0.0002f, ceil = 0.891f, released = 1.0f, minGain = 1.0f;
    double boxSum = 72.0;
    std::vector<float> dL, dR, hold, box;
};
} // namespace nw
