#include "Displays.h"
#include "Materials.h"
#include "../dsp/DroneSynth.h"

namespace drone
{
// Ink series: the displays print in white (no green / amber phosphor)
static bool inkDisp() { return inkSeries(); }
static juce::Colour kGreenC()    { return inkDisp() ? juce::Colour (0xfff1f0ec) : juce::Colour (0xff8dffa8); }
static juce::Colour kGreenDimC() { return inkDisp() ? juce::Colour (0xff4a4d4b) : juce::Colour (0xff2f5a3a); }
static juce::Colour kAmberC()    { return inkDisp() ? juce::Colour (0xfff1f0ec) : juce::Colour (0xffffb13b); }
static juce::Colour dc (juce::Colour c, juce::Colour inkC = juce::Colour (0xfff1f0ec)) { return inkDisp() ? inkC.withAlpha (c.getFloatAlpha()) : c; }

//==============================================================================
float ParamDisplay::val (const juce::String& id) const
{
    if (auto* p = proc.apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}
void ParamDisplay::set (const juce::String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
}
void ParamDisplay::begin (const juce::String& id) { if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture(); }
void ParamDisplay::end (const juce::String& id)   { if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture(); }

void ParamDisplay::timerCallback()
{
    if (! isShowing()) return;
    bool changed = alwaysRepaint();
    if ((int) last.size() != watch.size()) { last.assign ((size_t) watch.size(), -1e9f); changed = true; }
    for (int i = 0; i < watch.size(); ++i)
    {
        const float v = val (watch[i]);
        if (std::abs (v - last[(size_t) i]) > 1e-6f) { last[(size_t) i] = v; changed = true; }
    }
    if (changed) repaint();
}

//==============================================================================
// Envelope editor
EnvelopeDisplay::EnvelopeDisplay (ProcessorBase& p, const juce::String& t, juce::String a, juce::String d, juce::String s, juce::String r, juce::String c)
    : ParamDisplay (p, { a, d, s, r, c }, 30), title (t), idA (a), idD (d), idS (s), idR (r), idC (c)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

EnvelopeDisplay::Geo EnvelopeDisplay::geo() const
{
    Geo g;
    g.plot = getLocalBounds().toFloat().reduced (10.0f, 0.0f).withTrimmedTop (18.0f).withTrimmedBottom (20.0f);
    const float W = g.plot.getWidth(), maxW = W * 0.27f;
    g.x0 = g.plot.getX();
    g.xA = g.x0 + juce::jmax (2.0f, timeToW (val (idA), 10.0f, maxW));
    g.xD = g.xA + juce::jmax (2.0f, timeToW (val (idD), 10.0f, maxW));
    g.xS = g.xD + W * 0.13f;
    g.xR = g.xS + juce::jmax (2.0f, timeToW (val (idR), 15.0f, maxW));
    g.yTop = g.plot.getY(); g.yBot = g.plot.getBottom();
    g.ySus = g.yBot - val (idS) * (g.yBot - g.yTop);
    const float k = val (idC) * 8.0f;
    g.curveHandle = { (g.x0 + g.xA) * 0.5f, g.yBot - nw::Envelope::shape (0.5f, k) * (g.yBot - g.yTop) };
    return g;
}

int EnvelopeDisplay::pointAt (juce::Point<float> p) const
{
    const auto g = geo();
    const juce::Point<float> pts[5] { { g.xA, g.yTop }, { g.xD, g.ySus }, { g.xS, g.ySus }, { g.xR, g.yBot }, g.curveHandle };
    int best = -1; float bd = 12.0f;
    for (int i = 0; i < 5; ++i) if (pts[i].getDistanceFrom (p) < bd) { bd = pts[i].getDistanceFrom (p); best = i; }
    return best;
}

void EnvelopeDisplay::mouseMove (const juce::MouseEvent& e) { const int h = pointAt (e.position); if (h != hover) { hover = h; repaint(); } }

void EnvelopeDisplay::mouseDown (const juce::MouseEvent& e)
{
    drag = pointAt (e.position);
    if (drag < 0)
    {   // click into a segment: grab the nearest editable point horizontally
        const auto g = geo();
        if (e.position.x < g.xA) drag = 0; else if (e.position.x < g.xD) drag = 1; else if (e.position.x < g.xS) drag = 2; else drag = 3;
    }
    dragStart = e.position; dragCurve0 = val (idC);
    for (auto& id : { idA, idD, idS, idR, idC }) begin (id);
}

void EnvelopeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    const auto g = geo();
    const float W = g.plot.getWidth(), maxW = W * 0.27f;
    const float h = g.yBot - g.yTop;
    const float sus = juce::jlimit (0.0f, 1.0f, (g.yBot - e.position.y) / h);
    switch (drag)
    {
        case 0: set (idA, juce::jlimit (0.001f, 10.0f, wToTime (e.position.x - g.x0, 10.0f, maxW))); break;
        case 1: set (idD, juce::jlimit (0.01f, 10.0f, wToTime (e.position.x - g.xA, 10.0f, maxW))); set (idS, sus); break;
        case 2: set (idS, sus); break;
        case 3: set (idR, juce::jlimit (0.01f, 15.0f, wToTime (e.position.x - g.xS, 15.0f, maxW))); break;
        case 4: set (idC, juce::jlimit (-1.0f, 1.0f, dragCurve0 - (e.position.y - dragStart.y) / 70.0f)); break;
        default: break;
    }
    hover = drag;
    repaint();
}

void EnvelopeDisplay::mouseUp (const juce::MouseEvent&)
{
    for (auto& id : { idA, idD, idS, idR, idC }) end (id);
    drag = -1;
}

static juce::String secs (float t) { return t < 0.995f ? juce::String (t * 1000.0f, 0) + "ms" : juce::String (t, t < 10.0f ? 2 : 1) + "s"; }

void EnvelopeDisplay::paint (juce::Graphics& gr)
{
    const auto b = getLocalBounds().toFloat();
    mat::screenFace (gr, b, kGreenDimC().withAlpha (0.55f), 8, 4);
    const auto g = geo();
    const float k = val (idC) * 8.0f;

    // envelope path (exactly the synth's segment formula)
    juce::Path p; p.startNewSubPath (g.x0, g.yBot);
    const int steps = 40;
    for (int i = 1; i <= steps; ++i) { const float t = (float) i / steps; p.lineTo (g.x0 + (g.xA - g.x0) * t, g.yBot - nw::Envelope::shape (t, k) * (g.yBot - g.yTop)); }
    for (int i = 1; i <= steps; ++i) { const float t = (float) i / steps; p.lineTo (g.xA + (g.xD - g.xA) * t, g.yTop + (g.ySus - g.yTop) * nw::Envelope::shape (t, k)); }
    p.lineTo (g.xS, g.ySus);
    for (int i = 1; i <= steps; ++i) { const float t = (float) i / steps; p.lineTo (g.xS + (g.xR - g.xS) * t, g.ySus + (g.yBot - g.ySus) * nw::Envelope::shape (t, k)); }
    // filled area (phosphor glow under the line)
    juce::Path fill (p); fill.lineTo (g.xR, g.yBot); fill.closeSubPath();
    gr.setColour (kGreenC().withAlpha (0.07f)); gr.fillPath (fill);
    mat::trace (gr, p, kGreenC(), 1.4f);

    // stage separators + labels
    gr.setColour (kGreenDimC());
    for (float x : { g.xA, g.xD, g.xS }) for (float y = g.yTop; y < g.yBot; y += 5) gr.fillRect (x, y, 1.0f, 2.0f);
    gr.setFont (DroneLookAndFeel::mono (9.0f)); gr.setColour (kGreenC().withAlpha (0.8f));
    gr.drawText ("A", juce::Rectangle<float> (g.x0, g.yBot + 2, g.xA - g.x0, 10), juce::Justification::centred);
    gr.drawText ("D", juce::Rectangle<float> (g.xA, g.yBot + 2, g.xD - g.xA, 10), juce::Justification::centred);
    gr.drawText ("S", juce::Rectangle<float> (g.xD, g.yBot + 2, g.xS - g.xD, 10), juce::Justification::centred);
    gr.drawText ("R", juce::Rectangle<float> (g.xS, g.yBot + 2, g.xR - g.xS, 10), juce::Justification::centred);

    // handles: square points like a vector display
    const juce::Point<float> pts[5] { { g.xA, g.yTop }, { g.xD, g.ySus }, { g.xS, g.ySus }, { g.xR, g.yBot }, g.curveHandle };
    for (int i = 0; i < 5; ++i)
    {
        const bool hot = i == hover || i == drag;
        gr.setColour (hot ? juce::Colours::white : kGreenC());
        if (i == 4) gr.drawEllipse (juce::Rectangle<float> (hot ? 10.0f : 8.0f, hot ? 10.0f : 8.0f).withCentre (pts[i]), 1.2f);
        else gr.fillRect (juce::Rectangle<float> (hot ? 7.0f : 5.0f, hot ? 7.0f : 5.0f).withCentre (pts[i]));
    }

    // header / readout
    gr.setFont (DroneLookAndFeel::mono (10.0f));
    gr.setColour (kGreenC());
    gr.drawText (title, juce::Rectangle<float> (6, 3, 100, 12), juce::Justification::centredLeft);
    const float c = val (idC);
    gr.drawText ("A " + secs (val (idA)) + "  D " + secs (val (idD)) + "  S " + juce::String ((int) std::lround (val (idS) * 100)) + "%  R " + secs (val (idR))
                     + "  C " + (c >= 0 ? "+" : "") + juce::String (c, 2),
                 juce::Rectangle<float> (70, 3, b.getWidth() - 76, 12), juce::Justification::centredRight);
    mat::glass (gr, b);
}

//==============================================================================
// Spectrum
SpectrumDisplay::SpectrumDisplay (ProcessorBase& p) : ParamDisplay (p, { "thresh", "tilt", "fftSize" }, 25) {}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    mat::screenFace (g, b, dc (juce::Colour (0xff34433a), juce::Colour (0xff2a2c2b)), 6, 5);
    proc.copyLevels (lv); proc.copyGateCurve (gate);
    const int n = proc.getFftSize(), half = n / 2 + 1;
    const float binHz = 48000.0f / (float) n;
    const auto plot = b.reduced (4.0f, 0.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto xOf = [&] (float f) { return plot.getX() + plot.getWidth() * std::log (f / 30.0f) / std::log (18000.0f / 30.0f); };
    auto yOf = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 100.0f); };

    if ((int) lv.size() >= half && (int) gate.size() >= half)
    {
        juce::Path spec, gp;
        for (size_t i = 0; i < smooth.size(); ++i)
        {
            const float f = 30.0f * std::pow (18000.0f / 30.0f, (float) i / (float) (smooth.size() - 1));
            const int k = juce::jlimit (1, half - 1, (int) (f / binHz));
            smooth[i] += (lv[(size_t) k] - smooth[i]) * 0.35f;
            const float x = xOf (f), y = yOf (smooth[i]);
            i == 0 ? spec.startNewSubPath (x, y) : spec.lineTo (x, y);
            const float yg = plot.getBottom() - gate[(size_t) k] * plot.getHeight() * 0.35f;
            i == 0 ? gp.startNewSubPath (x, yg) : gp.lineTo (x, yg);
        }
        juce::Path fill (spec); fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
        g.setColour (dc (juce::Colour (0xff73d2e6)).withAlpha (0.10f)); g.fillPath (fill);
        mat::trace (g, spec, dc (juce::Colour (0xff73d2e6)), 1.1f);
        mat::trace (g, gp, dc (juce::Colour (0xffe9e16b), juce::Colour (0xffa9aaa6)), 1.0f);
    }
    // threshold line with tilt
    {
        juce::Path th;
        const float t0 = val ("thresh"), tilt = val ("tilt");
        for (int i = 0; i <= 40; ++i)
        {
            const float f = 30.0f * std::pow (18000.0f / 30.0f, (float) i / 40.0f);
            const float y = yOf (t0 + tilt * std::log2 (f / 1000.0f));
            i == 0 ? th.startNewSubPath (xOf (f), y) : th.lineTo (xOf (f), y);
        }
        juce::Path dashed; const float d[] { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, th, d, 2);
        g.setColour (juce::Colour (0xffff6a5a)); g.fillPath (dashed);
    }
    g.setFont (DroneLookAndFeel::mono (9.0f));
    g.setColour (dc (juce::Colour (0xffd8d8d0)));
    g.drawText ("SPECTRUM  FFT " + juce::String (n), juce::Rectangle<float> (6, 2, b.getWidth() - 12, 12), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffff6a5a)); g.drawText ("THR", juce::Rectangle<float> (6, 2, b.getWidth() - 12, 12), juce::Justification::centredRight);
    g.setColour (juce::Colour (0xff9aa39c));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), juce::Rectangle<float> (30, 10).withCentre ({ xOf (f), b.getBottom() - 7 }), juce::Justification::centred);
    mat::glass (g, b);
}

