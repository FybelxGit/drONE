#pragma once
// Key detector: listens to a melody / chords and estimates
//   * the key (tonic + scale: major, minor and common modes)
//   * the tuning reference (A4 in Hz) and the deviation from 440 Hz in cents
// Audio thread: push() only copies samples into a lock-free ring.
// Analysis thread: analyse() pulls blocks, runs a 16k FFT, picks spectral peaks, builds a
// tuning-aware chroma vector and matches it against Krumhansl-Kessler key profiles.
#include "DspUtil.h"
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

static constexpr double kPi = 3.14159265358979323846;   // pi (M_PI is not standard C++)

namespace nw
{
class KeyDetector
{
public:
    static constexpr int N = 16384, Hop = 4096, Ring = 1 << 17;

    enum Scale { Major = 0, Minor, Dorian, Mixolydian, Lydian, Phrygian, HarmonicMinor, NumScales };
    static const char* scaleName (int s)
    {
        static const char* n[] { "Major", "Minor", "Dorian", "Mixolydian", "Lydian", "Phrygian", "Harmonic Minor" };
        return n[s];
    }

    KeyDetector() : fft (N), ring ((size_t) Ring), frame ((size_t) N), re ((size_t) N), im ((size_t) N), win ((size_t) N)
    {
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        reset();
    }

    void setSampleRate (double sr) { rate = sr; }

    // ---- audio thread ------------------------------------------------------------
    void push (const float* l, const float* r, int n) noexcept
    {
        if (! active.load (std::memory_order_relaxed)) return;
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) w] = r != nullptr ? 0.5f * (l[i] + r[i]) : l[i];
            w = (w + 1) & (Ring - 1);
        }
        writePos.store (w, std::memory_order_release);
    }

    /** instrument: the notes being played are known exactly, so they are counted directly
        (weight = how long and how loud they sound). Tuning is the instrument's own: 440 Hz. */
    void setMidiMode (bool m) { midiMode.store (m); }
    void addNoteTime (int midiNote, float weight) noexcept
    {
        if (! active.load (std::memory_order_relaxed)) return;
        auto& a = midiAcc[(size_t) (((midiNote % 12) + 12) % 12)];
        float cur = a.load (std::memory_order_relaxed);
        while (! a.compare_exchange_weak (cur, cur + weight, std::memory_order_relaxed)) {}
    }

    // ---- control -----------------------------------------------------------------
    void setActive (bool on)
    {
        if (on && ! active.load()) { readPos = writePos.load(); fill = 0; }
        active.store (on);
    }
    bool isActive() const { return active.load(); }
    void reset()
    {
        chroma.fill (0.0); tunC = tunS = 0.0; frames = 0;
        for (auto& a : midiAcc) a.store (0.0f);
        resultKey.store (-1); resultScale.store (0); resultRef.store (440.0f); resultCents.store (0.0f); confidence.store (0.0f);
        for (auto& c : chromaOut) c.store (0.0f);
        level.store (0.0f);
    }

    // ---- analysis thread: returns true when a new frame was analysed --------------
    bool analyse()
    {
        if (midiMode.load())
        {
            std::array<double, 12> acc {}; double sum = 0;
            for (int i = 0; i < 12; ++i) { acc[(size_t) i] = midiAcc[(size_t) i].exchange (0.0f); sum += acc[(size_t) i]; }
            if (sum <= 0) return false;
            for (int i = 0; i < 12; ++i) chroma[(size_t) i] = chroma[(size_t) i] * 0.996 + acc[(size_t) i];
            tunC = 1.0; tunS = 0.0;
            level.store (0.1f);
            frames.fetch_add (1);
            decide();
            return true;
        }
        const int w = writePos.load (std::memory_order_acquire);
        bool any = false;
        while (((w - readPos) & (Ring - 1)) >= Hop)
        {
            // shift the analysis frame by Hop and append new samples
            std::copy (frame.begin() + Hop, frame.end(), frame.begin());
            for (int i = 0; i < Hop; ++i) { frame[(size_t) (N - Hop + i)] = ring[(size_t) readPos]; readPos = (readPos + 1) & (Ring - 1); }
            fill = std::min (N, fill + Hop);
            if (fill >= N) { analyseFrame(); any = true; }
        }
        return any;
    }

    // ---- results (any thread) ----------------------------------------------------
    std::atomic<int> resultKey { -1 }, resultScale { 0 };
    std::atomic<float> resultRef { 440.0f }, resultCents { 0.0f }, confidence { 0.0f }, level { 0.0f };
    std::array<std::atomic<float>, 12> chromaOut {};
    std::atomic<int> frames { 0 };

