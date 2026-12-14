// Verifies the spectral engine: pitchmap snaps to the scale, frequency shift moves partials,
// all FFT sizes work, switching sizes mid-stream stays finite.
#include "dsp/SpectralProcessor.h"
#include <cstdio>

static float peakFreq (const std::vector<float>& x, float sr)
{   // DFT peak search 100..2000 Hz with 0.5 Hz resolution on the last 16384 samples
    const size_t n = 16384, off = x.size() - n;
    float best = 0, bestF = 0;
    for (float f = 100; f < 2000; f += 0.5f)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < n; i += 2) { const double a = 2 * M_PI * f * (double) i / sr; re += x[off + i] * std::cos (a); im += x[off + i] * std::sin (a); }
        const float m = (float) std::hypot (re, im);
        if (m > best) { best = m; bestF = f; }
    }
    return bestF;
}

static std::vector<float> run (nw::SpectralParams p, float inHz, int secs, bool switchSizes, long& bad)
{
    const float sr = 48000; nw::SpectralProcessor sp; sp.prepare (sr);
    std::vector<float> out; const int block = 256; float ph = 0;
    std::vector<float> L (block), R (block), oL (block), oR (block);
    for (int b = 0; b < secs * (int) sr / block; ++b)
    {
        if (switchSizes && b % 150 == 0) p.fftIndex = (b / 150) % 4;
        for (int i = 0; i < block; ++i) { L[i] = R[i] = 0.4f * std::sin (ph); ph += 2 * (float) M_PI * inHz / sr; }
        sp.process (L.data(), R.data(), oL.data(), oR.data(), block, p);
        for (int i = 0; i < block; ++i) { if (! std::isfinite (oL[i]) || std::abs (oL[i]) > 4) ++bad; out.push_back (oL[i]); }
    }
    return out;
}

int main()
{
    long bad = 0; int fails = 0;
    nw::SpectralParams base; base.threshDb = -90; base.rangeDb = 0; base.motion = 0; base.tame = 0;

    for (int s = 0; s < 4; ++s)
    {
        auto p = base; p.fftIndex = s;
        const float f = peakFreq (run (p, 450, 2, false, bad), 48000);
        std::printf ("FFT %4d  passthrough 450 Hz -> %.1f Hz\n", nw::SpectralProcessor::Sizes[s], f);
        if (std::abs (f - 450) > 3) ++fails;
    }
    {   auto p = base; p.tuneAmt = 1; p.tuneKey = 0; p.tuneMask = 0x0fff;   // chromatic: 450 → A4 440
        const float f = peakFreq (run (p, 450, 2, false, bad), 48000);
        std::printf ("pitchmap chromatic   450 Hz -> %.1f Hz (expect 440)\n", f); if (std::abs (f - 440) > 3) ++fails; }
    {   auto p = base; p.tuneAmt = 1; p.tuneKey = 0; p.tuneMask = (1 << 0) | (1 << 4) | (1 << 7);   // C major triad: 450 → G4 392 or C5 523
        const float f = peakFreq (run (p, 420, 2, false, bad), 48000);
        std::printf ("pitchmap C-E-G       420 Hz -> %.1f Hz (expect 392)\n", f); if (std::abs (f - 392) > 3) ++fails; }
    {   auto p = base; p.shiftHz = 100;
        const float f = peakFreq (run (p, 450, 2, false, bad), 48000);
        std::printf ("freq shift +100 Hz   450 Hz -> %.1f Hz (expect 550)\n", f); if (std::abs (f - 550) > 4) ++fails; }
    {   auto p = base; p.warp = 1.2f;
        const float f = peakFreq (run (p, 450, 2, false, bad), 48000);
        const float e = 1000.0f * std::pow (0.45f, 1.2f);
        std::printf ("warp 1.2             450 Hz -> %.1f Hz (expect %.1f)\n", f, e); if (std::abs (f - e) > 4) ++fails; }
    {   auto p = base; p.vowelAmt = 1; p.vowel = 2.5f; p.formantSt = 5; p.blur = 0.7f; p.tuneAmt = 0.5f; p.motion = 0.8f; p.threshDb = -50;
        run (p, 330, 4, true, bad);
        std::printf ("everything on + FFT size switching every 0.8 s: done\n"); }
    std::printf ("bad samples: %ld | failures: %d\n", bad, fails);
    return (bad == 0 && fails == 0) ? 0 : 1;
}
