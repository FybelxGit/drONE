// Offline test of the key detector with synthetic melodies (harmonic tones, chords, detuned references).
#include "dsp/KeyDetector.h"
#include <cstdio>
#include <vector>
#include <cmath>
using namespace nw;

static void play (KeyDetector& kd, double ref, const std::vector<std::vector<int>>& seq, double noteSec)
{
    const double sr = 48000; std::vector<float> buf (512);
    double t = 0; size_t idx = 0; double nextNote = noteSec; unsigned rng = 1;
    for (int rep = 0; rep < 4; ++rep)
        for (auto& chord : seq)
        {
            const int n = (int) (noteSec * sr);
            for (int s = 0; s < n; s += 512)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const double tt = (s + i) / sr; float v = 0;
                    for (int m : chord)
                    {
                        const double f = ref * std::pow (2.0, (m - 69) / 12.0);
                        for (int h = 1; h <= 6; ++h) v += (float) (0.2 / h * std::sin (2 * M_PI * f * h * tt));
                    }
                    rng = rng * 1664525u + 1013904223u;
                    buf[(size_t) i] = v * (float) std::exp (-1.5 * tt) + ((rng >> 9) / 8388608.0f - 1.0f) * 0.002f;
                }
                kd.push (buf.data(), nullptr, 512);
                kd.analyse();
            }
        }
    (void) t; (void) idx; (void) nextNote;
}

static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static int fails = 0;
static void check (const char* label, double ref, const std::vector<std::vector<int>>& seq, int key, int scale)
{
    KeyDetector kd; kd.setSampleRate (48000); kd.setActive (true);
    play (kd, ref, seq, 0.5);
    const int k = kd.resultKey.load(), s = kd.resultScale.load();
    const bool ok = k == key && s == scale && std::abs (kd.resultRef.load() - ref) < 0.6;
    if (! ok) ++fails;
    for (int i = 0; i < 12; ++i) std::printf ("%s:%.2f ", names[i], kd.chromaOut[(size_t) i].load()); std::printf ("\n");
    std::printf ("%-28s -> %s %-15s A4 = %.2f Hz (%+.1f ct)  conf %.2f  %s\n", label, k >= 0 ? names[k] : "?", KeyDetector::scaleName (s),
                 kd.resultRef.load(), kd.resultCents.load(), kd.confidence.load(), ok ? "OK" : "FAIL");
}

int main()
{
    // C major melody + chords at 440
    check ("C major, 440 Hz", 440, { { 48, 60, 64, 67 }, { 72 }, { 74 }, { 76 }, { 53, 65, 69 }, { 77 }, { 76 }, { 74 }, { 55, 67, 71, 74 }, { 79 }, { 77 }, { 74 }, { 48, 64, 67, 72 }, { 72 } }, 0, KeyDetector::Major);
    // A minor at 432 Hz
    check ("A minor, 432 Hz", 432, { { 45, 57, 60, 64 }, { 69 }, { 71 }, { 72 }, { 50, 62, 65, 69 }, { 74 }, { 72 }, { 71 }, { 52, 64, 67, 71 }, { 76 }, { 74 }, { 72 }, { 45, 60, 64, 69 }, { 69 } }, 9, KeyDetector::Minor);
    // D dorian (B natural) at 443 Hz
    check ("D dorian, 443 Hz", 443, { { 38, 50, 57, 62 }, { 62 }, { 64 }, { 65 }, { 67 }, { 69 }, { 71 }, { 72 }, { 43, 55, 59, 62 }, { 71 }, { 69 }, { 65 }, { 38, 50, 57, 65 }, { 62 } }, 2, KeyDetector::Dorian);
    // G mixolydian (F natural) at 438
    check ("G mixolydian, 438 Hz", 438, { { 43, 55, 59, 62 }, { 67 }, { 69 }, { 71 }, { 72 }, { 74 }, { 77 }, { 74 }, { 41, 53, 57, 60 }, { 77 }, { 74 }, { 71 }, { 43, 55, 59, 62 }, { 67 } }, 7, KeyDetector::Mixolydian);
    // E minor at 440 (relative of G major: tonic must win)
    check ("E minor, 440 Hz", 440, { { 40, 52, 55, 59 }, { 64 }, { 66 }, { 67 }, { 45, 57, 60, 64 }, { 69 }, { 67 }, { 66 }, { 47, 59, 62, 66 }, { 71 }, { 69 }, { 67 }, { 40, 52, 59, 64 }, { 64 } }, 4, KeyDetector::Minor);
    std::printf (fails == 0 ? "ALL KEY TESTS PASSED\n" : "%d FAILED\n", fails);
    return fails;
}
