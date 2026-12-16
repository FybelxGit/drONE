#!/usr/bin/env python3
"""Generates the extended factory library (Source/shared/FactoryPresetsExtra.h).

Every new preset is derived from the hand-made presets of the same category, so it keeps that category's
character: either a *variation* (one parent, 4-8 musical parameters moved, sometimes an extra module such
as echo, tape or shimmer switched in) or a *hybrid* (two parents of the category blended).
Deterministic (fixed seed). Loudness: pass a CSV of measured trims (from drone_preset_tool --csv) with
--trims to write the "out" values; without it every new preset gets out = 0.

usage: gen_presets.py <handmade.json> <defs.json> <out.h> [--trims trims.csv]
"""
import json, math, random, sys, re

handmade = json.load(open(sys.argv[1]))
defs = {d["id"]: d for d in json.load(open(sys.argv[2]))}
OUT = sys.argv[3]
trims = {}
if "--trims" in sys.argv:
    for line in open(sys.argv[sys.argv.index("--trims") + 1]):
        p = line.rstrip("\n").split("\t")
        if len(p) >= 3 and p[0] in ("synth", "fx"):
            trims[(p[0], p[1])] = p[2:]

rng = random.Random(20261215)

# target number of presets per category (hand-made + generated)
TARGET = {
    "synth": {"Pad": 86, "Drone": 86, "Texture": 60, "Keys": 40, "Atmos": 60, "Bass": 35, "Arp": 30,
              "Cinematic": 45, "Lead": 25, "Pluck": 30, "Lo-Fi": 35, "Experimental": 45, "Vocal": 30},
    "fx": {"Cloud": 55, "Space": 55, "Spectral": 45, "Character": 40, "Freeze": 35, "Echo": 45, "Tape": 35,
           "Vocal": 25, "Guitar": 25, "Drums": 20, "Cinematic": 25},
}

# never touched by the generator (kept from the parent): switches, file/sample settings, routing, quality
FIXED = {"out", "quality", "bypGrain", "bypSpec", "bypSpace", "bypTape", "freeze", "specFreeze", "infinite", "arpOn",
         "arpLatch", "smpLevel", "smpStart", "smpLoop", "smpRoot", "tuneRef", "tuneFormant", "voiceMode", "fftSize",
         "duckSrc", "capLen", "macro1", "macro2", "macro3", "macro4", "echoSync", "lfo1Sync", "lfo2Sync", "lfo3Sync", "lfo4Sync",
         "tuneKey", "tuneScale", "chordMode", "velSens"}
LOG = {"cutoff", "gSize", "density", "stretch", "decay", "damp", "attack", "releaseEnv", "decayEnv", "lfoRate", "echoTime",
       "hpf", "lpf", "gRelease", "fDecay", "fAttack", "fRelease", "rndRate", "lfo1Rate", "lfo2Rate", "lfo3Rate", "lfo4Rate", "glide"}
RARE = {"chord", "scale", "shimPitch", "spaceType", "vowel", "echoDiv", "octA", "octB", "semiB", "unisonA", "unisonB",
        "transpose", "arpMode", "arpRate", "arpOct", "lfo1Shape", "lfo2Shape", "lfo3Shape", "lfo4Shape", "lfo1Div", "lfo2Div",
        "lfo3Div", "lfo4Div"}
# safety ceilings on top of the parameter ranges
CAP = {"echoFb": 0.82, "reso": 0.78, "shimmer": 0.85, "tapeHiss": 0.5, "tapeCrackle": 0.5, "noise": 0.6, "decay": 45.0}

