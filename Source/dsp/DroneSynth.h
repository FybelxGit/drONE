#pragma once
// drONE source synth: 8 voices, 2 morphing oscillators with unison, sub, noise,
// per-voice stereo SVF low-pass, ADSR, global LFO, analog-style pitch drift.
// Output feeds the shared texture chain (granular → spectral → space).
#include "Filters.h"
#include <array>
#include <atomic>
#include <string>

namespace nw
{
struct SynthParams
{
    float waveA = 2.0f, levelA = 0.8f, octA = 0, unisonA = 3, detuneA = 12.0f;
    float waveB = 1.0f, levelB = 0.4f, octB = 0, semiB = 7, unisonB = 1, detuneB = 6.0f;
    float sub = 0.3f, noise = 0.05f, noiseColor = 0.5f, oscDrift = 0.3f;
    float cutoff = 2500.0f, reso = 0.2f, fEnv = 0.2f, lfoRate = 0.15f, lfoDepth = 0.2f;
    float attack = 1.2f, decay = 1.0f, sustain = 0.9f, release = 3.0f, ampCurve = 0.4f, velSens = 0.5f;
    float fAttack = 0.5f, fDecay = 1.5f, fSustain = 0.4f, fRelease = 3.0f, fCurve = 0.4f;
    float pitchBend = 0.0f;   // semitones, set from MIDI
    float modWheel = 0.0f;    // 0..1, opens filter
    int voiceMode = 0;        // 0 poly, 1 mono, 2 legato
    float glide = 0.0f;       // seconds
    float smpLevel = 0.0f, smpStart = 0.0f, smpRoot = 60.0f; bool smpLoop = true;
    int maxUnison = 7;        // ECO quality limits unison
};

/** Imported sample for the sample oscillator (immutable once handed to the audio thread). */
struct SampleData
{
    std::vector<float> L, R;
    double rate = 48000.0;
    std::string name;
};

/** ADSR with a shared curve: every segment follows (1 - e^(-k t)) / (1 - e^(-k)), k = curve * 8.
    The same formula is used by the editor's envelope display, so what you see is what you hear. */
struct Envelope
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0, phase = 0, start = 0;

    static float shape (float t, float k) noexcept
    {
        if (std::abs (k) < 0.01f) return t;
        return (1.0f - std::exp (-k * t)) / (1.0f - std::exp (-k));
    }
    void trigger() noexcept { stage = Attack; phase = 0; start = level; }
    void release() noexcept { if (stage != Idle) { stage = Release; phase = 0; start = level; } }

    /** a/d/r: phase increment per sample (1 / samples), s: sustain level, k: curve */
    inline float tick (float a, float d, float s, float r, float k) noexcept
    {
        switch (stage)
        {
            case Attack:
                phase += a;
                if (phase >= 1.0f) { level = 1.0f; stage = Decay; phase = 0; }
                else level = start + (1.0f - start) * shape (phase, k);
                break;
            case Decay:
                phase += d;
                if (phase >= 1.0f) { level = s; stage = Sustain; }
                else level = 1.0f + (s - 1.0f) * shape (phase, k);
                break;
            case Sustain: level = s; break;
            case Release:
                phase += r;
                if (phase >= 1.0f) { level = 0.0f; stage = Idle; }
                else level = start * (1.0f - shape (phase, k));
                break;
            case Idle: level = 0.0f; break;
        }
        return level;
    }
};

