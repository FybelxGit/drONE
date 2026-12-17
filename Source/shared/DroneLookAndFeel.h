#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Series.h"

namespace drone
{
/** Set by the 3D export tool: knob bodies, keys, cables, lamp overlay and painted shadows are left out
    so the panel can be used as a flat decal on a real 3D model. */
inline bool& exportMode() { static bool b = false; return b; }

/** Vintage hardware palette: Prophet-style black panel, cream silkscreen, walnut,
    an aged beige oscilloscope module and phosphor traces. Only things that glow on
    real hardware glow here (LEDs, 7-segment display, CRT phosphor). */
struct Palette
{
    juce::Colour panel     { 0xff151413 }, panelHi { 0xff22201e };
    juce::Colour silk      { 0xffe6dfcc }, silkDim { 0xff9d978a };
    juce::Colour barInk    { 0xffe6dfcc }, barInkDim { 0xff9d978a };   // print on the black top / bottom bars and dark controls
    juce::Colour woodDark  { 0xff2e170c }, woodMid { 0xff5c3219 }, woodLight { 0xff8a5430 };
    juce::Colour cream     { 0xffd8d2c1 }, creamShade { 0xffb4ad9a }, creamInk { 0xff38362f };
    juce::Colour keyCap    { 0xffcfc8b5 }, keyCapShade { 0xffa39b86 };
    juce::Colour led       { 0xffff2a14 }, ledOff { 0xff3e0d08 };
    juce::Colour screen    { 0xff060908 }, grid { 0xff34433a };
    juce::Colour ch1       { 0xffe9e16b }, ch2 { 0xff73d2e6 }, cursor { 0xffa9e7f2 };
    juce::Colour bar       { 0xff1b1b1b };
    juce::Colour keyInk    { 0xff38362f };
    juce::Colour modRing   { 0xffffa63d };   // amber LED ring for modulation
    bool night = false;
    bool darkScope = false;
    int skin = 0;
    // Ink / Mythic series: the ink on light ground (paper) and on dark ground (moss bed, frosted glass)
    int series = 0;
    juce::Colour paperInk { 0xff141614 }, bedInk { 0xffe9e7e1 };

