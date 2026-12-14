#pragma once
// Single source of truth for all drONE / drONE FX parameters (no JUCE dependency,
// so the offline preset/loudness tool uses exactly the same mapping as the plugins).
#include "../dsp/DroneEngine.h"
#include "../dsp/DroneSynth.h"
#include "../dsp/Arp.h"
#include "../dsp/Modulation.h"
#include <string>
#include <vector>

namespace drone
{
enum Target : int { kSynth = 1, kFx = 2, kBoth = 3 };

struct ParamDef
{
    const char* id;
    const char* name;      // shown in host automation lists
    float min, max, def;
    float centre;          // >0 → skewed range with this centre (log feel)
    float step;            // >0 → stepped
    const char* unit;
    std::vector<const char*> choices; // non-empty → choice parameter (value = index)
    bool isBool;
    int target;
};

inline const std::vector<const char*>& chordNames() { static std::vector<const char*> v { "Octaves", "Fifths", "Major", "Minor", "Sus", "Maj9" }; return v; }
inline const std::vector<const char*>& scaleNames() { static std::vector<const char*> v { "Free", "Chromatic", "Major", "Minor", "Pentatonic", "Dorian" }; return v; }
inline const std::vector<const char*>& shimNames()  { static std::vector<const char*> v { "Octave", "Fifth", "Twelfth" }; return v; }
inline const std::vector<const char*>& fftNames()   { static std::vector<const char*> v { "512", "1024", "2048", "4096" }; return v; }
inline const std::vector<const char*>& keyNames()   { static std::vector<const char*> v { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return v; }

#define DRONE_NAMES(fn, ...) inline const std::vector<const char*>& fn() { static std::vector<const char*> v { __VA_ARGS__ }; return v; }
DRONE_NAMES (voiceModeNames, "Poly", "Mono", "Legato")
DRONE_NAMES (arpModeNames, "Up", "Down", "Up/Down", "Random", "As Played")
DRONE_NAMES (arpRateNames, "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32")
DRONE_NAMES (chordModeNames, "Off", "Octave", "Fifth", "Major", "Minor", "Sus2", "Sus4", "Maj7", "Min7", "Add9", "Min9")
DRONE_NAMES (echoDivNames, "1/2", "1/4", "1/8D", "1/8", "1/8T", "1/16", "1/4D")
DRONE_NAMES (spaceTypeNames, "Hall", "Plate", "Room", "Cathedral")
DRONE_NAMES (duckSrcNames, "Input", "Sidechain")
DRONE_NAMES (qualityNames, "Eco", "HQ", "Ultra")
DRONE_NAMES (lfoShapeNames, "Sine", "Triangle", "Saw", "Square", "S&H", "Smooth")
DRONE_NAMES (lfoDivNames, "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16")
DRONE_NAMES (modSourceNames, "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Random", "Bloom", "Motion", "Dark", "Texture",
             "Mod Wheel", "Velocity", "Env Follow", "Sidechain")
#undef DRONE_NAMES
inline float echoDivBeats (int i) { static const float b[] { 2.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 1.5f }; return b[std::clamp (i, 0, 6)]; }

/** Pitchmap scales: name + semitones above the key. */
struct TuneScale { const char* name; std::vector<int> notes; };
inline const std::vector<TuneScale>& tuneScales()
{
    static const std::vector<TuneScale> s {
        { "Chromatic", { 0,1,2,3,4,5,6,7,8,9,10,11 } }, { "Major", { 0,2,4,5,7,9,11 } }, { "Minor", { 0,2,3,5,7,8,10 } },
        { "Harmonic Minor", { 0,2,3,5,7,8,11 } }, { "Melodic Minor", { 0,2,3,5,7,9,11 } }, { "Dorian", { 0,2,3,5,7,9,10 } },
        { "Phrygian", { 0,1,3,5,7,8,10 } }, { "Lydian", { 0,2,4,6,7,9,11 } }, { "Mixolydian", { 0,2,4,5,7,9,10 } },
        { "Penta Major", { 0,2,4,7,9 } }, { "Penta Minor", { 0,3,5,7,10 } }, { "Blues", { 0,3,5,6,7,10 } },
        { "Whole Tone", { 0,2,4,6,8,10 } }, { "Hirajoshi", { 0,2,3,7,8 } }, { "In Sen", { 0,1,5,7,10 } },
        { "Double Harmonic", { 0,1,4,5,7,8,11 } }, { "Fifths", { 0,7 } }, { "Octaves", { 0 } } };
    return s;
}
inline const std::vector<const char*>& tuneScaleNames()
{
    static std::vector<const char*> v = [] { std::vector<const char*> r; for (auto& t : tuneScales()) r.push_back (t.name); return r; }();
    return v;
}
inline uint16_t tuneMask (int idx)
{
    uint16_t m = 0; for (int n : tuneScales()[(size_t) std::clamp (idx, 0, (int) tuneScales().size() - 1)].notes) m |= (uint16_t) (1u << n);
    return m;
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = {
        // ---------------- Source synth (instrument only) ----------------
        { "waveA",    "Osc A Wave",     0, 3, 2, 0, 0, "", {}, false, kSynth },
        { "levelA",   "Osc A Level",    0, 1, 0.8f, 0, 0, "", {}, false, kSynth },
        { "octA",     "Osc A Octave",  -2, 2, 0, 0, 1, "", {}, false, kSynth },
        { "unisonA",  "Osc A Unison",   1, 7, 3, 0, 1, "", {}, false, kSynth },
        { "detuneA",  "Osc A Detune",   0, 50, 12, 0, 0, "ct", {}, false, kSynth },
        { "waveB",    "Osc B Wave",     0, 3, 1, 0, 0, "", {}, false, kSynth },
        { "levelB",   "Osc B Level",    0, 1, 0.4f, 0, 0, "", {}, false, kSynth },
        { "octB",     "Osc B Octave",  -2, 2, 0, 0, 1, "", {}, false, kSynth },
        { "semiB",    "Osc B Semi",   -12, 12, 7, 0, 1, "st", {}, false, kSynth },
        { "unisonB",  "Osc B Unison",   1, 7, 1, 0, 1, "", {}, false, kSynth },
        { "detuneB",  "Osc B Detune",   0, 50, 6, 0, 0, "ct", {}, false, kSynth },
        { "sub",      "Sub",            0, 1, 0.3f, 0, 0, "", {}, false, kSynth },
        { "noise",    "Noise",          0, 1, 0.05f, 0, 0, "", {}, false, kSynth },
        { "noiseColor","Noise Color",   0, 1, 0.5f, 0, 0, "", {}, false, kSynth },
        { "oscDrift", "Analog Drift",   0, 1, 0.3f, 0, 0, "", {}, false, kSynth },
        { "cutoff",   "Cutoff",        40, 18000, 2500, 1200, 0, "Hz", {}, false, kSynth },
        { "reso",     "Resonance",      0, 1, 0.2f, 0, 0, "", {}, false, kSynth },
        { "fEnv",     "Filter Env",    -1, 1, 0.2f, 0, 0, "", {}, false, kSynth },
        { "lfoRate",  "LFO Rate",    0.01f, 10, 0.15f, 0.4f, 0, "Hz", {}, false, kSynth },
        { "lfoDepth", "LFO Depth",      0, 1, 0.2f, 0, 0, "", {}, false, kSynth },
        { "attack",   "Attack",    0.001f, 10, 1.2f, 0.6f, 0, "s", {}, false, kSynth },
        { "decayEnv", "Decay",      0.01f, 10, 1.0f, 0.8f, 0, "s", {}, false, kSynth },
        { "sustain",  "Sustain",        0, 1, 0.9f, 0, 0, "", {}, false, kSynth },
        { "releaseEnv","Release",   0.01f, 15, 3.0f, 1.5f, 0, "s", {}, false, kSynth },
        { "ampCurve", "Amp Curve",     -1, 1, 0.4f, 0, 0, "", {}, false, kSynth },
        { "fAttack",  "Filter Attack", 0.001f, 10, 0.5f, 0.6f, 0, "s", {}, false, kSynth },
        { "fDecay",   "Filter Decay",  0.01f, 10, 1.5f, 0.8f, 0, "s", {}, false, kSynth },
        { "fSustain", "Filter Sustain",  0, 1, 0.4f, 0, 0, "", {}, false, kSynth },
        { "fRelease", "Filter Release",0.01f, 15, 3.0f, 1.5f, 0, "s", {}, false, kSynth },
        { "fCurve",   "Filter Curve",  -1, 1, 0.4f, 0, 0, "", {}, false, kSynth },
        { "velSens",  "Velocity",       0, 1, 0.5f, 0, 0, "", {}, false, kSynth },
        { "voiceMode","Voice Mode",     0, 2, 0, 0, 0, "", voiceModeNames(), false, kSynth },
        { "glide",    "Glide",          0, 2, 0, 0.25f, 0, "s", {}, false, kSynth },
        { "arpOn",    "Arp On",         0, 1, 0, 0, 0, "", {}, true, kSynth },
        { "arpMode",  "Arp Mode",       0, 4, 0, 0, 0, "", arpModeNames(), false, kSynth },
        { "arpRate",  "Arp Rate",       0, 7, 3, 0, 0, "", arpRateNames(), false, kSynth },
        { "arpOct",   "Arp Octaves",    1, 3, 1, 0, 1, "", {}, false, kSynth },
        { "arpGate",  "Arp Gate",       0, 1, 0.7f, 0, 0, "", {}, false, kSynth },
        { "arpLatch", "Arp Latch",      0, 1, 0, 0, 0, "", {}, true, kSynth },
        { "chordMode","Chord Mode",     0, 10, 0, 0, 0, "", chordModeNames(), false, kSynth },
        { "smpLevel", "Sample Level",   0, 1, 0, 0, 0, "", {}, false, kSynth },
        { "smpStart", "Sample Start",   0, 1, 0, 0, 0, "", {}, false, kSynth },
        { "smpLoop",  "Sample Loop",    0, 1, 1, 0, 0, "", {}, true, kSynth },
        { "smpRoot",  "Sample Root",   24, 96, 60, 0, 1, "", {}, false, kSynth },

        // ---------------- Texture chain (both) ----------------
        { "freeze",   "Freeze",         0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "capLen",   "Capture",        1, 12, 8, 0, 0, "s", {}, false, kFx },
        { "direct",   "Direct",         0, 1, 0, 0, 0, "", {}, false, kFx },
        { "gSize",    "Grain Size",    20, 1000, 280, 180, 0, "ms", {}, false, kBoth },
        { "density",  "Density",        1, 120, 30, 20, 0, "/s", {}, false, kBoth },
        { "stretch",  "Stretch",        1, 64, 16, 8, 0, "x", {}, false, kBoth },
        { "position", "Position",       0, 1, 0.5f, 0, 0, "", {}, false, kBoth },
        { "posScatter","Scatter",       0, 1, 0.2f, 0, 0, "", {}, false, kBoth },
        { "spread",   "Spread",         0, 1, 0.8f, 0, 0, "", {}, false, kBoth },
        { "drift",    "Drift",          0, 1, 0.3f, 0, 0, "", {}, false, kBoth },
        { "harmony",  "Harmony",        0, 1, 0.5f, 0, 0, "", {}, false, kBoth },
        { "transpose","Pitch",        -12, 12, 0, 0, 1, "st", {}, false, kBoth },
        { "pitchScatter","Pitch Jitter",0, 12, 0.3f, 3, 0, "st", {}, false, kBoth },
        { "chord",    "Chord",          0, 5, 1, 0, 0, "", chordNames(), false, kBoth },
        { "scale",    "Scale Lock",     0, 5, 4, 0, 0, "", scaleNames(), false, kBoth },
        { "formant",  "Formant",      -12, 12, 0, 0, 0, "st", {}, false, kBoth },
        { "fWidth",   "Formant Width",  0, 1, 0.5f, 0, 0, "", {}, false, kBoth },
        { "vowel",    "Vowel",          0, 4, 0, 0, 0, "", {}, false, kBoth },
        { "vowelAmt", "Vowel Amount",   0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tuneAmt",  "Pitchmap",       0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tuneKey",  "Pitchmap Key",   0, 11, 0, 0, 0, "", keyNames(), false, kBoth },
        { "tuneScale","Pitchmap Scale", 0, 17, 9, 0, 0, "", tuneScaleNames(), false, kBoth },
        { "tuneFormant","Keep Formants",0, 1, 1, 0, 0, "", {}, true, kBoth },
        { "tuneRef",  "Pitchmap A4",  415, 466, 440, 0, 0.1f, "Hz", {}, false, kBoth },
        { "shiftHz",  "Freq Shift",  -500, 500, 0, 0, 0, "Hz", {}, false, kBoth },
        { "warp",     "Warp",         0.5f, 2, 1, 1, 0, "x", {}, false, kBoth },
        { "fftSize",  "FFT Size",       0, 3, 2, 0, 0, "", fftNames(), false, kBoth },
        { "blur",     "Spectral Blur",  0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "thresh",   "Gate Threshold",-90, -10, -60, 0, 0, "dB", {}, false, kBoth },
        { "gRange",   "Gate Depth",     0, 60, 30, 0, 0, "dB", {}, false, kBoth },
        { "tilt",     "Gate Tilt",     -6, 6, 0, 0, 0, "dB", {}, false, kBoth },
        { "motion",   "Motion",         0, 1, 0.3f, 0, 0, "", {}, false, kBoth },
        { "tame",     "Tame",           0, 1, 0.5f, 0, 0, "", {}, false, kBoth },
        { "gRelease", "Gate Release",  20, 2000, 300, 250, 0, "ms", {}, false, kBoth },
        { "mix",      "Space Mix",      0, 1, 0.6f, 0, 0, "", {}, false, kBoth },
        { "decay",    "Space Decay",    1, 60, 12, 10, 0, "s", {}, false, kBoth },
        { "vSize",    "Space Size",   0.5f, 2, 1.2f, 0, 0, "x", {}, false, kBoth },
        { "damp",     "Damping",      800, 16000, 6000, 4000, 0, "Hz", {}, false, kBoth },
        { "shimmer",  "Shimmer",        0, 1, 0.25f, 0, 0, "", {}, false, kBoth },
        { "shimPitch","Shimmer Interval",0, 2, 0, 0, 0, "", shimNames(), false, kBoth },
        { "vMod",     "Space Mod",      0, 1, 0.4f, 0, 0, "", {}, false, kBoth },
        { "infinite", "Infinite",       0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "hpf",      "HPF",           20, 2000, 20, 200, 0, "Hz", {}, false, kBoth },
        { "lpf",      "LPF",          500, 20000, 20000, 4000, 0, "Hz", {}, false, kBoth },
        { "tapeWow",  "Tape Wow",       0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tapeFlutter","Tape Flutter", 0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tapeSat",  "Tape Saturation",0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tapeHiss", "Tape Hiss",      0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tapeCrackle","Vinyl Crackle",0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "tapeAge",  "Tape Age",       0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "bypTape",  "Tape Off",       0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "echoMix",  "Echo Mix",       0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "echoTime", "Echo Time",     10, 2000, 375, 300, 0, "ms", {}, false, kBoth },
        { "echoSync", "Echo Sync",      0, 1, 1, 0, 0, "", {}, true, kBoth },
        { "echoDiv",  "Echo Division",  0, 6, 3, 0, 0, "", echoDivNames(), false, kBoth },
        { "echoFb",   "Echo Feedback",  0, 0.95f, 0.45f, 0, 0, "", {}, false, kBoth },
        { "echoTone", "Echo Tone",      0, 1, 0.5f, 0, 0, "", {}, false, kBoth },
        { "echoWow",  "Echo Wow",       0, 1, 0.3f, 0, 0, "", {}, false, kBoth },
        { "spaceType","Space Type",     0, 3, 0, 0, 0, "", spaceTypeNames(), false, kBoth },
        { "duck",     "Ducking",        0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "duckSrc",  "Duck Source",    0, 1, 0, 0, 0, "", duckSrcNames(), false, kFx },
        { "specFreeze","Spectral Freeze",0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "quality",  "Quality",        0, 2, 1, 0, 0, "", qualityNames(), false, kBoth },
        { "lfo1Shape","LFO 1 Shape",    0, 5, 0, 0, 0, "", lfoShapeNames(), false, kBoth },
        { "lfo1Rate", "LFO 1 Rate",  0.01f, 20, 0.2f, 0.5f, 0, "Hz", {}, false, kBoth },
        { "lfo1Sync", "LFO 1 Sync",     0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "lfo1Div",  "LFO 1 Division", 0, 6, 2, 0, 0, "", lfoDivNames(), false, kBoth },
        { "lfo2Shape","LFO 2 Shape",    0, 5, 1, 0, 0, "", lfoShapeNames(), false, kBoth },
        { "lfo2Rate", "LFO 2 Rate",  0.01f, 20, 0.07f, 0.5f, 0, "Hz", {}, false, kBoth },
        { "lfo2Sync", "LFO 2 Sync",     0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "lfo2Div",  "LFO 2 Division", 0, 6, 1, 0, 0, "", lfoDivNames(), false, kBoth },
        { "lfo3Shape","LFO 3 Shape",    0, 5, 5, 0, 0, "", lfoShapeNames(), false, kBoth },
        { "lfo3Rate", "LFO 3 Rate",  0.01f, 20, 0.5f, 0.5f, 0, "Hz", {}, false, kBoth },
        { "lfo3Sync", "LFO 3 Sync",     0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "lfo3Div",  "LFO 3 Division", 0, 6, 4, 0, 0, "", lfoDivNames(), false, kBoth },
        { "lfo4Shape","LFO 4 Shape",    0, 5, 4, 0, 0, "", lfoShapeNames(), false, kBoth },
        { "lfo4Rate", "LFO 4 Rate",  0.01f, 20, 1.5f, 0.5f, 0, "Hz", {}, false, kBoth },
        { "lfo4Sync", "LFO 4 Sync",     0, 1, 1, 0, 0, "", {}, true, kBoth },
        { "lfo4Div",  "LFO 4 Division", 0, 6, 5, 0, 0, "", lfoDivNames(), false, kBoth },
        { "rndRate",  "Random Rate", 0.01f, 10, 0.3f, 0.3f, 0, "Hz", {}, false, kBoth },
        { "rndSmooth","Random Smooth",  0, 1, 0.7f, 0, 0, "", {}, false, kBoth },
        { "macro1",   "Macro Bloom",    0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "macro2",   "Macro Motion",   0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "macro3",   "Macro Dark",     0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "macro4",   "Macro Texture",  0, 1, 0, 0, 0, "", {}, false, kBoth },
        { "bypGrain", "Grain Off",      0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "bypSpec",  "Spectral Off",   0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "bypSpace", "Space Off",      0, 1, 0, 0, 0, "", {}, true, kBoth },
        { "one",      "drONE",          0, 1, 0.6f, 0, 0, "", {}, false, kBoth },
        { "out",      "Output",       -24, 12, 0, 0, 0, "dB", {}, false, kBoth },
    };
    return defs;
}

inline const ParamDef* findDef (const std::string& id)
{
    for (auto& d : paramDefs()) if (id == d.id) return &d;
    return nullptr;
}
inline int defIndex (const std::string& id)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i) if (id == d[i].id) return (int) i;
    return -1;
}

