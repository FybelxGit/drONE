// Renders short melody ideas offline, using only drONE / drONE FX sounds.
// usage: drone_melodies <out_dir>   -> writes NN_name.wav (32-bit float), converted to mp3 afterwards
#include "shared/ProcessorBase.h"
#include <juce_audio_formats/juce_audio_formats.h>

static constexpr double SR = 48000.0;
static constexpr int BLOCK = 256;

struct Head : juce::AudioPlayHead
{
    double t = 0, bpm = 90;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setIsPlaying (true);
        p.setPpqPosition (t * bpm / 60.0); p.setTimeInSeconds (t);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

struct Note { double beat, len; int note, vel; };
struct Auto { double beat; const char* id; float value; };

struct Track
{
    int program = 0, fxProgram = -1;
    float gain = 1.0f, fxMix = 1.0f;
    std::vector<std::pair<const char*, float>> params, fxParams;
    std::vector<Note> notes;
    std::vector<Auto> autos;
};

struct Piece { const char* name; double bpm; double beats; std::vector<Track> tracks; };

static void setP (drone::ProcessorBase& p, const char* id, float plain)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

// ---------------------------------------------------------------------------- helpers to write music
static void chord (Track& t, double beat, double len, std::initializer_list<int> ns, int vel = 84) { for (int n : ns) t.notes.push_back ({ beat, len, n, vel }); }
static void line (Track& t, double start, double step, double len, std::initializer_list<int> ns, int vel = 96)
{
    double b = start;
    for (int n : ns) { if (n > 0) t.notes.push_back ({ b, len, n, vel }); b += step; }
}

static std::vector<Piece> pieces()
{
    std::vector<Piece> P;
    {   // 1: Glass Horizon, Eb major, slow pad with a pentatonic bell melody through Shimmer Heaven
        Piece p { "Glass Horizon", 72, 40, {} };
        Track pad; pad.program = 2; pad.gain = 0.8f;
        chord (pad, 0, 7.8, { 51, 58, 62, 65, 70 }); chord (pad, 8, 7.8, { 48, 55, 58, 62, 67 });
        chord (pad, 16, 7.8, { 44, 51, 55, 60, 63 }); chord (pad, 24, 7.8, { 46, 53, 56, 58, 65 }); chord (pad, 32, 7.0, { 51, 58, 62, 65, 70 });
        Track bells; bells.program = 17; bells.fxProgram = 6; bells.gain = 0.9f; bells.fxMix = 0.8f;
        line (bells, 2, 1.0, 0.9, { 75, 77, 79, 0, 82, 79, 77, 0, 75, 74, 70, 0, 72, 74, 75, 0 });
        line (bells, 18, 1.0, 0.9, { 79, 82, 84, 0, 82, 79, 77, 75, 77, 0, 74, 0, 75, 0, 0, 0 });
        Track bass; bass.program = 21; bass.gain = 0.7f;
        for (int i = 0; i < 5; ++i) bass.notes.push_back ({ i * 8.0, 7.5, std::vector<int> { 39, 36, 32, 34, 39 }[(size_t) i], 90 });
        p.tracks = { pad, bells, bass };
        P.push_back (p);
    }
    {   // 2: Night Arp, A minor, one key per bar, chord mode + arpeggiator, through Tape Memory
        Piece p { "Night Arp", 92, 36, {} };
        Track arp; arp.program = 18; arp.fxProgram = 12; arp.gain = 0.45f; arp.fxMix = 0.7f;
        arp.params = { { "arpOn", 1 }, { "arpMode", 2 }, { "arpRate", 5 }, { "arpOct", 2 } };
        const int roots[] { 57, 53, 60, 55, 57, 53, 60, 52 }, modes[] { 4, 3, 3, 3, 4, 3, 3, 3 };
        for (int i = 0; i < 8; ++i) arp.notes.push_back ({ i * 4.0, 3.95, roots[i], 100 });
        Track pad; pad.program = 3; pad.gain = 0.55f;
        const std::vector<std::vector<int>> ch { { 45, 52, 57, 60, 64 }, { 41, 48, 53, 57, 60 }, { 48, 55, 60, 64, 67 }, { 43, 50, 55, 59, 62 } };
        for (int i = 0; i < 8; ++i) for (int n : ch[(size_t) i % 4]) pad.notes.push_back ({ i * 4.0, 3.9, n, 70 });
        Track bass; bass.program = 20; bass.gain = 0.6f;
        const int b[] { 33, 29, 36, 31, 33, 29, 36, 28 };
        for (int i = 0; i < 8; ++i) { bass.notes.push_back ({ i * 4.0, 1.6, b[i], 100 }); bass.notes.push_back ({ i * 4.0 + 2.5, 1.2, b[i], 90 }); }
        for (int i = 0; i < 8; ++i) arp.autos.push_back ({ i * 4.0 - 0.05, "chordMode", (float) modes[i] });
        p.tracks = { arp, pad, bass };
        P.push_back (p);
    }
    {   // 3: Monolith, D dorian drone with a slow voice-like melody through Deep Freeze
        Piece p { "Monolith Dorian", 60, 36, {} };
        Track drone; drone.program = 7; drone.gain = 0.7f;
        chord (drone, 0, 34, { 38, 45, 50 }, 80);
        Track halo; halo.program = 11; halo.gain = 0.45f;
        chord (halo, 4, 14, { 57, 62, 64, 69 }, 70); chord (halo, 18, 14, { 55, 60, 62, 67 }, 70);
        Track voice; voice.program = 13; voice.fxProgram = 7; voice.gain = 0.8f; voice.fxMix = 0.65f;
        line (voice, 6, 2.0, 1.9, { 74, 76, 77, 0, 81, 79, 77, 76, 74, 0, 72, 74, 0, 0 }, 92);
        p.tracks = { drone, halo, voice };
        P.push_back (p);
    }
    {   // 4: Tidal Memory, F lydian 8th-note plucks through Granular Haze, Northern Lights pad
        Piece p { "Tidal Memory", 84, 36, {} };
        Track pl; pl.program = 14; pl.fxProgram = 2; pl.gain = 0.6f; pl.fxMix = 0.6f;
        const int pat[] { 65, 69, 72, 76, 79, 76, 72, 71 }, pat2[] { 62, 65, 69, 72, 74, 72, 69, 67 };
        for (int bar = 0; bar < 8; ++bar)
            for (int i = 0; i < 8; ++i) pl.notes.push_back ({ bar * 4.0 + i * 0.5, 0.45, (bar % 4 < 2 ? pat : pat2)[i] + (bar >= 4 && i == 4 ? 5 : 0), 84 + (i % 2 == 0 ? 12 : 0) });
        Track pad; pad.program = 22; pad.gain = 0.55f;
        chord (pad, 0, 7.9, { 53, 60, 64, 67, 71 }, 70); chord (pad, 8, 7.9, { 50, 57, 62, 65, 69 }, 70);
        chord (pad, 16, 7.9, { 53, 60, 64, 67, 71 }, 70); chord (pad, 24, 7.9, { 55, 62, 67, 71, 74 }, 70);
        Track bass; bass.program = 21; bass.gain = 0.6f;
        for (int i = 0; i < 4; ++i) bass.notes.push_back ({ i * 8.0, 7.8, std::vector<int> { 29, 26, 29, 31 }[(size_t) i], 92 });
        p.tracks = { pl, pad, bass };
        P.push_back (p);
    }
    {   // 5: Vowel Hymn, C major hymn on the vowel organ through Pitchmap Choir, music-box melody
        Piece p { "Vowel Hymn", 66, 36, {} };
        Track org; org.program = 27; org.fxProgram = 15; org.gain = 0.6f; org.fxMix = 0.75f;
        const std::vector<std::vector<int>> ch { { 48, 55, 60, 64 }, { 45, 52, 57, 60 }, { 41, 53, 57, 60 }, { 43, 50, 55, 59 },
                                                  { 48, 55, 60, 64 }, { 41, 48, 57, 60 }, { 43, 50, 55, 62 }, { 48, 55, 60, 64 } };
        for (int i = 0; i < 8; ++i) for (int n : ch[(size_t) i]) org.notes.push_back ({ i * 4.0, 3.9, n, 80 });
        Track box; box.program = 19; box.gain = 0.7f;
        line (box, 0, 1.0, 0.9, { 76, 74, 72, 74, 76, 76, 76, 0, 74, 74, 74, 0, 76, 79, 79, 0,
                                  76, 74, 72, 74, 76, 76, 76, 76, 74, 74, 76, 74, 72, 0, 0, 0 }, 90);
        Track bass; bass.program = 10; bass.gain = 0.5f;
        chord (bass, 0, 32, { 36 }, 80);
        p.tracks = { org, box, bass };
        P.push_back (p);
    }
    return P;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "/tmp/melodies");
    out.createDirectory();
    int idx = 1;
    for (auto& piece : pieces())
    {
        Head head; head.bpm = piece.bpm;
        const double secPerBeat = 60.0 / piece.bpm;
        const double total = piece.beats * secPerBeat + 6.0;      // reverb tail
        const int nTotal = (int) (total * SR);
        juce::AudioBuffer<float> mix (2, nTotal); mix.clear();

        for (auto& tr : piece.tracks)
        {
            drone::ProcessorBase syn (true);
            syn.setPlayConfigDetails (0, 2, SR, BLOCK); syn.setPlayHead (&head); syn.prepareToPlay (SR, BLOCK);
            syn.setCurrentProgram (tr.program);
            for (auto& [id, v] : tr.params) setP (syn, id, v);
            std::unique_ptr<drone::ProcessorBase> fx;
            if (tr.fxProgram >= 0)
            {
                fx = std::make_unique<drone::ProcessorBase> (false);
                fx->setPlayConfigDetails (2, 2, SR, BLOCK); fx->setPlayHead (&head); fx->prepareToPlay (SR, BLOCK);
                fx->setCurrentProgram (tr.fxProgram);
                for (auto& [id, v] : tr.fxParams) setP (*fx, id, v);
            }
            juce::AudioBuffer<float> b (2, BLOCK), d (2, BLOCK);
            for (int pos = 0; pos < nTotal; pos += BLOCK)
            {
                const int n = std::min (BLOCK, nTotal - pos);
                head.t = pos / SR;
                for (auto& a : tr.autos)
                {
                    const int at = (int) std::lround (std::max (0.0, a.beat) * secPerBeat * SR);
                    if (at >= pos && at < pos + n) setP (syn, a.id, a.value);
                }
                juce::MidiBuffer midi;
                for (auto& nt : tr.notes)
                {
                    const int on = (int) std::lround (nt.beat * secPerBeat * SR), off = (int) std::lround ((nt.beat + nt.len) * secPerBeat * SR);
                    if (on >= pos && on < pos + n) midi.addEvent (juce::MidiMessage::noteOn (1, nt.note, (juce::uint8) nt.vel), on - pos);
                    if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.note), off - pos);
                }
                b.setSize (2, n, false, false, true); b.clear();
                syn.processBlock (b, midi);
                if (fx)
                {
                    d.makeCopyOf (b, true);
                    juce::MidiBuffer none;
                    fx->processBlock (b, none);
                    for (int ch = 0; ch < 2; ++ch) { b.applyGain (ch, 0, n, tr.fxMix); b.addFrom (ch, 0, d, ch, 0, n, 1.0f - tr.fxMix); }
                }
                for (int ch = 0; ch < 2; ++ch) mix.addFrom (ch, pos, b, ch, 0, n, tr.gain);
            }
        }
        const float peak = mix.getMagnitude (0, nTotal);
        if (peak > 0) mix.applyGain (0.89f / peak);
        // gentle fade at the very end
        mix.applyGainRamp (nTotal - (int) SR, (int) SR, 1.0f, 0.0f);
        const auto name = juce::String (idx).paddedLeft ('0', 2) + " " + piece.name;
        auto f = out.getChildFile (name + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        if (auto os = f.createOutputStream())
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), SR, 2, 32, {}, 0)))
            { os.release(); w->writeFromAudioSampleBuffer (mix, 0, nTotal); }
        std::printf ("%s: %.1f s, raw peak %.2f\n", name.toRawUTF8(), total, peak);
        ++idx;
    }
    return 0;
}
