#pragma once
// Physical parts of the front panel. Surfaces come from surf:: (lit height fields with mottling and wear);
// this file adds geometry: thickness, contact shadows, bevels, screws, engraving, bezels.
#include <juce_gui_basics/juce_gui_basics.h>
#include "DroneLookAndFeel.h"
#include "Surface.h"

namespace drone::mat
{
/** Ambient occlusion: soft darkening where a raised part meets the surface below. */
inline void contactShadow (juce::Graphics& g, juce::Rectangle<float> r, float spread, float alpha)
{
    for (int i = 0; i < 6; ++i)
    {
        const float e = spread * (float) (i + 1) / 6.0f;
        g.setColour (juce::Colours::black.withAlpha (alpha * (1.0f - (float) i / 6.0f) * 0.35f));
        g.drawRect (r.expanded (e).translated (e * 0.25f, e * 0.45f), 1.6f);
    }
}

inline void screw (juce::Graphics& g, juce::Point<float> pt, float d, juce::Random& rnd)
{
    const auto sc = juce::Rectangle<float> (d, d).withCentre (pt);
    // countersink + AO
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xc0000000), pt, juce::Colour (0x00000000), pt.translated (d * 0.95f, 0), true));
    g.fillEllipse (sc.expanded (d * 0.45f).translated (0.6f, 0.9f));
    g.setColour (juce::Colour (0xff0a0a09)); g.fillEllipse (sc.expanded (1.0f));
    // head: zinc plated, some heads dull or slightly rusty
    const float rust = rnd.nextFloat() < 0.15f ? 0.1f + rnd.nextFloat() * 0.15f : 0.0f;
    const auto hi = juce::Colour (0xffd2d0c9).interpolatedWith (juce::Colour (0xff8a6a4a), rust);
    const auto lo = juce::Colour (0xff47453f).interpolatedWith (juce::Colour (0xff4a3020), rust);
    g.setGradientFill (juce::ColourGradient (hi, sc.getX(), sc.getY(), lo, sc.getRight(), sc.getBottom(), false));
    g.fillEllipse (sc);
    for (int i = 0; i < 2; ++i)   // tiny pits / stains
    {
        g.setColour (juce::Colours::black.withAlpha (0.15f + rnd.nextFloat() * 0.2f));
        g.fillEllipse (sc.getX() + rnd.nextFloat() * d * 0.8f, sc.getY() + rnd.nextFloat() * d * 0.8f, 0.9f, 0.9f);
    }
    const float a = rnd.nextFloat() * 3.14f;
    g.setColour (juce::Colour (0xd0141412));
    g.drawLine (pt.x - std::cos (a) * d * 0.38f, pt.y - std::sin (a) * d * 0.38f, pt.x + std::cos (a) * d * 0.38f, pt.y + std::sin (a) * d * 0.38f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (pt.x - std::cos (a) * d * 0.38f + 0.5f, pt.y - std::sin (a) * d * 0.38f + 0.8f, pt.x + std::cos (a) * d * 0.38f + 0.5f, pt.y + std::sin (a) * d * 0.38f + 0.8f, 0.5f);
}

/** Steel chassis with punched vents, seen in the gaps between modules. */
inline void chassis (juce::Graphics& g, juce::Rectangle<float> r, juce::Random& rnd, bool vents, float scale)
{
    surf::fill (g, r, scale, surf::chassis ((uint32_t) rnd.nextInt()));
    if (vents)
        for (float y = r.getY() + 6; y < r.getBottom() - 4; y += 7)
            for (float x = r.getX() + 6 + (std::fmod (y, 14.0f) < 7 ? 0.0f : 3.5f); x < r.getRight() - 4; x += 7)
            {
                g.setColour (juce::Colour (0xff000000)); g.fillEllipse (x, y, 3.2f, 3.2f);
                g.setColour (juce::Colour (0x22ffffff)); g.drawEllipse (x + 0.2f, y + 0.8f, 3.0f, 3.0f, 0.5f);
            }
}

