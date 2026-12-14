#pragma once
// One-line descriptions shown in the info bar when hovering a control.
#include <map>
#include <string>

namespace drone
{
inline const char* paramInfo (const std::string& id)
{
    static const std::map<std::string, const char*> m {
        { "waveA", "Oscillator A waveform: morphs continuously from sine to triangle, saw and square." },
        { "levelA", "Oscillator A level." }, { "octA", "Oscillator A octave." },
        { "unisonA", "Oscillator A unison voices (stacked, detuned and spread in stereo)." },
        { "detuneA", "Oscillator A unison detune in cents." },
        { "waveB", "Oscillator B waveform: sine to triangle, saw and square." }, { "levelB", "Oscillator B level." },
        { "octB", "Oscillator B octave." }, { "semiB", "Oscillator B interval in semitones (7 = fifth)." },
        { "unisonB", "Oscillator B unison voices." }, { "detuneB", "Oscillator B unison detune in cents." },
        { "sub", "Sub oscillator one octave below oscillator A." }, { "noise", "Noise level." },
        { "noiseColor", "Noise colour: dark rumble to bright hiss." }, { "oscDrift", "Analog pitch drift of the oscillators." },
        { "cutoff", "Low-pass filter cutoff." }, { "reso", "Filter resonance." }, { "fEnv", "How far the filter envelope opens (or closes) the filter." },
        { "lfoRate", "Speed of the built-in filter LFO." }, { "lfoDepth", "Depth of the built-in filter LFO." },
        { "attack", "Amp envelope attack time." }, { "decayEnv", "Amp envelope decay time." }, { "sustain", "Amp envelope sustain level." },
        { "releaseEnv", "Amp envelope release time." }, { "ampCurve", "Shape of the amp envelope segments: log, linear or exponential." },
        { "velSens", "How strongly key velocity affects the level." },
        { "fAttack", "Filter envelope attack." }, { "fDecay", "Filter envelope decay." }, { "fSustain", "Filter envelope sustain." },
        { "fRelease", "Filter envelope release." }, { "fCurve", "Shape of the filter envelope segments." },
        { "voiceMode", "Poly: chords. Mono: one note, retriggers. Legato: one note, glides without retriggering." },
        { "glide", "Portamento time between notes." },
        { "arpOn", "Arpeggiator on/off (follows the host tempo)." }, { "arpMode", "Arpeggiator note order." },
        { "arpRate", "Arpeggiator step length." }, { "arpOct", "Octave range of the arpeggio." }, { "arpGate", "Length of each arpeggio note." },
        { "arpLatch", "Keeps the arpeggio running after the keys are released." },
        { "chordMode", "Every key plays a whole chord." },
        { "smpLevel", "Level of the imported sample (sample oscillator)." }, { "smpStart", "Start position inside the sample (loops from here)." },
        { "smpLoop", "Loop the sample while the key is held." }, { "smpRoot", "Original pitch of the sample." },
        { "freeze", "Freeze the capture buffer: the grains keep reading the frozen moment." },
        { "capLen", "Length of the live capture buffer." }, { "direct", "Unprocessed signal level inside the grain stage." },
        { "gSize", "Grain length." }, { "density", "Grains per second." }, { "stretch", "How slowly the read head travels through frozen audio." },
        { "position", "Read position inside the buffer." }, { "posScatter", "Random spread of grain positions." },
        { "spread", "Stereo spread of the grains." }, { "drift", "Slow wandering of the read position." },
        { "harmony", "Probability that a grain is shifted to a chord tone." }, { "transpose", "Transposes all grains." },
        { "pitchScatter", "Random pitch per grain, locked to the scale." }, { "chord", "Chord used by the grain harmonizer." },
        { "scale", "Scale used by the grain pitch jitter." },
        { "formant", "Formant shift: changes the vocal character without changing the pitch." },
        { "fWidth", "Smoothing of the spectral envelope used for formant shifting." },
        { "vowel", "Vowel filter: morphs A-E-I-O-U." }, { "vowelAmt", "Amount of the vowel filter." },
        { "tuneAmt", "Pitchmap: pulls every partial to the nearest note of the scale." }, { "tuneKey", "Pitchmap key." },
        { "tuneScale", "Pitchmap scale." }, { "tuneFormant", "Keeps the original formants while retuning." },
        { "shiftHz", "Frequency shift in Hz: moves all partials by the same amount (inharmonic)." },
        { "warp", "Spectral warp: stretches or compresses the partials (bell-like)." },
        { "fftSize", "FFT size: small = tight timing, large = fine frequency detail." },
        { "blur", "Spectral blur: smears the spectrum over time." }, { "specFreeze", "Spectral freeze: holds the current spectrum forever." },
        { "thresh", "Spectral gate threshold." }, { "gRange", "How much quiet bins are attenuated." }, { "tilt", "Threshold tilt over frequency." },
        { "motion", "A slowly travelling wave in the gate threshold: makes the spectrum breathe." },
        { "tame", "Softens fast transients per frequency bin." }, { "gRelease", "Gate release time." },
        { "echoMix", "Tape echo level." }, { "echoTime", "Echo time in ms (when sync is off)." }, { "echoSync", "Sync the echo to the host tempo." },
        { "echoDiv", "Echo note value when synced." }, { "echoFb", "Echo repeats (feedback)." }, { "echoTone", "Tone of the repeats: dark to bright." },
        { "echoWow", "Tape wow on the repeats." },
        { "mix", "Reverb level." }, { "decay", "Reverb decay time." }, { "vSize", "Room size." }, { "damp", "High-frequency damping of the tail." },
        { "shimmer", "Pitch-shifted feedback in the reverb (shimmer)." }, { "shimPitch", "Shimmer interval." }, { "vMod", "Modulation of the reverb tail." },
        { "infinite", "Infinite reverb: the tail never decays." }, { "spaceType", "Hall, Plate, Room or Cathedral." },
        { "duck", "Ducks echo and reverb while the input (or sidechain) is playing." }, { "duckSrc", "What drives the ducking: input or sidechain." },
        { "tapeWow", "Slow tape speed wobble." }, { "tapeFlutter", "Fast tape speed flutter." }, { "tapeSat", "Tape saturation (oversampled)." },
        { "tapeHiss", "Tape hiss." }, { "tapeCrackle", "Vinyl crackle." }, { "tapeAge", "Worn tape: loses highs and lows." },
        { "hpf", "Output high-pass filter." }, { "lpf", "Output low-pass filter." },
        { "one", "drONE: instrument = raw synth vs. grain cloud, FX = dry vs. wet." }, { "out", "Output level." },
        { "quality", "Eco saves CPU, Ultra uses 4x oversampling on the tape stage." },
        { "rndRate", "Speed of the random modulation source." }, { "rndSmooth", "Smoothness of the random modulation." },
        { "macro1", "BLOOM: opens up the space (mix, decay, shimmer)." }, { "macro2", "MOTION: more movement (gate motion, drift, reverb modulation)." },
        { "macro3", "DARK: closes the output filter and damping." }, { "macro4", "TEXTURE: smaller, more scattered grains." },
    };
    auto it = m.find (id);
    if (it != m.end()) return it->second;
    if (id.rfind ("lfo", 0) == 0) return "LFO settings. Drag the LFO jack onto any knob to modulate it.";
    if (id.rfind ("mod", 0) == 0) return "Modulation slot: source, target and amount.";
    return "";
}
} // namespace drone