class DroneSynth
{
public:
    static constexpr int kVoices = 8, kMaxUni = 7;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& v : voices) v = Voice {};
        lfoPhase = 0;
    }

    /** Voice mode and glide must be set before MIDI of a block is handled. */
    void setMode (int voiceMode, float glideSec) noexcept { mode = voiceMode; glide = glideSec; }
    void setSample (const SampleData* s) noexcept { sample.store (s, std::memory_order_release); }

    void noteOn (int note, float velocity) noexcept
    {
        if (mode != 0) { monoOn (note, velocity); return; }
        noteOnPoly (note, velocity);
    }

    void noteOnPoly (int note, float velocity) noexcept
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active && x.note == note) { v = &x; break; }   // retrigger
        if (! v) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (! v)
        {   // steal: quietest released voice, otherwise oldest
            float best = 1e9f;
            for (auto& x : voices) if (x.amp.stage == Envelope::Release && x.amp.level < best) { best = x.amp.level; v = &x; }
            if (! v) { uint64_t oldest = UINT64_MAX; for (auto& x : voices) if (x.age < oldest) { oldest = x.age; v = &x; } }
        }
        const bool wasActive = v->active;
        v->active = true; v->note = note; v->vel = velocity; v->age = ++ageCounter;
        v->sustained = false;
        if (! wasActive)
        {
            v->amp = Envelope {}; v->fenv = Envelope {}; v->fL.reset(); v->fR.reset();
            for (int o = 0; o < 2; ++o) for (int u = 0; u < kMaxUni; ++u) v->ph[o][u] = rng.next01();
            v->subPh = 0; v->driftT[0] = v->driftT[1] = 0; v->drift[0] = v->drift[1] = 0;
        }
        v->amp.trigger(); v->fenv.trigger();
        v->curNote = (glide > 0.001f && lastNote >= 0) ? (float) lastNote : (float) note;
        startSample (*v);
        lastNote = note;
    }

    void monoOn (int note, float velocity) noexcept
    {
        removeFromStack (note);
        if (stackSize < (int) stack.size()) stack[(size_t) stackSize++] = note;
        Voice& v = voices[0];
        const bool sounding = v.active && v.amp.stage != Envelope::Release;
        const bool legato = mode == 2 && sounding;
        if (! v.active) { v = Voice {}; for (int o = 0; o < 2; ++o) for (int u = 0; u < kMaxUni; ++u) v.ph[o][u] = rng.next01(); v.curNote = (float) note; }
        else if (glide < 0.001f) v.curNote = (float) note;
        v.active = true; v.note = note; v.vel = velocity; v.age = ++ageCounter; v.sustained = false;
        if (! legato) { v.amp.trigger(); v.fenv.trigger(); startSample (v); }
        lastNote = note;
    }

    void removeFromStack (int note) noexcept
    {
        int w = 0;
        for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
        stackSize = w;
    }

    template <typename V> void startSample (V& v) noexcept
    {
        if (auto* s = sample.load (std::memory_order_acquire)) v.smpPos = (double) smpStartCache * (double) s->L.size();
        else v.smpPos = 0.0;
    }

    void noteOff (int note) noexcept
    {
        if (mode != 0)
        {
            removeFromStack (note);
            Voice& v = voices[0];
            if (! v.active) return;
            if (stackSize > 0) { v.note = stack[(size_t) stackSize - 1]; if (glide < 0.001f) v.curNote = (float) v.note; return; }   // fall back to held note
            if (v.note == note || stackSize == 0)
            {
                if (sustainPedal) v.sustained = true; else { v.amp.release(); v.fenv.release(); }
            }
            return;
        }
        for (auto& v : voices)
            if (v.active && v.note == note && v.amp.stage != Envelope::Release)
            {
                if (sustainPedal) v.sustained = true;
                else { v.amp.release(); v.fenv.release(); }
            }
    }

    void setSustain (bool down) noexcept
    {
        sustainPedal = down;
        if (! down) for (auto& v : voices) if (v.active && v.sustained) { v.sustained = false; v.amp.release(); v.fenv.release(); }
    }

    void allNotesOff() noexcept { stackSize = 0; for (auto& v : voices) if (v.active) { v.amp.release(); v.fenv.release(); } }

    int activeVoices() const noexcept { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }

    /** Renders (adds) n samples. Call in sub-blocks between MIDI events. */
    void render (float* L, float* R, int n, const SynthParams& p) noexcept
    {
        auto inc = [this] (float sec) { return 1.0f / std::max (1.0f, sec * sr); };
        const float aI = inc (p.attack), dI = inc (p.decay), rI = inc (p.release), kA = p.ampCurve * 8.0f;
        const float faI = inc (p.fAttack), fdI = inc (p.fDecay), frI = inc (p.fRelease), kF = p.fCurve * 8.0f;
        const float nCoef = 1.0f - std::exp (-kTwoPi * (300.0f * std::pow (60.0f, p.noiseColor)) / sr);
        const int uA = std::clamp ((int) std::lround (p.unisonA), 1, std::min (kMaxUni, p.maxUnison));
        const int uB = std::clamp ((int) std::lround (p.unisonB), 1, std::min (kMaxUni, p.maxUnison));
        smpStartCache = p.smpStart;
        const SampleData* smp = p.smpLevel > 0.001f ? sample.load (std::memory_order_acquire) : nullptr;
        const float glideCoef = p.glide < 0.001f ? 1.0f : 1.0f - std::exp (-16.0f / (p.glide * sr));
        const float gA = p.levelA / std::sqrt ((float) uA), gB = p.levelB / std::sqrt ((float) uB);

        for (int vi = 0; vi < kVoices; ++vi)
        {
            Voice& v = voices[(size_t) vi];
            if (! v.active) continue;
            const float velAmp = 1.0f - p.velSens + p.velSens * v.vel;

            for (int start = 0; start < n; start += 16)
            {
                const int end = std::min (n, start + 16);
                // --- control rate (every 16 samples) ---
                for (int o = 0; o < 2; ++o)
                {
                    if ((v.driftT[o] -= 16) <= 0) { v.driftTarget[o] = rng.bipolar(); v.driftT[o] = (int) (sr * (0.4f + rng.next01())); }
                    v.drift[o] += (v.driftTarget[o] - v.drift[o]) * 0.004f;
                }
                v.curNote += ((float) v.note - v.curNote) * glideCoef;
                const float baseNote = v.curNote + p.pitchBend;
                const float smpInc = smp ? (float) (std::pow (2.0, (baseNote - p.smpRoot) / 12.0) * smp->rate / sr) : 0.0f;
                const float lfo = std::sin (lfoPhase + (float) vi * 0.37f);
                const float fc = p.cutoff * std::pow (2.0f, p.fEnv * v.fenv.level * 5.0f + lfo * p.lfoDepth * 2.0f + p.modWheel * 3.0f);
                v.fL.set (fc, p.reso, sr); v.fR.set (fc, p.reso, sr);

                float incA[kMaxUni], incB[kMaxUni], panA[kMaxUni], panB[kMaxUni];
                const float noteA = baseNote + p.octA * 12.0f + v.drift[0] * p.oscDrift * 0.15f;
                const float noteB = baseNote + p.octB * 12.0f + p.semiB + v.drift[1] * p.oscDrift * 0.15f;
                for (int u = 0; u < uA; ++u)
                {
                    const float d = uA == 1 ? 0.0f : (float) u / (float) (uA - 1) * 2.0f - 1.0f;
                    incA[u] = hz (noteA + d * p.detuneA * 0.01f) / sr; panA[u] = 0.5f + d * 0.4f;
                }
                for (int u = 0; u < uB; ++u)
                {
                    const float d = uB == 1 ? 0.0f : (float) u / (float) (uB - 1) * 2.0f - 1.0f;
                    incB[u] = hz (noteB + d * p.detuneB * 0.01f) / sr; panB[u] = 0.5f - d * 0.4f;
                }
                const float subInc = hz (noteA - 12.0f) / sr;

                for (int i = start; i < end; ++i)
                {
                    // envelopes
                    const float envA = v.amp.tick (aI, dI, p.sustain, rI, kA);
                    v.fenv.tick (faI, fdI, p.fSustain, frI, kF);
                    if (v.amp.stage == Envelope::Idle) { v.active = false; break; }

                    float l = 0, r = 0;
                    for (int u = 0; u < uA; ++u)
                    {
                        const float s = shape (v.ph[0][u], incA[u], p.waveA) * gA;
                        l += s * (1.0f - panA[u]); r += s * panA[u];
                        v.ph[0][u] += incA[u]; v.ph[0][u] -= std::floor (v.ph[0][u]);
                    }
                    for (int u = 0; u < uB; ++u)
                    {
                        const float s = shape (v.ph[1][u], incB[u], p.waveB) * gB;
                        l += s * (1.0f - panB[u]); r += s * panB[u];
                        v.ph[1][u] += incB[u]; v.ph[1][u] -= std::floor (v.ph[1][u]);
                    }
                    if (smp)
                    {   // sample oscillator: pitched playback with optional loop back to the start point
                        const int len = (int) smp->L.size();
                        if (len > 2 && v.smpPos < (double) (len - 1))
                        {
                            const int i0 = (int) v.smpPos; const float fr = (float) (v.smpPos - i0);
                            const float sl = smp->L[(size_t) i0] + (smp->L[(size_t) i0 + 1] - smp->L[(size_t) i0]) * fr;
                            const float sr2 = smp->R[(size_t) i0] + (smp->R[(size_t) i0 + 1] - smp->R[(size_t) i0]) * fr;
                            l += sl * p.smpLevel * 1.2f; r += sr2 * p.smpLevel * 1.2f;
                            v.smpPos += smpInc;
                            if (v.smpPos >= (double) (len - 1) && p.smpLoop)
                                v.smpPos = (double) p.smpStart * len + std::fmod (v.smpPos - (double) (len - 1), std::max (1.0, (double) (len - 1) * (1.0 - p.smpStart)));
                        }
                    }
                    const float sub = std::sin (kTwoPi * v.subPh) * p.sub * 0.7f;
                    v.subPh += subInc; v.subPh -= std::floor (v.subPh);
                    v.noise += (rng.bipolar() - v.noise) * nCoef;
                    const float nz = v.noise * p.noise * 0.8f;
                    l += sub + nz; r += sub + nz;

                    const float amp = envA * velAmp * 0.32f;
                    L[i] += v.fL.lp (l) * amp;
                    R[i] += v.fR.lp (r) * amp;
                }
                if (! v.active) break;
            }
        }
        lfoPhase += kTwoPi * p.lfoRate * (float) n / sr;
        if (lfoPhase > kTwoPi) lfoPhase -= kTwoPi;
    }

