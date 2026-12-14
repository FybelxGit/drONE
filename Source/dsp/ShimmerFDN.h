#pragma once
// Stage 5: Lush space. Stereo allpass diffusion → 8-line FDN (Householder matrix,
// modulated delays, per-line damping, RT60-derived gains) with an octave/fifth
// shimmer pitch shifter in the feedback path. "Infinite" = gain 1 + input fade.
#include "DspUtil.h"
#include <array>

namespace nw
{
struct ReverbParams
{
    float mix = 0.6f;        // equal-power dry/wet
    float decayS = 12.0f;    // RT60
    float size = 1.2f;       // 0.5..2
    float dampHz = 6000.0f;
    float shimmer = 0.25f;   // 0..1
    float shimPitch = 12.0f; // semitones
    float mod = 0.4f;
    bool infinite = false;
    bool bypass = false;
    int type = 0;            // 0 Hall, 1 Plate, 2 Room, 3 Cathedral
};

class ShimmerFDN
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const float s = sr / 48000.0f;
        int need = (int) (sr * 0.62f) + 64, m = 1; while (m < need) m <<= 1;
        mask = m - 1;
        for (auto& l : lines) l.assign ((size_t) m, 0.0f);
        const int dl[4] = { 142, 107, 379, 277 }, dr[4] = { 151, 113, 367, 293 };
        for (int i = 0; i < 4; ++i) { difL[i].init ((int) std::lround (dl[i] * s)); difR[i].init ((int) std::lround (dr[i] * s)); }
        pitchBuf.fill (0.0f);
        wp = pw = 0; pph = 0; sizeS = 1.2f; inG = 1.0f;
        lp.fill (0); ph.fill (0); hpx[0] = hpx[1] = hpy[0] = hpy[1] = 0;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n,
                  const ReverbParams& p, const float* duck = nullptr) noexcept
    {
        static constexpr float typeScale[4] { 1.0f, 0.42f, 0.28f, 1.9f }, typeDiff[4] { 0.70f, 0.80f, 0.62f, 0.72f };
        const int ty = std::clamp (p.type, 0, 3);
        for (int a = 0; a < 4; ++a) { difL[a].g = typeDiff[ty]; difR[a].g = typeDiff[ty]; }
        const float sizeTarget = p.size * typeScale[ty];
        if (p.bypass) { for (int i = 0; i < n; ++i) { outL[i] = inL[i]; outR[i] = inR[i]; } return; }

        std::array<float, 8> g {};
        for (int k = 0; k < 8; ++k)
        {
            const float d = baseMs[(size_t) k] * sizeTarget * 0.001f * sr;
            g[(size_t) k] = p.infinite ? 1.0f : std::pow (10.0f, -3.0f * d / (std::max (0.3f, p.decayS) * sr));
        }
        const float dc  = 1.0f - std::exp (-kTwoPi * (p.infinite ? std::max (p.dampHz, 9000.0f) : p.dampHz) / sr);
        const float md  = p.mod * 10.0f;
        const float wetA = std::sin (p.mix * kPi * 0.5f), dryA = std::cos (p.mix * kPi * 0.5f);
        const float ratio = semisToRatio (p.shimPitch);
        const float inTarget = p.infinite ? 0.0f : 1.0f;
        const float shA = p.shimmer * 0.6f;

        for (int i = 0; i < n; ++i)
        {
            sizeS += (sizeTarget - sizeS) * 0.0004f;
            inG   += (inTarget - inG) * 0.0005f;
            const float xl = inL[i], xr = inR[i];
            float dl = xl * inG, dr = xr * inG;
            for (int a = 0; a < 4; ++a) { dl = difL[a].tick (dl); dr = difR[a].tick (dr); }

            std::array<float, 8> o {};
            float sum = 0.0f;
            for (int k = 0; k < 8; ++k)
            {
                ph[(size_t) k] += kTwoPi * rates[(size_t) k] / sr;
                if (ph[(size_t) k] > kTwoPi) ph[(size_t) k] -= kTwoPi;
                const float d = baseMs[(size_t) k] * sizeS * 0.001f * sr + md * (1.0f + std::sin (ph[(size_t) k])) + 2.0f;
                const float rp = (float) wp - d; const int ri = (int) std::floor (rp); const float fr = rp - (float) ri;
                const auto& ln = lines[(size_t) k];
                const float v = ln[(size_t) (ri & mask)] + (ln[(size_t) ((ri + 1) & mask)] - ln[(size_t) (ri & mask)]) * fr;
                lp[(size_t) k] += dc * (v - lp[(size_t) k]);
                o[(size_t) k] = lp[(size_t) k]; sum += o[(size_t) k];
            }

            // shimmer: 2-tap crossfaded delay-line pitch shifter on the tank sum
            pitchBuf[(size_t) pw] = sum * 0.125f;
            pph -= (ratio - 1.0f) / kPW; pph -= std::floor (pph);
            float sh = 0.0f;
            for (int t = 0; t < 2; ++t)
            {
                const float phs = std::fmod (pph + 0.5f * (float) t, 1.0f), d = phs * kPW + 1.0f;
                const float rp = (float) pw - d; const int ri = (int) std::floor (rp); const float fr = rp - (float) ri;
                const float a0 = pitchBuf[(size_t) (ri & 4095)], a1 = pitchBuf[(size_t) ((ri + 1) & 4095)];
                const float wv = std::sin (kPi * phs);
                sh += (a0 + (a1 - a0) * fr) * wv * wv;
            }
            pw = (pw + 1) & 4095;

            const float hh = sum * 0.25f; // Householder: I - 2/N * 11ᵀ
            for (int k = 0; k < 8; ++k)
            {
                const float inj = ((k & 1) ? dr : dl) * ((k & 2) ? -0.45f : 0.45f);
                const float x = (o[(size_t) k] - hh) * g[(size_t) k] + inj + sh * shA * ((k & 1) ? -1.0f : 1.0f);
                lines[(size_t) k][(size_t) wp] = std::tanh (x);
            }
            wp = (wp + 1) & mask;

            const float wl = (o[0] + o[2] + o[4] + o[6]) * 0.6f, wr = (o[1] + o[3] + o[5] + o[7]) * 0.6f;
            const float yl = wl - hpx[0] + 0.9985f * hpy[0]; hpx[0] = wl; hpy[0] = yl;
            const float yr = wr - hpx[1] + 0.9985f * hpy[1]; hpx[1] = wr; hpy[1] = yr;
            const float dg = duck ? duck[i] : 1.0f;
            outL[i] = xl * dryA + yl * wetA * dg;
            outR[i] = xr * dryA + yr * wetA * dg;
        }
    }

private:
public:
    struct AllPass
    {
        std::vector<float> b; int i = 0; float g = 0.7f;
        void init (int len) { b.assign ((size_t) len, 0.0f); i = 0; }
        float tick (float x) noexcept
        {
            const float d = b[(size_t) i], y = d - g * x;
            b[(size_t) i] = x + g * y;
            if (++i >= (int) b.size()) i = 0;
            return y;
        }
    };

private:
    static constexpr float kPW = 2800.0f;
    const std::array<float, 8> baseMs { 58.2f, 67.1f, 74.7f, 83.6f, 92.2f, 101.4f, 111.6f, 123.3f }; // ×1.35 of JS base
    const std::array<float, 8> rates { 0.11f, 0.13f, 0.17f, 0.19f, 0.23f, 0.29f, 0.31f, 0.37f };
    float sr = 48000.0f;
    std::array<std::vector<float>, 8> lines;
    int mask = 0, wp = 0, pw = 0;
    std::array<float, 8> lp {}, ph {};
    AllPass difL[4], difR[4];
    std::array<float, 4096> pitchBuf {};
    float pph = 0, sizeS = 1.2f, inG = 1.0f;
    float hpx[2] {}, hpy[2] {};
};
} // namespace nw