/** Crinkle-finish steel module plate, 3 mm thick, screwed onto the chassis. */
inline void crinklePlate (juce::Graphics& g, juce::Rectangle<float> r, juce::Random& rnd, float scale, bool screws = true)
{
    juce::Path p; p.addRectangle (r);
    juce::DropShadow (juce::Colour (0xe0000000), 18, { 4, 10 }).drawForPath (g, p);
    contactShadow (g, r, 6.0f, 0.9f);
    // plate edge (thickness): bottom and right faces
    g.setColour (juce::Colour (0xff060606)); g.fillRect (r.translated (1.5f, 3.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2a28), r.getX(), r.getBottom(), juce::Colour (0xff0d0d0c), r.getX(), r.getBottom() + 3.5f, false));
    g.fillRect (r.getX() + 1.0f, r.getBottom(), r.getWidth(), 3.5f);
    surf::fill (g, r, scale, surf::crinkle ((uint32_t) rnd.nextInt()));
    // satin powder coat: a broad, soft reflection of the studio light, no hard highlight
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), r.getX() + r.getWidth() * 0.3f, r.getY() + r.getHeight() * 0.2f,
                                             juce::Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 1.0f, r.getY() + r.getHeight() * 0.9f, true));
    g.fillRect (r);
    // rolled edge catching the light
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f), r.getX() + 60, r.getY() + 60, false));
    g.drawRect (r.reduced (0.5f), 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (r.getX(), r.getBottom() - 0.5f, r.getRight(), r.getBottom() - 0.5f, 1.0f);
    g.drawLine (r.getRight() - 0.5f, r.getY(), r.getRight() - 0.5f, r.getBottom(), 1.0f);
    if (screws)
        for (auto pt : { r.getTopLeft().translated (9, 9), r.getTopRight().translated (-9, 9),
                         r.getBottomLeft().translated (9, -9), r.getBottomRight().translated (-9, -9) })
            screw (g, pt, 7.5f, rnd);
}

/** Brushed aluminium strip / badge: rounded profile, engraved and black-filled lettering. */
inline void aluminium (juce::Graphics& g, juce::Rectangle<float> r, juce::Random& rnd, float scale, const juce::String& engraved = {},
                       float textH = 10.0f, juce::Justification just = juce::Justification::centred)
{
    juce::Path p; p.addRectangle (r);
    juce::DropShadow (juce::Colour (0xb0000000), 6, { 1, 3 }).drawForPath (g, p);
    g.setColour (juce::Colour (0xff2a2926)); g.fillRect (r.translated (0.0f, 1.5f));      // thickness
    surf::fill (g, r, scale, surf::brushed ((uint32_t) rnd.nextInt()));
    // profile: bright top edge, soft fall-off, dark lower edge (slightly convex strip)
    juce::ColourGradient prof (juce::Colours::white.withAlpha (0.30f), 0, r.getY(), juce::Colours::black.withAlpha (0.30f), 0, r.getBottom(), false);
    prof.addColour (0.25, juce::Colours::white.withAlpha (0.0f)); prof.addColour (0.7, juce::Colours::black.withAlpha (0.0f));
    g.setGradientFill (prof); g.fillRect (r);
    // anisotropic sheen: brushed metal smears the light into a horizontal band
    juce::ColourGradient band (juce::Colours::white.withAlpha (0.0f), r.getX(), 0, juce::Colours::white.withAlpha (0.0f), r.getRight(), 0, false);
    const float hot = 0.2f + rnd.nextFloat() * 0.2f;
    band.addColour (juce::jmax (0.0, hot - 0.18), juce::Colours::white.withAlpha (0.0f));
    band.addColour (hot, juce::Colours::white.withAlpha (0.22f));
    band.addColour (juce::jmin (1.0, hot + 0.35), juce::Colours::white.withAlpha (0.0f));
    g.setGradientFill (band); g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.drawLine (r.getX(), r.getY() + 0.5f, r.getRight(), r.getY() + 0.5f, 0.8f);
    if (engraved.isNotEmpty())
    {
        g.setFont (DroneLookAndFeel::font (textH, true));
        const auto tr = r.reduced (8.0f, 0.0f);
        if (juce::Colour (currentSkin().brushed).getPerceivedBrightness() < 0.45f)
        {   // engraving cut through black anodising shows the bright raw metal underneath
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawText (engraved, tr.translated (-0.3f, -0.6f), just);
            g.setColour (juce::Colour (0xffc9c4b8)); g.drawText (engraved, tr, just);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawText (engraved, tr.translated (0.4f, 0.9f), just);   // lit lower lip
            g.setColour (juce::Colour (0xff0f0e0d).withAlpha (0.35f)); g.drawText (engraved, tr.translated (-0.3f, -0.4f), just);  // shadowed upper wall
            g.setColour (juce::Colour (0xff1c1b19)); g.drawText (engraved, tr, just);
        }
    }
}

