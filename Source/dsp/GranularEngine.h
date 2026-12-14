#pragma once
// Stage 1+2+3a: Capture/Freeze ring buffer, time-stretch granular engine,
// per-grain harmonizer (chord voices + scale-locked pitch scatter).
#include "DspUtil.h"
#include <array>
#include <atomic>

namespace nw
{
struct GranularParams
{
    float capLen = 8.0f;       // s
    float dry = 0.0f;          // 0..1 direct signal
    float wet = 1.0f;          // 0..1 grain level
    float sizeMs = 280.0f;     // grain size
    float density = 30.0f;     // grains / s
    float stretch = 16.0f;     // 1..64 (read-head slowdown when frozen)
    float position = 0.5f;     // 0..1
    float posScatter = 0.2f;   // 0..1
    float pitchScatter = 0.3f; // semitones
    float spread = 0.8f;       // stereo
    float drift = 0.3f;        // slow LFO on position
    float harmony = 0.5f;      // probability of a harmony voice
    float transpose = 0.0f;    // semitones
    std::array<float, 8> voices { -12.f, 7.f, 12.f, 19.f, 0, 0, 0, 0 };
    int numVoices = 4;
    uint16_t scaleMask = 0b001010010101; // pentatonic (bits = semitones 0..11), 0 = free
    bool bypass = false;
    int maxGrains = 160;       // reduced in ECO quality
};

/** One spawned grain, for the UI (written by audio thread, read lock-free by editor). */
struct GrainEvt { float pos, semi, pan; };

class GranularEngine
{
public:
    static constexpr uint32_t kEvtSize = 512;
    static constexpr int kMaxGrains = 192;
    static constexpr int kWinSize   = 2048;

    void prepare (double sampleRate, float maxSeconds = 12.0f)
    {
        sr = (float) sampleRate;
        capacity = (int) (sr * maxSeconds);
        buffer.assign ((size_t) capacity, 0.0f);
        bufLen = capacity;
        writePos = filled = 0;
        for (int i = 0; i <= kWinSize; ++i)
        {
            const float s = std::sin (kPi * (float) i / (float) kWinSize);
            window[(size_t) i] = s * s;
        }
        numGrains = 0; nextGrain = 0.0f; head = 0.0f; lfo = 0.0f;
    }

    void setFrozen (bool f) noexcept { frozen = f; }
    bool isFrozen() const noexcept { return frozen; }
    int activeGrains() const noexcept { return numGrains; }

    /** Message thread: load an audio file as frozen source (call while audio is suspended
        or swap via a lock-free FIFO in production). */
    void loadSample (const float* mono, int len)
    {
        len = std::min (len, capacity);
        std::copy (mono, mono + len, buffer.begin());
        bufLen = filled = len; writePos = 0; frozen = true; loaded = true; numGrains = 0; head = 0;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n,
                  const GranularParams& p) noexcept
    {
        // capture
        if (! frozen)
        {
            for (int i = 0; i < n; ++i)
            {
                buffer[(size_t) writePos] = 0.5f * (inL[i] + inR[i]);
                if (++writePos >= bufLen) writePos = 0;
            }
            filled = std::min (filled + n, bufLen);
        }

        if (p.bypass)
        {
            for (int i = 0; i < n; ++i) { outL[i] = inL[i]; outR[i] = inR[i]; }
            return;
        }
        for (int i = 0; i < n; ++i) { outL[i] = inL[i] * p.dry; outR[i] = inR[i] * p.dry; }

        const int len = regionLen (p);
        if (len < (int) (sr * 0.08f)) return;
        const int start = loaded ? 0 : (writePos - len + bufLen) % bufLen;

        // scheduling (jittered interval → organic, non-periodic texture)
        const float mean = sr / std::max (0.5f, p.density);
        for (int i = 0; i < n; ++i)
            if ((nextGrain -= 1.0f) <= 0.0f)
            {
                spawn (i, len, start, p);
                nextGrain = mean * (0.5f + rng.next01());
            }

        // render
        const float* b = buffer.data();
        for (int g = numGrains - 1; g >= 0; --g)
        {
            Grain& gr = grains[(size_t) g];
            const float wk = (float) kWinSize / (float) gr.len;
            double pos = gr.pos; int age = gr.age;
            for (int i = gr.offset; i < n && age < gr.len; ++i, ++age)
            {
                int ip = (int) pos; const float fr = (float) (pos - ip);
                ip %= bufLen; const int ip2 = ip + 1 < bufLen ? ip + 1 : 0;
                const float s = b[ip] + (b[ip2] - b[ip]) * fr;
                const float v = s * window[(size_t) (age * wk)];
                outL[i] += v * gr.gL * p.wet; outR[i] += v * gr.gR * p.wet;
                pos += gr.rate;
            }
            gr.pos = pos; gr.age = age; gr.offset = 0;
            if (age >= gr.len) grains[(size_t) g] = grains[(size_t) --numGrains];
        }

        if (frozen) head = std::fmod (head + (float) n / std::max (1.0f, p.stretch), (float) len);
        lfo += kTwoPi * 0.043f * (float) n / sr;
        if (lfo > kTwoPi) lfo -= kTwoPi;
        const float hn = frozen ? std::fmod (head + p.position * (float) len + p.drift * std::sin (lfo) * 0.15f * (float) len + 4.0f * (float) len, (float) len) / (float) len
                                : std::clamp (p.position + p.drift * std::sin (lfo) * 0.15f, 0.0f, 1.0f);
        headNorm.store (hn, std::memory_order_relaxed);
    }

