#pragma once
// The three looks of drONE. Every plug-in binary is built for one of them (DRONE_SERIES); the sound,
// the parameters and the presets are the same in all of them.
//   Analog: the hardware synth panel (the original drONE)
//   Ink:    a Rorschach print on paper over moss; every preset has its own print. Day and night skin.
//   Mythic: a misty forest behind frosted glass; a glowing sigil that moves with the sound.
#include <juce_gui_basics/juce_gui_basics.h>

namespace drone
{
enum class Series { Analog = 0, Ink = 1, Mythic = 2 };

/** Series of this binary (set once by the processor; the tools can switch it). */
inline Series& currentSeries() { static Series s = Series::Analog; return s; }
inline bool inkSeries()    { return currentSeries() == Series::Ink; }
inline bool mythicSeries() { return currentSeries() == Series::Mythic; }

inline juce::String seriesName (Series s)
{
    return s == Series::Ink ? "Ink" : (s == Series::Mythic ? "Mythic" : "Analog");
}

/** "drONE Analog", "drONE Ink FX", "drONE Mythic Lite", "drONE Analog FX Lite" ... */
inline juce::String productName (Series s, bool synth, bool lite)
{
    return "drONE " + seriesName (s) + (synth ? "" : " FX") + (lite ? " Lite" : "");
}

/** Pre-rendered backgrounds of the Ink and Mythic panels (empty image in the Analog builds).
    Names: ink_synth_day, ink_synth_night, ink_fx_day, ink_fx_night, ink_lite_day, ink_lite_night,
    myth_synth, myth_fx, myth_lite. Decoded once, then shared. */
juce::Image seriesImage (const juce::String& name);

/** Embedded type faces: Inter (Ink series) and Cardo (Mythic series). nullptr in the Analog builds. */
juce::Typeface::Ptr seriesTypeface (bool serif, bool bold, bool italic = false);
} // namespace drone