// ---- normalisation identical to juce::NormalisableRange (min, max, step) + setSkewForCentre ----
inline float skewOf (const ParamDef& d)
{
    if (d.centre <= 0.0f) return 1.0f;
    return std::log (0.5f) / std::log ((d.centre - d.min) / (d.max - d.min));
}
inline float toNorm (const ParamDef& d, float v)
{
    float p = std::clamp ((v - d.min) / (d.max - d.min), 0.0f, 1.0f);
    const float sk = skewOf (d);
    return std::abs (sk - 1.0f) < 1e-6f ? p : std::pow (p, sk);
}
inline float fromNorm (const ParamDef& d, float n)
{
    n = std::clamp (n, 0.0f, 1.0f);
    const float sk = skewOf (d);
    if (std::abs (sk - 1.0f) > 1e-6f && n > 0.0f) n = std::exp (std::log (n) / sk);
    float v = d.min + (d.max - d.min) * n;
    if (d.step > 0.0f) v = d.min + d.step * std::round ((v - d.min) / d.step);
    return v;
}

/** Continuous parameters that can be modulation targets (per plugin). */
inline std::vector<int> modTargets (bool isSynth)
{
    std::vector<int> t;
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i)
    {
        const auto& p = d[i];
        if ((p.target & (isSynth ? kSynth : kFx)) == 0 || p.isBool || ! p.choices.empty() || p.step > 0.0f) continue;
        const std::string id (p.id);
        if (id.rfind ("lfo", 0) == 0 || id.rfind ("rnd", 0) == 0 || id.rfind ("macro", 0) == 0) continue;
        t.push_back ((int) i);
    }
    return t;
}