# parameters worth moving, per plug-in (besides what the parent already sets)
POOL = {
    "synth": ["waveA", "waveB", "detuneA", "unisonA", "levelB", "semiB", "sub", "oscDrift", "cutoff", "reso",
              "fEnv", "lfoRate", "lfoDepth", "attack", "releaseEnv", "gSize", "density", "stretch", "posScatter", "spread", "drift",
              "harmony", "chord", "scale", "formant", "vowel", "vowelAmt", "motion", "mix", "decay", "vSize", "damp", "shimmer",
              "vMod", "tapeWow", "tapeFlutter", "tapeSat", "tapeAge", "echoMix", "echoFb", "echoTone", "spaceType", "one"],
    "fx": ["gSize", "density", "stretch", "position", "posScatter", "spread", "drift", "harmony", "transpose", "pitchScatter",
           "chord", "scale", "formant", "fWidth", "vowel", "vowelAmt", "shiftHz", "warp", "blur", "thresh", "gRange", "tilt",
           "motion", "tame", "mix", "decay", "vSize", "damp", "shimmer", "vMod", "hpf", "lpf", "tapeWow", "tapeFlutter",
           "tapeSat", "tapeAge", "echoMix", "echoTime", "echoDiv", "echoFb", "echoTone", "echoWow", "spaceType", "direct", "one"],
}
# category character that variations must keep
KEEP = {
    ("synth", "Bass"): {"octA": (-2, 0)}, ("synth", "Lead"): {"attack": (0.001, 0.6)}, ("synth", "Pluck"): {"attack": (0.001, 0.08), "sustain": (0, 0.4)},
    ("synth", "Keys"): {"attack": (0.001, 0.3)}, ("synth", "Arp"): {"arpOn": (1, 1)}, ("fx", "Freeze"): {},
    ("synth", "Drone"): {"attack": (0.5, 10)}, ("synth", "Pad"): {"attack": (0.3, 10)},
}
MODULES = {
    "echo": {"echoMix": (0.12, 0.35), "echoFb": (0.3, 0.65), "echoDiv": [2, 3, 4, 5], "echoTone": (0.3, 0.7)},
    "tape": {"tapeWow": (0.08, 0.4), "tapeFlutter": (0.05, 0.3), "tapeSat": (0.1, 0.45), "tapeAge": (0.1, 0.5)},
    "shimmer": {"shimmer": (0.3, 0.7), "shimPitch": [0, 0, 1, 2], "decay": (12, 30)},
    "grain": {"density": (20, 70), "posScatter": (0.2, 0.6), "pitchScatter": (0.1, 0.6), "gSize": (120, 600)},
    "formant": {"vowel": (0, 4), "vowelAmt": (0.3, 0.8), "formant": (-4, 5)},
    "motion": {"motion": (0.4, 0.85), "lfoDepth": (0.2, 0.5), "lfoRate": (0.04, 0.4)},
    "dark": {"damp": (1200, 3500), "lpf": (2500, 8000)},
}
MODS_FOR = {"synth": ["echo", "tape", "shimmer", "grain", "formant", "motion", "dark"],
            "fx": ["echo", "tape", "shimmer", "grain", "formant", "motion", "dark"]}

