#include "DroneLookAndFeel.h"

namespace drone
{
DroneLookAndFeel::DroneLookAndFeel (Palette p) : pal (p)
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1c1b));
    setColour (juce::PopupMenu::textColourId, pal.barInk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff4a463f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, pal.silkDim);
    setColour (juce::ComboBox::textColourId, pal.barInk);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1d1c1b));
    setColour (juce::AlertWindow::textColourId, pal.barInk);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e0e0d));
    setColour (juce::TextEditor::textColourId, pal.barInk);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff4a463f));
    setColour (juce::TextEditor::focusedOutlineColourId, pal.barInk);
    setColour (juce::TextButton::textColourOffId, pal.silk);
}

juce::Font DroneLookAndFeel::font (float h, bool bold)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (0.06f);
}

juce::Font DroneLookAndFeel::mono (float h)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
}

void DroneLookAndFeel::drawScale (juce::Graphics& g, juce::Point<float> c, float r, float start, float end, juce::Colour ink, bool numbers)
{
    // Prophet-5 style: a short dash at every step, numbers 0..10 around the knob, the centre (5) is a bold bar
    g.setColour (ink);
    const bool full = numbers && r >= 16.0f;
    const float fs = juce::jlimit (6.5f, 11.0f, r * 0.27f);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (end - start) * (float) i / 10.0f;
        const float sa = std::sin (a), ca = std::cos (a);
        if (i == 5)
        {
            const float r0 = r + 2.5f, r1 = r + (full ? fs * 1.35f : 7.0f);
            juce::Path bar; bar.startNewSubPath (c.x + sa * r0, c.y - ca * r0); bar.lineTo (c.x + sa * r1, c.y - ca * r1);
            g.strokePath (bar, juce::PathStrokeType (juce::jlimit (2.0f, 3.2f, r * 0.07f), juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            continue;
        }
        const float r0 = r + 2.5f, r1 = r + (full ? 4.5f : 6.0f);
        g.drawLine (c.x + sa * r0, c.y - ca * r0, c.x + sa * r1, c.y - ca * r1, 1.1f);
        if (full || (numbers && (i == 0 || i == 10)))
        {
            g.setFont (font (fs, true));
            const float rr = r + 4.5f + fs * 0.75f;
            g.drawText (juce::String (i), juce::Rectangle<float> (fs * 1.6f, fs * 1.1f).withCentre ({ c.x + sa * rr, c.y - ca * rr }),
                        juce::Justification::centred);
        }
    }
}

void DroneLookAndFeel::drawLed (juce::Graphics& g, juce::Point<float> c, float d, bool on, const Palette& pal)
{
    // bezel
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (juce::Rectangle<float> (d + 3, d + 3).withCentre (c));
    const auto led = juce::Rectangle<float> (d, d).withCentre (c);
    if (on)
    {
        // a real lit LED illuminates the panel only very slightly around it
        g.setGradientFill (juce::ColourGradient (pal.led.withAlpha (0.28f), c, pal.led.withAlpha (0.0f), c.translated (d * 1.6f, 0), true));
        g.fillEllipse (juce::Rectangle<float> (d * 3.2f, d * 3.2f).withCentre (c));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd0c0), c.translated (-d * 0.12f, -d * 0.12f), pal.led, c.translated (d * 0.5f, 0), true));
        g.fillEllipse (led);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a1a12), c.translated (-d * 0.2f, -d * 0.2f), pal.ledOff, c.translated (d * 0.5f, 0), true));
        g.fillEllipse (led);
    }
    // dome reflection
    g.setColour (juce::Colours::white.withAlpha (on ? 0.6f : 0.25f));
    g.fillEllipse (juce::Rectangle<float> (d * 0.28f, d * 0.22f).withCentre (c.translated (-d * 0.18f, -d * 0.2f)));
}