constexpr int kModSlots = 16;
/** Factory macro routing: { slot source, target id, amount }. Macros at 0 = no change. */
struct DefaultRoute { int src; const char* target; float amt; };
inline const std::vector<DefaultRoute>& defaultRoutes()
{
    static const std::vector<DefaultRoute> r {
        { 6, "mix", 0.35f }, { 6, "decay", 0.45f }, { 6, "shimmer", 0.5f },          // Bloom
        { 7, "motion", 0.6f }, { 7, "drift", 0.5f }, { 7, "vMod", 0.5f },            // Motion
        { 8, "lpf", -0.55f }, { 8, "damp", -0.5f }, { 8, "tilt", -0.3f },             // Dark
        { 9, "gSize", -0.45f }, { 9, "posScatter", 0.5f }, { 9, "pitchScatter", 0.3f } // Texture
    };
    return r;
}

inline const float kShimSemis[] { 12.0f, 7.0f, 19.0f };
inline const std::vector<std::vector<float>>& chordVoices()
{
    static std::vector<std::vector<float>> v { { -12, 12, 24 }, { -12, 7, 12, 19 }, { 4, 7, 12, 16, 19 },
                                               { 3, 7, 12, 15, 19 }, { 5, 7, 12, 14, 19 }, { 4, 7, 11, 14, 19 } };
    return v;
}
inline uint16_t scaleMask (int idx)
{
    static const std::vector<std::vector<int>> s { {}, { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,2,4,5,7,9,11 },
                                                   { 0,2,3,5,7,8,10 }, { 0,2,4,7,9 }, { 0,2,3,5,7,9,10 } };
    uint16_t m = 0; for (int n : s[(size_t) std::clamp (idx, 0, 5)]) m |= (uint16_t) (1u << n);
    return m;
}