//==============================================================================
// Note lamps
NoteLamps::NoteLamps (ProcessorBase& p) : ParamDisplay (p, { "tuneKey", "tuneScale", "tuneAmt" }, 20)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> NoteLamps::lamp (int note) const
{
    static const int whiteIdx[12] { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    static const float blackPos[12] { 0, 0.5f, 0, 1.5f, 0, 0, 3.5f, 0, 4.5f, 0, 5.5f, 0 };
    const auto r = getLocalBounds().toFloat().reduced (6.0f, 18.0f);
    const float cw = r.getWidth() / 7.0f, d = juce::jmin (cw * 0.62f, r.getHeight() * 0.36f);
    if (whiteIdx[note] >= 0) return juce::Rectangle<float> (d, d).withCentre ({ r.getX() + cw * ((float) whiteIdx[note] + 0.5f), r.getBottom() - d * 0.6f });
    return juce::Rectangle<float> (d, d).withCentre ({ r.getX() + cw * (blackPos[note] + 0.5f), r.getY() + d * 0.6f });
}

void NoteLamps::paint (juce::Graphics& g)
{
    const int key = (int) std::lround (val ("tuneKey"));
    const uint16_t mask = tuneMask ((int) std::lround (val ("tuneScale")));
    const float amt = val ("tuneAmt");
    const auto& names = keyNames();
    for (int note = 0; note < 12; ++note)
    {
        const auto r = lamp (note);
        const int deg = (note - key + 12) % 12;
        const bool in = (mask >> deg) & 1, root = deg == 0;
        // chrome lamp holder
        g.setColour (juce::Colour (0x90000000)); g.fillEllipse (r.expanded (4.0f).translated (1, 2));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2e1dc), r.getX(), r.getY() - 4, juce::Colour (0xff55544f), r.getRight(), r.getBottom() + 4, false));
        g.fillEllipse (r.expanded (4.0f));
        g.setColour (juce::Colour (0xff0a0a0a)); g.fillEllipse (r.expanded (1.0f));
        // coloured lens: incandescent behind amber (scale) or red (key) glass
        const juce::Colour lens = root ? juce::Colour (0xffff3a24) : kAmberC();
        const float on = in ? (0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, amt * 1.5f + 0.2f)) : 0.0f;
        if (on > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (lens.withAlpha (0.30f * on), r.getCentre(), lens.withAlpha (0.0f), r.getCentre().translated (r.getWidth() * 1.4f, 0), true));
            g.fillEllipse (r.expanded (r.getWidth() * 0.9f));
        }
        g.setGradientFill (juce::ColourGradient (lens.interpolatedWith (juce::Colours::white, 0.6f * on).withMultipliedBrightness (0.25f + 0.75f * on), r.getCentre().translated (-r.getWidth() * 0.15f, -r.getHeight() * 0.15f),
                                                 lens.withMultipliedBrightness (0.18f + 0.6f * on), r.getBottomRight(), true));
        g.fillEllipse (r);
        // faceted lens reflection
        g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (r.getWidth() * 0.3f, r.getHeight() * 0.2f).withCentre (r.getCentre().translated (-r.getWidth() * 0.18f, -r.getHeight() * 0.22f)));
        // silkscreen note name
        g.setColour (dc (juce::Colour (0xffe6dfcc))); g.setFont (DroneLookAndFeel::font (8.5f, true));
        const bool black = juce::String (names[(size_t) note]).containsChar ('#');
        g.drawText (names[(size_t) note], juce::Rectangle<float> (24, 10).withCentre ({ r.getCentreX(), black ? r.getY() - 11 : r.getBottom() + 11 }), juce::Justification::centred);
    }
}

