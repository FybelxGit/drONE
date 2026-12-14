#pragma once
// drONE Lite / drONE FX Lite: one knob morphs every parameter from a raw state to a drone atmosphere.
// Continuous parameters are blended in their normalised (knob) range; switches and choices always use
// the drone state, so nothing clicks while turning.
#include "ParamDefs.h"
#include "FactoryPresets.h"
#include <atomic>
#include <cstring>
#include <vector>

namespace drone
{
struct LiteMorph
{
    std::vector<float> rawV, droneV;
    std::vector<int> idx;              // parameter definitions used by this plugin
    std::vector<bool> blend;

    using KV = std::vector<std::pair<const char*, float>>;

    /** synth/fx: which plugin; preset: factory preset used as the drone end; extra: tweaks on top of it */
    LiteMorph (bool synth, const char* presetName, const KV& extra)
    {
        const auto& d = paramDefs();
        rawV.resize (d.size()); droneV.resize (d.size()); blend.resize (d.size());
        for (size_t i = 0; i < d.size(); ++i)
        {
            rawV[i] = droneV[i] = d[i].def;
            blend[i] = ! d[i].isBool && d[i].choices.empty() && d[i].step <= 0.0f;
            if (d[i].target & (synth ? kSynth : kFx)) idx.push_back ((int) i);
        }
        auto set = [&d] (std::vector<float>& v, const KV& kv)
        {
            for (auto& [id, val] : kv)
                for (size_t i = 0; i < d.size(); ++i) if (std::strcmp (d[i].id, id) == 0) v[i] = val;
        };
        for (auto& p : synth ? synthPresets() : fxPresets())
            if (std::strcmp (p.name, presetName) == 0) set (droneV, p.values);
        set (droneV, extra);
        rawV = droneV;
        // the raw end: same sound source, without the drone processing
        if (synth)
            set (rawV, { { "one", 0.0f }, { "mix", 0.0f }, { "shimmer", 0.0f }, { "harmony", 0.0f }, { "decay", 2.0f }, { "stretch", 1.0f },
                         { "attack", 0.02f }, { "releaseEnv", 0.5f }, { "tapeWow", 0.0f }, { "tapeAge", 0.0f }, { "echoMix", 0.0f },
                         { "drift", 0.0f }, { "motion", 0.0f }, { "blur", 0.0f }, { "shiftHz", 0.0f } });
        else
            set (rawV, { { "one", 0.0f }, { "decay", 3.0f }, { "shimmer", 0.0f }, { "harmony", 0.0f }, { "tapeWow", 0.0f }, { "tapeAge", 0.0f },
                         { "stretch", 1.0f }, { "mix", 0.3f }, { "echoMix", 0.0f }, { "blur", 0.0f }, { "shiftHz", 0.0f }, { "out", 0.0f } });
    }

    /** amount 0..1 -> parameter values (plain units) */
    void apply (float amount, std::vector<std::atomic<float>>& store) const
    {
        const auto& d = paramDefs();
        const float t = std::pow (std::clamp (amount, 0.0f, 1.0f), 1.15f);
        for (int i : idx)
        {
            const auto& def = d[(size_t) i];
            float v;
            if (! blend[(size_t) i]) v = droneV[(size_t) i];
            else
            {
                const float a = toNorm (def, rawV[(size_t) i]), b = toNorm (def, droneV[(size_t) i]);
                v = fromNorm (def, a + (b - a) * t);
            }
            store[(size_t) i].store (v, std::memory_order_relaxed);
        }
    }
};

/** The characters of the Lite versions: each one is a different drone the knob turns the sound into. */
struct LiteCharacter { const char* name; const char* preset; LiteMorph::KV extra; };
inline const std::vector<LiteCharacter>& liteCharacters (bool synth)
{
    static const std::vector<LiteCharacter> s {
        { "Cathedral",     "Cathedral Halo",  { { "tapeWow", 0.18f }, { "tapeAge", 0.25f }, { "echoMix", 0.12f }, { "drift", 0.5f }, { "motion", 0.4f } } },
        { "Monolith",      "Monolith",        { { "tapeAge", 0.2f } } },
        { "Northern Lights","Northern Lights", {} },
        { "Glass Choir",   "Glass Choir",     {} },
        { "Deep Field",    "Deep Field",      {} },
        { "Om",            "Om",              {} },
        { "Velvet",        "Velvet Horizon",  { { "tapeWow", 0.15f } } },
        { "Infinite",      "Infinite One",    {} },
        { "Frozen Bells",  "Frozen Bells",    { { "attack", 0.5f }, { "sustain", 0.6f } } },
        { "Ghost Signal",  "Ghost Signal",    {} },
        { "Cassette",      "Cassette Pad",    {} },
        { "Dusk Choir",    "Dusk Choir",      {} },
        { "Monks",         "Monks",           {} },
        { "Arctic",        "Arctic Station",  {} },
        { "Underwater",    "Underwater Cave", {} },
        { "Glitter Fog",   "Glitter Fog",     {} },
    };
    static const std::vector<LiteCharacter> f {
        { "Endless Hall",  "Endless Hall",    { { "one", 0.85f }, { "decay", 30.0f }, { "gSize", 450.0f }, { "harmony", 0.3f }, { "tapeWow", 0.2f }, { "stretch", 6.0f }, { "out", 2.0f } } },
        { "Deep Freeze",   "Deep Freeze",     { { "one", 0.85f } } },
        { "Shimmer",       "Shimmer Heaven",  { { "one", 0.8f } } },
        { "Granular Haze", "Granular Haze",   { { "one", 0.8f }, { "decay", 14.0f } } },
        { "Tape Memory",   "Tape Memory",     { { "one", 0.8f }, { "tapeWow", 0.3f }, { "decay", 16.0f } } },
        { "Octave Down",   "Octave Down Drone",{ { "one", 0.85f } } },
        { "Fifth Dimension","Fifth Dimension", { { "one", 0.8f } } },
        { "Spectral Breath","Spectral Breath", { { "one", 0.8f } } },
        { "Cassette",      "Cassette Dream",  { { "one", 0.75f } } },
        { "Dub Echo",      "Dub Echo",        { { "one", 0.7f } } },
        { "Frozen Vocal",  "Frozen Vocal",    { { "one", 0.85f } } },
        { "Stone Cathedral","Stone Cathedral", { { "one", 0.8f } } },
        { "Glacier",       "Glacier",         { { "one", 0.9f } } },
        { "Post-Rock Wall","Post-Rock Wall",  { { "one", 0.85f } } },
        { "Underworld",    "Underworld",      { { "one", 0.85f } } },
        { "Score Swell",   "Score Swell",     { { "one", 0.85f } } },
    };
    return synth ? s : f;
}
} // namespace drone