private:
    struct Voice
    {
        bool active = false, sustained = false;
        int note = 60; float vel = 1.0f; uint64_t age = 0;
        Envelope amp, fenv;
        float curNote = 60.0f; double smpPos = 0.0;
        float ph[2][kMaxUni] {}; float subPh = 0, noise = 0;
        float drift[2] {}, driftTarget[2] {}; int driftT[2] {};
        SVF fL, fR;
    };

    static float hz (float midi) noexcept { return 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f); }

    static inline float blep (float t, float dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    static inline float basic (int idx, float p, float dt) noexcept
    {
        switch (idx)
        {
            case 0:  return std::sin (kTwoPi * p);
            case 1:  return 1.0f - 4.0f * std::abs (p - 0.5f);
            case 2:  return 2.0f * p - 1.0f - blep (p, dt);
            default: { float q = p + 0.5f; q -= std::floor (q); return (p < 0.5f ? 1.0f : -1.0f) + blep (p, dt) - blep (q, dt); }
        }
    }
    /** wave 0..3 morphs sine → triangle → saw → square */
    static inline float shape (float p, float dt, float wave) noexcept
    {
        wave = std::clamp (wave, 0.0f, 3.0f);
        const int a = std::min (2, (int) wave); const float f = wave - (float) a;
        const float s0 = basic (a, p, dt);
        return f < 0.001f ? s0 : s0 + (basic (a + 1, p, dt) - s0) * f;
    }

    float sr = 48000.0f, lfoPhase = 0, glide = 0.0f, smpStartCache = 0.0f;
    int mode = 0, lastNote = -1, stackSize = 0;
    std::array<int, 16> stack {};
    std::atomic<const SampleData*> sample { nullptr };
    std::array<Voice, kVoices> voices {};
    uint64_t ageCounter = 0;
    bool sustainPedal = false;
    Rng rng;
};
} // namespace nw
