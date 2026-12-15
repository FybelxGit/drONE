#pragma once
// Factory presets. Every preset starts from the parameter defaults, then applies its values.
// "out" values are loudness trims measured by tools/preset_tool (target ≈ -18 dBFS RMS).
#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace drone
{
struct PresetDef
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

/** Keeps each category together, in the order the categories first appear. */
inline std::vector<PresetDef> groupByCategory (std::vector<PresetDef> v)
{
    std::vector<const char*> order;
    for (auto& p : v)
        if (std::none_of (order.begin(), order.end(), [&] (const char* c) { return std::strcmp (c, p.category) == 0; })) order.push_back (p.category);
    auto rank = [&] (const PresetDef& p) { for (size_t i = 0; i < order.size(); ++i) if (std::strcmp (order[i], p.category) == 0) return i; return order.size(); };
    std::stable_sort (v.begin(), v.end(), [&] (const PresetDef& a, const PresetDef& b) { return rank (a) < rank (b); });
    return v;
}

inline std::vector<PresetDef> withExtra (std::vector<PresetDef> v, std::vector<PresetDef> extra)
{
    v.insert (v.end(), extra.begin(), extra.end());
    return v;
}
} // namespace drone

#include "FactoryPresetsExtra.h"   // ~830 generated variations (tools/gen_presets.py)