# ---- names
ADJ = """Amber Ashen Azure Bleached Blue Bronze Burnt Calm Cobalt Cold Copper Crimson Crystal Dawn Deep Distant Drifting Dusky
Dusty Dying Echoing Ember Endless Faded Faint Fallen Feathered Floating Foggy Forgotten Fractured Frozen Gentle Ghost Gilded
Glacial Golden Grey Hazy Hidden Hollow Hushed Icy Indigo Inner Iron Ivory Jade Last Late Liquid Lonely Long Lost Low Lunar
Midnight Misty Molten Mossy Muted Nocturnal Northern Obsidian Old Opal Pale Patient Pearl Polar Quiet Rainy Restless Rising
Rusty Sacred Salt Sea Secret Silent Silver Slow Smoky Soft Solar Sombre Static Still Stone Submerged Sunken Tidal Twilight
Umber Velvet Violet Warm Wasted Weathered White Wild Winter Woven Worn Yellow""".split()
NOUNS = {
    "Pad": "Horizon Bloom Veil Canopy Meadow Haze Cloud Halo Lantern Garden Field Shore Window Glow Silk Prayer Hymn Choir Dream Season".split(),
    "Drone": "Monolith Engine Tower Cavern Abyss Vault Pylon Turbine Hull Bunker Reactor Furnace Crypt Well Signal Mass Pulse Current Core Hum".split(),
    "Texture": "Grain Static Fabric Lattice Mesh Dust Sand Gravel Moss Bark Thread Weave Ash Rust Frost Lichen Pollen Silt Shard Fibre".split(),
    "Keys": "Piano Bells Celesta Organ Mallets Chimes Felt Keys Harp Glass Music Box Tines Rhodes Clavier Dulcimer Gamelan Toy Keys Carillon Kalimba Marimba".split(),
    "Atmos": "Weather Fog Rain Wind Tide Storm Aurora Dusk Dawn Night Sky Breath Air Mist Air Current Drizzle Snowfall Heat Haze Overcast Twilight".split(),
    "Bass": "Bass Sub Floor Rumble Root Ground Undertow Bedrock Depth Keel Anchor Pressure Weight Low End Foundation Basement Cellar".split(),
    "Arp": "Sequence Cycle Pattern Steps Circuit Loop Orbit Carousel Machine Clockwork Ladder Spiral Pulse Run Wheel Ticker".split(),
    "Cinematic": "Title Finale Reveal Aftermath Exodus Requiem Odyssey Overture Frontier Descent Ascent Prologue Epilogue Credits Siege Arrival".split(),
    "Lead": "Lead Voice Line Whistle Signal Call Beam Ray Melody Song Cry Flute Siren Solo".split(),
    "Pluck": "Pluck Harp Strings Drops Pizzicato Koto Plink Pebbles Raindrops Kalimba Dew Sparks Seeds Taps".split(),
    "Lo-Fi": "Cassette Tape Radio VHS Dictaphone Answering Machine Walkman Polaroid Postcard Memory Reel Broadcast Jukebox Attic".split(),
    "Experimental": "Anomaly Glitch Mutation Artefact Fault Paradox Specimen Prototype Error Static Fracture Machine Mirage Ritual Theory".split(),
    "Vocal": "Choir Voices Chant Hymn Breath Whisper Psalm Vowels Mantra Lullaby Prayer Hum Aria Canticle".split(),
    "Cloud": "Cloud Haze Swarm Dust Mist Plume Fog Nimbus Pollen Spray Vapour Smoke Fume Drift".split(),
    "Space": "Hall Chamber Cathedral Cave Dome Canyon Room Nave Atrium Cistern Silo Tunnel Crypt Vault Valley".split(),
    "Spectral": "Prism Spectrum Mirror Refraction Lens Rainbow Filter Scanner Ghost Shadow Mirage Ray Wavefront Lattice".split(),
    "Character": "Colour Patina Grit Varnish Lacquer Bruise Glaze Warmth Bite Fuzz Edge Grain Wash".split(),
    "Freeze": "Freeze Stillness Frost Icefield Glacier Permafrost Statue Snapshot Stasis Pause Moment Amber Crystal".split(),
    "Echo": "Echo Repeat Return Reflection Ripple Canyon Call Answer Delay Rebound Stairs Corridor Pingback".split(),
    "Tape": "Tape Reel Spool Cassette Splice Loop Warble Hiss Dub Archive Leader Capstan".split(),
    "Guitar": "Strings Fretboard Shimmer Swell Volume Swell Ebow Bloom Chime Feedback Drone String Bridge Pickup".split(),
    "Drums": "Room Kit Smear Hit Skins Cymbal Wash Thunder Toms Snare Bloom Pulse Machine Clatter".split(),
}
FX_VOCAL_NOUNS = "Choir Voices Chant Breath Whisper Halo Vowels Mantra Hum Aria Ghost Throat".split()
FX_CINE_NOUNS = "Title Finale Reveal Aftermath Requiem Odyssey Overture Frontier Descent Ascent Prologue Epilogue Trailer Siege".split()

used_names = set()
for kind in ("synth", "fx"):
    for n, c, v in handmade[kind]:
        used_names.add(n.lower())

def make_name(kind, cat):
    nouns = NOUNS.get(cat, NOUNS["Atmos"])
    if kind == "fx" and cat == "Vocal": nouns = FX_VOCAL_NOUNS
    if kind == "fx" and cat == "Cinematic": nouns = FX_CINE_NOUNS
    for _ in range(400):
        n = rng.choice(ADJ) + " " + rng.choice(nouns)
        if len(n) <= 22 and n.lower() not in used_names:
            used_names.add(n.lower()); return n
    raise RuntimeError("names exhausted for " + cat)

def clamp(pid, v):
    d = defs[pid]
    lo, hi = d["min"], d["max"]
    if pid in CAP: hi = min(hi, CAP[pid])
    v = max(lo, min(hi, v))
    if d["step"] >= 1 or d["nch"] > 0: v = round(v)
    return v

def nudge(pid, v):
    d = defs[pid]
    lo, hi = d["min"], d["max"]
    if d["nch"] > 0 or pid in RARE:
        if pid in ("octA", "octB"): return clamp(pid, v + rng.choice([-1, 1]))
        if pid == "semiB": return clamp(pid, rng.choice([0, 3, 4, 5, 7, 12, -5, -12]))
        if pid in ("unisonA", "unisonB"): return clamp(pid, rng.choice([1, 3, 5, 7]))
        if pid == "transpose": return clamp(pid, rng.choice([-12, -5, 0, 0, 7, 12]))
        if d["nch"] > 0: return float(rng.randrange(d["nch"]))
        return clamp(pid, v + rng.choice([-1, 1]))
    if pid in LOG and lo > 0:
        return clamp(pid, v * math.exp(rng.gauss(0, 0.45)))
    if pid in ("waveA", "waveB"): return clamp(pid, v + rng.gauss(0, 0.7))
    return clamp(pid, v + rng.gauss(0, 0.18 * (hi - lo)))

