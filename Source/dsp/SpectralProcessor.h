#pragma once
// drONE spectral engine (STFT, Hann/Hann, 75 % overlap, FFT size 512 … 4096)
//  1. Phase-vocoder frequency remapping: PITCHMAP (scale/key quantisation), FREQ SHIFT (Hz), WARP (inharmonic stretch)
//     optionally keeping the original formants
//  2. Formant section: shift, vowel filter (A-E-I-O-U morph), envelope width
//  3. Spectral gate with tilt + travelling motion, transient tamer
//  4. Spectral blur (temporal magnitude smoothing)
#include "DspUtil.h"
#include <atomic>
#include <memory>

namespace nw
{
struct SpectralParams
{
    int   fftIndex = 2;          // 0:512 1:1024 2:2048 3:4096
    // formant
    float formantSt = 0.0f;      // -12..12
    float formantWidth = 0.5f;   // 0..1 → envelope smoothing width
    float vowel = 0.0f;          // 0..4 (A E I O U)
    float vowelAmt = 0.0f;       // 0..1
    // pitch map / frequency
    float tuneAmt = 0.0f;        // 0..1
    int   tuneKey = 0;           // 0 = C
    uint16_t tuneMask = 0x0fff;  // bit n = semitone n above key
    float tuneRef = 440.0f;      // A4 of the pitch grid (Hz), e.g. taken from the key detector
    bool  tuneFormant = true;
    float shiftHz = 0.0f;        // -500..500
    float warp = 1.0f;           // 0.5..2
    // gate
    float threshDb = -60.0f, rangeDb = 30.0f, tiltDbOct = 0.0f, motion = 0.3f, tame = 0.5f, releaseMs = 300.0f;
    float blur = 0.0f;           // 0..1
    bool freeze = false;         // spectral freeze: hold the current magnitude spectrum
    bool bypass = false;
};

class SpectralProcessor
{
public:
    static constexpr int MaxN = 4096, MaxHalf = MaxN / 2 + 1, Sizes[4] { 512, 1024, 2048, 4096 };
    static constexpr int N = 2048, Half = N / 2 + 1;   // default size (kept for UI/back-compat)

    SpectralProcessor()
    {
        for (int i = 0; i < 4; ++i) ffts[i] = std::make_unique<FFT> (Sizes[i]);
    }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            inF[c].assign (MaxN, 0.0f); outF[c].assign (MaxN, 0.0f); acc[c].assign (2 * MaxN, 0.0f);
            re[c].assign (MaxN, 0.0f); im[c].assign (MaxN, 0.0f);
            lastPhase[c].assign (MaxHalf, 0.0f); sumPhase[c].assign (MaxHalf, 0.0f);
            blurMag[c].assign (MaxHalf, 0.0f); frozen[c].assign (MaxHalf, 0.0f);
        }
        win.assign (MaxN, 0.0f);
        gain.assign (MaxHalf, 1.0f); avg.assign (MaxHalf, 0.0f); lvl.assign (MaxHalf, -120.0f);
        mag.assign (MaxHalf, 0.0f); ph.assign (MaxHalf, 0.0f); env.assign (MaxHalf, 0.0f); env2.assign (MaxHalf, 0.0f);
        envW.assign (MaxHalf, 0.0f); pre.assign (MaxHalf + 1, 0.0); synMag.assign (MaxHalf, 0.0f); synFreq.assign (MaxHalf, 0.0f);
        vowelW.assign (MaxHalf, 1.0f);
        setSize (2);
    }

    int getLatencySamples() const noexcept { return n - h; }
    int getFftSize() const noexcept { return currentN.load(); }
    /** Gate gain per bin (first getFftSize()/2+1 entries valid). */
    const std::vector<float>& getGateCurve() const noexcept { return gain; }
    /** Output level per bin in dB (first getFftSize()/2+1 entries valid). */
    const std::vector<float>& getLevels() const noexcept { return lvl; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int count, const SpectralParams& p) noexcept
    {
        if (std::clamp (p.fftIndex, 0, 3) != sizeIndex) setSize (std::clamp (p.fftIndex, 0, 3));
        const int lat = n - h;
        for (int i = 0; i < count; ++i)
        {
            inF[0][(size_t) rover] = inL[i];
            inF[1][(size_t) rover] = inR[i];
            outL[i] = outF[0][(size_t) (rover - lat)];
            outR[i] = outF[1][(size_t) (rover - lat)];
            if (++rover >= n) { rover = lat; frame (p); }
        }
    }

