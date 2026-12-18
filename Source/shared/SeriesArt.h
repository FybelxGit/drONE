#pragma once
// Artwork of the Ink and Mythic series that is computed from the sound:
//   Ink:    every preset has its own mirrored ink print. Its shape comes from the sound ("sound DNA":
//           brightness, space, grain, harmony, release) and from the preset name (the random seed).
//           While a sound is being changed the print is still wet (soft); saving or loading prints it.
//           The last notes leave small mirrored drops that fade. The ink is never still: changes soak in,
//           the print flows slowly and beads of ink run down even when nothing is played.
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
    void reprint (bool crisp, const Palette&, float morphSeconds);
    void updateMorph (double now);
    void warpInto (int w, int h, double now);

    ProcessorBase& proc;
    const bool lite;
    PrintDNA dna, savedDNA, printedDNA;
    juce::String name;
    juce::uint32 seed = 1;
    bool wet = false, needPrint = true, printCrisp = true, nameChanged = true;
    // Ink: the print as it looks now (base), the two ends of a running change (from -> to), and the frame on screen
    juce::Image base, from, to, frame;
    std::vector<float> soak;          // order in which a new print soaks in (middle first, ragged)
    double morphT0 = -1.0; float morphDur = 0.4f;
    juce::Rectangle<int> printSize;
    juce::Colour printInk;
    double lastPrint = 0.0, t = 0.0, lastTick = 0.0, nextBead = 1.5;
    float level = 0.0f, prevLevel = 0.0f, wetness = 0.0f;
    struct Drop { float x, y, r, life; juce::uint32 s; float age = 0.0f, vy = 0.0f, y0 = 0.0f, fade = 5.0f; };
    std::vector<Drop> drops;          // Ink: the last three notes, and beads of ink running down
    std::array<bool, 128> held {};
    struct Fly { float x, y, vx, vy, life; };
    std::vector<Fly> flies;           // Mythic: grains
    std::unique_ptr<Sigil> sigil;
    float open = 1.0f, curl = 1.0f, tendril = 1.0f;
};

/** Ink: the lower half lives. Grass of the background glitches at random places (bands shift sideways,
    pieces of grass jump, pixel-sort streaks) and the hex numbers at the edges keep changing.
    Drawn over the background (by the root and by the sections of the lower half), never over the
    control panel or the keys. Coordinates: the editor's design pixels (960 wide). */
class InkLife : private juce::Timer
{
public:
    InkLife (juce::Component& host, bool synth, std::function<float()> level, std::function<int()> bottom);
    ~InkLife() override { stopTimer(); }
    /** g in design coordinates; bg: the background image (bgScale image pixels per design pixel) */
    void paint (juce::Graphics& g, const juce::Image& bg, bool night);
    /** The two sketched frames (SOURCE / TEXTURE): they take turns between four finished sketches in the same style, at a steady tempo.
        obstacles: everything on the panel the strokes must not touch (asked again now and then, the layout can change) */
    void setFrames (std::vector<juce::Rectangle<float>> frames, std::function<std::vector<juce::Rectangle<float>>()> obstacles);
    /** For the tests: "" if no stroke can ever reach an obstacle, else which side touches what. */
    juce::String frameClash() const;
    int numFrameSides() const noexcept { return (int) sides.size(); }
private:
    struct Side
    {
        juce::Point<float> a, b;                     // a -> b along an axis
        bool vertical = false;
        float limPlus = 4.0f, limMinus = 4.0f;       // room across the line (towards +x/+y and -x/-y)
        float overA = 6.0f, overB = 6.0f;            // room beyond the ends
        float baseOverA = 6.0f, baseOverB = 6.0f, ph = 0.0f;
        juce::uint32 seed = 1;
        juce::Rectangle<float> band() const;
    };
    void computeRoom();
    void drawSide (juce::Graphics&, const Side&, juce::Colour ink) const;
    std::vector<Side> sides;
    std::function<std::vector<juce::Rectangle<float>>()> obstacleSource;
    int boil = 0; double nextBoil = 0.0, nextRoom = 0.0;
    void timerCallback() override;
    bool free (juce::Rectangle<float>) const;
    void spawn();
    void analyse (const juce::Image& bg);
    juce::Component& host;
    const bool synth;
    std::function<float()> level;
    std::function<int()> bottom;
    juce::Random rng;
    double t = 0.0, lastTick = 0.0, nextBurst = 1.0;
    struct Glitch
    {
        int kind = 0;                               // 0 band shifted sideways, 1 piece of grass elsewhere, 2 pixel-sort streak
        juce::Rectangle<float> dst, src;
        float age = 0.0f, life = 0.3f;
        int slices = 1;
        std::array<float, 6> dx {}, cut {};
        juce::Rectangle<float> area() const;
    };
    std::vector<Glitch> glitches;
    std::vector<juce::Rectangle<float>> forbidden;
    std::vector<juce::Point<float>> grass;          // design points over green grass (sources)
    const void* analysedFor = nullptr;
    float bgScale = 2.0f;
    struct Row { juce::uint16 v; float flash; };
    std::array<std::vector<Row>, 2> cols;
    int burstCol = 0, burstRow = 0, burstLeft = 0; double burstNext = 0.0;
    static constexpr float numTop = 448.3f, numStep = 8.5f, colX[2] { 3.0f, 938.0f };
};
} // namespace drone