/** Fills engine parameter structs. get(id) returns the plain (denormalised) value. */
template <typename Getter>
void readParams (Getter&& get, bool isSynth, nw::DroneParams& d, nw::SynthParams* s, double bpm = 120.0)
{
    const int quality = (int) std::lround (get ("quality"));   // 0 eco, 1 HQ, 2 ultra
    auto& g = d.gran;
    g.capLen = isSynth ? 4.0f : get ("capLen");
    g.position = get ("position");
    g.sizeMs = get ("gSize"); g.density = get ("density"); g.stretch = get ("stretch");
    g.posScatter = get ("posScatter"); g.spread = get ("spread"); g.drift = get ("drift");
    g.harmony = get ("harmony"); g.transpose = get ("transpose"); g.pitchScatter = get ("pitchScatter");
    g.bypass = get ("bypGrain") > 0.5f;
    const auto& cv = chordVoices()[(size_t) std::clamp ((int) std::lround (get ("chord")), 0, 5)];
    g.numVoices = (int) cv.size();
    for (size_t i = 0; i < cv.size(); ++i) g.voices[i] = cv[i];
    g.scaleMask = scaleMask ((int) std::lround (get ("scale")));

    // ONE: in the instrument it blends raw synth (direct path) ↔ grain cloud inside the chain;
    // in the FX it is the global dry/wet, applied by the processor (latency-compensated).
    if (isSynth)
    {
        const float one = std::clamp (get ("one") + (s ? s->modWheel * 0.5f : 0.0f), 0.0f, 1.0f);
        g.dry = std::cos (one * nw::kPi * 0.5f);
        g.wet = std::sin (one * nw::kPi * 0.5f) * 1.25f;
    }
    else { g.dry = get ("direct"); g.wet = 1.0f; }

    auto& sp = d.spec;
    sp.formantSt = get ("formant"); sp.threshDb = get ("thresh"); sp.rangeDb = get ("gRange");
    sp.tiltDbOct = get ("tilt"); sp.motion = get ("motion"); sp.tame = get ("tame");
    sp.releaseMs = get ("gRelease"); sp.bypass = get ("bypSpec") > 0.5f;
    sp.formantWidth = get ("fWidth"); sp.vowel = get ("vowel"); sp.vowelAmt = get ("vowelAmt");
    sp.tuneAmt = get ("tuneAmt"); sp.tuneKey = (int) std::lround (get ("tuneKey"));
    sp.tuneMask = tuneMask ((int) std::lround (get ("tuneScale"))); sp.tuneFormant = get ("tuneFormant") > 0.5f;
    sp.tuneRef = get ("tuneRef");
    sp.shiftHz = get ("shiftHz"); sp.warp = get ("warp");
    sp.fftIndex = std::clamp ((int) std::lround (get ("fftSize")), 0, 3); sp.blur = get ("blur");
    if (quality == 0) sp.fftIndex = std::min (sp.fftIndex, 1);
    sp.freeze = get ("specFreeze") > 0.5f;
    g.maxGrains = quality == 0 ? 64 : 160;

    auto& e = d.echo;
    e.mix = get ("echoMix"); e.feedback = get ("echoFb"); e.tone = get ("echoTone"); e.wow = get ("echoWow");
    e.timeMs = get ("echoSync") > 0.5f ? echoDivBeats ((int) std::lround (get ("echoDiv"))) * 60000.0f / (float) std::max (20.0, bpm) : get ("echoTime");
    auto& t = d.tape;
    t.wow = get ("tapeWow"); t.flutter = get ("tapeFlutter"); t.sat = get ("tapeSat"); t.hiss = get ("tapeHiss");
    t.crackle = get ("tapeCrackle"); t.age = get ("tapeAge"); t.bypass = get ("bypTape") > 0.5f;
    t.oversampling = quality == 0 ? 1 : (quality == 1 ? 2 : 4);
    d.duck = get ("duck"); d.duckSrc = isSynth ? 0 : (int) std::lround (get ("duckSrc"));

    auto& v = d.verb;
    v.mix = get ("mix"); v.decayS = get ("decay"); v.size = get ("vSize"); v.dampHz = get ("damp");
    v.shimmer = get ("shimmer"); v.shimPitch = kShimSemis[std::clamp ((int) std::lround (get ("shimPitch")), 0, 2)];
    v.mod = get ("vMod"); v.infinite = get ("infinite") > 0.5f; v.bypass = get ("bypSpace") > 0.5f;
    v.type = (int) std::lround (get ("spaceType"));

    d.hpfHz = get ("hpf"); d.lpfHz = get ("lpf"); d.outGainDb = get ("out");

    if (isSynth && s)
    {
        s->waveA = get ("waveA"); s->levelA = get ("levelA"); s->octA = get ("octA");
        s->unisonA = get ("unisonA"); s->detuneA = get ("detuneA");
        s->waveB = get ("waveB"); s->levelB = get ("levelB"); s->octB = get ("octB"); s->semiB = get ("semiB");
        s->unisonB = get ("unisonB"); s->detuneB = get ("detuneB");
        s->sub = get ("sub"); s->noise = get ("noise"); s->noiseColor = get ("noiseColor"); s->oscDrift = get ("oscDrift");
        s->cutoff = get ("cutoff"); s->reso = get ("reso"); s->fEnv = get ("fEnv");
        s->lfoRate = get ("lfoRate"); s->lfoDepth = get ("lfoDepth");
        s->attack = get ("attack"); s->decay = get ("decayEnv"); s->sustain = get ("sustain");
        s->release = get ("releaseEnv"); s->velSens = get ("velSens"); s->ampCurve = get ("ampCurve");
        s->fAttack = get ("fAttack"); s->fDecay = get ("fDecay"); s->fSustain = get ("fSustain");
        s->fRelease = get ("fRelease"); s->fCurve = get ("fCurve");
        s->voiceMode = (int) std::lround (get ("voiceMode")); s->glide = get ("glide");
        s->smpLevel = get ("smpLevel"); s->smpStart = get ("smpStart"); s->smpLoop = get ("smpLoop") > 0.5f; s->smpRoot = get ("smpRoot");
        s->maxUnison = quality == 0 ? 3 : 7;
    }
}
} // namespace drone