void DroneLookAndFeel::draw7Seg (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& digits, const Palette& pal)
{
    // window
    g.setColour (juce::Colour (0xff120303)); g.fillRect (area);
    g.setColour (juce::Colour (0xff000000)); g.drawRect (area, 1.0f);
    static const uint8_t segs[10] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const int n = digits.length();
    const float dw = (area.getWidth() - 8.0f) / (float) juce::jmax (1, n), dh = area.getHeight() - 8.0f;
    for (int i = 0; i < n; ++i)
    {
        const int v = juce::jlimit (0, 9, (int) digits[i] - (int) '0');
        const float x0 = area.getX() + 4.0f + dw * (float) i + dw * 0.12f, y0 = area.getY() + 4.0f;
        const float w = dw * 0.7f, h = dh, t = juce::jmax (2.0f, w * 0.17f);
        const juce::Rectangle<float> s[7] {
            { x0 + t, y0, w - 2 * t, t }, { x0 + w - t, y0 + t, t, h / 2 - t * 1.5f }, { x0 + w - t, y0 + h / 2 + t * 0.5f, t, h / 2 - t * 1.5f },
            { x0 + t, y0 + h - t, w - 2 * t, t }, { x0, y0 + h / 2 + t * 0.5f, t, h / 2 - t * 1.5f }, { x0, y0 + t, t, h / 2 - t * 1.5f },
            { x0 + t, y0 + h / 2 - t / 2, w - 2 * t, t } };
        for (int k = 0; k < 7; ++k)
        {
            const bool lit = (segs[v] >> k) & 1;
            g.setColour (lit ? pal.led : juce::Colour (0xff2a0805));
            g.fillRect (s[k].reduced (0.4f));
            if (lit) { g.setColour (pal.led.withAlpha (0.18f)); g.fillRect (s[k].expanded (1.2f)); }
        }
    }
    // smoked glass
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), area.getX(), area.getY(), juce::Colours::white.withAlpha (0.0f), area.getX(), area.getCentreY(), false));
    g.fillRect (area);
}