/** Display bezel: moulded dark plastic frame, the glass sits recessed. */
inline void bezel (juce::Graphics& g, juce::Rectangle<float> screen, const juce::String& label = {})
{
    const auto outer = screen.expanded (9.0f);
    juce::Path p; p.addRectangle (outer);
    juce::DropShadow (juce::Colour (0xd0000000), 10, { 2, 5 }).drawForPath (g, p);
    g.setColour (juce::Colour (0xff0b0b0a)); g.fillRect (outer.translated (0, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3b38), outer.getX(), outer.getY(), juce::Colour (0xff1a1918), outer.getX(), outer.getBottom(), false));
    g.fillRect (outer);
    // inner chamfer: dark on the top (in shadow), lit at the bottom
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050505), screen.getX(), screen.getY() - 5, juce::Colour (0xff45443f), screen.getX(), screen.getBottom() + 5, false));
    g.fillRect (screen.expanded (5.0f));
    g.setColour (juce::Colours::black); g.fillRect (screen.expanded (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawLine (outer.getX(), outer.getY() + 0.5f, outer.getRight(), outer.getY() + 0.5f, 1.0f);
    if (label.isNotEmpty())
    {
        g.setColour (juce::Colour (0xff8e897e)); g.setFont (DroneLookAndFeel::font (7.5f, true));
        g.drawText (label, juce::Rectangle<float> (outer.getX() + 6, outer.getBottom() - 8.5f, outer.getWidth() - 12, 8), juce::Justification::centredRight);
    }
}

/** Phosphor screen with dotted graticule, faint burn-in and tube curvature shading. */
inline void screenFace (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour gridCol, int divX, int divY)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff111a13), r.getCentreX(), r.getCentreY(), juce::Colour (0xff030504), r.getRight(), r.getBottom(), true));
    g.fillRect (r);
    g.setColour (gridCol);
    for (int i = 0; i <= divX; ++i)
        for (float y = r.getY(); y <= r.getBottom(); y += 4.0f) g.fillRect (r.getX() + r.getWidth() * (float) i / (float) divX - 0.5f, y, 1.0f, 1.0f);
    for (int j = 0; j <= divY; ++j)
        for (float x = r.getX(); x <= r.getRight(); x += 4.0f) g.fillRect (x, r.getY() + r.getHeight() * (float) j / (float) divY - 0.5f, 1.0f, 1.0f);
    // burn-in: years of the same centre line
    g.setColour (juce::Colour (0x0c9cff9c));
    g.fillRect (r.getX(), r.getCentreY() - 1.0f, r.getWidth(), 2.0f);
}

/** Glass in front of a screen: darker edges plus the soft reflection of a window / softbox. */
inline void glass (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), r.getCentreX(), r.getCentreY(), juce::Colours::black.withAlpha (0.45f), r.getX(), r.getY(), true));
    g.fillRect (r);
    juce::Path win;   // slanted reflection of a bright rectangle (the studio window)
    win.startNewSubPath (r.getX() + r.getWidth() * 0.08f, r.getY());
    win.lineTo (r.getX() + r.getWidth() * 0.42f, r.getY());
    win.lineTo (r.getX() + r.getWidth() * 0.22f, r.getBottom());
    win.lineTo (r.getX() - r.getWidth() * 0.12f, r.getBottom());
    win.closeSubPath();
    g.saveState(); g.reduceClipRegion (r.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.075f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f), r.getX(), r.getBottom(), false));
    g.fillPath (win);
    g.setColour (juce::Colours::white.withAlpha (0.05f));   // thin second reflection (glass thickness)
    g.drawLine (r.getX() + r.getWidth() * 0.48f, r.getY(), r.getX() + r.getWidth() * 0.30f, r.getBottom(), 1.2f);
    g.restoreState();
}

/** Phosphor trace with a faint bloom. */
inline void trace (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w = 1.2f)
{
    g.setColour (c.withAlpha (0.16f)); g.strokePath (p, juce::PathStrokeType (w + 2.2f));
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (w));
}
} // namespace drone::mat
