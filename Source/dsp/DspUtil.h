#pragma once
// Nebelwerk DSP core – shared helpers (no JUCE dependency, real-time safe)
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <array>

namespace nw
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

/** Fast, allocation-free PRNG (xorshift32). */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    float next01() noexcept
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (s >> 8) * (1.0f / 16777216.0f);
    }
    float bipolar() noexcept { return next01() * 2.0f - 1.0f; }
};

inline float semisToRatio (float st) noexcept { return std::pow (2.0f, st / 12.0f); }

/** Radix-2 complex FFT, in place. Inverse = fft(im, re) swap trick, scale 1/N. */
class FFT
{
public:
    explicit FFT (int n) : N (n), rev ((size_t) n), cs ((size_t) n / 2), sn ((size_t) n / 2)
    {
        int lev = 0; while ((1 << lev) < N) ++lev;
        for (int i = 0; i < N; ++i)
        {
            int r = 0;
            for (int b = 0; b < lev; ++b) r = (r << 1) | ((i >> b) & 1);
            rev[(size_t) i] = r;
        }
        for (int i = 0; i < N / 2; ++i)
        {
            cs[(size_t) i] = std::cos (kTwoPi * (float) i / (float) N);
            sn[(size_t) i] = std::sin (kTwoPi * (float) i / (float) N);
        }
    }

    void perform (float* re, float* im) const noexcept
    {
        for (int i = 0; i < N; ++i)
        {
            const int j = rev[(size_t) i];
            if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (int size = 2; size <= N; size <<= 1)
        {
            const int half = size >> 1, step = N / size;
            for (int i = 0; i < N; i += size)
                for (int j = 0, k = 0; j < half; ++j, k += step)
                {
                    const int a = i + j, l = a + half;
                    const float tr =  re[l] * cs[(size_t) k] + im[l] * sn[(size_t) k];
                    const float ti = -re[l] * sn[(size_t) k] + im[l] * cs[(size_t) k];
                    re[l] = re[a] - tr; im[l] = im[a] - ti;
                    re[a] += tr;        im[a] += ti;
                }
        }
    }
    int size() const noexcept { return N; }

private:
    int N;
    std::vector<int> rev;
    std::vector<float> cs, sn;
};
} // namespace nw