void NoteLamps::mouseUp (const juce::MouseEvent& e)
{
    for (int note = 0; note < 12; ++note)
        if (lamp (note).expanded (5.0f).contains (e.position))
        {
            begin ("tuneKey"); set ("tuneKey", (float) note); end ("tuneKey");
            return;
        }
}

//==============================================================================
// Formant
FormantDisplay::FormantDisplay (ProcessorBase& p) : ParamDisplay (p, { "formant", "vowel", "vowelAmt", "fWidth" }, 20) {}

void FormantDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    mat::screenFace (g, b, kGreenDimC().withAlpha (0.55f), 6, 4);
    const auto plot = b.reduced (6.0f, 0.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    static const float F[5][3] { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
    static const float Bw[3] { 90, 110, 160 }, A[3] { 1.0f, 0.65f, 0.4f };
    const float v = juce::jlimit (0.0f, 4.0f, val ("vowel")), amt = val ("vowelAmt");
    const float shift = std::pow (2.0f, val ("formant") / 12.0f);
    const int a = juce::jmin (3, (int) v); const float t = v - (float) a;
    float fr[3]; for (int i = 0; i < 3; ++i) fr[i] = (F[a][i] + (F[a + 1][i] - F[a][i]) * t) * shift;
    auto xOf = [&] (float f) { return plot.getX() + plot.getWidth() * std::log (f / 80.0f) / std::log (6000.0f / 80.0f); };

    juce::Path p; float mx = 0.0f; std::array<float, 120> w {};
    for (size_t i = 0; i < w.size(); ++i)
    {
        const float f = 80.0f * std::pow (6000.0f / 80.0f, (float) i / (float) (w.size() - 1));
        float s = 0.08f; for (int k = 0; k < 3; ++k) { const float d = (f - fr[k]) / (Bw[k] * 2.5f * shift); s += A[k] * std::exp (-d * d); }
        w[i] = s; mx = juce::jmax (mx, s);
    }
    for (size_t i = 0; i < w.size(); ++i)
    {
        const float f = 80.0f * std::pow (6000.0f / 80.0f, (float) i / (float) (w.size() - 1));
        const float gain = 1.0f - amt + amt * 2.2f * w[i] / mx;
        const float y = plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, gain / 2.4f);
        i == 0 ? p.startNewSubPath (xOf (f), y) : p.lineTo (xOf (f), y);
    }
    mat::trace (g, p, kGreenC(), 1.3f);
    g.setColour (kGreenC().withAlpha (0.8f));
    for (int k = 0; k < 3; ++k)
    {
        const float x = xOf (fr[k]);
        for (float y = plot.getY(); y < plot.getBottom(); y += 5) g.fillRect (x, y, 1.0f, 2.0f);
        g.setFont (DroneLookAndFeel::mono (8.5f));
        g.drawText ("F" + juce::String (k + 1), juce::Rectangle<float> (20, 10).withCentre ({ x, b.getBottom() - 7 }), juce::Justification::centred);
    }
    static const char* vn[] { "A", "E", "I", "O", "U" };
    juce::String vs = t < 0.05f ? vn[a] : t > 0.95f ? vn[a + 1] : juce::String (vn[a]) + ">" + vn[a + 1];
    g.setFont (DroneLookAndFeel::mono (10.0f)); g.setColour (kGreenC());
    g.drawText ("VOWEL " + vs, juce::Rectangle<float> (6, 2, 120, 12), juce::Justification::centredLeft);
    g.drawText ("SHIFT " + juce::String (val ("formant"), 1) + "st", juce::Rectangle<float> (6, 2, b.getWidth() - 12, 12), juce::Justification::centredRight);
    mat::glass (g, b);
}
} // namespace drone