    static Palette day() { return {}; }
    static Palette nightMode()
    {
        Palette p; p.night = true;
        p.silk = juce::Colour (0xffd6cfbc); p.silkDim = juce::Colour (0xff8a8476);
        p.cream = juce::Colour (0xff3a3936); p.creamShade = juce::Colour (0xff2a2927); p.creamInk = juce::Colour (0xffcfc8b6);
        p.keyCap = juce::Colour (0xff4a4843); p.keyCapShade = juce::Colour (0xff302f2c); p.keyInk = juce::Colour (0xffe0d9c6);
        p.bar = juce::Colour (0xff101010);
        return p;
    }
};

/** A skin: the colours of every material on the panel. Index 0 is the classic look, 1 the night version. */
struct Skin
{
    const char* name;
    bool dark;                  // night-like: dim keys, light engraving on dark aluminium
    bool darkScope;             // graphite scope casing + dark ONE knob
    juce::uint32 crinkle, crinkleAlt, brushed, brushedAlt, wood, woodAlt, scope, scopeAlt, chassis;
    juce::uint32 silk, silkDim, led, modRing;
};

inline const std::vector<Skin>& skins()
{
    static const std::vector<Skin> list {
        //  name          dark   dScope crinkle     crinkleAlt  brushed     brushedAlt  wood        woodAlt     scope       scopeAlt    chassis     silk        silkDim     led         modRing
        { "Classic",     false, false, 0xff1c1b1a, 0xff22201e, 0xffbfbdb6, 0xffb0ada4, 0xff86502a, 0xff4a2610, 0xffdcd6c5, 0xffcdbf9d, 0xff121212, 0xffe6dfcc, 0xff9d978a, 0xffff2a14, 0xffffa63d },
        { "Night",       true,  true,  0xff121211, 0xff161514, 0xff3b3c40, 0xff323336, 0xff3e2416, 0xff1c0e06, 0xff3a3936, 0xff33312d, 0xff0c0c0c, 0xffd6cfbc, 0xff8a8476, 0xffff2a14, 0xffffa63d },
        { "Ivory",       false, true,  0xffc9c1ad, 0xffbdb49e, 0xffc4c2bb, 0xffb3b0a7, 0xff5a3520, 0xff2c170a, 0xff2e2d2b, 0xff262523, 0xff8f877a, 0xff23211d, 0xff5b564c, 0xffff6a10, 0xffff8a1d },
        { "Navy",        false, false, 0xff17233a, 0xff1b2943, 0xffc3c4c6, 0xffb2b4b8, 0xff1d1c1b, 0xff0d0c0c, 0xffd9d6cc, 0xffc9c3b2, 0xff0d1220, 0xffe8e6de, 0xff9aa3b5, 0xffff3b1e, 0xff6fd3ff },
        { "Moss",        false, false, 0xff2b3124, 0xff30372a, 0xffbab8ae, 0xffaaa79c, 0xff6e4524, 0xff3c210d, 0xffd6cfb6, 0xffc6bc98, 0xff151812, 0xffe4dcc2, 0xffa39c84, 0xffffb21e, 0xffffc85a },
        { "Oxblood",     false, false, 0xff3a1512, 0xff421916, 0xffc2bfb8, 0xffb1ada4, 0xff2a1a12, 0xff120905, 0xffdcd5c2, 0xffcabf9f, 0xff1a0908, 0xffeee2cf, 0xffb39d8c, 0xffff2a14, 0xffffa63d },
        { "Arctic",      false, true,  0xff9ea2a6, 0xff979b9f, 0xffd6d7d8, 0xffc8c9cb, 0xff222222, 0xff0e0e0e, 0xff1f2022, 0xff19191b, 0xff4d5155, 0xff15171a, 0xff4a5058, 0xff31a8ff, 0xff31a8ff },
    };
    return list;
}
inline int& currentSkinIndex() { static int i = 0; return i; }
inline const Skin& currentSkin() { return skins()[(size_t) juce::jlimit (0, (int) skins().size() - 1, currentSkinIndex())]; }
/** true for the night skin (kept for the places that dim things at night). */
inline bool nightSkin() { return currentSkin().dark; }

/** Ink series: skin 0 = day (white paper, black ink), 1 = night (black paper, light ink).
    Mythic series: one skin (light glyphs on frosted glass). */
inline Palette seriesPalette (Series s, bool night)
{
    Palette p;
    p.series = (int) s; p.skin = night ? 1 : 0;
    p.bar = juce::Colours::transparentBlack;
    if (s == Series::Ink)
    {
        p.paperInk = night ? juce::Colour (0xffe6e4de) : juce::Colour (0xff141614);
        p.bedInk = juce::Colour (0xffe9e7e1);
        p.silk = p.bedInk; p.silkDim = juce::Colour (0xffa29f97);
        p.barInk = p.paperInk; p.barInkDim = p.paperInk.withAlpha (0.62f);
        p.creamInk = p.paperInk;
        p.keyInk = p.paperInk;
        p.led = juce::Colour (0xffc0392b); p.ledOff = juce::Colour (0x00000000);   // vermilion seal red
        p.modRing = juce::Colour (0xffc0392b);
        p.night = night; p.darkScope = night;
    }
    else
    {
        p.paperInk = p.bedInk = juce::Colour (0xfff1f4ef);
        p.silk = p.paperInk; p.silkDim = juce::Colour (0xffaab6ad);
        p.barInk = p.paperInk; p.barInkDim = p.silkDim;
        p.creamInk = p.paperInk; p.keyInk = p.paperInk;
        p.led = juce::Colour (0xffe4fbe9); p.ledOff = juce::Colour (0x00000000);
        p.modRing = juce::Colour (0xff9ff0c4);
        p.ch1 = juce::Colour (0xffe9fff0); p.ch2 = juce::Colour (0xff9ff0c4);
        p.night = true; p.darkScope = true;
    }
    return p;
}

inline Palette paletteFor (int index)
{
    if (currentSeries() != Series::Analog) return seriesPalette (currentSeries(), index == 1);
    const Skin& sk = skins()[(size_t) index];
    Palette p = sk.dark ? Palette::nightMode() : Palette::day();
    p.silk = juce::Colour (sk.silk); p.silkDim = juce::Colour (sk.silkDim);
    p.led = juce::Colour (sk.led); p.modRing = juce::Colour (sk.modRing);
    p.night = sk.dark; p.darkScope = sk.darkScope || sk.dark;
    if (sk.darkScope && ! sk.dark)
    {   // graphite scope casing on a light panel: light print on the casing
        p.cream = juce::Colour (0xff3a3936); p.creamShade = juce::Colour (0xff2a2927); p.creamInk = juce::Colour (0xffd8d1bf);
    }
    p.skin = index;
    return p;
}

class DroneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit DroneLookAndFeel (Palette p);
    const Palette pal;

    static juce::Font font (float h, bool bold = false);
    static juce::Font mono (float h);

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    static juce::Rectangle<float> prophetKey (juce::Rectangle<float> r);
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.0f, true); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;

    /** Panel knob. kind: "black" (Prophet), "scope" (cream oscilloscope knob). */
    static void drawKnob (juce::Graphics&, juce::Rectangle<float> area, float pos, float start, float end,
                          const juce::String& kind, const Palette& pal, bool hover, int seed = 0, bool onDark = false);
    /** Ink / Mythic: the value marks around a knob (ink ticks filled up to the value / a glowing arc). */
    static void drawSeriesScale (juce::Graphics&, juce::Point<float> c, float r, float pos, float start, float end,
                                 juce::Colour ink, const Palette& pal);

    /** Ink / Mythic: does this component sit on dark ground? (night paper, the moss bed, frosted glass) */
    bool onDark (const juce::Component& c) const;
    /** The colour to print with on the ground this component sits on. */
    juce::Colour inkFor (const juce::Component& c) const { return onDark (c) ? pal.bedInk : pal.paperInk; }
    bool series() const noexcept { return pal.series != 0; }
private:
    void drawSeriesButton (juce::Graphics&, juce::Button&, const juce::String& style, bool over, bool down);
    void drawSeriesButtonText (juce::Graphics&, juce::TextButton&, const juce::String& style, bool down);
public:
    /** Printed scale (ticks + 0/10) around a knob, in silkscreen ink. */
    static void drawScale (juce::Graphics&, juce::Point<float> c, float r, float start, float end, juce::Colour ink, bool numbers);
    /** Small 3 mm LED in a black bezel, as seen on real gear. */
    static void drawLed (juce::Graphics&, juce::Point<float> c, float d, bool on, const Palette& pal);
    /** Classic red 7-segment display (digits only). */
    static void draw7Seg (juce::Graphics&, juce::Rectangle<float> area, const juce::String& digits, const Palette& pal);
};
} // namespace drone
