#pragma once
// Chord expander + arpeggiator (host-tempo synced). JUCE-free: works on a simple event list.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "DspUtil.h"

namespace nw
{
struct NoteEvt { int pos; int note; float vel; bool on; };

inline const std::vector<std::vector<int>>& chordShapes()
{   // Off, Octave, Fifth, Major, Minor, Sus2, Sus4, Maj7, Min7, Add9, Min9
    static const std::vector<std::vector<int>> c { { 0 }, { 0, 12 }, { 0, 7 }, { 0, 4, 7 }, { 0, 3, 7 }, { 0, 2, 7 }, { 0, 5, 7 },
                                                   { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 4, 7, 14 }, { 0, 3, 7, 10, 14 } };
    return c;
}

/** Expands every note into a chord (same intervals on note-off). */
inline void expandChords (std::vector<NoteEvt>& ev, int chordIdx)
{
    if (chordIdx <= 0) return;
    const auto& sh = chordShapes()[(size_t) std::clamp (chordIdx, 0, (int) chordShapes().size() - 1)];
    std::vector<NoteEvt> out; out.reserve (ev.size() * sh.size());
    for (auto& e : ev)
        for (int iv : sh)
            if (e.note + iv < 128) out.push_back ({ e.pos, e.note + iv, e.vel, e.on });
    ev.swap (out);
}

struct ArpParams { bool on = false; int mode = 0; float stepBeats = 0.5f; int octaves = 1; float gate = 0.8f; bool latch = false; };

class Arp
{
public:
    static float divisionBeats (int idx)
    {   // 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
        static const float b[] { 4.0f, 2.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f };
        return b[std::clamp (idx, 0, 7)];
    }

    void reset() { held.clear(); sounding = -1; offCountdown = 0; stepCount = 0; free = 0; lastStep = -1; anyKeyDown = 0; }

    /** in: events of this block (sorted by pos). out: events to send to the synth. */
    void process (const std::vector<NoteEvt>& in, std::vector<NoteEvt>& out, int n, double sr, double ppqStart, double bpm, bool playing, const ArpParams& p)
    {
        out.clear();
        if (! p.on)
        {
            if (sounding >= 0) { out.push_back ({ 0, sounding, 0.0f, false }); sounding = -1; }
            held.clear(); anyKeyDown = 0;
            out = in;
            return;
        }
        size_t ei = 0;
        const double spb = 60.0 / std::max (20.0, bpm) * sr;            // samples per beat
        const double stepSamples = spb * p.stepBeats;
        for (int i = 0; i < n; ++i)
        {
            while (ei < in.size() && in[ei].pos <= i)
            {
                const auto& e = in[ei++];
                if (e.on)
                {
                    if (p.latch && anyKeyDown == 0) held.clear();
                    ++anyKeyDown;
                    if (std::find_if (held.begin(), held.end(), [&] (auto& h) { return h.first == e.note; }) == held.end() && held.size() < 32)
                        held.push_back ({ e.note, e.vel });
                }
                else
                {
                    anyKeyDown = std::max (0, anyKeyDown - 1);
                    if (! p.latch) held.erase (std::remove_if (held.begin(), held.end(), [&] (auto& h) { return h.first == e.note; }), held.end());
                }
            }
            // step clock: host position when playing, internal otherwise
            bool trigger = false;
            if (playing)
            {
                const double ppq = ppqStart + (double) i / spb;
                const long step = (long) std::floor (ppq / p.stepBeats + 1e-9);
                if (step != lastStep) { lastStep = step; trigger = true; }
            }
            else
            {
                if (free <= 0.0) { trigger = true; free += stepSamples; }
                free -= 1.0;
                lastStep = -1;
            }
            if (offCountdown > 0 && --offCountdown == 0 && sounding >= 0) { out.push_back ({ i, sounding, 0.0f, false }); sounding = -1; }
            if (trigger)
            {
                if (sounding >= 0) { out.push_back ({ i, sounding, 0.0f, false }); sounding = -1; }
                if (! held.empty())
                {
                    const auto seq = sequence (p);
                    const auto& nv = seq[(size_t) (stepCount++ % (long) seq.size())];
                    out.push_back ({ i, nv.first, nv.second, true });
                    sounding = nv.first;
                    offCountdown = std::max (1, (int) (stepSamples * std::clamp (p.gate, 0.05f, 1.0f)));
                }
                else { stepCount = 0; free = 0; }
            }
        }
    }

private:
    std::vector<std::pair<int, float>> sequence (const ArpParams& p)
    {
        std::vector<std::pair<int, float>> base = held;
        if (p.mode != 4) std::sort (base.begin(), base.end());
        std::vector<std::pair<int, float>> seq;
        for (int o = 0; o < std::clamp (p.octaves, 1, 3); ++o)
            for (auto& h : base) if (h.first + 12 * o < 128) seq.push_back ({ h.first + 12 * o, h.second });
        switch (p.mode)
        {
            case 1: std::reverse (seq.begin(), seq.end()); break;
            case 2: { auto down = seq; std::reverse (down.begin(), down.end()); if (down.size() > 2) seq.insert (seq.end(), down.begin() + 1, down.end() - 1); break; }
            case 3: { for (size_t i = seq.size(); i > 1; --i) std::swap (seq[i - 1], seq[(size_t) (rng.next01() * (float) i) % i]); break; }
            default: break;
        }
        if (seq.empty()) seq.push_back ({ 60, 0.8f });
        return seq;
    }

    std::vector<std::pair<int, float>> held;
    int sounding = -1, offCountdown = 0, anyKeyDown = 0;
    long stepCount = 0, lastStep = -1;
    double free = 0;
    Rng rng;
};
} // namespace nw