void DroneLookAndFeel::drawKnob (juce::Graphics& g, juce::Rectangle<float> area, float pos, float start, float end,
                                 const juce::String& kind, const Palette& pal, bool hover, int seed)
{
    // Seen straight from above, like the knobs of a Prophet-5: a round, finely knurled skirt, a flat cap with a
    // soft bevel and a printed pointer from the centre to the edge. "black" = moulded black knob with white line,
    // "scope" = spun aluminium knob (VOLUME / KEYBOARD style) with a black line.
    juce::ignoreUnused (pal);
    juce::Random kr ((juce::int64) seed);
    const float tone = 1.0f + (kr.nextFloat() - 0.5f) * 0.06f;
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float r = size * 0.5f;
    const bool chrome = kind == "scope";
    const float pi = juce::MathConstants<float>::pi, la = -2.35f;     // light from the upper left
    const auto circle = [&] (float rad) { return juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c); };

    // skirt: knurled edge, darker than the cap
    g.setColour (juce::Colour (chrome ? 0xff1c1c1b : 0xff0b0b0b));
    g.fillEllipse (circle (r));
    const int teeth = juce::jlimit (36, 90, (int) (r * 2.2f));
    for (int i = 0; i < teeth; ++i)
    {
        const float a = 2.0f * pi * (float) i / (float) teeth;
        const float lit = 0.5f + 0.5f * std::cos (a - (la + pi * 0.5f));      // ridges facing the lamp catch light
        const float r0 = r * 0.84f, r1 = r * 0.985f;
        g.setColour ((chrome ? juce::Colour (0xffcfcfcb) : juce::Colour (0xff6a6a66)).withAlpha ((chrome ? 0.25f : 0.10f) + (chrome ? 0.45f : 0.30f) * lit * lit));
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, juce::jmax (0.7f, r * 0.028f));
    }
    // outer rim highlight/shadow (the skirt is rounded at its top edge)
    {
        juce::ColourGradient rim (juce::Colours::white.withAlpha (chrome ? 0.35f : 0.16f), c.x - r * 0.7f, c.y - r * 0.7f,
                                  juce::Colours::black.withAlpha (0.5f), c.x + r * 0.7f, c.y + r * 0.7f, false);
        g.setGradientFill (rim); g.drawEllipse (circle (r * 0.99f), juce::jmax (0.8f, r * 0.03f));
    }

    const float rc = r * 0.80f;
    const auto cap = circle (rc);
    // the cap sits slightly proud of the skirt: thin dark gap, then a bevel
    g.setColour (juce::Colours::black.withAlpha (0.75f)); g.drawEllipse (circle (rc + r * 0.02f), juce::jmax (0.8f, r * 0.035f));
    if (chrome)
    {
        // spun aluminium: a conic sheen with two bright opposite sectors
        g.setColour (juce::Colour (0xff9c9b96).withMultipliedBrightness (tone)); g.fillEllipse (cap);
        const int seg = 96;
        for (int k = 0; k < seg; ++k)
        {
            const float a0 = 2.0f * pi * (float) k / (float) seg, a1 = a0 + 2.0f * pi / (float) seg + 0.012f;
            const float am = 0.5f * (a0 + a1);
            const float v = std::cos (2.0f * (am - (la + pi * 0.5f)));       // -1..1, period pi (bow-tie)
            const float sharp = std::pow (juce::jmax (0.0f, v), 3.0f), dark = std::pow (juce::jmax (0.0f, -v), 1.5f);
            juce::Path w; w.addPieSegment (cap, a0, a1, 0.0f);
            g.setColour (sharp > dark ? juce::Colours::white.withAlpha (0.62f * sharp) : juce::Colours::black.withAlpha (0.42f * dark));
            g.fillPath (w);
        }
        for (int k = 1; k < 9; ++k)   // fine concentric machining rings
        {
            g.setColour ((k % 2 ? juce::Colours::black : juce::Colours::white).withAlpha (0.045f));
            g.drawEllipse (cap.reduced (rc * 0.1f * (float) k), 0.6f);
        }
        // small centre dimple
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), c.x - rc * 0.05f, c.y - rc * 0.05f,
                                                 juce::Colours::white.withAlpha (0.35f), c.x + rc * 0.08f, c.y + rc * 0.08f, false));
        g.fillEllipse (circle (rc * 0.09f));
    }
    else
    {
        // moulded black cap: almost flat, a broad soft sheen towards the lamp
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2b2a).withMultipliedBrightness (tone), c.x - rc * 0.55f, c.y - rc * 0.6f,
                                                 juce::Colour (0xff121212), c.x + rc * 0.6f, c.y + rc * 0.65f, false));
        g.fillEllipse (cap);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), c.x - rc * 0.3f, c.y - rc * 0.35f,
                                                 juce::Colours::white.withAlpha (0.0f), c.x - rc * 0.3f + rc * 0.9f, c.y - rc * 0.35f, true));
        g.fillEllipse (cap);
    }
    // bevel on the cap edge: lit upper left, shaded lower right
    {
        juce::ColourGradient bev (juce::Colours::white.withAlpha (chrome ? 0.75f : 0.30f), c.x - rc * 0.7f, c.y - rc * 0.7f,
                                  juce::Colours::black.withAlpha (chrome ? 0.45f : 0.6f), c.x + rc * 0.7f, c.y + rc * 0.7f, false);
        bev.addColour (0.5, juce::Colours::transparentBlack);
        g.setGradientFill (bev); g.drawEllipse (cap.reduced (r * 0.02f), juce::jmax (0.9f, r * 0.045f));
    }
    if (hover) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillEllipse (circle (r)); }

    // pointer: printed line from the centre to the edge of the cap
    const float a = start + pos * (end - start);
    const juce::Point<float> p0 (c.x + std::sin (a) * rc * 0.08f, c.y - std::cos (a) * rc * 0.08f);
    const juce::Point<float> p1 (c.x + std::sin (a) * rc * 0.97f, c.y - std::cos (a) * rc * 0.97f);
    juce::Path ptr; ptr.startNewSubPath (p0); ptr.lineTo (p1);
    g.setColour (chrome ? juce::Colour (0xff111111) : juce::Colour (0xfff2efe6));
    g.strokePath (ptr, juce::PathStrokeType (juce::jmax (1.6f, r * 0.07f), juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

void DroneLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float start, float end, juce::Slider& s)
{
    if (exportMode()) return;
    juce::ignoreUnused (h);
    // the knob body sits in the square top part; the space below is for its side wall and shadow
    drawKnob (g, juce::Rectangle<int> (x, y, w, w).toFloat().reduced (3.0f), pos, start, end,
              s.getProperties().getWithDefault ("kind", "black").toString(), pal, s.isMouseOverOrDragging(),
              (int) s.getProperties().getWithDefault ("seed", 0));
}

void DroneLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto style = b.getProperties()["style"].toString();
    auto r = b.getLocalBounds().toFloat();
    if (style == "flat")
    {
        if (over) { g.setColour (juce::Colour (0x18ffffff)); g.fillRect (r); }
        return;
    }
    if (style == "tab" || style == "small")
    {
        const bool on = b.getToggleState();
        const float wall = 3.0f;
        g.setColour (juce::Colour (0xff050505)); g.fillRect (r.expanded (1.0f));
        g.setColour (juce::Colour (0xff5e5a4e).withMultipliedBrightness (pal.night ? 0.6f : 1.0f)); g.fillRect (r.withTrimmedTop (wall));
        const auto face = r.withTrimmedBottom (wall).translated (0, on || down ? 1.5f : 0.0f);
        g.setGradientFill (juce::ColourGradient (over ? pal.keyCap.brighter (0.05f) : pal.keyCap, face.getX(), face.getY(), pal.keyCapShade, face.getX(), face.getBottom(), false));
        g.fillRect (face);
        g.setColour (juce::Colours::white.withAlpha (pal.night ? 0.12f : 0.35f)); g.drawHorizontalLine ((int) face.getY(), face.getX(), face.getRight());
        if (style == "tab") drawLed (g, { face.getX() + 9.0f, face.getCentreY() }, 4.5f, on, pal);
        return;
    }
    // Prophet-5 push button: the legend is printed on the panel above, the key is a dark grey cap with
    // its LED sitting in the upper part of the cap; seen from above with a little of the front face.
    const bool toggle = b.getClickingTogglesState();
    const bool legendAbove = toggle || style == "prophet" || style == "scope";
    if (legendAbove) r.removeFromTop (13.0f);
    const auto key = legendAbove ? prophetKey (r) : r.reduced (1.0f);
    const bool pressed = down || (toggle && b.getToggleState() && false);
    const float front = juce::jmax (3.0f, key.getHeight() * 0.22f);
    // hole in the panel
    g.setColour (juce::Colour (0xff030303)); g.fillRect (key.expanded (1.5f));
    const auto body = key.translated (0, pressed ? 1.5f : 0.0f);
    const auto topFace = body.withTrimmedBottom (front);
    const auto frontFace = body.withTop (topFace.getBottom());
    // front face: slightly lighter, lit from above
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b5b59), 0, frontFace.getY(), juce::Colour (0xff3a3a39), 0, frontFace.getBottom(), false));
    g.fillRect (frontFace);
    // top face: satin dark grey
    const juce::Colour t0 = over ? juce::Colour (0xff4a4a48) : juce::Colour (0xff444442), t1 (0xff2c2c2b);
    g.setGradientFill (juce::ColourGradient (t0, topFace.getX(), topFace.getY(), t1, topFace.getX(), topFace.getBottom(), false));
    g.fillRect (topFace);
    g.setColour (juce::Colours::white.withAlpha (0.22f)); g.drawHorizontalLine ((int) topFace.getY(), topFace.getX() + 1, topFace.getRight() - 1);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawHorizontalLine ((int) frontFace.getY(), frontFace.getX(), frontFace.getRight());
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRect (body, 0.8f);
    // the LED in the cap
    if (toggle)
        drawLed (g, { topFace.getCentreX(), topFace.getY() + juce::jmin (topFace.getHeight() * 0.38f, 7.0f) }, juce::jlimit (4.0f, 7.0f, topFace.getWidth() * 0.18f), b.getToggleState(), pal);
}