    /** Editor side: copies grain events written since readIndex (SPSC, lock-free). */
    int readEvents (uint32_t& readIndex, GrainEvt* dst, int maxN) const noexcept
    {
        const uint32_t w = evtWrite.load (std::memory_order_acquire);
        if (w - readIndex > kEvtSize) readIndex = w - kEvtSize;
        int n = 0;
        while (readIndex != w && n < maxN) dst[n++] = evts[(size_t) (readIndex++ % kEvtSize)];
        return n;
    }
    float getHead() const noexcept { return headNorm.load (std::memory_order_relaxed); }

private:
    struct Grain { double pos; float rate; int len, age, offset; float gL, gR; };

    int regionLen (const GranularParams& p) const noexcept
    {
        if (loaded) return bufLen;
        return std::min ({ filled, (int) (p.capLen * sr), bufLen });
    }

    float quantise (float st, uint16_t mask) const noexcept
    {
        if (mask == 0) return st;
        const int r = (int) std::lround (st);
        for (int d = 0; d < 7; ++d)
            for (int c : { r + d, r - d })
                if (mask & (1u << (((c % 12) + 12) % 12))) return (float) c;
        return (float) r;
    }

    void spawn (int offset, int len, int start, const GranularParams& p) noexcept
    {
        if (numGrains >= std::min (kMaxGrains, p.maxGrains)) return;
        int gl = std::max (64, (int) (p.sizeMs * 0.001f * sr));
        float semi = p.transpose;
        if (p.numVoices > 0 && rng.next01() < p.harmony)
            semi += p.voices[(size_t) std::min (p.numVoices - 1, (int) (rng.next01() * (float) p.numVoices))];
        semi += quantise (rng.bipolar() * p.pitchScatter, p.scaleMask);
        const float rate = semisToRatio (semi);
        float span = (float) gl * rate;
        if (span > (float) len - 4.0f) { gl = (int) (((float) len - 4.0f) / rate); span = (float) gl * rate; }
        if (gl < 64) return;
        const float maxStart = (float) len - span - 2.0f;

        float base = frozen ? head + p.position * (float) len : p.position * (float) len;
        base += p.drift * std::sin (lfo) * 0.15f * (float) len;
        base += rng.bipolar() * p.posScatter * 0.5f * (float) len;
        float rel = base - span * 0.5f;
        if (! frozen) rel = std::clamp (rel, 0.0f, maxStart);
        else
        {
            rel = std::fmod (std::fmod (rel, (float) len) + (float) len, (float) len);
            if (rel > maxStart) rel = maxStart * rng.next01();
        }

        const float pan = 0.5f + rng.bipolar() * 0.5f * p.spread;
        const float overlap = std::max (1.0f, p.density * p.sizeMs * 0.001f);
        const float amp = 0.9f / std::sqrt (overlap);
        const uint32_t w = evtWrite.load (std::memory_order_relaxed);
        evts[(size_t) (w % kEvtSize)] = { rel / (float) len, semi, pan };
        evtWrite.store (w + 1, std::memory_order_release);
        grains[(size_t) numGrains++] = { (double) start + rel, rate, gl, 0, offset,
                                         std::cos (pan * kPi * 0.5f) * amp, std::sin (pan * kPi * 0.5f) * amp };
    }

    float sr = 48000.0f;
    std::vector<float> buffer;
    int capacity = 0, bufLen = 0, writePos = 0, filled = 0;
    bool frozen = false, loaded = false;
    std::array<Grain, kMaxGrains> grains {};
    int numGrains = 0;
    float nextGrain = 0, head = 0, lfo = 0;
    std::array<float, kWinSize + 1> window {};
    Rng rng;
    std::array<GrainEvt, kEvtSize> evts {};
    std::atomic<uint32_t> evtWrite { 0 };
    std::atomic<float> headNorm { 0.0f };
};
} // namespace nw