namespace drone
{
// chord: 0 Octaves 1 Fifths 2 Major 3 Minor 4 Sus 5 Maj9 | scale: 0 Free 1 Chrom 2 Maj 3 Min 4 Penta 5 Dorian
// shimPitch: 0 Octave 1 Fifth 2 Twelfth | wave: 0 sine 1 tri 2 saw 3 square (continuous morph)
inline const std::vector<PresetDef>& synthPresets()
{
    static const std::vector<PresetDef> p = groupByCategory (withExtra ({
        { "Init", "Init", { { "out", 0.5f }, { "one", 0.5f } } },

        // ---------------- PAD ----------------
        { "First Light", "Pad", { { "out", 3.0f }, { "waveA", 2 }, { "unisonA", 5 }, { "detuneA", 14 }, { "waveB", 1 }, { "octB", 1 }, { "semiB", 0 }, { "levelB", 0.35f },
            { "cutoff", 1800 }, { "reso", 0.15f }, { "attack", 1.5f }, { "releaseEnv", 4 }, { "gSize", 380 }, { "density", 26 }, { "harmony", 0.35f },
            { "chord", 1 }, { "scale", 4 }, { "mix", 0.55f }, { "decay", 9 }, { "shimmer", 0.2f }, { "one", 0.6f } } },
        { "Glass Choir", "Pad", { { "out", 2.5f }, { "waveA", 0.7f }, { "unisonA", 3 }, { "waveB", 0.3f }, { "semiB", 12 }, { "levelB", 0.3f }, { "cutoff", 5000 },
            { "formant", 4 }, { "harmony", 0.6f }, { "chord", 5 }, { "shimmer", 0.45f }, { "decay", 16 }, { "mix", 0.7f }, { "gSize", 320 }, { "one", 0.65f } } },
        { "Velvet Horizon", "Pad", { { "out", 0.5f }, { "waveA", 2 }, { "waveB", 2 }, { "semiB", 7 }, { "unisonA", 5 }, { "detuneA", 20 }, { "unisonB", 3 }, { "detuneB", 15 },
            { "cutoff", 1200 }, { "reso", 0.1f }, { "lfoDepth", 0.3f }, { "lfoRate", 0.08f }, { "mix", 0.65f }, { "decay", 14 }, { "shimmer", 0.15f }, { "one", 0.5f } } },
        { "Cathedral Halo", "Pad", { { "out", 3.0f }, { "waveA", 1.5f }, { "unisonA", 5 }, { "detuneA", 10 }, { "cutoff", 3000 }, { "attack", 2.5f }, { "releaseEnv", 7 },
            { "shimmer", 0.6f }, { "decay", 40 }, { "vSize", 1.9f }, { "mix", 0.85f }, { "harmony", 0.7f }, { "chord", 2 }, { "scale", 2 },
            { "gSize", 650 }, { "density", 32 }, { "stretch", 40 }, { "one", 0.7f } } },
        { "Warm Analog Dream", "Pad", { { "out", 0.5f }, { "waveA", 2 }, { "waveB", 2 }, { "semiB", 0 }, { "octB", -1 }, { "detuneA", 8 }, { "oscDrift", 0.6f },
            { "cutoff", 1500 }, { "reso", 0.25f }, { "fEnv", 0.3f }, { "one", 0.35f }, { "mix", 0.45f }, { "decay", 6 }, { "harmony", 0.2f } } },
        { "Silk Memory", "Pad", { { "out", 0.5f }, { "waveA", 1 }, { "unisonA", 7 }, { "detuneA", 9 }, { "waveB", 0 }, { "octB", 1 }, { "semiB", 0 }, { "cutoff", 2600 },
            { "attack", 2 }, { "releaseEnv", 6 }, { "harmony", 0.3f }, { "chord", 4 }, { "formant", 2 }, { "decay", 18 }, { "mix", 0.65f }, { "shimmer", 0.3f }, { "one", 0.55f } } },

        // ---------------- DRONE ----------------
        { "Monolith", "Drone", { { "out", 3.0f }, { "waveA", 2.5f }, { "octA", -1 }, { "sub", 0.6f }, { "cutoff", 600 }, { "reso", 0.35f }, { "lfoRate", 0.08f }, { "lfoDepth", 0.4f },
            { "stretch", 48 }, { "gSize", 800 }, { "density", 16 }, { "chord", 0 }, { "harmony", 0.5f }, { "formant", -5 }, { "damp", 2500 },
            { "decay", 25 }, { "mix", 0.7f }, { "attack", 3 }, { "releaseEnv", 8 }, { "one", 0.7f } } },
        { "Deep Field", "Drone", { { "out", -2.0f }, { "waveA", 0 }, { "waveB", 2 }, { "octB", -1 }, { "semiB", 0 }, { "levelB", 0.5f }, { "sub", 0.8f }, { "noise", 0.1f },
            { "noiseColor", 0.2f }, { "cutoff", 900 }, { "transpose", 0 }, { "chord", 0 }, { "formant", -7 }, { "damp", 1800 }, { "decay", 25 },
            { "mix", 0.75f }, { "shimmer", 0 }, { "gSize", 800 }, { "density", 18 }, { "stretch", 64 }, { "attack", 2.5f }, { "releaseEnv", 8 }, { "one", 0.65f } } },
        { "Iron Sky", "Drone", { { "out", -2.0f }, { "waveA", 3 }, { "unisonA", 3 }, { "detuneA", 18 }, { "cutoff", 2200 }, { "reso", 0.5f }, { "motion", 0.6f }, { "thresh", -55 },
            { "gRange", 40 }, { "tilt", 1.5f }, { "decay", 18 }, { "shimmer", 0.3f }, { "shimPitch", 1 }, { "attack", 2 }, { "releaseEnv", 6 }, { "one", 0.6f } } },
        { "Om", "Drone", { { "out", 2.5f }, { "waveA", 0.3f }, { "waveB", 1 }, { "octB", -1 }, { "semiB", 0 }, { "sub", 0.4f }, { "formant", -7 }, { "chord", 1 }, { "harmony", 0.8f },
            { "gSize", 900 }, { "density", 20 }, { "decay", 30 }, { "mix", 0.7f }, { "attack", 3 }, { "releaseEnv", 9 }, { "one", 0.7f } } },
        { "Infinite One", "Drone", { { "out", 1.0f }, { "waveA", 1.8f }, { "unisonA", 5 }, { "detuneA", 16 }, { "cutoff", 1600 }, { "stretch", 64 }, { "gSize", 1000 }, { "density", 12 },
            { "decay", 60 }, { "vSize", 2 }, { "shimmer", 0.4f }, { "mix", 0.8f }, { "harmony", 0.5f }, { "chord", 1 }, { "attack", 4 }, { "releaseEnv", 12 }, { "one", 0.8f } } },

        // ---------------- TEXTURE ----------------
        { "Grain Storm", "Texture", { { "out", 3.0f }, { "waveA", 2 }, { "gSize", 60 }, { "density", 100 }, { "pitchScatter", 7 }, { "scale", 4 }, { "posScatter", 0.6f },
            { "motion", 0.8f }, { "tame", 0.3f }, { "attack", 0.02f }, { "releaseEnv", 2 }, { "spread", 1 }, { "one", 0.75f } } },
        { "Dust Choir", "Texture", { { "out", 1.5f }, { "noise", 0.4f }, { "noiseColor", 0.7f }, { "waveA", 1 }, { "formant", 5 }, { "gSize", 120 }, { "density", 70 },
            { "pitchScatter", 3 }, { "harmony", 0.4f }, { "chord", 4 }, { "decay", 14 }, { "one", 0.7f } } },
        { "Tidal Shards", "Texture", { { "waveA", 3 }, { "cutoff", 4000 }, { "gSize", 90 }, { "density", 60 }, { "pitchScatter", 12 }, { "scale", 3 }, { "spread", 1 },
            { "shimmer", 0.4f }, { "decay", 12 }, { "attack", 0.05f }, { "one", 0.7f } } },
        { "Spectral Rain", "Texture", { { "out", 4.0f }, { "thresh", -50 }, { "gRange", 50 }, { "motion", 0.9f }, { "tilt", 2 }, { "noise", 0.25f }, { "gSize", 200 },
            { "density", 45 }, { "cutoff", 6000 }, { "waveA", 2.4f }, { "one", 0.65f } } },
        { "Broken Radio", "Texture", { { "out", 5.5f }, { "waveA", 3 }, { "noise", 0.35f }, { "noiseColor", 0.9f }, { "hpf", 300 }, { "lpf", 5000 }, { "gSize", 70 }, { "density", 50 },
            { "posScatter", 0.7f }, { "pitchScatter", 1.5f }, { "scale", 0 }, { "motion", 0.7f }, { "thresh", -48 }, { "gRange", 45 }, { "mix", 0.4f }, { "one", 0.6f } } },

        // ---------------- KEYS ----------------
        { "Frozen Bells", "Keys", { { "out", 7.0f }, { "waveA", 0 }, { "waveB", 0 }, { "octB", 2 }, { "semiB", 0 }, { "levelB", 0.4f }, { "attack", 0.005f }, { "decayEnv", 1.5f },
            { "sustain", 0.3f }, { "releaseEnv", 4 }, { "harmony", 0.5f }, { "chord", 0 }, { "shimmer", 0.5f }, { "shimPitch", 2 }, { "decay", 14 },
            { "gSize", 160 }, { "density", 40 }, { "unisonA", 1 }, { "sub", 0 }, { "noise", 0 }, { "one", 0.55f } } },
        { "Celesta Fog", "Keys", { { "out", 11.0f }, { "waveA", 0.8f }, { "unisonA", 2 }, { "attack", 0.01f }, { "decayEnv", 2 }, { "sustain", 0.2f }, { "releaseEnv", 5 },
            { "gSize", 300 }, { "mix", 0.7f }, { "decay", 20 }, { "sub", 0.1f }, { "noise", 0 }, { "one", 0.5f } } },
        { "Music Box Memory", "Keys", { { "out", 8.5f }, { "waveA", 1 }, { "octA", 1 }, { "unisonA", 2 }, { "levelA", 1 }, { "attack", 0.003f }, { "decayEnv", 1.2f }, { "sustain", 0.15f }, { "releaseEnv", 3 },
            { "pitchScatter", 0 }, { "harmony", 0.4f }, { "chord", 5 }, { "formant", 3 }, { "shimmer", 0.35f }, { "sub", 0 }, { "noise", 0 }, { "one", 0.5f } } },

        // ---------------- BASS ----------------
        { "Subterra", "Bass", { { "out", -0.5f }, { "octA", -1 }, { "waveA", 2 }, { "unisonA", 1 }, { "sub", 0.7f }, { "cutoff", 400 }, { "reso", 0.3f }, { "fEnv", 0.3f },
            { "attack", 0.05f }, { "releaseEnv", 1.5f }, { "one", 0.25f }, { "mix", 0.3f }, { "decay", 4 }, { "harmony", 0.2f }, { "chord", 0 }, { "shimmer", 0 } } },
        { "Low Orbit", "Bass", { { "out", 2.5f }, { "waveA", 1.5f }, { "octA", -1 }, { "unisonA", 2 }, { "cutoff", 700 }, { "lfoRate", 0.2f }, { "lfoDepth", 0.3f },
            { "one", 0.4f }, { "decay", 6 }, { "mix", 0.4f }, { "shimmer", 0 }, { "attack", 0.1f }, { "releaseEnv", 2 } } },

        // ---------------- ATMOS ----------------
        { "Northern Lights", "Atmos", { { "out", -0.5f }, { "waveA", 2 }, { "unisonA", 7 }, { "detuneA", 25 }, { "cutoff", 3500 }, { "shimmer", 0.6f }, { "motion", 0.5f },
            { "decay", 30 }, { "mix", 0.8f }, { "attack", 3 }, { "releaseEnv", 8 }, { "one", 0.7f } } },
        { "Ghost Signal", "Atmos", { { "out", 1.0f }, { "noise", 0.3f }, { "waveA", 0.5f }, { "formant", 6 }, { "thresh", -50 }, { "gRange", 45 }, { "motion", 0.7f },
            { "gSize", 250 }, { "chord", 3 }, { "harmony", 0.6f }, { "decay", 20 }, { "one", 0.7f } } },
        { "Ocean Memory", "Atmos", { { "out", 1.5f }, { "waveB", 2 }, { "semiB", 12 }, { "noise", 0.35f }, { "noiseColor", 0.3f }, { "lfoRate", 0.05f }, { "lfoDepth", 0.5f },
            { "decay", 22 }, { "damp", 3000 }, { "attack", 2.5f }, { "releaseEnv", 8 }, { "one", 0.6f } } },
        { "Solar Wind", "Atmos", { { "out", 3.5f }, { "waveA", 2.2f }, { "unisonA", 7 }, { "detuneA", 30 }, { "hpf", 200 }, { "shimmer", 0.5f }, { "decay", 25 },
            { "mix", 0.75f }, { "attack", 2 }, { "releaseEnv", 7 }, { "one", 0.65f } } },
        { "Tuned Haze", "Texture", { { "out", 4.5f }, { "waveA", 2.6f }, { "unisonA", 5 }, { "detuneA", 22 }, { "noise", 0.2f }, { "tuneAmt", 1 }, { "tuneKey", 9 }, { "tuneScale", 10 },
            { "gSize", 140 }, { "density", 60 }, { "pitchScatter", 5 }, { "posScatter", 0.5f }, { "decay", 16 }, { "shimmer", 0.3f }, { "one", 0.7f } } },
        { "Vowel Organ", "Keys", { { "out", 1.5f }, { "waveA", 2 }, { "waveB", 3 }, { "octB", -1 }, { "semiB", 0 }, { "vowel", 1.5f }, { "vowelAmt", 0.9f }, { "formant", 2 },
            { "attack", 0.02f }, { "decayEnv", 0.8f }, { "sustain", 0.7f }, { "releaseEnv", 2 }, { "ampCurve", 0.7f }, { "one", 0.4f }, { "decay", 8 } } },
        // ================= 1.2 library =================
        // ---------------- PAD ----------------
        { "Amber Fields", "Pad", { { "out", -4.3f }, { "waveA", 1.6f }, { "unisonA", 5 }, { "detuneA", 12 }, { "waveB", 1 }, { "octB", -1 }, { "semiB", 0 }, { "levelB", 0.4f }, { "cutoff", 2000 }, { "reso", 0.12f },
            { "attack", 1.8f }, { "releaseEnv", 5 }, { "tapeSat", 0.3f }, { "tapeWow", 0.15f }, { "decay", 10 }, { "mix", 0.55f }, { "harmony", 0.25f }, { "chord", 1 }, { "one", 0.5f } } },
        { "Soft Focus", "Pad", { { "out", 0.8f }, { "waveA", 0.6f }, { "unisonA", 4 }, { "detuneA", 8 }, { "waveB", 0 }, { "semiB", 12 }, { "levelB", 0.25f }, { "cutoff", 1600 }, { "attack", 2.2f },
            { "releaseEnv", 6 }, { "lpf", 7000 }, { "decay", 14 }, { "mix", 0.6f }, { "vSize", 1.6f }, { "shimmer", 0.15f }, { "one", 0.45f } } },
        { "Polar Glass", "Pad", { { "out", -1.8f }, { "waveA", 0.2f }, { "unisonA", 3 }, { "waveB", 0.5f }, { "octB", 1 }, { "semiB", 7 }, { "levelB", 0.35f }, { "cutoff", 7000 }, { "attack", 1.5f },
            { "releaseEnv", 6 }, { "shimmer", 0.55f }, { "shimPitch", 2 }, { "spaceType", 1 }, { "decay", 22 }, { "mix", 0.7f }, { "damp", 12000 }, { "one", 0.55f } } },
        { "Dusk Choir", "Pad", { { "out", 1.9f }, { "waveA", 2 }, { "unisonA", 5 }, { "detuneA", 14 }, { "vowel", 3 }, { "vowelAmt", 0.7f }, { "formant", -2 }, { "cutoff", 2200 }, { "attack", 2 },
            { "releaseEnv", 7 }, { "harmony", 0.5f }, { "chord", 3 }, { "scale", 3 }, { "decay", 18 }, { "mix", 0.65f }, { "one", 0.6f } } },
        { "Lydian Bloom", "Pad", { { "out", 1.1f }, { "waveA", 1.2f }, { "unisonA", 5 }, { "detuneA", 10 }, { "cutoff", 3200 }, { "attack", 1.2f }, { "releaseEnv", 5 }, { "tuneAmt", 0.8f }, { "tuneKey", 0 },
            { "tuneScale", 7 }, { "harmony", 0.55f }, { "chord", 5 }, { "shimmer", 0.35f }, { "decay", 16 }, { "mix", 0.65f }, { "macro1", 0.3f }, { "one", 0.55f } } },
        { "Heatwave", "Pad", { { "out", -4.9f }, { "waveA", 2.2f }, { "unisonA", 7 }, { "detuneA", 28 }, { "oscDrift", 0.8f }, { "cutoff", 2600 }, { "attack", 1 }, { "releaseEnv", 4 }, { "tapeWow", 0.45f },
            { "tapeFlutter", 0.2f }, { "tapeSat", 0.35f }, { "decay", 9 }, { "mix", 0.5f }, { "one", 0.4f } } },
        { "Paper Lanterns", "Pad", { { "out", 0.4f }, { "waveA", 1 }, { "unisonA", 3 }, { "waveB", 0 }, { "octB", 1 }, { "levelB", 0.3f }, { "cutoff", 2800 }, { "attack", 0.8f }, { "releaseEnv", 4 },
            { "echoMix", 0.25f }, { "echoDiv", 2 }, { "echoFb", 0.5f }, { "decay", 12 }, { "mix", 0.55f }, { "harmony", 0.3f }, { "chord", 4 }, { "one", 0.45f } } },
        { "Slow Tide Pad", "Pad", { { "out", -0.2f }, { "waveA", 1.8f }, { "unisonA", 5 }, { "detuneA", 15 }, { "cutoff", 1400 }, { "reso", 0.2f }, { "lfoRate", 0.04f }, { "lfoDepth", 0.55f },
            { "attack", 3 }, { "releaseEnv", 8 }, { "decay", 20 }, { "mix", 0.7f }, { "vMod", 0.8f }, { "one", 0.55f } } },

        // ---------------- DRONE ----------------
        { "Basalt", "Drone", { { "out", -9.7f }, { "waveA", 2.8f }, { "octA", -1 }, { "sub", 0.7f }, { "cutoff", 450 }, { "reso", 0.4f }, { "tapeSat", 0.5f }, { "stretch", 56 }, { "gSize", 900 },
            { "density", 14 }, { "damp", 1500 }, { "decay", 30 }, { "mix", 0.6f }, { "attack", 3 }, { "releaseEnv", 9 }, { "one", 0.7f } } },
        { "Hollow Earth", "Drone", { { "out", 4.3f }, { "waveA", 0.4f }, { "octA", -2 }, { "waveB", 1.5f }, { "octB", -1 }, { "levelB", 0.5f }, { "noise", 0.15f }, { "noiseColor", 0.15f }, { "cutoff", 700 },
            { "formant", -9 }, { "spaceType", 3 }, { "decay", 45 }, { "vSize", 2 }, { "mix", 0.75f }, { "attack", 4 }, { "releaseEnv", 10 }, { "one", 0.75f } } },
        { "Tanpura Field", "Drone", { { "out", 1.2f }, { "waveA", 2 }, { "unisonA", 2 }, { "detuneA", 4 }, { "waveB", 2 }, { "semiB", 7 }, { "octB", -1 }, { "levelB", 0.6f }, { "cutoff", 3500 },
            { "reso", 0.3f }, { "lfoRate", 0.25f }, { "lfoDepth", 0.25f }, { "chord", 1 }, { "harmony", 0.6f }, { "decay", 16 }, { "mix", 0.55f }, { "attack", 1.5f }, { "releaseEnv", 8 }, { "one", 0.55f } } },
        { "Cold Engine", "Drone", { { "out", -1.6f }, { "waveA", 3 }, { "octA", -1 }, { "unisonA", 3 }, { "detuneA", 6 }, { "cutoff", 900 }, { "reso", 0.55f }, { "thresh", -52 }, { "gRange", 45 },
            { "motion", 0.5f }, { "shiftHz", -12 }, { "decay", 20 }, { "mix", 0.6f }, { "attack", 2 }, { "releaseEnv", 7 }, { "one", 0.6f } } },
        { "Fifth Pillar", "Drone", { { "out", -0.1f }, { "waveA", 1.5f }, { "octA", -1 }, { "waveB", 1.5f }, { "semiB", 7 }, { "levelB", 0.7f }, { "sub", 0.5f }, { "cutoff", 1200 }, { "chord", 1 },
            { "harmony", 0.7f }, { "stretch", 40 }, { "gSize", 700 }, { "decay", 28 }, { "mix", 0.7f }, { "attack", 3 }, { "releaseEnv", 9 }, { "one", 0.7f } } },
        { "Sunken Bell", "Drone", { { "out", -1.9f }, { "waveA", 0 }, { "waveB", 0 }, { "octB", 1 }, { "semiB", 3 }, { "levelB", 0.5f }, { "shiftHz", 7 }, { "cutoff", 4000 }, { "damp", 2500 },
            { "shimmer", 0.3f }, { "decay", 40 }, { "mix", 0.75f }, { "attack", 2 }, { "releaseEnv", 10 }, { "one", 0.65f } } },
        { "Long Shadow", "Drone", { { "out", 2.9f }, { "waveA", 2.4f }, { "unisonA", 5 }, { "detuneA", 18 }, { "octA", -1 }, { "cutoff", 800 }, { "macro3", 0.6f }, { "stretch", 64 }, { "gSize", 1000 },
            { "density", 10 }, { "decay", 50 }, { "mix", 0.8f }, { "attack", 5 }, { "releaseEnv", 12 }, { "one", 0.8f } } },
        { "Helium Drone", "Drone", { { "out", -1.0f }, { "waveA", 1 }, { "octA", 1 }, { "unisonA", 5 }, { "detuneA", 9 }, { "formant", 8 }, { "cutoff", 6000 }, { "shimmer", 0.5f }, { "shimPitch", 0 },
            { "harmony", 0.4f }, { "chord", 0 }, { "decay", 25 }, { "mix", 0.7f }, { "attack", 2 }, { "releaseEnv", 8 }, { "one", 0.65f } } },

        // ---------------- TEXTURE ----------------
        { "Static Garden", "Texture", { { "out", 4.8f }, { "noise", 0.5f }, { "noiseColor", 0.8f }, { "waveA", 0.5f }, { "gSize", 40 }, { "density", 110 }, { "posScatter", 0.9f }, { "pitchScatter", 6 },
            { "scale", 4 }, { "tapeCrackle", 0.3f }, { "decay", 10 }, { "attack", 0.5f }, { "one", 0.75f } } },
        { "Mica Flakes", "Texture", { { "out", 0.5f }, { "waveA", 0 }, { "octA", 1 }, { "gSize", 35 }, { "density", 80 }, { "pitchScatter", 12 }, { "scale", 2 }, { "shimmer", 0.5f }, { "spaceType", 1 },
            { "decay", 15 }, { "attack", 0.3f }, { "one", 0.8f } } },
        { "Insect Choir", "Texture", { { "out", -0.7f }, { "waveA", 3 }, { "octA", 1 }, { "formant", 9 }, { "gSize", 25 }, { "density", 120 }, { "pitchScatter", 2 }, { "motion", 0.9f }, { "tilt", 4 },
            { "lfoRate", 6 }, { "lfoDepth", 0.3f }, { "decay", 8 }, { "one", 0.7f } } },
        { "Rust Particles", "Texture", { { "out", -8.3f }, { "waveA", 2.8f }, { "noise", 0.3f }, { "tapeSat", 0.7f }, { "tapeAge", 0.6f }, { "gSize", 80 }, { "density", 55 }, { "posScatter", 0.8f },
            { "pitchScatter", 1 }, { "hpf", 150 }, { "decay", 10 }, { "one", 0.65f } } },
        { "Swarm", "Texture", { { "out", 4.3f }, { "waveA", 2 }, { "unisonA", 7 }, { "detuneA", 45 }, { "gSize", 50 }, { "density", 120 }, { "pitchScatter", 0.8f }, { "spread", 1 }, { "motion", 0.8f },
            { "decay", 12 }, { "one", 0.8f } } },
        { "Paper Rain", "Texture", { { "out", 4.7f }, { "noise", 0.6f }, { "noiseColor", 0.6f }, { "waveA", 0 }, { "levelA", 0.3f }, { "gSize", 30 }, { "density", 90 }, { "posScatter", 1 }, { "thresh", -45 },
            { "gRange", 50 }, { "tame", 0.8f }, { "decay", 6 }, { "spaceType", 2 }, { "one", 0.7f } } },
        { "Glitter Fog", "Texture", { { "out", 1.0f }, { "waveA", 0.8f }, { "unisonA", 5 }, { "detuneA", 20 }, { "gSize", 70 }, { "density", 70 }, { "pitchScatter", 12 }, { "scale", 4 }, { "shimmer", 0.6f },
            { "shimPitch", 2 }, { "decay", 25 }, { "mix", 0.75f }, { "attack", 1.5f }, { "releaseEnv", 6 }, { "one", 0.75f } } },

        // ---------------- KEYS ----------------
        { "Felt Piano Haze", "Keys", { { "out", 6.8f }, { "waveA", 0.9f }, { "waveB", 0 }, { "octB", 1 }, { "levelB", 0.2f }, { "cutoff", 1800 }, { "fEnv", 0.4f }, { "attack", 0.004f }, { "decayEnv", 2.5f },
            { "sustain", 0.1f }, { "releaseEnv", 2.5f }, { "tapeWow", 0.15f }, { "tapeHiss", 0.15f }, { "decay", 8 }, { "mix", 0.45f }, { "one", 0.3f } } },
        { "Glass Harp", "Keys", { { "out", 1.5f }, { "waveA", 0 }, { "waveB", 0.4f }, { "octB", 1 }, { "semiB", 7 }, { "levelB", 0.3f }, { "attack", 0.2f }, { "decayEnv", 3 }, { "sustain", 0.5f },
            { "releaseEnv", 5 }, { "shimmer", 0.45f }, { "decay", 18 }, { "mix", 0.6f }, { "one", 0.45f } } },
        { "Tine Dream", "Keys", { { "out", 1.5f }, { "waveA", 0.2f }, { "waveB", 0 }, { "octB", 2 }, { "levelB", 0.15f }, { "attack", 0.003f }, { "decayEnv", 2 }, { "sustain", 0.25f }, { "releaseEnv", 3 },
            { "tapeSat", 0.25f }, { "echoMix", 0.2f }, { "echoDiv", 2 }, { "decay", 7 }, { "mix", 0.4f }, { "lfo1Rate", 4 }, { "one", 0.3f } } },
        { "Toy Glockenspiel", "Keys", { { "out", 9.7f }, { "waveA", 0 }, { "octA", 2 }, { "waveB", 1 }, { "octB", 2 }, { "semiB", 0 }, { "levelB", 0.3f }, { "attack", 0.001f }, { "decayEnv", 0.8f },
            { "sustain", 0 }, { "releaseEnv", 1.5f }, { "shiftHz", 3 }, { "decay", 6 }, { "mix", 0.4f }, { "one", 0.35f } } },
        { "Kalimba Cloud", "Keys", { { "out", 12.0f }, { "waveA", 0.5f }, { "octA", 1 }, { "attack", 0.002f }, { "decayEnv", 0.9f }, { "sustain", 0.05f }, { "releaseEnv", 2 }, { "formant", 3 },
            { "gSize", 140 }, { "density", 45 }, { "pitchScatter", 0 }, { "harmony", 0.3f }, { "chord", 1 }, { "decay", 12 }, { "one", 0.6f } } },
        { "Bowed Vibes", "Keys", { { "out", 1.2f }, { "waveA", 0.1f }, { "waveB", 1 }, { "octB", 1 }, { "levelB", 0.3f }, { "attack", 0.6f }, { "decayEnv", 3 }, { "sustain", 0.6f }, { "releaseEnv", 4 },
            { "lfoRate", 5 }, { "lfoDepth", 0.15f }, { "spaceType", 3 }, { "decay", 20 }, { "mix", 0.6f }, { "one", 0.45f } } },

        // ---------------- BASS ----------------
        { "Tectonic", "Bass", { { "out", -10.4f }, { "octA", -1 }, { "waveA", 2.5f }, { "unisonA", 2 }, { "detuneA", 6 }, { "sub", 0.8f }, { "cutoff", 300 }, { "reso", 0.45f }, { "fEnv", 0.5f },
            { "fDecay", 0.8f }, { "tapeSat", 0.5f }, { "attack", 0.01f }, { "releaseEnv", 1 }, { "voiceMode", 1 }, { "mix", 0.2f }, { "decay", 3 }, { "one", 0.15f } } },
        { "Rubber Sub", "Bass", { { "out", -1.2f }, { "octA", -1 }, { "waveA", 0.3f }, { "sub", 0.9f }, { "cutoff", 600 }, { "attack", 0.005f }, { "decayEnv", 0.6f }, { "sustain", 0.7f }, { "releaseEnv", 0.5f },
            { "voiceMode", 2 }, { "glide", 0.08f }, { "mix", 0.1f }, { "shimmer", 0 }, { "harmony", 0 }, { "one", 0.05f } } },
        { "Fog Bass", "Bass", { { "out", 1.8f }, { "octA", -1 }, { "waveA", 1.5f }, { "unisonA", 3 }, { "detuneA", 10 }, { "cutoff", 500 }, { "sub", 0.5f }, { "attack", 0.2f }, { "releaseEnv", 3 },
            { "decay", 8 }, { "mix", 0.45f }, { "damp", 2000 }, { "one", 0.45f } } },
        { "Drone Bass Fifth", "Bass", { { "out", 2.5f }, { "octA", -2 }, { "waveA", 2 }, { "waveB", 2 }, { "octB", -1 }, { "semiB", 7 }, { "levelB", 0.5f }, { "cutoff", 650 }, { "reso", 0.25f },
            { "attack", 0.5f }, { "releaseEnv", 4 }, { "chord", 1 }, { "harmony", 0.4f }, { "decay", 10 }, { "mix", 0.4f }, { "one", 0.5f } } },
        { "Pulse Floor", "Bass", { { "out", 3.4f }, { "octA", -1 }, { "waveA", 3 }, { "cutoff", 700 }, { "reso", 0.3f }, { "arpOn", 1 }, { "arpMode", 0 }, { "arpRate", 5 }, { "arpOct", 1 }, { "arpGate", 0.5f },
            { "attack", 0.003f }, { "decayEnv", 0.3f }, { "sustain", 0.4f }, { "releaseEnv", 0.2f }, { "mix", 0.25f }, { "decay", 4 }, { "one", 0.2f } } },
        { "Night Bass", "Bass", { { "out", 2.7f }, { "octA", -1 }, { "waveA", 2 }, { "cutoff", 380 }, { "fEnv", 0.35f }, { "fDecay", 1.5f }, { "sub", 0.6f }, { "tapeWow", 0.1f }, { "tapeAge", 0.3f },
            { "attack", 0.02f }, { "releaseEnv", 1.2f }, { "voiceMode", 1 }, { "mix", 0.3f }, { "decay", 5 }, { "one", 0.25f } } },

        // ---------------- ATMOS ----------------
        { "Arctic Station", "Atmos", { { "out", 5.4f }, { "noise", 0.45f }, { "noiseColor", 0.55f }, { "waveA", 0 }, { "levelA", 0.4f }, { "octA", 1 }, { "hpf", 300 }, { "lfoRate", 0.07f }, { "lfoDepth", 0.6f },
            { "shimmer", 0.4f }, { "decay", 35 }, { "mix", 0.8f }, { "attack", 3 }, { "releaseEnv", 9 }, { "one", 0.7f } } },
        { "Desert Night", "Atmos", { { "out", -2.7f }, { "waveA", 1 }, { "unisonA", 3 }, { "detuneA", 7 }, { "tuneAmt", 1 }, { "tuneKey", 4 }, { "tuneScale", 15 }, { "harmony", 0.4f }, { "chord", 1 },
            { "echoMix", 0.2f }, { "echoDiv", 6 }, { "decay", 24 }, { "mix", 0.7f }, { "attack", 2 }, { "releaseEnv", 7 }, { "one", 0.6f } } },
        { "Rain on Steel", "Atmos", { { "out", 3.9f }, { "noise", 0.55f }, { "noiseColor", 0.85f }, { "waveA", 3 }, { "levelA", 0.25f }, { "shiftHz", 23 }, { "gSize", 30 }, { "density", 100 },
            { "posScatter", 1 }, { "spaceType", 1 }, { "decay", 14 }, { "mix", 0.6f }, { "one", 0.7f } } },
        { "Deep Space Probe", "Atmos", { { "out", -0.7f }, { "waveA", 0 }, { "octA", 2 }, { "lfoRate", 3 }, { "lfoDepth", 0.2f }, { "noise", 0.2f }, { "noiseColor", 0.3f }, { "shiftHz", -40 }, { "blur", 0.6f },
            { "decay", 45 }, { "vSize", 2 }, { "mix", 0.8f }, { "attack", 2 }, { "releaseEnv", 10 }, { "one", 0.75f } } },
        { "Underwater Cave", "Atmos", { { "out", 2.0f }, { "waveA", 1.2f }, { "octA", -1 }, { "cutoff", 500 }, { "lpf", 1800 }, { "lfoRate", 0.12f }, { "lfoDepth", 0.4f }, { "spaceType", 3 }, { "damp", 1200 },
            { "decay", 30 }, { "mix", 0.75f }, { "vMod", 0.9f }, { "attack", 2.5f }, { "releaseEnv", 8 }, { "one", 0.65f } } },
        { "Forest at Dawn", "Atmos", { { "out", 1.5f }, { "waveA", 0.3f }, { "octA", 1 }, { "noise", 0.25f }, { "noiseColor", 0.6f }, { "gSize", 60 }, { "density", 25 }, { "pitchScatter", 12 }, { "scale", 4 },
            { "harmony", 0.3f }, { "decay", 18 }, { "mix", 0.6f }, { "attack", 2 }, { "releaseEnv", 6 }, { "one", 0.6f } } },

        // ---------------- LEAD ----------------
        { "Solo Glass", "Lead", { { "out", 0.6f }, { "waveA", 0.4f }, { "waveB", 0 }, { "octB", 1 }, { "levelB", 0.3f }, { "voiceMode", 2 }, { "glide", 0.12f }, { "attack", 0.05f }, { "releaseEnv", 1.5f },
            { "lfoRate", 5 }, { "lfoDepth", 0.12f }, { "echoMix", 0.3f }, { "echoDiv", 2 }, { "decay", 8 }, { "mix", 0.4f }, { "one", 0.2f } } },
        { "Saw Comet", "Lead", { { "out", 0.5f }, { "waveA", 2 }, { "unisonA", 5 }, { "detuneA", 18 }, { "cutoff", 3500 }, { "reso", 0.35f }, { "fEnv", 0.3f }, { "voiceMode", 2 }, { "glide", 0.06f },
            { "attack", 0.01f }, { "releaseEnv", 0.8f }, { "echoMix", 0.25f }, { "echoDiv", 3 }, { "decay", 6 }, { "mix", 0.35f }, { "one", 0.2f } } },
        { "Whistle Ghost", "Lead", { { "out", -1.0f }, { "waveA", 0 }, { "octA", 1 }, { "noise", 0.15f }, { "noiseColor", 0.7f }, { "voiceMode", 2 }, { "glide", 0.2f }, { "attack", 0.15f }, { "releaseEnv", 2 },
            { "lfoRate", 5.5f }, { "lfoDepth", 0.2f }, { "decay", 14 }, { "mix", 0.55f }, { "one", 0.35f } } },
        { "Mono Prophet", "Lead", { { "out", -9.0f }, { "waveA", 2 }, { "waveB", 3 }, { "semiB", 0 }, { "detuneB", 9 }, { "levelB", 0.7f }, { "cutoff", 1500 }, { "reso", 0.5f }, { "fEnv", 0.6f }, { "fDecay", 0.6f },
            { "voiceMode", 1 }, { "attack", 0.005f }, { "releaseEnv", 0.4f }, { "tapeSat", 0.4f }, { "mix", 0.2f }, { "decay", 3 }, { "one", 0.1f } } },
        { "Vowel Lead", "Lead", { { "out", 4.4f }, { "waveA", 2.5f }, { "vowel", 1 }, { "vowelAmt", 1 }, { "formant", 1 }, { "voiceMode", 2 }, { "glide", 0.1f }, { "attack", 0.03f }, { "releaseEnv", 1 },
            { "lfoRate", 4.5f }, { "lfoDepth", 0.15f }, { "decay", 6 }, { "mix", 0.35f }, { "one", 0.25f } } },

        // ---------------- PLUCK ----------------
        { "Glass Pluck", "Pluck", { { "out", 12.0f }, { "waveA", 0.3f }, { "waveB", 0 }, { "octB", 1 }, { "levelB", 0.3f }, { "attack", 0.001f }, { "decayEnv", 0.4f }, { "sustain", 0 }, { "releaseEnv", 0.8f },
            { "cutoff", 5000 }, { "fEnv", 0.5f }, { "fDecay", 0.3f }, { "decay", 10 }, { "mix", 0.5f }, { "shimmer", 0.3f }, { "one", 0.35f } } },
        { "Raindrop", "Pluck", { { "out", 12.0f }, { "waveA", 0 }, { "octA", 1 }, { "attack", 0.001f }, { "decayEnv", 0.25f }, { "sustain", 0 }, { "releaseEnv", 0.5f }, { "echoMix", 0.35f }, { "echoDiv", 5 },
            { "echoFb", 0.6f }, { "echoTone", 0.7f }, { "decay", 9 }, { "mix", 0.45f }, { "one", 0.3f } } },
        { "Harp Shimmer", "Pluck", { { "out", 9.8f }, { "waveA", 1 }, { "attack", 0.002f }, { "decayEnv", 1.2f }, { "sustain", 0.05f }, { "releaseEnv", 2 }, { "cutoff", 4000 }, { "fEnv", 0.4f },
            { "shimmer", 0.55f }, { "decay", 18 }, { "mix", 0.6f }, { "harmony", 0.3f }, { "chord", 0 }, { "one", 0.45f } } },
        { "Dub Stab", "Pluck", { { "out", 12.0f }, { "waveA", 2 }, { "unisonA", 2 }, { "chordMode", 8 }, { "cutoff", 1400 }, { "reso", 0.3f }, { "fEnv", 0.5f }, { "fDecay", 0.25f }, { "attack", 0.002f },
            { "decayEnv", 0.3f }, { "sustain", 0 }, { "releaseEnv", 0.3f }, { "echoMix", 0.45f }, { "echoDiv", 2 }, { "echoFb", 0.65f }, { "echoTone", 0.3f },
            { "spaceType", 1 }, { "decay", 6 }, { "mix", 0.35f }, { "one", 0.15f } } },
        { "Koto Cloud", "Pluck", { { "out", 12.0f }, { "waveA", 1.6f }, { "attack", 0.001f }, { "decayEnv", 0.7f }, { "sustain", 0 }, { "releaseEnv", 1.2f }, { "cutoff", 3000 }, { "fEnv", 0.4f },
            { "tuneAmt", 1 }, { "tuneKey", 2 }, { "tuneScale", 13 }, { "gSize", 180 }, { "density", 35 }, { "decay", 14 }, { "mix", 0.55f }, { "one", 0.5f } } },

        // ---------------- ARP ----------------
        { "Clockwork Stars", "Arp", { { "out", 12.0f }, { "waveA", 0.3f }, { "octA", 1 }, { "arpOn", 1 }, { "arpMode", 0 }, { "arpRate", 5 }, { "arpOct", 2 }, { "arpGate", 0.4f }, { "arpLatch", 1 },
            { "attack", 0.002f }, { "decayEnv", 0.3f }, { "sustain", 0.1f }, { "releaseEnv", 0.6f }, { "echoMix", 0.3f }, { "echoDiv", 2 }, { "decay", 12 }, { "mix", 0.55f }, { "one", 0.35f } } },
        { "Pulse Garden", "Arp", { { "out", 9.9f }, { "waveA", 3 }, { "cutoff", 2200 }, { "reso", 0.4f }, { "fEnv", 0.4f }, { "fDecay", 0.2f }, { "arpOn", 1 }, { "arpMode", 2 }, { "arpRate", 3 }, { "arpOct", 2 },
            { "arpGate", 0.6f }, { "attack", 0.002f }, { "decayEnv", 0.25f }, { "sustain", 0.2f }, { "releaseEnv", 0.4f }, { "decay", 8 }, { "mix", 0.45f }, { "one", 0.3f } } },
        { "Rising Steps", "Arp", { { "out", 0.1f }, { "waveA", 1.5f }, { "unisonA", 3 }, { "arpOn", 1 }, { "arpMode", 0 }, { "arpRate", 4 }, { "arpOct", 3 }, { "arpGate", 0.7f }, { "chordMode", 5 },
            { "attack", 0.005f }, { "releaseEnv", 0.8f }, { "shimmer", 0.35f }, { "decay", 14 }, { "mix", 0.6f }, { "one", 0.4f } } },
        { "Random Fireflies", "Arp", { { "out", 12.0f }, { "waveA", 0 }, { "octA", 1 }, { "arpOn", 1 }, { "arpMode", 3 }, { "arpRate", 6 }, { "arpOct", 3 }, { "arpGate", 0.25f }, { "attack", 0.001f },
            { "decayEnv", 0.15f }, { "sustain", 0 }, { "releaseEnv", 0.8f }, { "gSize", 90 }, { "density", 50 }, { "decay", 20 }, { "mix", 0.7f }, { "one", 0.55f } } },
        { "Minor Sequencer", "Arp", { { "out", 0.3f }, { "waveA", 2 }, { "cutoff", 1600 }, { "reso", 0.45f }, { "fEnv", 0.55f }, { "fDecay", 0.18f }, { "chordMode", 4 }, { "arpOn", 1 }, { "arpMode", 4 },
            { "arpRate", 5 }, { "arpOct", 1 }, { "arpGate", 0.5f }, { "attack", 0.001f }, { "releaseEnv", 0.3f }, { "echoMix", 0.2f }, { "echoDiv", 4 }, { "decay", 6 }, { "mix", 0.35f }, { "one", 0.2f } } },
        { "Tape Arp", "Arp", { { "out", 1.9f }, { "waveA", 1 }, { "arpOn", 1 }, { "arpMode", 1 }, { "arpRate", 3 }, { "arpOct", 2 }, { "arpGate", 0.8f }, { "tapeWow", 0.4f }, { "tapeFlutter", 0.3f },
            { "tapeHiss", 0.2f }, { "tapeAge", 0.5f }, { "attack", 0.01f }, { "releaseEnv", 1 }, { "decay", 9 }, { "mix", 0.5f }, { "one", 0.35f } } },

        // ---------------- CINEMATIC ----------------
        { "Trailer Rise", "Cinematic", { { "out", -2.7f }, { "waveA", 2 }, { "unisonA", 7 }, { "detuneA", 22 }, { "sub", 0.6f }, { "cutoff", 600 }, { "fAttack", 8 }, { "fSustain", 1 }, { "fEnv", 0.8f },
            { "attack", 6 }, { "releaseEnv", 6 }, { "shimmer", 0.5f }, { "decay", 25 }, { "mix", 0.65f }, { "one", 0.55f } } },
        { "Suspense Bed", "Cinematic", { { "out", 3.0f }, { "waveA", 1.5f }, { "octA", -1 }, { "waveB", 2 }, { "semiB", 1 }, { "levelB", 0.3f }, { "cutoff", 800 }, { "lfoRate", 0.3f }, { "lfoDepth", 0.3f },
            { "thresh", -50 }, { "gRange", 40 }, { "decay", 22 }, { "mix", 0.7f }, { "attack", 3 }, { "releaseEnv", 8 }, { "one", 0.6f } } },
        { "Hope Theme", "Cinematic", { { "out", 0.1f }, { "waveA", 1.4f }, { "unisonA", 5 }, { "detuneA", 11 }, { "chordMode", 9 }, { "cutoff", 3000 }, { "attack", 1.5f }, { "releaseEnv", 6 },
            { "shimmer", 0.45f }, { "spaceType", 3 }, { "decay", 30 }, { "mix", 0.7f }, { "one", 0.5f } } },
        { "Dark Corridor", "Cinematic", { { "out", -3.3f }, { "waveA", 3 }, { "octA", -1 }, { "noise", 0.2f }, { "noiseColor", 0.2f }, { "cutoff", 500 }, { "reso", 0.5f }, { "macro3", 0.7f }, { "formant", -8 },
            { "spaceType", 2 }, { "decay", 18 }, { "mix", 0.65f }, { "attack", 2 }, { "releaseEnv", 6 }, { "one", 0.6f } } },
        { "Epic Swell", "Cinematic", { { "out", -8.6f }, { "waveA", 2 }, { "unisonA", 7 }, { "detuneA", 18 }, { "waveB", 2 }, { "octB", -1 }, { "semiB", 0 }, { "levelB", 0.6f }, { "chordMode", 2 },
            { "attack", 4 }, { "ampCurve", 0.9f }, { "releaseEnv", 5 }, { "tapeSat", 0.4f }, { "decay", 20 }, { "mix", 0.55f }, { "one", 0.45f } } },
        { "Lost Signal", "Cinematic", { { "out", 2.1f }, { "waveA", 0.5f }, { "noise", 0.3f }, { "lfoRate", 0.5f }, { "lfoDepth", 0.5f }, { "blur", 0.7f }, { "shiftHz", 18 }, { "tapeAge", 0.6f },
            { "decay", 28 }, { "mix", 0.75f }, { "attack", 2 }, { "releaseEnv", 8 }, { "one", 0.7f } } },

        // ---------------- LO-FI ----------------
        { "Cassette Pad", "Lo-Fi", { { "out", -5.5f }, { "waveA", 1.8f }, { "unisonA", 5 }, { "detuneA", 14 }, { "cutoff", 1800 }, { "attack", 1.2f }, { "releaseEnv", 5 }, { "tapeWow", 0.35f },
            { "tapeFlutter", 0.25f }, { "tapeSat", 0.4f }, { "tapeHiss", 0.3f }, { "tapeAge", 0.5f }, { "decay", 10 }, { "mix", 0.5f }, { "one", 0.45f } } },
        { "Warped Memory", "Lo-Fi", { { "out", 3.0f }, { "waveA", 1 }, { "unisonA", 3 }, { "tapeWow", 0.8f }, { "tapeFlutter", 0.4f }, { "tapeAge", 0.7f }, { "lpf", 4000 }, { "attack", 0.8f },
            { "releaseEnv", 4 }, { "decay", 12 }, { "mix", 0.55f }, { "one", 0.5f } } },
        { "Vinyl Choir", "Lo-Fi", { { "out", 0.3f }, { "waveA", 2 }, { "unisonA", 5 }, { "vowel", 2 }, { "vowelAmt", 0.6f }, { "tapeCrackle", 0.5f }, { "tapeAge", 0.6f }, { "hpf", 120 }, { "lpf", 5000 },
            { "attack", 1.5f }, { "releaseEnv", 5 }, { "decay", 14 }, { "mix", 0.6f }, { "one", 0.5f } } },
        { "Dusty Keys", "Lo-Fi", { { "out", -0.0f }, { "waveA", 0.7f }, { "attack", 0.004f }, { "decayEnv", 1.8f }, { "sustain", 0.2f }, { "releaseEnv", 2 }, { "cutoff", 2200 }, { "tapeWow", 0.25f },
            { "tapeCrackle", 0.35f }, { "tapeHiss", 0.2f }, { "tapeSat", 0.35f }, { "decay", 6 }, { "mix", 0.4f }, { "one", 0.25f } } },
        { "Broken Walkman", "Lo-Fi", { { "out", -2.8f }, { "waveA", 2.4f }, { "unisonA", 2 }, { "tapeWow", 1 }, { "tapeFlutter", 0.8f }, { "tapeSat", 0.6f }, { "tapeAge", 0.9f }, { "hpf", 250 }, { "lpf", 3500 },
            { "attack", 0.3f }, { "releaseEnv", 3 }, { "decay", 8 }, { "mix", 0.45f }, { "one", 0.4f } } },

        // ---------------- VOCAL ----------------
        { "Aah Choir", "Vocal", { { "out", 4.2f }, { "waveA", 2 }, { "unisonA", 7 }, { "detuneA", 12 }, { "vowel", 0 }, { "vowelAmt", 1 }, { "formant", 0 }, { "attack", 1 }, { "releaseEnv", 4 },
            { "harmony", 0.4f }, { "chord", 2 }, { "decay", 16 }, { "mix", 0.6f }, { "one", 0.45f } } },
        { "Ooh Cloud", "Vocal", { { "out", -3.0f }, { "waveA", 1.5f }, { "unisonA", 5 }, { "detuneA", 10 }, { "vowel", 4 }, { "vowelAmt", 1 }, { "formant", -2 }, { "gSize", 300 }, { "density", 40 },
            { "attack", 1.5f }, { "releaseEnv", 6 }, { "decay", 22 }, { "mix", 0.7f }, { "one", 0.6f } } },
        { "Monks", "Vocal", { { "out", 7.7f }, { "waveA", 2.2f }, { "octA", -1 }, { "unisonA", 5 }, { "detuneA", 8 }, { "vowel", 3 }, { "vowelAmt", 0.9f }, { "formant", -6 }, { "chord", 1 },
            { "harmony", 0.6f }, { "spaceType", 3 }, { "decay", 35 }, { "mix", 0.7f }, { "attack", 2 }, { "releaseEnv", 8 }, { "one", 0.6f } } },
        { "Siren Voices", "Vocal", { { "out", -2.1f }, { "waveA", 1.2f }, { "octA", 1 }, { "unisonA", 3 }, { "vowel", 1.5f }, { "vowelAmt", 0.8f }, { "formant", 6 }, { "lfoRate", 0.2f }, { "lfoDepth", 0.4f },
            { "shimmer", 0.4f }, { "decay", 25 }, { "mix", 0.7f }, { "attack", 2 }, { "releaseEnv", 7 }, { "one", 0.6f } } },

        // ---------------- EXPERIMENTAL ----------------
        { "Frequency Shifter", "Experimental", { { "out", 0.3f }, { "waveA", 2 }, { "unisonA", 3 }, { "shiftHz", 85 }, { "warp", 1.2f }, { "fftSize", 2 }, { "decay", 14 }, { "mix", 0.6f },
            { "attack", 0.5f }, { "releaseEnv", 4 }, { "one", 0.55f } } },
        { "Spectral Smear Pad", "Experimental", { { "out", 1.0f }, { "waveA", 1.6f }, { "unisonA", 5 }, { "blur", 0.9f }, { "fftSize", 3 }, { "decay", 20 }, { "mix", 0.7f },
            { "attack", 1 }, { "releaseEnv", 6 }, { "one", 0.6f } } },
        { "Metallic Rain", "Experimental", { { "out", -0.1f }, { "waveA", 3 }, { "octA", 1 }, { "shiftHz", -140 }, { "warp", 0.8f }, { "gSize", 30 }, { "density", 100 }, { "posScatter", 1 }, { "pitchScatter", 4 },
            { "spaceType", 1 }, { "decay", 12 }, { "one", 0.7f } } },
        { "Whole Tone Dream", "Experimental", { { "out", 1.1f }, { "waveA", 1 }, { "unisonA", 5 }, { "detuneA", 12 }, { "tuneAmt", 1 }, { "tuneKey", 0 }, { "tuneScale", 12 }, { "pitchScatter", 12 },
            { "gSize", 200 }, { "density", 40 }, { "shimmer", 0.4f }, { "decay", 22 }, { "mix", 0.7f }, { "attack", 1.5f }, { "releaseEnv", 6 }, { "one", 0.65f } } },
        { "Alien Choir", "Experimental", { { "out", 0.3f }, { "waveA", 2 }, { "unisonA", 5 }, { "vowel", 2.5f }, { "vowelAmt", 1 }, { "formant", 11 }, { "warp", 1.5f }, { "shiftHz", -25 }, { "harmony", 0.6f },
            { "chord", 4 }, { "decay", 25 }, { "mix", 0.7f }, { "attack", 2 }, { "releaseEnv", 7 }, { "one", 0.65f } } },
    }, synthPresetsExtra()));
    return p;
}

inline const std::vector<PresetDef>& fxPresets()
{
    static const std::vector<PresetDef> p = groupByCategory (withExtra ({
        { "Init", "Init", { { "out", 3.5f },} },
        { "Soft Cloud", "Cloud", { { "out", 2.5f }, { "one", 0.5f } } },
        { "Granular Haze", "Cloud", { { "out", 3.0f }, { "gSize", 150 }, { "density", 60 }, { "posScatter", 0.5f }, { "pitchScatter", 0.3f }, { "one", 0.55f } } },
        { "Glass Shards", "Cloud", { { "out", 4.0f }, { "gSize", 60 }, { "density", 90 }, { "pitchScatter", 7 }, { "scale", 4 }, { "formant", 5 }, { "one", 0.6f } } },
        { "Ambient Wash", "Cloud", { { "out", 1.0f }, { "one", 0.35f }, { "gSize", 400 }, { "decay", 8 }, { "harmony", 0.2f } } },
        { "Endless Hall", "Space", { { "out", 3.0f }, { "decay", 45 }, { "vSize", 2 }, { "shimmer", 0.3f }, { "mix", 0.8f }, { "one", 0.6f } } },
        { "Shimmer Heaven", "Space", { { "out", 2.5f }, { "shimmer", 0.7f }, { "decay", 30 }, { "mix", 0.8f }, { "harmony", 0.5f }, { "one", 0.6f } } },
        { "Deep Freeze", "Freeze", { { "out", 3.5f }, { "stretch", 64 }, { "gSize", 900 }, { "density", 18 }, { "decay", 30 }, { "mix", 0.75f }, { "one", 0.8f } } },
        { "Slow Motion", "Freeze", { { "out", 5.5f }, { "stretch", 40 }, { "gSize", 600 }, { "position", 0.3f }, { "drift", 0.6f }, { "one", 0.75f } } },
        { "Vocal Choir", "Character", { { "out", 3.0f }, { "harmony", 0.8f }, { "chord", 2 }, { "gSize", 300 }, { "formant", 2 }, { "one", 0.55f } } },
        { "Octave Down Drone", "Character", { { "out", 5.5f }, { "transpose", -12 }, { "chord", 0 }, { "formant", -6 }, { "damp", 2000 }, { "one", 0.7f } } },
        { "Fifth Dimension", "Character", { { "out", 4.0f }, { "chord", 1 }, { "harmony", 0.9f }, { "spread", 1 }, { "shimPitch", 1 }, { "shimmer", 0.4f }, { "one", 0.6f } } },
        { "Tape Memory", "Character", { { "out", 2.5f }, { "drift", 0.8f }, { "posScatter", 0.1f }, { "pitchScatter", 0.15f }, { "damp", 3000 }, { "lpf", 6000 }, { "hpf", 80 }, { "one", 0.5f } } },
        { "Spectral Breath", "Spectral", { { "out", 4.0f }, { "thresh", -45 }, { "gRange", 50 }, { "motion", 0.9f }, { "tame", 0.8f }, { "one", 0.6f } } },
        { "Noise Tamer", "Spectral", { { "out", 2.0f }, { "thresh", -50 }, { "gRange", 40 }, { "motion", 0.1f }, { "tame", 1 }, { "gRelease", 600 }, { "one", 0.45f } } },
        { "Pitchmap Choir", "Spectral", { { "out", 3.0f }, { "tuneAmt", 1 }, { "tuneKey", 2 }, { "tuneScale", 5 }, { "tuneFormant", 1 }, { "harmony", 0.6f }, { "chord", 3 }, { "one", 0.6f } } },
        { "Robot Vowels", "Spectral", { { "out", 3.0f }, { "vowel", 2 }, { "vowelAmt", 1 }, { "formant", -3 }, { "fftSize", 1 }, { "gSize", 120 }, { "density", 50 }, { "one", 0.6f } } },
        { "Frequency Drift", "Spectral", { { "out", 2.5f }, { "shiftHz", 35 }, { "warp", 1.08f }, { "blur", 0.5f }, { "fftSize", 3 }, { "decay", 20 }, { "one", 0.55f } } },
        // ================= 1.2 library =================
        { "Morning Mist", "Cloud", { { "out", 2.0f }, { "one", 0.45f }, { "gSize", 250 }, { "density", 35 }, { "posScatter", 0.3f }, { "lpf", 9000 }, { "decay", 10 }, { "mix", 0.5f } } },
        { "Particle Bloom", "Cloud", { { "out", 3.6f }, { "one", 0.6f }, { "gSize", 70 }, { "density", 100 }, { "posScatter", 0.8f }, { "pitchScatter", 2 }, { "spread", 1 }, { "shimmer", 0.3f } } },
        { "Velvet Grains", "Cloud", { { "out", 2.1f }, { "one", 0.5f }, { "gSize", 500 }, { "density", 22 }, { "drift", 0.5f }, { "damp", 3500 }, { "decay", 12 }, { "harmony", 0.2f } } },
        { "Fifth Cloud", "Cloud", { { "out", 3.7f }, { "one", 0.6f }, { "gSize", 220 }, { "density", 45 }, { "chord", 1 }, { "harmony", 0.7f }, { "decay", 14 } } },
        { "Stutter Cloud", "Cloud", { { "out", 3.0f }, { "one", 0.55f }, { "gSize", 30 }, { "density", 110 }, { "posScatter", 0.95f }, { "motion", 0.6f }, { "decay", 5 }, { "spaceType", 2 } } },

        { "Small Room", "Space", { { "out", 0.9f }, { "one", 0.3f }, { "spaceType", 2 }, { "decay", 1.5f }, { "vSize", 0.6f }, { "mix", 0.5f }, { "gSize", 40 }, { "harmony", 0 }, { "shimmer", 0 } } },
        { "Bright Plate", "Space", { { "out", 1.2f }, { "one", 0.35f }, { "spaceType", 1 }, { "decay", 4 }, { "damp", 14000 }, { "mix", 0.6f }, { "harmony", 0 }, { "shimmer", 0 } } },
        { "Stone Cathedral", "Space", { { "out", 2.9f }, { "one", 0.55f }, { "spaceType", 3 }, { "decay", 35 }, { "vSize", 2 }, { "damp", 4500 }, { "mix", 0.8f }, { "harmony", 0.1f } } },
        { "Twelfth Heaven", "Space", { { "out", 2.7f }, { "one", 0.6f }, { "shimmer", 0.65f }, { "shimPitch", 2 }, { "decay", 28 }, { "mix", 0.8f } } },
        { "Ducked Hall", "Space", { { "out", 2.7f }, { "one", 0.5f }, { "decay", 18 }, { "mix", 0.75f }, { "duck", 0.8f }, { "harmony", 0.1f } } },
        { "Modulated Lake", "Space", { { "out", 3.0f }, { "one", 0.55f }, { "decay", 22 }, { "vMod", 1 }, { "vSize", 1.7f }, { "mix", 0.75f }, { "drift", 0.6f } } },
        { "Infinite Pad Maker", "Space", { { "out", 2.8f }, { "one", 0.7f }, { "decay", 60 }, { "shimmer", 0.3f }, { "mix", 0.7f }, { "stretch", 8 } } },

        { "Glacier", "Freeze", { { "out", 4.2f }, { "one", 0.8f }, { "stretch", 64 }, { "gSize", 1000 }, { "density", 12 }, { "damp", 3000 }, { "decay", 40 }, { "mix", 0.8f }, { "shimmer", 0.2f } } },
        { "Spectral Ice", "Freeze", { { "out", 8.4f }, { "one", 0.75f }, { "specFreeze", 1 }, { "blur", 0.6f }, { "fftSize", 3 }, { "decay", 25 }, { "mix", 0.7f } } },
        { "Held Breath", "Freeze", { { "out", 3.9f }, { "one", 0.7f }, { "freeze", 1 }, { "gSize", 600 }, { "density", 25 }, { "posScatter", 0.4f }, { "decay", 18 } } },
        { "Time Smear", "Freeze", { { "out", 3.7f }, { "one", 0.7f }, { "stretch", 24 }, { "gSize", 450 }, { "drift", 0.8f }, { "posScatter", 0.5f }, { "decay", 20 } } },

        { "Octave Up Halo", "Character", { { "out", 3.0f }, { "one", 0.55f }, { "transpose", 12 }, { "formant", 3 }, { "shimmer", 0.4f }, { "decay", 18 } } },
        { "Minor Harmonizer", "Character", { { "out", 2.6f }, { "one", 0.5f }, { "chord", 3 }, { "harmony", 0.85f }, { "gSize", 250 }, { "decay", 12 } } },
        { "Major Harmonizer", "Character", { { "out", 2.6f }, { "one", 0.5f }, { "chord", 2 }, { "harmony", 0.85f }, { "gSize", 250 }, { "decay", 12 } } },
        { "Detuned Chorus Cloud", "Character", { { "out", 2.2f }, { "one", 0.45f }, { "pitchScatter", 0.25f }, { "gSize", 120 }, { "density", 80 }, { "spread", 1 }, { "decay", 6 }, { "mix", 0.4f } } },

        { "Whisper Gate", "Spectral", { { "out", 3.3f }, { "one", 0.55f }, { "thresh", -40 }, { "gRange", 60 }, { "tilt", 3 }, { "motion", 0.4f }, { "decay", 12 } } },
        { "Blurred Spectrum", "Spectral", { { "out", 3.6f }, { "one", 0.6f }, { "blur", 0.8f }, { "fftSize", 3 }, { "decay", 16 } } },
        { "Shift Down", "Spectral", { { "out", 2.8f }, { "one", 0.55f }, { "shiftHz", -60 }, { "warp", 0.9f }, { "decay", 14 } } },
        { "Hirajoshi Map", "Spectral", { { "out", 3.2f }, { "one", 0.6f }, { "tuneAmt", 1 }, { "tuneKey", 9 }, { "tuneScale", 13 }, { "harmony", 0.4f }, { "chord", 1 }, { "decay", 14 } } },

        { "Cassette Dream", "Tape", { { "out", -0.0f }, { "one", 0.5f }, { "tapeWow", 0.35f }, { "tapeFlutter", 0.25f }, { "tapeSat", 0.4f }, { "tapeHiss", 0.25f }, { "tapeAge", 0.5f }, { "decay", 10 } } },
        { "Old Reel", "Tape", { { "out", -1.8f }, { "one", 0.4f }, { "tapeWow", 0.2f }, { "tapeSat", 0.6f }, { "tapeAge", 0.4f }, { "lpf", 9000 }, { "hpf", 60 }, { "decay", 6 }, { "mix", 0.4f } } },
        { "Vinyl Dust", "Tape", { { "out", 2.0f }, { "one", 0.45f }, { "tapeCrackle", 0.6f }, { "tapeAge", 0.6f }, { "lpf", 6000 }, { "hpf", 150 }, { "decay", 8 } } },
        { "Seasick", "Tape", { { "out", 2.8f }, { "one", 0.5f }, { "tapeWow", 1 }, { "tapeFlutter", 0.6f }, { "drift", 0.8f }, { "decay", 10 } } },
        { "Memory Loss", "Tape", { { "out", 4.5f }, { "one", 0.65f }, { "tapeWow", 0.6f }, { "tapeAge", 0.9f }, { "tapeHiss", 0.4f }, { "stretch", 12 }, { "lpf", 4500 }, { "decay", 18 } } },

        { "Dub Echo", "Echo", { { "out", 1.5f }, { "one", 0.4f }, { "echoMix", 0.55f }, { "echoDiv", 2 }, { "echoFb", 0.72f }, { "echoTone", 0.3f }, { "echoWow", 0.4f }, { "spaceType", 1 }, { "decay", 5 } } },
        { "Ping Clouds", "Echo", { { "out", 2.0f }, { "one", 0.45f }, { "echoMix", 0.4f }, { "echoDiv", 3 }, { "echoFb", 0.5f }, { "echoTone", 0.6f }, { "gSize", 150 }, { "density", 40 } } },
        { "Slapback Space", "Echo", { { "out", 1.0f }, { "one", 0.3f }, { "echoMix", 0.4f }, { "echoSync", 0 }, { "echoTime", 110 }, { "echoFb", 0.15f }, { "spaceType", 2 }, { "decay", 2 } } },
        { "Triplet Drift", "Echo", { { "out", 2.1f }, { "one", 0.45f }, { "echoMix", 0.45f }, { "echoDiv", 4 }, { "echoFb", 0.6f }, { "echoWow", 0.5f }, { "decay", 9 } } },
        { "Infinite Tape Loop", "Echo", { { "out", 2.3f }, { "one", 0.6f }, { "echoMix", 0.6f }, { "echoDiv", 0 }, { "echoFb", 0.9f }, { "echoTone", 0.4f }, { "tapeAge", 0.5f }, { "decay", 14 } } },
        { "Shimmer Echo", "Echo", { { "out", 2.8f }, { "one", 0.55f }, { "echoMix", 0.35f }, { "echoDiv", 6 }, { "echoFb", 0.55f }, { "shimmer", 0.5f }, { "decay", 20 } } },

        { "Vocal Air", "Vocal", { { "out", 1.3f }, { "one", 0.35f }, { "spaceType", 1 }, { "decay", 5 }, { "hpf", 200 }, { "shimmer", 0.2f }, { "mix", 0.55f }, { "duck", 0.5f } } },
        { "Frozen Vocal", "Vocal", { { "out", 4.2f }, { "one", 0.75f }, { "stretch", 48 }, { "gSize", 700 }, { "formant", 0 }, { "tuneFormant", 1 }, { "decay", 30 }, { "harmony", 0.4f }, { "chord", 1 } } },
        { "Vocal Choir Pad", "Vocal", { { "out", 3.8f }, { "one", 0.6f }, { "harmony", 0.8f }, { "chord", 4 }, { "gSize", 350 }, { "density", 35 }, { "decay", 20 }, { "shimmer", 0.3f } } },
        { "Robot Choir", "Vocal", { { "out", 3.2f }, { "one", 0.6f }, { "tuneAmt", 1 }, { "tuneKey", 0 }, { "tuneScale", 1 }, { "tuneFormant", 0 }, { "harmony", 0.5f }, { "chord", 2 }, { "decay", 10 } } },

        { "Guitar Swell", "Guitar", { { "out", 2.9f }, { "one", 0.55f }, { "gSize", 400 }, { "density", 30 }, { "decay", 16 }, { "shimmer", 0.35f }, { "mix", 0.7f } } },
        { "Post-Rock Wall", "Guitar", { { "out", -7.5f }, { "one", 0.65f }, { "tapeSat", 0.5f }, { "echoMix", 0.35f }, { "echoDiv", 2 }, { "echoFb", 0.6f }, { "decay", 25 }, { "shimmer", 0.45f }, { "mix", 0.8f } } },
        { "Ebow Drone", "Guitar", { { "out", 4.3f }, { "one", 0.7f }, { "stretch", 32 }, { "gSize", 800 }, { "density", 20 }, { "decay", 30 }, { "harmony", 0.3f }, { "chord", 0 } } },
        { "Clean Shimmer", "Guitar", { { "out", 1.5f }, { "one", 0.4f }, { "shimmer", 0.5f }, { "spaceType", 1 }, { "decay", 10 }, { "mix", 0.6f }, { "hpf", 100 } } },

        { "Drum Smear", "Drums", { { "out", -0.8f }, { "one", 0.45f }, { "gSize", 150 }, { "density", 50 }, { "posScatter", 0.5f }, { "spaceType", 2 }, { "decay", 3 }, { "tapeSat", 0.4f } } },
        { "Snare Clouds", "Drums", { { "out", 2.6f }, { "one", 0.5f }, { "spaceType", 1 }, { "decay", 8 }, { "gSize", 90 }, { "density", 70 }, { "pitchScatter", 1 }, { "duck", 0.4f } } },
        { "Kick Ghost", "Drums", { { "out", 1.7f }, { "one", 0.4f }, { "hpf", 250 }, { "decay", 10 }, { "shimmer", 0.2f }, { "duck", 0.9f }, { "mix", 0.7f } } },
        { "Lo-Fi Break", "Drums", { { "out", -2.7f }, { "one", 0.35f }, { "tapeSat", 0.7f }, { "tapeAge", 0.6f }, { "tapeCrackle", 0.3f }, { "lpf", 5000 }, { "hpf", 80 }, { "spaceType", 2 }, { "decay", 2 } } },

        { "Score Swell", "Cinematic", { { "out", 4.5f }, { "one", 0.65f }, { "spaceType", 3 }, { "decay", 40 }, { "vSize", 2 }, { "shimmer", 0.4f }, { "harmony", 0.4f }, { "chord", 1 } } },
        { "Distant Memory", "Cinematic", { { "out", 4.0f }, { "one", 0.6f }, { "lpf", 3000 }, { "tapeWow", 0.3f }, { "decay", 25 }, { "stretch", 4 }, { "damp", 2500 } } },
        { "Tension Rise", "Cinematic", { { "out", 3.4f }, { "one", 0.6f }, { "shiftHz", 9 }, { "thresh", -48 }, { "gRange", 40 }, { "motion", 0.7f }, { "decay", 20 } } },
        { "Underworld", "Cinematic", { { "out", 5.1f }, { "one", 0.7f }, { "transpose", -12 }, { "formant", -10 }, { "damp", 1500 }, { "spaceType", 3 }, { "decay", 35 } } },
    }, fxPresetsExtra()));
    return p;
}
} // namespace drone