juce::Rectangle<float> DroneLookAndFeel::prophetKey (juce::Rectangle<float> r)
{
    const float w = juce::jmin (r.getWidth(), juce::jmax (26.0f, r.getHeight() * 1.25f));
    return r.withSizeKeepingCentre (w, r.getHeight()).reduced (1.0f, 0.0f).withTrimmedBottom (1.0f);
}

void DroneLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const auto style = b.getProperties()["style"].toString();
    auto r = b.getLocalBounds().toFloat();
    if (style == "flat")
    {
        g.setColour (pal.barInk); g.setFont (font (15.0f, true));
        g.drawText (b.getButtonText(), r, juce::Justification::centred);
        return;
    }
    if (style == "tab" || style == "small")
    {
        r = r.withTrimmedBottom (3.0f).translated (0, b.getToggleState() || down ? 1.5f : 0.0f);
        if (style == "tab") r.removeFromLeft (14.0f);
        g.setColour (pal.keyInk); g.setFont (font (8.5f, true));
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1);
        return;
    }
    if (! (b.getClickingTogglesState() || style == "prophet" || style == "scope"))
    {   // plain key: legend printed on the cap
        r = r.reduced (1.0f).withTrimmedBottom (juce::jmax (3.0f, r.getHeight() * 0.22f)).translated (0, down ? 1.5f : 0.0f);
        g.setColour (juce::Colour (0xffe6e2d6)); g.setFont (font (9.0f, true));
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1);
        return;
    }
    const auto legend = r.removeFromTop (13.0f);
    g.setColour (style == "scope" ? (pal.darkScope ? pal.silk : pal.creamInk) : pal.silk);
    g.setFont (font (9.0f, true));
    g.drawFittedText (b.getButtonText(), legend.toNearestInt(), juce::Justification::centred, 1);
}

void DroneLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (juce::Colour (0xff050505)); g.fillRect (r);
    g.setColour (juce::Colour (0xff0d0f0e)); g.fillRect (r.reduced (2.0f));
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawHorizontalLine (h - 1, 0, (float) w);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (pal.silkDim); g.fillPath (arrow);
}

void DroneLookAndFeel::positionComboBoxText (juce::ComboBox& cb, juce::Label& l)
{
    l.setBounds (6, 0, cb.getWidth() - 22, cb.getHeight());
    l.setFont (getComboBoxFont (cb));
}

void DroneLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (juce::Colour (0xff4a463f)); g.drawRect (0, 0, w, h);
}
} // namespace drone