def keep_character(kind, cat, vals):
    for pid, (lo, hi) in KEEP.get((kind, cat), {}).items():
        vals[pid] = clamp(pid, min(hi, max(lo, vals.get(pid, defs[pid]["def"]))))
    return vals

def variation(kind, cat, parent):
    vals = dict(parent)
    vals.pop("out", None)
    cand = sorted(p for p in set(list(parent.keys()) + POOL[kind]) if p in defs and p not in FIXED)
    n = rng.randint(4, 8)
    for pid in rng.sample(cand, min(n, len(cand))):
        if pid in RARE and rng.random() < 0.6: continue
        vals[pid] = nudge(pid, vals.get(pid, defs[pid]["def"]))
    if rng.random() < 0.45:   # switch in one extra module
        mod = MODULES[rng.choice(MODS_FOR[kind])]
        for pid, r in mod.items():
            vals[pid] = clamp(pid, rng.choice(r) if isinstance(r, list) else rng.uniform(*r))
    return keep_character(kind, cat, vals)

def hybrid(kind, cat, a, b):
    vals = {}
    for pid in sorted(set(a) | set(b)):
        if pid == "out" or pid not in defs: continue
        va, vb = a.get(pid, defs[pid]["def"]), b.get(pid, defs[pid]["def"])
        d = defs[pid]
        if d["nch"] > 0 or d["bool"] or pid in RARE or pid in FIXED: vals[pid] = va if rng.random() < 0.5 else vb
        else:
            t = rng.uniform(0.25, 0.75)
            vals[pid] = clamp(pid, math.exp(math.log(va) * (1 - t) + math.log(vb) * t) if (pid in LOG and va > 0 and vb > 0) else va * (1 - t) + vb * t)
    return keep_character(kind, cat, vals)

def fmt(v):
    v = round(v, 3)
    if abs(v - round(v)) < 1e-6: return str(int(round(v)))
    return ("%.3f" % v).rstrip("0").rstrip(".") + "f"

out = ["#pragma once",
       "// GENERATED by tools/gen_presets.py from the hand-made presets in FactoryPresets.h. Do not edit by hand.",
       "// Variations and hybrids within each category; \"out\" = loudness trim measured with drone_preset_tool.",
       "// Included by FactoryPresets.h after PresetDef is declared.", "", "namespace drone", "{"]
count = {}
for kind in ("synth", "fx"):
    byCat = {}
    for n, c, v in handmade[kind]:
        byCat.setdefault(c, []).append(v)
    rows = []
    for cat, total in TARGET[kind].items():
        parents = byCat.get(cat, [])
        if not parents: continue
        need = total - len(parents)
        for _ in range(max(0, need)):
            if len(parents) >= 2 and rng.random() < 0.35:
                a, b = rng.sample(parents, 2); vals = hybrid(kind, cat, a, b)
            else:
                vals = variation(kind, cat, rng.choice(parents))
            name = make_name(kind, cat)
            t = trims.get((kind, name))
            if t is not None and t[0] == "drop": continue
            vals["out"] = float(t[0]) if t is not None else 0.0
            for quiet in ("noise", "tapeHiss", "tapeCrackle"):   # no preset starts with a noise floor
                if quiet in vals or quiet in defs and kind == "synth" and quiet == "noise": vals[quiet] = 0.0
            rows.append((name, cat, vals))
    count[kind] = len(rows)
    fn = "synthPresetsExtra" if kind == "synth" else "fxPresetsExtra"
    out.append("inline std::vector<PresetDef> %s()" % fn)
    out.append("{")
    out.append("    return {")
    for name, cat, vals in rows:
        items = ", ".join('{ "%s", %s }' % (k, fmt(v)) for k, v in sorted(vals.items(), key=lambda kv: (kv[0] != "out", kv[0])))
        out.append('        { "%s", "%s", { %s } },' % (name.replace('"', ""), cat, items))
    out.append("    };")
    out.append("}")
    out.append("")
out.append("} // namespace drone")
open(OUT, "w").write("\n".join(out) + "\n")
print("generated", count)