private:
    void setSize (int idx)
    {
        sizeIndex = idx; n = Sizes[idx]; h = n / 4; half = n / 2 + 1;
        currentN.store (n);
        fft = ffts[idx].get();
        for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) n);
        for (int c = 0; c < 2; ++c)
        {
            std::fill (inF[c].begin(), inF[c].end(), 0.0f); std::fill (outF[c].begin(), outF[c].end(), 0.0f);
            std::fill (acc[c].begin(), acc[c].end(), 0.0f); std::fill (lastPhase[c].begin(), lastPhase[c].end(), 0.0f);
            std::fill (sumPhase[c].begin(), sumPhase[c].end(), 0.0f); std::fill (blurMag[c].begin(), blurMag[c].end(), 0.0f);
        }
        std::fill (gain.begin(), gain.end(), 1.0f); std::fill (avg.begin(), avg.end(), 0.0f);
        rover = n - h; pvWasActive = false; lastVowel = -1.0f; wasFrozen = false;
    }

    /** Smoothed magnitude envelope (moving average over ±w bins). */
    void envelope (const std::vector<float>& m, std::vector<float>& out, int w) noexcept
    {
        pre[0] = 0.0;
        for (int k = 0; k < half; ++k) pre[(size_t) k + 1] = pre[(size_t) k] + m[(size_t) k];
        for (int k = 0; k < half; ++k)
        {
            const int a = std::max (0, k - w), b = std::min (half, k + w + 1);
            out[(size_t) k] = (float) ((pre[(size_t) b] - pre[(size_t) a]) / (b - a));
        }
    }

    float mapFrequency (float f, const SpectralParams& p) const noexcept
    {
        if (f <= 0.0f) return f;
        if (std::abs (p.warp - 1.0f) > 0.002f) f = 1000.0f * std::pow (f / 1000.0f, p.warp);
        f += p.shiftHz;
        if (p.tuneAmt > 0.001f && f > 30.0f && p.tuneMask != 0)
        {
            const float midi = 69.0f + 12.0f * std::log2 (f / p.tuneRef);
            const int r = (int) std::lround (midi);
            int best = r; float bestD = 1e9f;
            for (int d = -6; d <= 6; ++d)
            {
                const int c = r + d;
                const int deg = (((c - p.tuneKey) % 12) + 12) % 12;
                if ((p.tuneMask >> deg) & 1)
                    if (std::abs ((float) c - midi) < bestD) { bestD = std::abs ((float) c - midi); best = c; }
            }
            const float fq = p.tuneRef * std::pow (2.0f, ((float) best - 69.0f) / 12.0f);
            f += (fq - f) * p.tuneAmt;
        }
        return f;
    }

    void buildVowel (const SpectralParams& p) noexcept
    {
        static const float F[5][3] { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
        static const float B[3] { 90, 110, 160 }, A[3] { 1.0f, 0.65f, 0.4f };
        const float v = std::clamp (p.vowel, 0.0f, 4.0f);
        const int a = std::min (3, (int) v); const float t = v - (float) a;
        float fr[3]; for (int i = 0; i < 3; ++i) fr[i] = F[a][i] + (F[a + 1][i] - F[a][i]) * t;
        float mx = 0.0f;
        for (int k = 0; k < half; ++k)
        {
            const float f = (float) k * sr / (float) n;
            float w = 0.08f;
            for (int i = 0; i < 3; ++i) { const float d = (f - fr[i]) / (B[i] * 2.5f); w += A[i] * std::exp (-d * d); }
            vowelW[(size_t) k] = w; mx = std::max (mx, w);
        }
        for (int k = 0; k < half; ++k) vowelW[(size_t) k] /= mx;
        lastVowel = v;
    }

    void frame (const SpectralParams& p) noexcept
    {
        const float binHz = sr / (float) n;
        const float osamp = (float) n / (float) h, expct = kTwoPi * (float) h / (float) n;
        for (int c = 0; c < 2; ++c)
        {
            float* r = re[c].data(); float* m = im[c].data();
            for (int k = 0; k < n; ++k) { r[k] = inF[c][(size_t) k] * win[(size_t) k]; m[k] = 0.0f; }
            fft->perform (r, m);
        }

        if (! p.bypass)
        {
            const bool pvActive = p.tuneAmt > 0.001f || std::abs (p.shiftHz) > 0.5f || std::abs (p.warp - 1.0f) > 0.002f;
            const int envWidth = std::max (2, (int) ((4.0f + 36.0f * p.formantWidth) * (float) n / 2048.0f));
            if (p.vowelAmt > 0.001f && std::abs (p.vowel - lastVowel) > 0.001f) buildVowel (p);

            for (int c = 0; c < 2; ++c)
            {
                float* r = re[c].data(); float* m = im[c].data();
                for (int k = 0; k < half; ++k) { mag[(size_t) k] = std::hypot (r[k], m[k]); ph[(size_t) k] = std::atan2 (m[k], r[k]); }

                if (pvActive)
                {
                    if (! pvWasActive) for (int k = 0; k < half; ++k) sumPhase[c][(size_t) k] = ph[(size_t) k];
                    std::fill (synMag.begin(), synMag.begin() + half, 0.0f);
                    for (int k = 0; k < half; ++k) synFreq[(size_t) k] = (float) k * binHz;
                    for (int k = 0; k < half; ++k)
                    {
                        float d = ph[(size_t) k] - lastPhase[c][(size_t) k] - (float) k * expct;
                        d -= kTwoPi * std::round (d / kTwoPi);
                        const float trueF = ((float) k + d * osamp / kTwoPi) * binHz;
                        const float f2 = mapFrequency (trueF, p);
                        const int idx = (int) std::lround (f2 / binHz);
                        if (idx > 0 && idx < half)
                        {
                            if (mag[(size_t) k] > synMag[(size_t) idx]) synFreq[(size_t) idx] = f2;
                            synMag[(size_t) idx] += mag[(size_t) k];
                        }
                    }
                    if (p.tuneFormant)
                    {   // keep the original spectral envelope (formants) after remapping
                        envelope (mag, env, envWidth);
                        envelope (synMag, env2, envWidth);
                        for (int k = 1; k < half; ++k)
                            synMag[(size_t) k] *= std::min (4.0f, env[(size_t) k] / (env2[(size_t) k] + 1e-7f));
                    }
                    for (int k = 0; k < half; ++k)
                    {
                        const float dev = (synFreq[(size_t) k] - (float) k * binHz) / binHz;
                        float& sp = sumPhase[c][(size_t) k];
                        sp += kTwoPi * dev / osamp + (float) k * expct;
                        sp -= kTwoPi * std::floor (sp / kTwoPi);
                        r[k] = synMag[(size_t) k] * std::cos (sp);
                        m[k] = synMag[(size_t) k] * std::sin (sp);
                    }
                }
                for (int k = 0; k < half; ++k) lastPhase[c][(size_t) k] = ph[(size_t) k];

                // formant shift
                if (std::abs (p.formantSt) > 0.05f)
                {
                    for (int k = 0; k < half; ++k) mag[(size_t) k] = std::hypot (r[k], m[k]);
                    envelope (mag, env, envWidth);
                    const float f = semisToRatio (p.formantSt);
                    for (int k = 1; k < half; ++k)
                    {
                        const float x = (float) k / f; const int i0 = (int) x;
                        const float ew = i0 + 1 < half ? env[(size_t) i0] + (env[(size_t) i0 + 1] - env[(size_t) i0]) * (x - (float) i0) : 0.0f;
                        const float g = std::min (4.0f, ew / (env[(size_t) k] + 1e-7f));
                        r[k] *= g; m[k] *= g;
                    }
                }
                // vowel filter
                if (p.vowelAmt > 0.001f)
                    for (int k = 1; k < half; ++k)
                    {
                        const float g = 1.0f - p.vowelAmt + p.vowelAmt * 2.2f * vowelW[(size_t) k];
                        r[k] *= g; m[k] *= g;
                    }
            }
            pvWasActive = pvActive;

            // spectral freeze: capture the magnitude spectrum once, then resynthesise it with
            // free-running, slightly randomised phases (an endless, smooth sustain)
            if (p.freeze)
            {
                for (int c = 0; c < 2; ++c)
                {
                    float* r = re[c].data(); float* m = im[c].data();
                    if (! wasFrozen) for (int k = 0; k < half; ++k) { frozen[c][(size_t) k] = std::hypot (r[k], m[k]); sumPhase[c][(size_t) k] = std::atan2 (m[k], r[k]); }
                    for (int k = 0; k < half; ++k)
                    {
                        float& sp = sumPhase[c][(size_t) k];
                        sp += (float) k * expct + (rng.next01() - 0.5f) * 0.6f;
                        sp -= kTwoPi * std::floor (sp / kTwoPi);
                        r[k] = frozen[c][(size_t) k] * std::cos (sp);
                        m[k] = frozen[c][(size_t) k] * std::sin (sp);
                    }
                }
                pvWasActive = false;
            }
            wasFrozen = p.freeze;

            // spectral gate + transient tamer + blur
            const float norm = 4.0f / (float) n, floorG = std::pow (10.0f, -p.rangeDb / 20.0f);
            const float a  = 1.0f - std::exp (-(float) h / (sr * 0.012f));
            const float rl = 1.0f - std::exp (-(float) h / (sr * std::max (0.02f, p.releaseMs * 0.001f)));
            const float ta = 1.0f - std::exp (-(float) h / (sr * 0.35f));
            const float bl = 1.0f - 0.96f * std::clamp (p.blur, 0.0f, 1.0f);
            mph += kTwoPi * 0.06f * (float) h / sr;
            if (mph > kTwoPi) mph -= kTwoPi;
            for (int k = 1; k < half; ++k)
            {
                const float m0 = std::hypot (re[0][(size_t) k], im[0][(size_t) k]);
                const float m1 = std::hypot (re[1][(size_t) k], im[1][(size_t) k]);
                const float mg = 0.5f * (m0 + m1) * norm;
                const float db = 20.0f * std::log10 (mg + 1e-9f);
                const float fr = std::max (20.0f, (float) k * binHz);
                const float thr = p.threshDb + p.tiltDbOct * std::log2 (fr / 1000.0f)
                                + p.motion * 14.0f * std::sin (kTwoPi * 0.9f * std::log2 (fr / 40.0f) - mph);
                float t = std::clamp ((db - (thr - 4.0f)) / 8.0f, 0.0f, 1.0f);
                t = t * t * (3.0f - 2.0f * t);
                const float target = floorG + (1.0f - floorG) * t;
                float& g = gain[(size_t) k];
                g += (target - g) * (target > g ? a : rl);
                float tg = 1.0f;
                float& av = avg[(size_t) k];
                if (av > 0.0f && mg > 2.0f * av) tg = std::pow (2.0f * av / mg, p.tame);
                av += (mg - av) * ta;
                float G = g * tg;
                lvl[(size_t) k] = db + 20.0f * std::log10 (G + 1e-9f);
                if (p.blur > 0.001f)
                    for (int c = 0; c < 2; ++c)
                    {
                        const float mc = (c == 0 ? m0 : m1) * G;
                        float& bm = blurMag[c][(size_t) k];
                        bm += (mc - bm) * bl;
                        const float s = bm / (mc + 1e-9f) * G;
                        re[c][(size_t) k] *= s; im[c][(size_t) k] *= s;
                    }
                else
                {
                    re[0][(size_t) k] *= G; im[0][(size_t) k] *= G; re[1][(size_t) k] *= G; im[1][(size_t) k] *= G;
                }
            }
            re[0][0] *= gain[1]; re[1][0] *= gain[1];
        }

        const float sc = 1.0f / ((float) n * 1.5f);
        for (int c = 0; c < 2; ++c)
        {
            float* r = re[c].data(); float* m = im[c].data();
            for (int k = 1; k < half - 1; ++k) { r[n - k] = r[k]; m[n - k] = -m[k]; }
            m[0] = 0.0f; m[half - 1] = 0.0f;
            fft->perform (m, r);
            auto& ac = acc[c];
            for (int k = 0; k < n; ++k) ac[(size_t) k] += win[(size_t) k] * r[k] * sc;
            for (int k = 0; k < h; ++k) outF[c][(size_t) k] = ac[(size_t) k];
            std::copy (ac.begin() + h, ac.begin() + 2 * n, ac.begin());
            std::fill (ac.begin() + 2 * n - h, ac.begin() + 2 * n, 0.0f);
            std::copy (inF[c].begin() + h, inF[c].begin() + n, inF[c].begin());
        }
    }

    std::unique_ptr<FFT> ffts[4];
    FFT* fft = nullptr;
    float sr = 48000.0f, mph = 0.0f, lastVowel = -1.0f;
    int sizeIndex = 2, n = 2048, h = 512, half = 1025, rover = 1536;
    bool pvWasActive = false, wasFrozen = false;
    Rng rng;
    std::atomic<int> currentN { 2048 };
    std::vector<float> win;
    std::vector<float> inF[2], outF[2], acc[2], re[2], im[2], lastPhase[2], sumPhase[2], blurMag[2], frozen[2];
    std::vector<float> gain, avg, lvl, mag, ph, env, env2, envW, synMag, synFreq, vowelW;
    std::vector<double> pre;
};
} // namespace nw
