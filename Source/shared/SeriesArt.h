#pragma once
// Artwork of the Ink and Mythic series that is computed from the sound:
//   Ink:    every preset has its own mirrored ink print. Its shape comes from the sound ("sound DNA":
//           brightness, space, grain, harmony, release) and from the preset name (the random seed).
//           While a sound is being changed the print is still wet (soft); saving or loading prints it.
//           The last notes leave small mirrored drops that fade.
//   Mythic: a glowing sigil per preset; its wings open with the level, the curls follow the brightness,
//           the tendrils the release, and every grain is a firefly.
#include "ProcessorBase.h"
#include "DroneLookAndFeel.h"

namespace drone
{
/** The clock the moving art runs on (seconds). Real time in the plug-in; video tools set their own. */
inline std::function<double()>& artClock()
{
    static std::function<double()> c = [] { return juce::Time::getMillisecondCounterHiRes() / 1000.0; };
    return c;
}

struct PrintDNA
{
    float bright = 0.5f, space = 0.5f, grain = 0.5f, harmony = 0.3f, release = 0.5f;
    float distance (const PrintDNA& o) const
    {
        return std::abs (bright - o.bright) + std::abs (space - o.space) + std::abs (grain - o.grain)
             + std::abs (harmony - o.harmony) + std::abs (release - o.release);
    }
};

/** The sound DNA of the current settings (all values 0..1). */
PrintDNA printDNA (juce::AudioProcessorValueTreeState&, bool synth);
/** The sound DNA of a factory preset (plain values, everything else at its default) without loading it. */
PrintDNA presetDNA (juce::AudioProcessorValueTreeState&, bool synth, const std::vector<std::pair<const char*, float>>& values);
juce::uint32 printSeed (const juce::String& presetName);
/** Ink colour per preset category (all still read as black on paper / white on black paper). */
juce::Colour categoryInk (const juce::String& category, bool night);
/** The mirrored print as an ARGB image (w x h) in the given ink. */
juce::Image renderInkPrint (const PrintDNA&, juce::uint32 seed, int w, int h, juce::Colour ink);

/** Ink series logo: a round ink blot with a light eye, then "drONE" (and "FX"). Returns the width used. */
float drawInkLogo (juce::Graphics&, juce::Point<float> topLeft, float height, juce::Colour ink, juce::Colour paper, bool fx);

/** The print with depth: a soft shadow on the paper, darker rims, a glossy wet highlight (Ink series). */
juce::Image shadeInkPrint (const juce::Image& flat, juce::Colour ink);

/** Symmetric moth / antler shaped sigil. */
class Sigil
{
public:
    explicit Sigil (juce::uint32 seed);
    /** open: wing spread (level), curl: rolled ends (brightness), tendril: hanging threads (release); all around 1 */
    juce::Path path (juce::Point<float> c, float w, float h, float open, float curl, float tendril) const;
private:
    struct Stroke { std::vector<juce::Point<float>> pts; int kind; };   // 0 wing, 1 tendril, 2 filigree
    std::vector<Stroke> strokes;
};

/** The centre piece of an Ink / Mythic panel (in place of the oscilloscope / the dust logo of the Lite versions). */
class CentreArt
{
public:
    CentreArt (ProcessorBase& p, bool liteVersion);
    /** call at ~30 Hz; grains: new grain events (x = position 0..1, y = pitch -1..1) */
    void tick (const std::vector<juce::Point<float>>& grains);
    void paint (juce::Graphics&, juce::Rectangle<float> area, const Palette&);
    bool isWet() const noexcept { return wet; }
private:
    juce::String currentName() const;
    juce::String currentCategory() const;
    void reprint (bool crisp, const Palette&);

    ProcessorBase& proc;
    const bool lite;
    PrintDNA dna, savedDNA, printedDNA;
    juce::String name;
    juce::uint32 seed = 1;
    bool wet = false, needPrint = true, printCrisp = true;
    juce::Image print;
    juce::Rectangle<int> printSize;
    juce::Colour printInk;
    double lastPrint = 0.0, t = 0.0, lastTick = 0.0;
    float level = 0.0f, prevLevel = 0.0f;
    struct Drop { float x, y, r, life; juce::uint32 s; };
    std::vector<Drop> drops;          // Ink: the last three notes
    std::array<bool, 128> held {};
    struct Fly { float x, y, vx, vy, life; };
    std::vector<Fly> flies;           // Mythic: grains
    std::unique_ptr<Sigil> sigil;
    float open = 1.0f, curl = 1.0f, tendril = 1.0f;
};
} // namespace drone