private:
    void analyseFrame()
    {
        double e = 0;
        for (int i = 0; i < N; ++i) { re[(size_t) i] = frame[(size_t) i] * win[(size_t) i]; im[(size_t) i] = 0.0f; e += (double) frame[(size_t) i] * frame[(size_t) i]; }
        const float rms = (float) std::sqrt (e / N);
        level.store (rms);
        if (rms < 1.0e-4f) return;                      // silence: keep the last result
        fft.perform (re.data(), im.data());
        const int half = N / 2;
        std::vector<float>& mag = magBuf; mag.resize ((size_t) half);
        float mx = 0.0f;
        for (int k = 0; k < half; ++k) { mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]); mx = std::max (mx, mag[(size_t) k]); }
        if (mx <= 0.0f) return;
        const float binHz = (float) rate / (float) N;
        const int k0 = std::max (2, (int) (55.0f / binHz)), k1 = std::min (half - 2, (int) (4200.0f / binHz));
        const float thr = mx * 0.01f;                   // peaks within 40 dB of the loudest
        std::array<double, 12> frameChroma {}; frameChroma.fill (0.0);
        const double refNow = currentRef();
        peaks.clear();
        for (int k = k0; k < k1; ++k)
        {
            const float m = mag[(size_t) k];
            if (m < thr || m < mag[(size_t) k - 1] || m < mag[(size_t) k + 1]) continue;
            // parabolic interpolation on log magnitude for the exact frequency
            const float a = std::log (mag[(size_t) k - 1] + 1e-12f), b = std::log (m + 1e-12f), c = std::log (mag[(size_t) k + 1] + 1e-12f);
            const float d = 0.5f * (a - c) / (a - 2.0f * b + c + 1e-12f);
            const double f = (k + d) * binHz;
            if (f < 55.0 || f > 4200.0) continue;
            peaks.push_back ({ f, std::log1p (m / thr) });   // compressed weight, so one loud partial does not dominate
        }
        // harmonics of a lower note are not notes of their own: damp peaks that sit on 2f..8f of a stronger lower peak
        for (size_t i = 0; i < peaks.size(); ++i)
            for (size_t j = 0; j < i; ++j)
            {
                const double ratio = peaks[i].f / peaks[j].f, h = std::round (ratio);
                if (h >= 2 && h <= 8 && std::abs (ratio - h) < 0.012 * h && peaks[j].w > peaks[i].w * 0.5) { peaks[i].w *= 0.15; peaks[i].harmonic = true; break; }
            }
        for (auto& pk : peaks)
        {
            const double f = pk.f, w = pk.w;
            // tuning: deviation of the partial from the 440 Hz grid, as an angle on a circle (one semitone = 2 pi)
            const double midi440 = 69.0 + 12.0 * std::log2 (f / 440.0);
            const double dev = midi440 - std::round (midi440);
            // (harmonics 3, 5, 7 are not on the equal-tempered grid, so only fundamentals vote for the tuning)
            if (! pk.harmonic) { tunC += w * std::cos (2.0 * kPi * dev); tunS += w * std::sin (2.0 * kPi * dev); }
            // pitch class relative to the tuning found so far
            const double midi = 69.0 + 12.0 * std::log2 (f / refNow);
            const int pc = (((int) std::lround (midi)) % 12 + 12) % 12;
            frameChroma[(size_t) pc] += w;
        }
        double s = 0; for (double v : frameChroma) s += v;
        if (s <= 0) return;
        for (int i = 0; i < 12; ++i) chroma[(size_t) i] = chroma[(size_t) i] * 0.985 + frameChroma[(size_t) i] / s;   // ~20 s memory
        tunC *= 0.995; tunS *= 0.995;
        frames.fetch_add (1);
        decide();
    }

    double currentRef() const
    {
        if (std::abs (tunC) + std::abs (tunS) < 1e-9) return 440.0;
        const double cents = std::atan2 (tunS, tunC) / (2.0 * kPi) * 100.0;
        return 440.0 * std::pow (2.0, cents / 1200.0);
    }

    static double corr (const std::array<double, 12>& x, const double* prof, int tonic)
    {
        double mx = 0, mp = 0;
        for (int i = 0; i < 12; ++i) { mx += x[(size_t) i]; mp += prof[i]; }
        mx /= 12; mp /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = x[(size_t) ((i + tonic) % 12)] - mx, b = prof[i] - mp;
            sxy += a * b; sxx += a * a; syy += b * b;
        }
        return sxy / std::sqrt (sxx * syy + 1e-12);
    }

    void decide()
    {
        // Krumhansl-Kessler probe-tone profiles
        static const double maj[12] { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double min[12] { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double best = -2, second = -2; int bk = 0; bool bMinor = false;
        for (int t = 0; t < 12; ++t)
            for (int mode = 0; mode < 2; ++mode)
            {
                const double r = corr (chroma, mode == 0 ? maj : min, t);
                if (r > best) { second = best; best = r; bk = t; bMinor = mode == 1; }
                else if (r > second) second = r;
            }
        // the scale: which set of seven notes above that tonic explains the chroma best.
        // The plain major / minor wins unless a mode is clearly better (they differ by one or two notes).
        static const int masks[NumScales][7] { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,9,10 }, { 0,2,4,5,7,9,10 },
                                               { 0,2,4,6,7,9,11 }, { 0,1,3,5,7,8,10 }, { 0,2,3,5,7,8,11 } };
        double total = 0; for (double v : chroma) total += v;
        auto score = [this, bk, total] (int sc)
        {
            double in = 0;
            for (int d : masks[sc]) in += chroma[(size_t) ((bk + d) % 12)];
            return 2.0 * in - total;            // in - out
        };
        const int plain = bMinor ? Minor : Major;
        int scale = plain; double bestScore = score (plain);
        for (int sc = 0; sc < NumScales; ++sc)
        {
            const double v = score (sc);
            if (v > bestScore + 0.12 * total) { bestScore = v; scale = sc; }
        }
        const double ref = currentRef();
        resultKey.store (bk); resultScale.store (scale);
        resultRef.store ((float) ref); resultCents.store ((float) (1200.0 * std::log2 (ref / 440.0)));
        const double conf = std::clamp ((best - second) * 6.0 + (best - 0.5), 0.0, 1.0) * std::min (1.0, frames.load() / (midiMode.load() ? 60.0 : 20.0));
        confidence.store ((float) conf);
        double mxc = 1e-12; for (double v : chroma) mxc = std::max (mxc, v);
        for (int i = 0; i < 12; ++i) chromaOut[(size_t) i].store ((float) (chroma[(size_t) i] / mxc));
    }

    FFT fft;
    std::vector<float> ring, frame, re, im, win, magBuf;
    struct Peak { double f, w; bool harmonic = false; };
    std::vector<Peak> peaks;
    std::atomic<int> writePos { 0 };
    int readPos = 0, fill = 0;
    std::atomic<bool> active { false }, midiMode { false };
    std::array<std::atomic<float>, 12> midiAcc {};
    double rate = 48000.0;
    std::array<double, 12> chroma {};
    double tunC = 0, tunS = 0;
};
} // namespace nw
