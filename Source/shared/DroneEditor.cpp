#include "DroneEditor.h"
#include "Materials.h"
#include "ParamInfo.h"
#include "DustLogo.h"
#include "FileOps.h"
#include "SeriesArt.h"

#if defined (__GNUC__)
 #pragma GCC diagnostic ignored "-Wmissing-field-initializers"   // page tables list only the fields they use
#endif

namespace drone
{
namespace geo
{
constexpr int barH = 40, cheek = 20, deckY = 412;
/** Upper section layout. The instrument has the scope in the middle between two knob plates,
    drONE FX has the scope on the left and one wide knob plate on the right. */
struct Layout
{
    juce::Rectangle<int> boxL, boxR, scopeBody, bezel, screen, cableArea;
    juce::Point<float> bnc1, bnc2, jackL, jackR;
    const char* jackLText; const char* jackRText; bool jackLLabelLeft, jackRLabelLeft;
    int oneX; juce::Rectangle<int> freezeB, holdB;
    std::vector<int> cols;   // knob column centres (6), rows are shared
    bool wide;
};
inline const Layout& get (bool synth)
{
    static const Layout s { { 34, 58, 270, 336 }, { 656, 58, 270, 336 }, { 318, 50, 324, 348 }, { 332, 66, 296, 224 }, { 342, 76, 276, 204 }, { 250, 340, 460, 90 },
                            { 352.0f, 376.0f }, { 608.0f, 376.0f }, { 282.0f, 360.0f }, { 678.0f, 360.0f }, "AUDIO OUT", "GATE OUT", true, false,
                            480, { 342, 300, 64, 36 }, { 554, 300, 64, 36 }, { 86, 170, 254, 706, 790, 874 }, false };
    static const Layout f { { 364, 58, 562, 336 }, { 364, 58, 562, 336 }, { 26, 50, 324, 348 }, { 40, 66, 296, 224 }, { 50, 76, 276, 204 }, { 40, 340, 640, 90 },
                            { 60.0f, 376.0f }, { 316.0f, 376.0f }, { 560.0f, 362.0f }, { 640.0f, 362.0f }, "AUDIO IN", "SC IN", true, false,
                            188, { 50, 300, 64, 36 }, { 262, 300, 64, 36 }, { 411, 505, 599, 692, 786, 880 }, true };
    return synth ? s : f;
}
}

/** Ink / Mythic: the centre piece (print or sigil) takes the place of the oscilloscope and its bezel. */
inline juce::Rectangle<int> seriesCentreRect (bool synth) { return synth ? juce::Rectangle<int> { 318, 44, 324, 252 } : juce::Rectangle<int> { 30, 44, 316, 252 }; }

/** Ink series layout (synth and FX alike): two framed columns of 2 x 3 knobs, the print in between,
    a shorter page deck under its white tab strip, then the keys (synth). Must match tools/design/series_assets.py. */
namespace inkgeo
{
    constexpr int barH = 52;                 // the preset card reaches a little into the panel
    constexpr int face = 660;                // bottom of face + deck (the keys start here)
    constexpr int deckY = 460, deckH = 200;
    constexpr int cols[4] { 84, 168, 792, 876 };
    constexpr int rows[3] { 76, 186, 296 };
    inline juce::Rectangle<int> print()  { return { 240, 46, 480, 330 }; }
    inline juce::Rectangle<int> one()    { return { 434, 322, 92, 114 }; }
    inline juce::Rectangle<int> freeze() { return { 304, 380, 64, 40 }; }
    inline juce::Rectangle<int> hold()   { return { 592, 380, 64, 40 }; }
}

/** Rendered panel textures shared by all editor instances (message thread only). */
static juce::Image& textureCache (const juce::String& key)
{
    static std::map<juce::String, juce::Image> cache;
    return cache[key];
}

static const float kStart = juce::MathConstants<float>::pi * 1.25f;
static const float kEnd   = juce::MathConstants<float>::pi * 2.75f;

//==============================================================================
// Knob
Knob::Knob (ProcessorBase& p, const juce::String& id, const juce::String& l,
            const juce::String& k, juce::Colour inkColour, bool showNumbers, int size)
    : paramId (id), proc (p), label (l), kind (k), ink (inkColour), numbers (showNumbers), knobSize (size),
      defIdx (defIndex (id.toStdString()))
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (kStart, kEnd, true);
    slider.getProperties().set ("kind", kind);
    slider.getProperties().set ("seed", (int) (id.hashCode() & 0x7fffffff));
    slider.setMouseDragSensitivity (knobSize > 60 ? 320 : 240);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
    if (auto* prm = p.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
    startTimerHz (25);
}

void Knob::resized()
{
    const int d = knobSize + 6;
    const int wall = knobSize < 30 ? 6 : juce::roundToInt ((float) knobSize * 0.24f) + 6;   // room for the side wall below the cap
    slider.setBounds ((getWidth() - d) / 2, knobSize < 30 ? (getHeight() - d - 4) / 2 : (numbers ? 12 : 8), d, d + 4 + wall);
}

void Knob::mouseEnter (const juce::MouseEvent&)
{
    if (auto* ed = findParentComponentOfClass<DroneEditor>())
    {
        juce::String t = paramInfo (paramId.toStdString());
        if (const int cc = proc.getMappedCC (paramId); cc >= 0) t << "   [MIDI CC " << cc << "]";
        ed->setInfo (label.isNotEmpty() ? label : paramId, t);
    }
    repaint();
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void Knob::showMenu()
{
    juce::PopupMenu m;
    const int cc = proc.getMappedCC (paramId);
    m.addSectionHeader (label);
    m.addItem (1, proc.isLearning (paramId) ? "Cancel MIDI Learn" : "MIDI Learn");
    m.addItem (2, cc >= 0 ? "Clear MIDI (CC " + juce::String (cc) + ")" : "Clear MIDI", cc >= 0);
    m.addSeparator();
    juce::PopupMenu add;
    for (int s = 1; s < ProcessorBase::kNumSources; ++s) add.addItem (100 + s, modSourceNames()[(size_t) s]);
    m.addSubMenu ("Modulate with", add, defIdx >= 0 && std::find (proc.getModTargets().begin(), proc.getModTargets().end(), defIdx) != proc.getModTargets().end());
    m.addItem (3, "Remove modulation", proc.getModDepth (defIdx) > 0.0f);
    m.addSeparator();
    m.addItem (4, "Reset to default");
    juce::Component::SafePointer<Knob> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (findParentComponentOfClass<DroneEditor>()), [safe] (int r)
    {
        if (! safe) return;
        auto& k = *safe;
        if (r == 1) { if (k.proc.isLearning (k.paramId)) k.proc.cancelMidiLearn(); else k.proc.startMidiLearn (k.paramId); }
        else if (r == 2) k.proc.clearMidiMapping (k.paramId);
        else if (r == 3) k.proc.removeModRoutes (k.paramId);
        else if (r == 4) k.slider.setValue (k.slider.getDoubleClickReturnValue(), juce::sendNotificationSync);
        else if (r > 100) k.proc.addModRoute (r - 100, k.paramId, 0.3f);
        k.repaint();
    });
}

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    const int src = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();
    if (proc.addModRoute (src, paramId, 0.3f) >= 0)
        if (auto* ed = findParentComponentOfClass<DroneEditor>())
            ed->setInfo (label, juce::String (modSourceNames()[(size_t) src]) + " now modulates " + label + " (+30%). Change the amount on the MATRIX page.");
    repaint();
}

void Knob::timerCallback()
{
    const float off = proc.getModOffset (defIdx), depth = proc.getModDepth (defIdx);
    const bool learning = proc.isLearning (paramId);
    if (std::abs (off - lastOffset) > 0.002f || std::abs (depth - lastDepth) > 0.001f || learning || learning != lastLearning)
    {
        lastOffset = off; lastDepth = depth; lastLearning = learning;
        repaint();
    }
}

void Knob::paint (juce::Graphics& g)
{
    const auto kb = slider.getBounds().toFloat();
    const juce::Point<float> c (kb.getCentreX(), kb.getY() + kb.getWidth() * 0.5f);
    const float r = (float) knobSize * 0.5f;
    const auto& lf = static_cast<DroneLookAndFeel&> (getLookAndFeel());
    const bool series = lf.series();
    if (series) ink = lf.inkFor (*this);
    // seen from above: only a soft contact shadow, a little towards the bottom right
    for (int i = 0; i < (exportMode() || series ? 0 : 5); ++i)
    {
        const float t = (float) i / 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.12f * (1.0f - t * 0.7f)));
        g.fillEllipse (juce::Rectangle<float> ((r - 3.0f) * 2.0f + r * 0.22f * t, (r - 3.0f) * 2.0f + r * 0.22f * t).withCentre (c.translated (r * 0.06f + r * 0.05f * t, r * 0.09f + r * 0.07f * t)));
    }
    if (series) DroneLookAndFeel::drawSeriesScale (g, c, r, (float) slider.valueToProportionOfLength (slider.getValue()), kStart, kEnd, ink, lf.pal);
    else DroneLookAndFeel::drawScale (g, c, r, kStart, kEnd, ink.withAlpha (0.85f), numbers);

    // modulation: amber LED ring segment from the set value to the modulated value, faint band = range
    const auto& pal = static_cast<DroneLookAndFeel&> (getLookAndFeel()).pal;
    const float depth = proc.getModDepth (defIdx);
    if (depth > 0.0f)
    {
        const float base = (float) slider.valueToProportionOfLength (slider.getValue());
        const float mod = juce::jlimit (0.0f, 1.0f, base + proc.getModOffset (defIdx));
        const float rr = r + 4.5f;
        auto ang = [] (float p) { return kStart + p * (kEnd - kStart); };
        juce::Path band; band.addCentredArc (c.x, c.y, rr, rr, 0, ang (juce::jlimit (0.0f, 1.0f, base - depth)), ang (juce::jlimit (0.0f, 1.0f, base + depth)), true);
        g.setColour (pal.modRing.withAlpha (0.18f)); g.strokePath (band, juce::PathStrokeType (3.0f));
        juce::Path live; live.addCentredArc (c.x, c.y, rr, rr, 0, ang (juce::jmin (base, mod)), ang (juce::jmax (base, mod)) + 0.001f, true);
        g.setColour (pal.modRing.withAlpha (0.35f)); g.strokePath (live, juce::PathStrokeType (4.5f));
        g.setColour (pal.modRing); g.strokePath (live, juce::PathStrokeType (1.8f));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ c.x + std::sin (ang (mod)) * rr, c.y - std::cos (ang (mod)) * rr }));
    }
    if (dropHover)
    {
        g.setColour (pal.modRing.withAlpha (0.8f));
        g.drawEllipse (juce::Rectangle<float> ((r + 9) * 2, (r + 9) * 2).withCentre (c), 1.5f);
    }

    const bool learning = proc.isLearning (paramId);
    if (lf.pal.series == 1 && knobSize >= 30)
    {   // Ink: name and current value printed under every knob
        auto lr = getLocalBounds().removeFromBottom (30);
        if (kind == "scope")
        {   // the big knob sits on the print: a small paper label keeps it readable
            const auto plate = lr.toFloat().withSizeKeepingCentre (64.0f, 28.0f);
            g.setColour (lf.pal.night ? juce::Colour (0xf0161819) : juce::Colour (0xf0f3f2ee)); g.fillRoundedRectangle (plate, 2.0f);
        }
        const bool active = slider.isMouseOverOrDragging();
        g.setColour (learning && (juce::Time::getMillisecondCounter() / 300) % 2 ? lf.pal.led : ink);
        g.setFont (DroneLookAndFeel::font (10.0f, true));
        g.drawFittedText (learning ? juce::String ("LEARN...") : label, lr.removeFromTop (15), juce::Justification::centred, 1);
        g.setColour (ink.withAlpha (active ? 1.0f : 0.72f)); g.setFont (DroneLookAndFeel::font (9.5f, false));
        juce::String valueText = slider.getTextFromValue (slider.getValue());
        if (auto* prm = proc.apvts.getParameter (paramId)) valueText = prm->getCurrentValueAsText();   // the parameter's own wording ("180 ms")
        {   // while dragging a free parameter can read "144.086 ms": keep it to sensible digits
            const auto num = valueText.initialSectionContainingOnly ("+-0123456789.");
            const int dot = num.indexOfChar ('.');
            if (dot >= 0 && num.containsAnyOf ("0123456789"))
            {
                const double v = num.getDoubleValue();
                const int keep = std::abs (v) >= 100 ? 0 : std::abs (v) >= 10 ? 1 : 2;
                if (num.length() - dot - 1 > keep)
                    valueText = (num.startsWithChar ('+') && v >= 0 ? "+" : "") + (keep == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, keep)) + valueText.substring (num.length());
            }
        }
        g.drawFittedText (valueText, lr, juce::Justification::centredTop, 1);
        if (proc.getMappedCC (paramId) >= 0)
        {
            g.setColour (ink.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (7.5f, true));
            g.drawText ("M", juce::Rectangle<float> (10, 9).withCentre ({ c.x + r + 8, c.y - r - 2 }), juce::Justification::centred);
        }
        return;
    }
    const bool show = slider.isMouseOverOrDragging() || learning;
    auto txt = learning ? juce::String ("LEARN...") : (slider.isMouseOverOrDragging() ? slider.getTextFromValue (slider.getValue()) : label);
    if (txt.isEmpty()) return;
    const auto lr = knobSize < 30 ? getLocalBounds().withSizeKeepingCentre (getWidth(), 15) : getLocalBounds().removeFromBottom (15);
    if (show)
    {
        const float tw = juce::GlyphArrangement::getStringWidth (DroneLookAndFeel::font (10.0f, true), txt) + 10.0f;
        const auto tag = juce::Rectangle<float> (tw, 14.0f).withCentre (lr.toFloat().getCentre());
        g.setColour (learning && (juce::Time::getMillisecondCounter() / 300) % 2 ? pal.led : (series ? ink : juce::Colour (0xffe9e3cf)));
        if (series) g.fillRoundedRectangle (tag, 3.0f); else g.fillRect (tag);
        g.setColour (series ? (ink.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff141614) : juce::Colour (0xfff4f3ef)) : juce::Colour (0xff1a1a18));
    }
    else g.setColour (ink);
    g.setFont (DroneLookAndFeel::font (10.0f, true));
    g.drawFittedText (txt, lr, juce::Justification::centred, 1);
    if (proc.getMappedCC (paramId) >= 0 && ! show)
    {   // small "M" tag: this knob is mapped to a MIDI CC
        g.setColour (ink.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (7.5f, true));
        g.drawText ("M", juce::Rectangle<float> (10, 9).withCentre ({ c.x + r + 8, c.y - r - 2 }), juce::Justification::centred);
    }
}
//==============================================================================
LedButton::LedButton (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& buttonText, const juce::String& style)
    : juce::TextButton (buttonText)
{
    setClickingTogglesState (true);
    getProperties().set ("style", style);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

//==============================================================================
// Scope
Scope::Scope (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    padTargets = { "gSize", "density", "posScatter", "pitchScatter", "motion", "tame", "mix", "decay", "vSize", "shimmer", "stretch" };
    dots.reserve (400);
    scope.resize (480);
    if (pal.series != 0) art = std::make_unique<CentreArt> (p, false);
    startTimerHz (pal.series == 1 ? 60 : 30);   // Ink: the living print runs at 60 fps
}

juce::Rectangle<float> Scope::grid() const
{
    return getLocalBounds().toFloat().reduced (6.0f, 0.0f).withTrimmedTop (16.0f).withTrimmedBottom (18.0f);
}

void Scope::setPad (juce::Point<float> l)
{
    const auto gr = grid();
    const float x = juce::jlimit (0.0f, 1.0f, (l.x - gr.getX()) / gr.getWidth());
    const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (l.y - gr.getY()) / gr.getHeight());
    proc.apvts.state.setProperty ("padX", x, nullptr);
    proc.apvts.state.setProperty ("padY", y, nullptr);
    applyPad (x, y);
}

void Scope::applyPad (float x, float y)
{
    auto lerp = [] (float a, float b, float t) { return a + (b - a) * t; };
    auto lerpLog = [] (float a, float b, float t) { return std::exp (std::log (a) + (std::log (b) - std::log (a)) * t); };
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("gSize", lerpLog (700.f, 45.f, x));
    set ("density", lerpLog (14.f, 95.f, x));
    set ("posScatter", lerp (0.05f, 0.6f, x));
    set ("pitchScatter", x < 0.5f ? lerp (0.f, 0.6f, x * 2) : lerp (0.6f, 7.f, (x - 0.5f) * 2));
    set ("motion", lerp (0.1f, 0.8f, x));
    set ("tame", lerp (0.8f, 0.3f, x));
    set ("mix", lerp (0.25f, 0.88f, y));
    set ("decay", lerpLog (3.f, 45.f, y));
    set ("vSize", lerp (0.7f, 1.95f, y));
    set ("shimmer", y < 0.4f ? 0.f : lerp (0.f, 0.6f, (y - 0.4f) / 0.6f));
    set ("stretch", lerpLog (4.f, 64.f, y));
}

void Scope::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    for (auto& id : padTargets) if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
    setPad (e.position);
}
void Scope::mouseDrag (const juce::MouseEvent& e) { setPad (e.position); }
void Scope::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    for (auto& id : padTargets) if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
}

void Scope::timerCallback()
{
    const auto gr = grid();
    const int n = proc.readGrains (evtRead, evtBuf.data(), (int) evtBuf.size());
    if (art)
    {
        std::vector<juce::Point<float>> grains;
        for (int i = 0; i < n; ++i) grains.push_back ({ evtBuf[(size_t) i].pos, juce::jlimit (-24.0f, 24.0f, evtBuf[(size_t) i].semi) / 24.0f });
        art->tick (grains);
        repaint();
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        const auto& e = evtBuf[(size_t) i];
        if (dots.size() >= 360) dots.erase (dots.begin());
        dots.push_back ({ gr.getX() + e.pos * gr.getWidth(),
                          gr.getY() + gr.getHeight() * (0.62f - juce::jlimit (-24.0f, 24.0f, e.semi) / 24.0f * 0.2f), 1.0f });
    }
    for (auto& d : dots) d.life -= 0.03f;     // phosphor persistence
    dots.erase (std::remove_if (dots.begin(), dots.end(), [] (const Dot& d) { return d.life <= 0; }), dots.end());

    proc.copyGateCurve (gate);
    if (gate.size() > 8)
    {
        const float binHz = 48000.0f / (float) nw::SpectralProcessor::N;
        for (size_t i = 0; i < fft.size(); ++i)
        {
            const float f = 40.0f * std::pow (16000.0f / 40.0f, (float) i / (float) (fft.size() - 1));
            const size_t k = juce::jlimit<size_t> (1, gate.size() - 1, (size_t) (f / binHz));
            fft[i] += (gate[k] - fft[i]) * 0.4f;
        }
    }
    proc.readScope (scope.data(), (int) scope.size());
    float pk = 0.0f; for (float v : scope) pk = juce::jmax (pk, std::abs (v));
    const float target = 0.9f / juce::jmax (0.06f, pk);
    scopeGain += (target - scopeGain) * 0.06f;
    repaint();
}

static void drawDashed (juce::Graphics& g, juce::Line<float> l, float dash, float gap, float w)
{
    const float len = l.getLength();
    for (float t = 0; t < len; t += dash + gap)
        g.drawLine (juce::Line<float> (l.getPointAlongLine (t), l.getPointAlongLine (juce::jmin (len, t + dash))), w);
}

void Scope::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    if (art)
    {
        art->paint (g, b.reduced (4.0f, 2.0f), pal);
        // the XY pad stays: a small ring where texture (x) and space (y) are set
        const float px = (float) proc.apvts.state.getProperty ("padX", 0.35f);
        const float py = (float) proc.apvts.state.getProperty ("padY", 0.45f);
        const auto gr = grid();
        const juce::Point<float> pc (gr.getX() + px * gr.getWidth(), gr.getY() + (1.0f - py) * gr.getHeight());
        const auto ink = pal.series == 1 ? pal.paperInk : pal.bedInk;
        g.setColour (ink.withAlpha (dragging || isMouseOver() ? 0.85f : 0.35f));
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pc), 1.0f);
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (pc));
        if (dragging || isMouseOver())
        {
            g.setFont (DroneLookAndFeel::font (8.5f, false));
            g.drawText ("texture  x   /   space  y", b.withHeight (14.0f), juce::Justification::centred);
        }
        return;
    }
    juce::Path clip; clip.addRoundedRectangle (b, 7.0f);
    g.reduceClipRegion (clip);

    // CRT face: slightly lighter in the centre, dark corners
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff101612), b.getCentreX(), b.getCentreY(), pal.screen, b.getRight(), b.getBottom(), true));
    g.fillRect (b);

    const auto gr = grid();
    const float dx = gr.getWidth() / 10.0f, dy = gr.getHeight() / 8.0f;

    // graticule (dotted, with fine ticks on the centre axes)
    g.setColour (pal.grid);
    for (int i = 0; i <= 10; ++i)
        for (float y = gr.getY(); y <= gr.getBottom(); y += 4.0f)
            g.fillRect (gr.getX() + dx * (float) i - 0.5f, y, 1.0f, 1.0f);
    for (int j = 0; j <= 8; ++j)
        for (float x = gr.getX(); x <= gr.getRight(); x += 4.0f)
            g.fillRect (x, gr.getY() + dy * (float) j - 0.5f, 1.0f, 1.0f);
    g.setColour (pal.grid.brighter (0.25f));
    for (int i = 0; i <= 50; ++i)
    {
        const float x = gr.getX() + dx * (float) i / 5.0f;
        g.drawVerticalLine ((int) x, gr.getCentreY() - 2.5f, gr.getCentreY() + 2.5f);
    }
    for (int j = 0; j <= 40; ++j)
    {
        const float y = gr.getY() + dy * (float) j / 5.0f;
        g.drawHorizontalLine ((int) y, gr.getCentreX() - 2.5f, gr.getCentreX() + 2.5f);
    }

    // grains: persistence dots
    for (auto& d : dots)
    {
        g.setColour (juce::Colour (0xffe8e6d8).withAlpha (0.55f * d.life));
        g.fillRect (d.x - 1.0f, d.y - 1.0f, 2.0f, 2.0f);
    }

    // CH2: spectral gate as FFT (log frequency)
    {
        juce::Path p;
        const float base = gr.getBottom() - dy * 0.3f;
        for (size_t i = 0; i < fft.size(); ++i)
        {
            const float x = gr.getX() + gr.getWidth() * (float) i / (float) (fft.size() - 1);
            const float y = base - fft[i] * dy * 2.6f;
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (pal.ch2.withAlpha (0.16f)); g.strokePath (p, juce::PathStrokeType (3.0f));   // phosphor bloom
        g.setColour (pal.ch2); g.strokePath (p, juce::PathStrokeType (1.1f));
    }

    // CH1: output waveform
    const float zero1 = gr.getY() + dy * 2.6f;
    {
        juce::Path p;
        const int N = (int) scope.size();
        for (int i = 0; i < N; ++i)
        {
            const float x = gr.getX() + gr.getWidth() * (float) i / (float) (N - 1);
            const float y = juce::jlimit (gr.getY(), gr.getBottom(), zero1 - scope[(size_t) i] * scopeGain * dy * 1.8f);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (pal.ch1.withAlpha (0.16f)); g.strokePath (p, juce::PathStrokeType (3.2f));
        g.setColour (pal.ch1); g.strokePath (p, juce::PathStrokeType (1.2f));
    }

    // channel ground markers on the left edge
    auto marker = [&g] (float y, juce::Colour c, const char* t)
    {
        juce::Path m; m.startNewSubPath (0, y - 5); m.lineTo (9, y - 5); m.lineTo (13, y); m.lineTo (9, y + 5); m.lineTo (0, y + 5); m.closeSubPath();
        g.setColour (c); g.fillPath (m);
        g.setColour (juce::Colours::black); g.setFont (DroneLookAndFeel::mono (9.0f));
        g.drawText (t, juce::Rectangle<float> (0, y - 5, 10, 10), juce::Justification::centred);
    };
    marker (zero1, pal.ch1, "1");
    marker (gr.getBottom() - dy * 0.3f, pal.ch2, "2");

    // XY cursors = Texture (X) × Space (Y)
    const float px = (float) proc.apvts.state.getProperty ("padX", 0.35f);
    const float py = (float) proc.apvts.state.getProperty ("padY", 0.45f);
    const float cx = gr.getX() + px * gr.getWidth(), cy = gr.getY() + (1.0f - py) * gr.getHeight();
    g.setColour (pal.cursor.withAlpha (dragging ? 0.95f : 0.75f));
    drawDashed (g, { cx, gr.getY(), cx, gr.getBottom() }, 3.0f, 3.0f, 1.0f);
    drawDashed (g, { gr.getX(), cy, gr.getRight(), cy }, 3.0f, 3.0f, 1.0f);
    g.drawEllipse (juce::Rectangle<float> (11, 11).withCentre ({ cx, gr.getY() + 7 }), 1.0f);
    g.drawEllipse (juce::Rectangle<float> (11, 11).withCentre ({ gr.getRight() - 7, cy }), 1.0f);
    g.setFont (DroneLookAndFeel::mono (8.5f));
    g.drawText ("a", juce::Rectangle<float> (11, 11).withCentre ({ cx, gr.getY() + 7 }), juce::Justification::centred);
    g.drawText ("b", juce::Rectangle<float> (11, 11).withCentre ({ gr.getRight() - 7, cy }), juce::Justification::centred);

    // burn-in: the status text has been on this tube for years
    g.setFont (DroneLookAndFeel::mono (10.0f));
    g.setColour (juce::Colour (0x10a0ffa0));
    g.drawText ("drONE    Trig'd", juce::Rectangle<float> (7, 3, 160, 12), juce::Justification::centredLeft);
    g.drawText ("CH1 OUT  CH2 GATE FFT", juce::Rectangle<float> (7, b.getBottom() - 14, 200, 12), juce::Justification::centredLeft);

    // status lines
    const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    g.setFont (DroneLookAndFeel::mono (10.0f));
    g.setColour (juce::Colour (0xffd8d8d0));
    g.drawText (proc.synth ? "drONE" : "drONE FX", juce::Rectangle<float> (6, 2, 80, 12), juce::Justification::centredLeft);
    g.setColour (frozen ? juce::Colour (0xffff5a4a) : juce::Colour (0xff9be38c));
    g.drawText (frozen ? "STOP" : "Trig'd", juce::Rectangle<float> (88, 2, 60, 12), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffd8d8d0));
    g.drawText ("XY:TEX/SPC", juce::Rectangle<float> (b.getRight() - 96, 2, 90, 12), juce::Justification::centredRight);
    const float fy = b.getBottom() - 15;
    g.setColour (pal.ch1); g.drawText ("CH1 OUT", juce::Rectangle<float> (6, fy, 70, 12), juce::Justification::centredLeft);
    g.setColour (pal.ch2); g.drawText ("CH2 GATE FFT", juce::Rectangle<float> (78, fy, 90, 12), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffd8d8d0));
    g.drawText ("M 5.00ms", juce::Rectangle<float> (b.getRight() - 76, fy, 70, 12), juce::Justification::centredRight);

    // tube glass: dark vignette + faint reflection of the studio light
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), b.getCentreX(), b.getCentreY(),
                                             juce::Colours::black.withAlpha (0.5f), b.getX(), b.getY(), true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), b.getX(), b.getY(),
                                             juce::Colours::white.withAlpha (0.0f), b.getX() + b.getWidth() * 0.45f, b.getY() + b.getHeight() * 0.5f, false));
    g.fillRect (b);
}

//==============================================================================
// Cables (scope BNC → panel jacks)
static void drawCable (juce::Graphics& g, const juce::Path& p, juce::Colour band, juce::Point<float> bandAt)
{
    // shadow on the panel
    g.setColour (juce::Colour (0x55000000));
    g.strokePath (p, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (3.0f, 5.0f));
    // rubber jacket
    g.setColour (juce::Colour (0xff121212));
    g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff2e2e2d));
    g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // specular line (light from above)
    g.setColour (juce::Colour (0x40ffffff));
    g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-0.8f, -1.6f));
    // coloured heat-shrink band near the BNC end (channel colour code)
    g.setColour (band.darker (0.15f)); g.fillRect (juce::Rectangle<float> (9.0f, 6.0f).withCentre (bandAt));
    g.setColour (band.brighter (0.3f).withAlpha (0.6f)); g.fillRect (juce::Rectangle<float> (9.0f, 1.5f).withCentre (bandAt.translated (0, -2)));
}

static void drawBncPlug (juce::Graphics& g, juce::Point<float> c)
{
    // bayonet sleeve
    const juce::Rectangle<float> sleeve (c.x - 8.5f, c.y - 2.0f, 17.0f, 12.0f);
    juce::ColourGradient m (juce::Colour (0xff6c6c68), sleeve.getX(), 0, juce::Colour (0xff6c6c68), sleeve.getRight(), 0, false);
    m.addColour (0.35, juce::Colour (0xfff0f0ec)); m.addColour (0.6, juce::Colour (0xffa9a9a4));
    g.setGradientFill (m); g.fillRect (sleeve);
    g.setColour (juce::Colour (0x60000000)); g.drawHorizontalLine ((int) (sleeve.getY() + 4), sleeve.getX(), sleeve.getRight());
    // strain relief (black, tapering)
    juce::Path relief;
    relief.startNewSubPath (c.x - 6.0f, c.y + 10.0f); relief.lineTo (c.x + 6.0f, c.y + 10.0f);
    relief.lineTo (c.x + 4.0f, c.y + 24.0f); relief.lineTo (c.x - 4.0f, c.y + 24.0f); relief.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a38), c.x - 6, 0, juce::Colour (0xff0a0a0a), c.x + 6, 0, false));
    g.fillPath (relief);
}

static void drawJackPlug (juce::Graphics& g, juce::Point<float> c)
{
    // 6.35 mm plug body pushed into the panel jack (seen from above, pointing down)
    const juce::Rectangle<float> body (c.x - 7.0f, c.y - 3.0f, 14.0f, 22.0f);
    g.setColour (juce::Colour (0x60000000)); g.fillRect (body.translated (2.0f, 3.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3b39), body.getX(), 0, juce::Colour (0xff080808), body.getRight(), 0, false));
    g.fillRect (body);
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colour (0x50000000));
        g.drawHorizontalLine ((int) (body.getY() + 4.0f + (float) i * 3.0f), body.getX() + 1, body.getRight() - 1);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawVerticalLine ((int) body.getX() + 2, body.getY(), body.getBottom());
}

void Cables::paint (juce::Graphics& g)
{
    const auto o = getPosition().toFloat();
    auto P = [o] (juce::Point<float> p) { return p - o; };
    const auto& L = geo::get (synth);

    juce::Path left;
    left.startNewSubPath (P (L.bnc1.translated (0, 24)));
    left.cubicTo (P ({ L.bnc1.x, 414.0f }), P ({ L.jackL.x + 4.0f, 416.0f }), P (L.jackL.translated (0, 19)));
    juce::Path right;
    right.startNewSubPath (P (L.bnc2.translated (0, 24)));
    right.cubicTo (P ({ L.bnc2.x, 414.0f }), P ({ L.jackR.x - 4.0f, 416.0f }), P (L.jackR.translated (0, 19)));

    drawCable (g, left, pal.ch1, P (L.bnc1.translated (0, 27)));
    drawCable (g, right, pal.ch2, P (L.bnc2.translated (0, 27)));
    drawBncPlug (g, P (L.bnc1));
    drawBncPlug (g, P (L.bnc2));
    drawJackPlug (g, P (L.jackL));
    drawJackPlug (g, P (L.jackR));
}

//==============================================================================
// Preset bar
PresetBar::PresetBar (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    for (auto* b2 : std::initializer_list<juce::Button*> { &undoB, &redoB, &prev, &next, &save, &a, &b, &copy, &locksB, &libraryB, &stopB, &dice })
    {
        b2->getProperties().set ("style", "small");
        addAndMakeVisible (*b2);
    }
    libraryB.onClick = [this] { if (onOpenBrowser) onOpenBrowser(); };
    stopB.onClick = [this]
    {
        proc.panic();
        if (auto* ed = findParentComponentOfClass<DroneEditor>()) ed->setInfo ("Stop", "All sound and tails cut.");
    };
    prev.getProperties().set ("style", "flat"); next.getProperties().set ("style", "flat");
    a.setClickingTogglesState (true); b.setClickingTogglesState (true);
    a.setRadioGroupId (77); b.setRadioGroupId (77);
    a.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    b.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    undoB.onClick = [this] { proc.undo.undo(); };
    redoB.onClick = [this] { proc.undo.redo(); };
    prev.onClick = [this] { proc.presets.step (-1); };
    next.onClick = [this] { proc.presets.step (1); };
    save.onClick = [this]
    {
        juce::Component::SafePointer<DroneEditor> ed (findParentComponentOfClass<DroneEditor>());
        fileops::showMenu (proc, save, [this] { askSave(); }, [ed] (const juce::String& t, const juce::String& m) { if (ed) ed->setInfo (t, m); });
    };
    save.setTooltip ("Save, export or import presets, render to WAV");
    a.onClick = [this] { proc.switchAB (0); repaint(); };
    b.onClick = [this] { proc.switchAB (1); repaint(); };
    copy.onClick = [this] { proc.copyABToOther(); };
    dice.onClick = [this] { dice.roll(); proc.randomise(); };
    locksB.onClick = [this] { diceMenu(); };
    undoB.setTooltip ("Undo"); redoB.setTooltip ("Redo"); copy.setTooltip ("Copy the current state to the other slot");
    locksB.setTooltip ("Lock windows: a locked window keeps its settings when the dice rolls");
    if (pal.series == 1)
    {   // Ink: frameless icons; the library key is the preset's print (drawn by the bar)
        for (auto* b2 : std::initializer_list<juce::Component*> { &libraryB, &undoB, &redoB, &save, &a, &b, &copy, &locksB }) b2->setVisible (false);
        for (auto* b2 : std::initializer_list<juce::Button*> { &undoI, &redoI, &saveI, &lockI, &copyI, &abB }) { b2->getProperties().set ("style", "small"); addAndMakeVisible (*b2); }
        undoI.onClick = [this] { proc.undo.undo(); };
        redoI.onClick = [this] { proc.undo.redo(); };
        saveI.onClick = [this]
        {
            juce::Component::SafePointer<DroneEditor> ed (findParentComponentOfClass<DroneEditor>());
            fileops::showMenu (proc, saveI, [this] { askSave(); }, [ed] (const juce::String& t, const juce::String& m) { if (ed) ed->setInfo (t, m); });
        };
        lockI.onClick = [this] { diceMenu(); };
        copyI.onClick = [this] { wholeSoundMenu(); };
        abB.slot = proc.getABSlot();
        abB.setTooltip ("A/B: click to switch between two versions of the sound. Right click: copy the current one to the other slot");
        abB.onClick = [this] { proc.switchAB (1 - proc.getABSlot()); abB.slot = proc.getABSlot(); abB.repaint(); };
        abB.onCopy = [this]
        {
            proc.copyABToOther();
            if (auto* ed = findParentComponentOfClass<DroneEditor>()) ed->setInfo ("A/B", juce::String ("Copied ") + (proc.getABSlot() == 0 ? "A to B." : "B to A."));
        };
    }
    proc.presets.addChangeListener (this);
    startTimerHz (20);
}
PresetBar::~PresetBar() { proc.presets.removeChangeListener (this); }

void PresetBar::timerCallback()
{
    if (++tick % 5 == 0)
    {
        undoB.setEnabled (proc.undo.canUndo()); redoB.setEnabled (proc.undo.canRedo());
        undoI.setEnabled (proc.undo.canUndo()); redoI.setEnabled (proc.undo.canRedo());
        if (abB.slot != proc.getABSlot()) { abB.slot = proc.getABSlot(); abB.repaint(); }
    }
    if (exportMode()) return;
    // the dust logo breathes with the sound: louder = more dust, and it drifts faster
    const float target = proc.getOutputLevel();
    level += (target - level) * (target > level ? 0.45f : 0.08f);
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    const double dt = lastTick > 0.0 ? juce::jlimit (0.0, 0.2, now - lastTick) : 0.0;
    lastTick = now;
    logoTime += dt * (0.6 + 2.4 * (double) level);
    repaint (logoArea());
}

void PresetBar::resized()
{
    if (pal.series == 1) { resizedInk(); return; }
    const int y = 8, h = getHeight() - 16;
    undoB.setBounds (176, y, 46, h); redoB.setBounds (224, y, 46, h);
    segArea = { 278, y, 50, h };
    libraryB.setBounds (332, y, 28, h);
    nameArea = { 362, y, 212, h };
    prev.setBounds (nameArea.getRight() + 2, y, 22, h);
    next.setBounds (prev.getRight(), y, 22, h);
    stopB.setBounds (next.getRight() + 6, y, 28, h);
    save.setBounds (stopB.getRight() + 4, y, 46, h);
    a.setBounds (save.getRight() + 12, y, 24, h); b.setBounds (a.getRight() + 2, y, 24, h); copy.setBounds (b.getRight() + 2, y, 36, h);
    dice.setBounds (copy.getRight() + 12, y, 32, h); locksB.setBounds (dice.getRight() + 2, y, 48, h);
}

static void drawLogo (juce::Graphics& g, juce::Rectangle<float> r, const Palette& pal, bool fx, float amount, double t)
{
    // the logo slowly turns to dust at its right end: what drONE does to a sound
    static std::map<juce::String, std::unique_ptr<DustLogo>> cache;
    const juce::String key = juce::String (r.getHeight()) + (fx ? "fx" : "") + pal.barInk.toString();
    auto& lg = cache[key];
    if (! lg) lg = std::make_unique<DustLogo> (r.getHeight(), fx, pal.barInk);
    lg->draw (g, r.getTopLeft(), amount, t);
}

void PresetBar::paint (juce::Graphics& g)
{
    if (pal.series != 0) { paintSeries (g); return; }
    g.setColour (pal.bar); g.fillAll();
    g.setColour (juce::Colour (0xff000000)); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
    // the drONE knob dissolves the logo, like in the Lite versions; the sound itself blows more dust off it
    float one = 0.5f;
    if (auto* prm = proc.apvts.getRawParameterValue ("one")) one = prm->load();
    const double now = exportMode() ? 0.0 : logoTime;
    drawLogo (g, { 18.0f, 9.0f, 150.0f, (float) getHeight() - 18.0f }, pal, ! proc.synth,
              juce::jlimit (0.0f, 1.0f, 0.08f + 0.45f * one + 0.4f * level), now);
    DroneLookAndFeel::draw7Seg (g, segArea.toFloat(), juce::String (proc.presets.getCurrentIndex() + 1).paddedLeft ('0', 3), pal);
    const auto n = nameArea.toFloat();
    g.setColour (juce::Colour (0xff0c0c0c)); g.fillRect (n);
    g.setColour (juce::Colour (0xff3a3835)); g.drawRect (n, 1.0f);
    auto t = nameArea.reduced (8, 0);
    g.setFont (DroneLookAndFeel::font (9.0f, true)); g.setColour (pal.barInkDim);
    g.drawText (proc.presets.getCurrentCategory().toUpperCase(), t.removeFromLeft (62), juce::Justification::centredLeft);
    g.setColour (pal.barInk); g.setFont (DroneLookAndFeel::font (13.5f, true));
    g.drawText (proc.presets.getCurrentName(), t.withTrimmedRight (12), juce::Justification::centredLeft);
    juce::Path arrow; const float ax = n.getRight() - 10, ay = n.getCentreY();
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (pal.barInkDim); g.fillPath (arrow);
    // dice locks indicator
    const int nl = proc.lockedWindows().size();
    if (nl > 0)
    {
        g.setColour (pal.barInkDim); g.setFont (DroneLookAndFeel::font (8.0f, true));
        g.drawText (juce::String (nl) + " LOCKED", juce::Rectangle<int> (locksB.getRight() + 4, 0, 60, getHeight()), juce::Justification::centredLeft);
    }
}

/** Ink: logo, the preset on a raised paper card (category stamp, name, number, drop-down, < >), the library key
    with the preset's print, then the frameless icons. */
void PresetBar::resizedInk()
{
    card = { 296, 6, 368, 42 };
    nameArea = { card.getX() + 76, card.getY() + 4, card.getWidth() - 76 - 94, 22 };
    countArea = { nameArea.getX(), card.getY() + 26, nameArea.getWidth(), 12 };
    segArea = {};
    ddArea = { card.getRight() - 88, card.getY(), 36, card.getHeight() };
    prev.setBounds (card.getRight() - 50, card.getY() + 9, 24, 24);
    next.setBounds (card.getRight() - 26, card.getY() + 9, 24, 24);
    libraryB.setBounds (674, 4, 44, 44);
    int x = 726;
    for (auto* b2 : std::initializer_list<juce::Component*> { &dice, &lockI, &copyI, &undoI, &redoI })
    {
        b2->setBounds (x, 12, 28, 28); x += 28;
    }
    abB.setBounds (x + 1, 12, 32, 28); x += 34;
    stopB.setBounds (x, 12, 28, 28); x += 28;
    saveI.setBounds (x, 12, 28, 28);
    locksB.setBounds (lockI.getBounds()); save.setBounds (saveI.getBounds()); copy.setBounds (abB.getBounds());
}

void PresetBar::ABKey::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto* dl = dynamic_cast<const DroneLookAndFeel*> (&getLookAndFeel());
    const auto ink = dl ? dl->inkFor (*this) : juce::Colours::black;
    const auto r = getLocalBounds().toFloat();
    if (over) { g.setColour (ink.withAlpha (0.09f)); g.fillRoundedRectangle (r, 2.0f); }
    const auto f = DroneLookAndFeel::font (12.0f, true);
    g.setFont (f);
    const float wa = juce::GlyphArrangement::getStringWidth (f, "A"), ws = juce::GlyphArrangement::getStringWidth (f, "/");
    const float x0 = r.getCentreX() - (wa * 2.0f + ws) * 0.5f;
    g.setColour (ink.withAlpha (slot == 0 ? 1.0f : 0.38f)); g.drawText ("A", juce::Rectangle<float> (x0, r.getY(), wa, r.getHeight()), juce::Justification::centred);
    g.setColour (ink.withAlpha (0.6f)); g.drawText ("/", juce::Rectangle<float> (x0 + wa, r.getY(), ws, r.getHeight()), juce::Justification::centred);
    g.setColour (ink.withAlpha (slot == 1 ? 1.0f : 0.38f)); g.drawText ("B", juce::Rectangle<float> (x0 + wa + ws, r.getY(), wa, r.getHeight()), juce::Justification::centred);
}

void PresetBar::wholeSoundMenu()
{
    const auto from = ProcessorBase::settingsWindow (juce::SystemClipboard::getTextFromClipboard());
    juce::PopupMenu m;
    m.addItem (1, "Copy the whole sound");
    m.addItem (2, "Paste the whole sound" + (from == "ALL" ? juce::String() : juce::String ("  (nothing copied yet)")), from == "ALL");
    juce::Component::SafePointer<PresetBar> me (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyI).withParentComponent (findParentComponentOfClass<DroneEditor>()), [me] (int r)
    {
        if (me == nullptr || r == 0) return;
        auto* ed = me->findParentComponentOfClass<DroneEditor>();
        if (r == 1)
        {
            juce::SystemClipboard::copyTextToClipboard (me->proc.copySettings ("ALL", {}));
            if (ed) ed->setInfo ("Copy / paste", "Whole sound copied. Open another drONE and paste it there.");
        }
        else
        {
            juce::String w;
            const int n = me->proc.pasteSettings (juce::SystemClipboard::getTextFromClipboard(), w);
            if (ed) ed->setInfo ("Copy / paste", n > 0 ? juce::String (n) + " settings pasted." : juce::String ("Nothing to paste: copy a sound in a drONE first."));
        }
    });
}

void PresetBar::paintInk (juce::Graphics& g)
{
    const auto& lf = static_cast<DroneLookAndFeel&> (getLookAndFeel());
    const auto ink = lf.inkFor (*this);
    const auto paper = pal.night ? juce::Colour (0xff1b1d1c) : juce::Colour (0xfff5f4f0);
    drawInkLogo (g, { 18.0f, 13.0f }, 24.0f, ink, pal.night ? juce::Colour (0xff161819) : juce::Colour (0xfff2f2f0), ! proc.synth);
    // the card, lifted off the paper
    const auto c = card.toFloat();
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillRoundedRectangle (c.translated (0.0f, 1.5f + (float) i).expanded ((float) i * 0.8f), 3.0f + (float) i);
    }
    g.setColour (paper); g.fillRoundedRectangle (c, 3.0f);
    g.setColour (ink.withAlpha (0.12f)); g.drawRoundedRectangle (c.reduced (0.5f), 3.0f, 1.0f);
    // category stamp, solid
    const auto cat = proc.presets.getCurrentCategory();
    const auto stamp = juce::Rectangle<float> (c.getX() + 10.0f, c.getCentreY() - 9.0f, 58.0f, 18.0f);
    g.setColour (categoryInk (cat, pal.night)); g.fillRect (stamp);
    g.setColour (pal.night ? juce::Colour (0xff141614) : juce::Colour (0xfff5f4f0)); g.setFont (DroneLookAndFeel::font (8.5f, true));
    g.drawFittedText (cat.toUpperCase(), stamp.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1);
    // name and number
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (16.0f, false));
    g.drawFittedText (proc.presets.getCurrentName(), nameArea, juce::Justification::centred, 1);
    g.setColour (ink.withAlpha (0.55f)); g.setFont (DroneLookAndFeel::font (8.5f, false));
    g.drawText (juce::String (proc.presets.getCurrentIndex() + 1) + " / " + juce::String (proc.presets.getEntries().size()), countArea, juce::Justification::centred);
    // drop-down key, between hairlines
    g.setColour (ink.withAlpha (0.18f));
    g.drawVerticalLine (ddArea.getX(), c.getY() + 6.0f, c.getBottom() - 6.0f);
    g.drawVerticalLine (ddArea.getRight(), c.getY() + 6.0f, c.getBottom() - 6.0f);
    juce::Path arrow; const float ax = (float) ddArea.getCentreX(), ay = (float) ddArea.getCentreY();
    arrow.addTriangle (ax - 6.0f, ay - 3.5f, ax + 6.0f, ay - 3.5f, ax, ay + 4.5f);
    g.setColour (ink.withAlpha (libHover ? 0.9f : 1.0f)); g.fillPath (arrow);
    // the library key: the preset's print and the word
    const auto key = proc.presets.getCurrentName() + "|" + cat + (pal.night ? "n" : "d");
    if (key != libPrintKey || libPrint.isNull())
    {
        libPrintKey = key;
        libPrint = renderInkPrint (printDNA (proc.apvts, proc.synth), printSeed (proc.presets.getCurrentName()), 80, 52, categoryInk (cat, pal.night));
    }
    const auto lb = libraryB.getBounds().toFloat();
    if (libHover) { g.setColour (ink.withAlpha (0.08f)); g.fillRoundedRectangle (lb, 3.0f); }
    g.setOpacity (1.0f); g.drawImage (libPrint, lb.withHeight (30.0f).reduced (2.0f, 1.0f), juce::RectanglePlacement::centred);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (7.5f, true));
    g.drawText ("LIBRARY", lb.withTrimmedTop (31.0f), juce::Justification::centredTop);
    const int nl = proc.lockedWindows().size();
    if (nl > 0)
    {   // a red dot on the padlock: windows are locked
        g.setColour (pal.led); g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (lockI.getBounds().toFloat().getTopRight().translated (-6.0f, 6.0f)));
    }
}

/** Ink / Mythic: no bar, the print / glass shows through. Category stamp, name with drop-down arrow, number. */
void PresetBar::paintSeries (juce::Graphics& g)
{
    if (pal.series == 1) { paintInk (g); return; }
    const auto& lf = static_cast<DroneLookAndFeel&> (getLookAndFeel());
    const auto ink = lf.inkFor (*this);
    float one = 0.5f;
    if (auto* prm = proc.apvts.getRawParameterValue ("one")) one = prm->load();
    drawLogo (g, { 18.0f, 9.0f, 150.0f, (float) getHeight() - 18.0f }, pal, ! proc.synth,
              juce::jlimit (0.0f, 1.0f, 0.08f + 0.45f * one + 0.4f * level), exportMode() ? 0.0 : logoTime);
    if (pal.series == 1)
    {   // the library key: the current preset's print
        const auto key = proc.presets.getCurrentName() + "|" + proc.presets.getCurrentCategory() + (pal.night ? "n" : "d");
        if (key != libPrintKey || libPrint.isNull())
        {
            libPrintKey = key;
            libPrint = renderInkPrint (printDNA (proc.apvts, proc.synth), printSeed (proc.presets.getCurrentName()), 64, 44,
                                       categoryInk (proc.presets.getCurrentCategory(), pal.night));
        }
        const auto lb = libraryB.getBounds().toFloat().expanded (4.0f, 0.0f);
        g.setColour (ink.withAlpha (libHover ? 0.7f : 0.35f)); g.drawRoundedRectangle (lb.reduced (0.5f), 3.0f, 1.0f);
        g.setOpacity (1.0f); g.drawImage (libPrint, lb.reduced (2.0f), juce::RectanglePlacement::centred);
    }
    // preset number
    g.setColour (ink.withAlpha (0.7f)); g.setFont (DroneLookAndFeel::font (12.0f, false));
    g.drawText ("No. " + juce::String (proc.presets.getCurrentIndex() + 1), segArea, juce::Justification::centred);
    const auto n = nameArea.toFloat();
    // the category as a small stamp, then the name
    const auto cat = proc.presets.getCurrentCategory();
    const auto catCol = pal.series == 1 ? categoryInk (cat, pal.night) : ink;
    g.setFont (DroneLookAndFeel::font (8.0f, true));
    const float cw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), cat.toUpperCase()) + 10.0f;
    const auto stamp = juce::Rectangle<float> (n.getX(), n.getCentreY() - 7.0f, juce::jmin (70.0f, cw), 14.0f);
    g.setColour (catCol.withAlpha (0.85f)); g.drawRoundedRectangle (stamp, 2.0f, 1.0f);
    g.drawFittedText (cat.toUpperCase(), stamp.toNearestInt(), juce::Justification::centred, 1);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (pal.series == 2 ? 14.0f : 13.5f, pal.series != 2));
    g.drawText (proc.presets.getCurrentName(), n.withTrimmedLeft (stamp.getWidth() + 8.0f).withTrimmedRight (14.0f), juce::Justification::centredLeft);
    g.setColour (ink.withAlpha (0.4f)); g.drawHorizontalLine ((int) n.getBottom(), n.getX(), n.getRight());
    juce::Path arrow; const float ax = n.getRight() - 6, ay = n.getCentreY();
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (ink.withAlpha (0.75f)); g.fillPath (arrow);
    const int nl = proc.lockedWindows().size();
    if (nl > 0)
    {
        g.setColour (ink.withAlpha (0.65f)); g.setFont (DroneLookAndFeel::font (8.0f, true));
        g.drawText (juce::String (nl) + " LOCKED", juce::Rectangle<int> (locksB.getRight() + 4, 0, 60, getHeight()), juce::Justification::centredLeft);
    }
}

void PresetBar::mouseUp (const juce::MouseEvent& e)
{
    if (pal.series == 1)
    {
        const auto pos = e.getPosition();
        if (libraryB.getBounds().contains (pos)) { if (onOpenBrowser) onOpenBrowser(); return; }
        if (card.contains (pos) && ! prev.getBounds().contains (pos) && ! next.getBounds().contains (pos))
        {
            if (onOpenDropdown) onOpenDropdown (card.withY (card.getBottom() + 4));
            return;
        }
        if (logoArea().contains (pos) && onHome) onHome();
        return;
    }
    if (nameArea.contains (e.getPosition()) || segArea.contains (e.getPosition())) presetMenu();
    else if (logoArea().contains (e.getPosition()) && onHome) onHome();
}

void PresetBar::mouseMove (const juce::MouseEvent& e)
{
    if (pal.series == 1)
    {
        const bool h = libraryB.getBounds().contains (e.getPosition());
        if (h != libHover) { libHover = h; repaint(); }
        if (h) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Open the preset library: all prints, sorted by name or by likeness"); return; }
        if (card.contains (e.getPosition())) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Choose a preset by category"); return; }
    }
    const bool hot = logoArea().contains (e.getPosition()) || nameArea.contains (e.getPosition()) || segArea.contains (e.getPosition());
    setMouseCursor (hot ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (logoArea().contains (e.getPosition()) ? "Back to the start page"
                : (nameArea.contains (e.getPosition()) || segArea.contains (e.getPosition())) ? "Choose a preset by category" : "");
}

/** Drop-down below the preset name: favourites, one sub-menu per category, the user presets,
    and the way into the full library. */
void PresetBar::presetMenu()
{
    const auto& es = proc.presets.getEntries();
    const int cur = proc.presets.getCurrentIndex();
    juce::PopupMenu m;
    m.addItem (1, "Open library...  (search, tags, favourites)");
    m.addSeparator();
    const auto favs = PresetBrowser::readFavourites();
    const juce::String favPrefix = proc.synth ? "Synth|" : "FX|";
    juce::PopupMenu favMenu;
    juce::StringArray cats;
    for (auto& e : es) if (! cats.contains (e.category)) cats.add (e.category);
    for (int i = 0; i < es.size(); ++i)
        if (favs.contains (favPrefix + es[i].name)) favMenu.addItem (1000 + i, es[i].name, true, i == cur);
    if (favMenu.getNumItems() > 0) m.addSubMenu ("Favourites", favMenu);
    for (auto& c : cats)
    {
        juce::PopupMenu sub;
        bool here = false;
        for (int i = 0; i < es.size(); ++i)
            if (es[i].category == c) { sub.addItem (1000 + i, es[i].name, true, i == cur); here = here || i == cur; }
        m.addSubMenu (c, sub, true, nullptr, here);
    }
    juce::Component::SafePointer<PresetBar> me (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (nameArea))
                         .withMinimumWidth (nameArea.getWidth()).withParentComponent (findParentComponentOfClass<DroneEditor>()),
                     [me] (int r)
    {
        if (me == nullptr || r == 0) return;
        if (r == 1) { if (me->onOpenBrowser) me->onOpenBrowser(); return; }
        if (r >= 1000) me->proc.presets.load (r - 1000);
    });
}

void PresetBar::diceMenu()
{
    auto* ed = findParentComponentOfClass<DroneEditor>();
    if (ed == nullptr) return;
    const auto wins = ed->windowList();
    juce::PopupMenu m;
    m.addSectionHeader ("Locked windows keep their settings when you roll the dice");
    for (int i = 0; i < (int) wins.size(); ++i)
        m.addItem (i + 1, juce::String (proc.isWindowLocked (wins[(size_t) i].first) ? "Locked:  " : "") + wins[(size_t) i].first, true, proc.isWindowLocked (wins[(size_t) i].first));
    m.addSeparator();
    m.addItem (99, "Unlock all", ! proc.lockedWindows().isEmpty());
    m.addItem (100, "Roll the dice now");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&locksB).withParentComponent (ed), [this, wins] (int r)
    {
        if (r == 100) { dice.roll(); proc.randomise(); }
        else if (r == 99) proc.clearLocks();
        else if (r > 0 && r <= (int) wins.size())
        {
            const auto& w = wins[(size_t) r - 1];
            proc.setWindowLock (w.first, w.second, ! proc.isWindowLocked (w.first));
        }
        repaint();
    });
}

void PresetBar::askSave()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for the user preset:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addTextEditor ("name", proc.presets.getCurrentName());
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe) safe->proc.presets.saveUser (w->getTextEditorContents ("name"));
    }), true);
}
//==============================================================================
// Deck: two rows of page keys on an aluminium strip, the active page as a crinkle-finish plate.
//==============================================================================
// Window keys: lock + copy
WindowKeys::WindowKeys (ProcessorBase& p) : proc (p)
{
    for (auto* b : { &lock, &copy }) addAndMakeVisible (*b);
    lock.setClickingTogglesState (true);
    lock.onClick = [this]
    {
        proc.setWindowLock (name, ids, lock.getToggleState());
        if (auto* ed = findParentComponentOfClass<DroneEditor>())
            ed->setInfo ("Lock", lock.getToggleState() ? name + " is locked: the dice keeps its settings (choosing a preset still changes it)."
                                                     : name + " is unlocked: the dice may change it again.");
    };
    copy.onClick = [this] { copyMenu(); };
    startTimerHz (4);
}

void WindowKeys::setWindow (const juce::String& n, const juce::StringArray& i)
{
    name = n; ids = i;
    lock.setTooltip ("Lock " + name + ": the dice leaves these settings alone (a chosen preset still sets them)");
    copy.setTooltip ("Copy or paste the " + name + " settings, also into another drONE in your project");
    lock.setToggleState (proc.isWindowLocked (name), juce::dontSendNotification);
}

void WindowKeys::resized()
{
    lock.setBounds (0, 0, getWidth() / 2 - 1, getHeight());
    copy.setBounds (getWidth() / 2 + 1, 0, getWidth() / 2 - 1, getHeight());
}

void WindowKeys::timerCallback()
{
    const bool l = proc.isWindowLocked (name);
    if (l != lock.getToggleState()) lock.setToggleState (l, juce::dontSendNotification);
}

void WindowKeys::copyMenu()
{
    const auto clip = juce::SystemClipboard::getTextFromClipboard();
    const auto from = ProcessorBase::settingsWindow (clip);
    juce::PopupMenu m;
    m.addSectionHeader (name);
    m.addItem (1, "Copy " + name + " settings");
    m.addItem (2, from.isEmpty() ? juce::String ("Paste " + name + " settings") : ("Paste " + name + " settings  (copied from " + from + ")"), from.isNotEmpty());
    m.addSeparator();
    m.addItem (3, "Copy the whole sound");
    m.addItem (4, "Paste the whole sound", from == "ALL");
    juce::Component::SafePointer<WindowKeys> me (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copy).withParentComponent (findParentComponentOfClass<DroneEditor>()), [me] (int r)
    {
        if (me == nullptr || r == 0) return;
        auto* ed = me->findParentComponentOfClass<DroneEditor>();
        auto say = [ed] (const juce::String& t) { if (ed) ed->setInfo ("Copy / paste", t); };
        if (r == 1) { juce::SystemClipboard::copyTextToClipboard (me->proc.copySettings (me->name, me->ids)); say (me->name + " copied. Open another drONE and paste it there (copy key > Paste)."); }
        else if (r == 3) { juce::SystemClipboard::copyTextToClipboard (me->proc.copySettings ("ALL", {})); say ("Whole sound copied."); }
        else
        {
            juce::String w;
            const int n = me->proc.pasteSettings (juce::SystemClipboard::getTextFromClipboard(), w, r == 2 ? me->ids : juce::StringArray());
            say (n > 0 ? juce::String (n) + " settings pasted" + (w.isNotEmpty() ? " (from " + w + ")." : ".") : juce::String ("Nothing to paste here: copy a window of a drONE first."));
        }
    });
}

std::vector<std::pair<juce::String, juce::StringArray>> DroneEditor::windowList() const
{
    std::vector<std::pair<juce::String, juce::StringArray>> w;
    for (auto& f : faceWindowIds) w.push_back (f);
    if (deck)
        for (int i = 0; i < deck->numPages(); ++i)
            if (auto ids = deck->pageIds (i); ! ids.isEmpty()) w.push_back ({ deck->pageTitle (i), ids });
    return w;
}

Deck::Deck (ProcessorBase& p, const Palette& pl, std::vector<Page> pg) : proc (p), pages (std::move (pg)), pal (pl)
{
    built.resize (pages.size());
    for (size_t i = 0; i < pages.size(); ++i)
    {
        auto tab = std::make_unique<juce::TextButton> (pages[i].title);
        tab->getProperties().set ("style", "tab");
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (4711);
        tab->onClick = [this, i] { show ((int) i); };
        if (pal.series == 1) tab->getProperties().set ("bed", false);   // Ink: printed on the white strip
        addAndMakeVisible (*tab);
        tabs.push_back (std::move (tab));

        auto& B = built[i];
        switch (pages[i].display)
        {
            case AmpEnv:   B.display = std::make_unique<EnvelopeDisplay> (p, "AMP ENVELOPE", "attack", "decayEnv", "sustain", "releaseEnv", "ampCurve"); break;
            case FiltEnv:  B.display = std::make_unique<EnvelopeDisplay> (p, "FILTER ENVELOPE", "fAttack", "fDecay", "fSustain", "fRelease", "fCurve"); break;
            case Spectrum: B.display = std::make_unique<SpectrumDisplay> (p); break;
            case Lamps:    B.display = std::make_unique<NoteLamps> (p); break;
            case Formant:  B.display = std::make_unique<FormantDisplay> (p); break;
            case Sample:   B.display = std::make_unique<SampleDisplay> (p, pal); break;
            case Meter:    B.display = std::make_unique<VuMeter> (p, pal); break;
            case None: default: break;
        }
        if (B.display) addChildComponent (*B.display);
        if (pages[i].custom) { B.custom = pages[i].custom(); addChildComponent (*B.custom); }
        for (auto& k : pages[i].knobs)
        {
            B.knobs.push_back (std::make_unique<Knob> (p, k.first, k.second, "black", pal.silk, false, 46));
            addChildComponent (*B.knobs.back());
        }
        for (auto& c : pages[i].combos)
        {
            auto cb = std::make_unique<juce::ComboBox>();
            if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (c.first))) cb->addItemList (ch->choices, 1);
            B.comboAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, c.first, *cb));
            B.comboLabels.push_back (c.second);
            addChildComponent (*cb);
            B.combos.push_back (std::move (cb));
        }
        for (auto& t : pages[i].toggles)
        {
            B.toggles.push_back (std::make_unique<LedButton> (p.apvts, t.first, t.second, "prophet"));
            addChildComponent (*B.toggles.back());
        }
    }
    pageKeys = std::make_unique<WindowKeys> (p);
    addAndMakeVisible (*pageKeys);
    setOpaque (pal.series == 0);
    if (pal.series == 2) getProperties().set ("bed", true);   // Mythic: frosted glass (Ink: a light paper panel on the glitched grass)
    tabs[0]->setToggleState (true, juce::dontSendNotification);
    show (0);
}

juce::StringArray Deck::pageIds (int idx) const
{
    juce::StringArray ids;
    if (idx < 0 || idx >= (int) pages.size()) return ids;
    const auto& P = pages[(size_t) idx];
    for (auto& k : P.knobs) ids.addIfNotAlreadyThere (k.first);
    for (auto& c : P.combos) ids.addIfNotAlreadyThere (c.first);
    for (auto& t : P.toggles) if (t.first != "bypGrain" && t.first != "bypSpec" && t.first != "bypSpace" && t.first != "bypTape") ids.addIfNotAlreadyThere (t.first);
    if (P.custom)
    {   // custom pages: their parameters by name
        for (auto& d : paramDefs())
        {
            const juce::String id (d.id);
            if (proc.apvts.getParameter (id) == nullptr) continue;
            const bool lfo = id.startsWith ("lfo") && id.length() > 3 && juce::CharacterFunctions::isDigit (id[3]);
            if ((P.title == "LFO" && (lfo || id.startsWith ("rnd")))
                || (P.title == "MATRIX" && id.startsWith ("mod"))
                || (P.title == "MACROS" && id.startsWith ("macro")))
                ids.add (id);
        }
    }
    return ids;
}

int Deck::pageIndex (const juce::String& title) const
{
    for (size_t i = 0; i < pages.size(); ++i) if (pages[i].title == title) return (int) i;
    return current;
}

void Deck::show (int idx)
{
    current = juce::jlimit (0, (int) pages.size() - 1, idx);
    tabs[(size_t) current]->setToggleState (true, juce::dontSendNotification);
    if (pageKeys)
    {
        const auto ids = pageIds (current);
        pageKeys->setWindow (pages[(size_t) current].title, ids);
        pageKeys->setVisible (! ids.isEmpty());
        if (pal.series == 1)
        {   // Ink: right after the page's name
            const auto pl = plate();
            const float tw = juce::GlyphArrangement::getStringWidth (DroneLookAndFeel::font (12.0f, true), pages[(size_t) current].title);
            pageKeys->setBounds (juce::roundToInt (pl.getX() + 16.0f + tw + 10.0f), juce::roundToInt (pl.getY()) + 7, 38, 17);
        }
    }
    for (size_t i = 0; i < built.size(); ++i)
    {
        const bool v = (int) i == current;
        if (built[i].display) built[i].display->setVisible (v);
        if (built[i].custom) built[i].custom->setVisible (v);
        for (auto& k : built[i].knobs) k->setVisible (v);
        for (auto& c : built[i].combos) c->setVisible (v);
        for (auto& t : built[i].toggles) t->setVisible (v);
    }
    repaint();
}

void Deck::resized()
{
    // two rows of page keys
    for (int row = 0; row < 2; ++row)
    {
        std::vector<juce::TextButton*> rowTabs;
        for (size_t i = 0; i < pages.size(); ++i) if (pages[i].row == row) rowTabs.push_back (tabs[i].get());
        if (rowTabs.empty()) continue;
        if (pal.series == 1)
        {   // Ink: words on the paper strip, centred, each as wide as its name
            std::vector<int> ws;
            int total = 0;
            for (auto* t : rowTabs)
            {
                ws.push_back (juce::roundToInt (juce::GlyphArrangement::getStringWidth (DroneLookAndFeel::font (9.5f, true), t->getButtonText())) + 18);
                total += ws.back() + 6;
            }
            int x = (getWidth() - (total - 6)) / 2;
            for (size_t i = 0; i < rowTabs.size(); ++i) { rowTabs[i]->setBounds (x, 3 + row * 20, ws[i], 18); x += ws[i] + 6; }
            continue;
        }
        const int tw = juce::jmin (88, (getWidth() - 60) / (int) rowTabs.size());
        int x = (getWidth() - tw * (int) rowTabs.size()) / 2;
        for (auto* t : rowTabs) { t->setBounds (x + 2, 7 + row * 27, tw - 4, 24); x += tw; }
    }

    const auto pl = plate();
    const bool ink = pal.series == 1;
    if (pageKeys) pageKeys->setBounds (juce::roundToInt (pl.getX()) + 174, juce::roundToInt (pl.getY()) + 8, 38, 17);
    if (pageKeys && ink)
    {   // Ink: right after the page's name
        const float tw = juce::GlyphArrangement::getStringWidth (DroneLookAndFeel::font (12.0f, true), pages[(size_t) current].title);
        pageKeys->setBounds (juce::roundToInt (pl.getX() + 16.0f + tw + 10.0f), juce::roundToInt (pl.getY()) + 7, 38, 17);
    }
    for (size_t i = 0; i < built.size(); ++i)
    {
        auto& B = built[i]; auto& P = pages[i];
        B.cache = {};
        if (B.custom) { B.custom->setBounds (pl.toNearestInt().withTrimmedTop (ink ? 26 : 30).reduced (14, 4)); }
        float cx = pl.getX() + 18.0f;
        if (B.display)
        {
            const bool flat = P.display == Lamps || P.display == Meter;
            B.displayBounds = ink ? juce::Rectangle<float> (cx, pl.getY() + 30.0f, (float) P.displayW, pl.getHeight() - 38.0f).toNearestInt()
                                  : juce::Rectangle<float> (cx, pl.getY() + (flat ? 30.0f : 36.0f), (float) P.displayW, pl.getHeight() - (flat ? 38.0f : 50.0f)).toNearestInt();
            B.display->setBounds (B.displayBounds);
            cx += (float) P.displayW + 26.0f;
        }
        const int nItems = (int) B.combos.size() + (int) B.toggles.size();
        const int perCol = 3;
        const int cols = nItems == 0 ? 0 : (nItems + perCol - 1) / perCol;
        const float extrasW = (float) cols * 126.0f;
        const float avail = pl.getRight() - 14.0f - cx - extrasW;
        const float cw = juce::jmin (86.0f, avail / (float) juce::jmax (1, (int) B.knobs.size()));
        const float total = cw * (float) B.knobs.size() + extrasW;
        float kx = cx + juce::jmax (0.0f, (pl.getRight() - 14.0f - cx - total) * 0.5f);
        const float ky = pl.getY() + (ink ? 22.0f : 44.0f);
        for (auto& k : B.knobs) { k->setBounds (juce::Rectangle<float> (kx, ky, cw, ink ? 104.0f : 92.0f).toNearestInt()); kx += cw; }
        // extras: columns of up to three items (combo boxes with labels, keys)
        int item = 0;
        auto place = [&] (juce::Component& c, bool combo)
        {
            const int col = item / perCol, rowI = item % perCol;
            const float x = kx + (float) col * 126.0f, y = pl.getY() + (ink ? 24.0f : 34.0f) + (float) rowI * (ink ? 38.0f : 40.0f);
            if (combo) c.setBounds (juce::Rectangle<float> (x + 6, y + 14, 112, 22).toNearestInt());
            else c.setBounds (juce::Rectangle<float> (x + 18, y, 86, 38).toNearestInt());
            ++item;
        };
        for (auto& c : B.combos) place (*c, true);
        for (auto& t : B.toggles) place (*t, false);
    }
}

void Deck::renderPage (juce::Graphics& g, int idx, float scale)
{
    juce::Random rnd (0x51 + idx);
    const auto b = getLocalBounds().toFloat();
    mat::chassis (g, b, rnd, true, scale);
    mat::aluminium (g, { 0.0f, 0.0f, b.getWidth(), (float) stripH }, rnd, scale);
    for (float x : { 10.0f, b.getWidth() - 10.0f }) for (float y : { 16.0f, 48.0f }) mat::screw (g, { x, y }, 6.5f, rnd);
    g.setColour (juce::Colour (0xff050505)); g.fillRect (0.0f, (float) stripH, b.getWidth(), 2.0f);

    const auto pl = plate();
    mat::crinklePlate (g, pl, rnd, scale);
    auto& B = built[(size_t) idx]; auto& P = pages[(size_t) idx];
    mat::aluminium (g, { pl.getX() + 18.0f, pl.getY() + 8.0f, 150.0f, 17.0f }, rnd, scale, P.title, 9.5f, juce::Justification::centredLeft);
    if (B.display)
    {
        if (P.display == Lamps || P.display == Meter)
        {
            const auto w = B.displayBounds.toFloat().expanded (4.0f);
            g.setColour (juce::Colour (0xff0b0b0a)); g.fillRect (w);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xc0000000), 0, w.getY(), juce::Colour (0x00000000), 0, w.getY() + 10, false));
            g.fillRect (w.withHeight (10));
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (w.getX(), w.getBottom(), w.getRight(), w.getBottom(), 1.0f);
        }
        else mat::bezel (g, B.displayBounds.toFloat(), P.display == Spectrum ? "ANALYZER" : (P.display == Sample ? "SAMPLE MEMORY" : "VECTOR DISPLAY"));
    }
    g.setFont (DroneLookAndFeel::font (9.5f, true));
    g.setColour (pal.silk);
    for (size_t i = 0; i < B.combos.size(); ++i)
        g.drawText (B.comboLabels[i], B.combos[i]->getBounds().translated (0, -14).withHeight (13), juce::Justification::centredLeft);
}

void Deck::paint (juce::Graphics& g)
{
    if (pal.series == 1)
    {   // Ink: a strip of paper with the page names, under it the page in the moss bed
        const auto pl = plate();
        auto& B = built[(size_t) current]; auto& P = pages[(size_t) current];
        // the strip is only as wide as the page names, the glitched grass shows left and right of it
        juce::Rectangle<int> names;
        for (auto& t : tabs) names = names.isEmpty() ? t->getBounds() : names.getUnion (t->getBounds());
        const auto strip = names.toFloat().expanded (18.0f, 0.0f).withY (0.0f).withHeight ((float) this->strip() - 2.0f);
        g.setColour (juce::Colours::black.withAlpha (pal.night ? 0.5f : 0.16f)); g.fillRect (strip.translated (0.0f, 2.0f));
        g.setColour (pal.night ? juce::Colour (0xff262827) : juce::Colour (0xfffbfaf7)); g.fillRect (strip);
        g.setColour (pal.paperInk.withAlpha (0.22f)); g.drawRect (strip, 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.06f)); g.drawHorizontalLine ((int) strip.getCentreY(), 10.0f, strip.getRight() - 10.0f);
        const auto ink = pal.paperInk;
        g.setColour (ink); g.setFont (DroneLookAndFeel::font (12.0f, true));
        g.drawText (P.title, juce::Rectangle<float> (pl.getX() + 16.0f, pl.getY() + 6.0f, 160.0f, 18.0f), juce::Justification::centredLeft);
        if (B.display)
        {
            const auto w = B.displayBounds.toFloat().expanded (4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (w, 5.0f);
            g.setColour (ink.withAlpha (0.25f)); g.drawRoundedRectangle (w, 5.0f, 0.8f);
        }
        g.setFont (DroneLookAndFeel::font (9.0f, true));
        g.setColour (ink.withAlpha (0.85f));
        for (size_t i = 0; i < B.combos.size(); ++i)
            g.drawText (B.comboLabels[i], B.combos[i]->getBounds().translated (0, -14).withHeight (13), juce::Justification::centredLeft);
        return;
    }
    if (pal.series != 0)
    {   // Mythic: the frosted glass is part of the background; only the page's print
        const auto pl = plate();
        auto& B = built[(size_t) current]; auto& P = pages[(size_t) current];
        const auto ink = pal.bedInk;
        g.setColour (ink.withAlpha (0.18f)); g.drawHorizontalLine (stripH - 2, 18.0f, (float) getWidth() - 18.0f);
        g.setColour (ink); g.setFont (DroneLookAndFeel::font (pal.series == 2 ? 11.0f : 9.5f, true));
        g.drawText (pal.series == 2 ? P.title.toLowerCase().replace ("/", " / ") : P.title, juce::Rectangle<float> (pl.getX() + 18.0f, pl.getY() + 8.0f, 150.0f, 17.0f), juce::Justification::centredLeft);
        if (B.display)
        {   // displays sit in a dark well
            const auto w = B.displayBounds.toFloat().expanded (4.0f);
            g.setColour (juce::Colours::black.withAlpha (pal.series == 2 ? 0.35f : 0.45f)); g.fillRoundedRectangle (w, 5.0f);
            g.setColour (ink.withAlpha (0.25f)); g.drawRoundedRectangle (w, 5.0f, 0.8f);
        }
        g.setFont (DroneLookAndFeel::font (9.0f, true));
        g.setColour (ink.withAlpha (0.85f));
        for (size_t i = 0; i < B.combos.size(); ++i)
            g.drawText (B.comboLabels[i], B.combos[i]->getBounds().translated (0, -14).withHeight (13), juce::Justification::centredLeft);
        return;
    }
    currentSkinIndex() = pal.skin;
    auto& B = built[(size_t) current];
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    if (B.cache.isNull() || std::abs ((float) B.cache.getWidth() - (float) getWidth() * scale) > 1.0f)
    {
        auto& shared = textureCache ((juce::String ("s") + juce::String (pal.skin) + "/") + "deck/" + juce::String ((int) pages.size()) + "/" + juce::String (current) + "/" + juce::String (scale, 2));
        if (shared.isNull() || shared.getWidth() != juce::roundToInt ((float) getWidth() * scale))
        {
            shared = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
            juce::Graphics cg (shared);
            cg.addTransform (juce::AffineTransform::scale (scale));
            renderPage (cg, current, scale);
        }
        B.cache = shared;
    }
    g.drawImage (B.cache, getLocalBounds().toFloat());
}
//==============================================================================
// Keyboard
Keys::Keys (juce::MidiKeyboardState& st, const Palette& p)
    : juce::MidiKeyboardComponent (st, juce::MidiKeyboardComponent::horizontalKeyboard), pal (p)
{
    setAvailableRange (36, 96);
    setScrollButtonsVisible (false);
    setVelocity (0.8f, true);
    setOctaveForMiddleC (4);
    setMidiChannel (1);
    setWantsKeyboardFocus (false);
    setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colour (0x00000000));
    setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0x00000000));
    if (pal.series == 2) setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0x00000000));   // glass keys: the forest shows through
}

void Keys::resized()
{
    setKeyWidth ((float) getWidth() / 36.0f);
    setBlackNoteLengthProportion (0.64f);
    setBlackNoteWidthProportion (0.58f);
    juce::MidiKeyboardComponent::resized();
}

void Keys::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool isOver, juce::Colour, juce::Colour)
{
    if (pal.series == 2)
    {   // frosted glass keys; a pressed key lights up
        const auto k = a.reduced (1.0f, 0.0f).withTrimmedBottom (2.0f);
        g.setColour (juce::Colours::white.withAlpha (isDown ? 0.42f : (isOver ? 0.24f : 0.17f))); g.fillRoundedRectangle (k, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.38f)); g.drawRoundedRectangle (k.reduced (0.5f), 3.0f, 0.8f);
        if (isDown)
        {
            g.setGradientFill (juce::ColourGradient (pal.modRing.withAlpha (0.55f), k.getCentreX(), k.getBottom() - 12.0f, pal.modRing.withAlpha (0.0f), k.getCentreX(), k.getY(), false));
            g.fillRoundedRectangle (k, 3.0f);
        }
        juce::ignoreUnused (note);
        return;
    }
    juce::Random kr ((juce::int64) note * 7919);
    const auto k = a.reduced (0.7f, 0.0f).translated (0, kr.nextFloat() * 0.6f);   // keys never sit perfectly level
    const float lip = isDown ? 3.0f : 8.0f;
    const auto top = k.withTrimmedBottom (lip);
    // aged acrylic ivory, each key a touch different
    const float age = 0.03f + kr.nextFloat() * 0.09f;
    const auto hiC = juce::Colour (0xfff4f0e6).interpolatedWith (juce::Colour (0xffe2d3ae), age);
    const auto loC = juce::Colour (0xffd8d1c0).interpolatedWith (juce::Colour (0xffc4b48d), age);
    g.setGradientFill (juce::ColourGradient (loC, 0, top.getY(), hiC, 0, top.getBottom(), false));
    g.fillRect (top);
    // the wooden rail behind the keys casts a soft shadow onto their back ends
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (isDown ? 0.55f : 0.42f), 0, k.getY(), juce::Colours::black.withAlpha (0.0f), 0, k.getY() + (isDown ? 20.0f : 15.0f), false));
    g.fillRect (k.withHeight (20.0f));
    // gloss: the studio lamp reflects as a soft band; when pressed the key tilts and the reflection slides away
    const float by = top.getY() + top.getHeight() * (isDown ? 0.62f : 0.48f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), 0, by - 16, juce::Colours::white.withAlpha (0.0f), 0, by + 16, false));
    {
        juce::ColourGradient band (juce::Colours::white.withAlpha (0.0f), 0, by - 18, juce::Colours::white.withAlpha (0.0f), 0, by + 18, false);
        band.addColour (0.5, juce::Colours::white.withAlpha (isDown ? 0.10f : 0.32f));
        g.setGradientFill (band); g.fillRect (top.getX() + 1, by - 18, top.getWidth() - 2, 36.0f);
    }
    if (isOver && ! isDown) { g.setColour (juce::Colours::black.withAlpha (0.04f)); g.fillRect (top); }
    // rounded front edge: a thin bright glint, then the darker lip
    const auto front = k.withTop (top.getBottom());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4ddcc), 0, front.getY(), juce::Colour (0xff8c8476), 0, front.getBottom(), false));
    g.fillRect (front);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.drawHorizontalLine ((int) front.getY(), front.getX() + 1, front.getRight() - 1);
    // gap to the neighbour key
    g.setColour (juce::Colour (0xff141414)); g.drawVerticalLine ((int) a.getRight() - 1, a.getY(), a.getBottom());
    g.setColour (juce::Colours::black.withAlpha (0.12f)); g.drawVerticalLine ((int) a.getRight() - 2, a.getY(), a.getBottom());
    if (pal.night)
    {   // night: the room light is low, the ivory falls off towards the player
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x401a1208), 0, k.getY(), juce::Colour (0x90100c08), 0, k.getBottom(), false));
        g.fillRect (k);
    }
}

void Keys::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool isOver, juce::Colour)
{
    if (pal.series == 2)
    {
        const auto k = a.reduced (0.5f, 0.0f);
        g.setColour (juce::Colour (0xff0e1411).withAlpha (isDown ? 0.65f : 0.86f)); g.fillRoundedRectangle (k, 2.5f);
        g.setColour (juce::Colours::white.withAlpha (isOver ? 0.4f : 0.22f)); g.drawRoundedRectangle (k.reduced (0.5f), 2.5f, 0.8f);
        if (isDown) { g.setColour (pal.modRing.withAlpha (0.6f)); g.fillRoundedRectangle (k.reduced (2.0f).withTrimmedTop (k.getHeight() * 0.5f), 2.0f); }
        juce::ignoreUnused (note);
        return;
    }
    juce::Random kr ((juce::int64) note * 104729);
    // cast shadow on the white keys: light from the upper left → shadow falls right and towards the player
    for (int i = 0; i < 4; ++i)
    {
        const float t = (float) (i + 1) / 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.14f * (1.1f - t)));
        g.fillRect (a.translated (2.0f + 3.0f * t, 3.0f + 6.0f * t).withTrimmedTop (4.0f));
    }
    // body (sides visible)
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2e2e), a.getX(), 0, juce::Colour (0xff020202), a.getRight(), 0, false));
    g.fillRect (a);
    const float lip = isDown ? 2.0f : 7.0f;
    const auto top = a.reduced (a.getWidth() * 0.14f, 0).withTrimmedBottom (lip).withTrimmedTop (isDown ? 3.0f : 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0b0b), 0, top.getY(), isOver ? juce::Colour (0xff383838) : juce::Colour (0xff272727), 0, top.getBottom(), false));
    g.fillRect (top);
    // glossy reflections: a long streak on the top face, a bright glint on the front bevel
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), 0, top.getY() + 10, juce::Colours::white.withAlpha (isDown ? 0.08f : 0.22f), 0, top.getBottom(), false));
    g.fillRect (top.withX (top.getX() + 1.5f).withWidth (top.getWidth() * 0.35f));
    const auto bevel = juce::Rectangle<float> (top.getX(), top.getBottom(), top.getWidth(), lip);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff505050), 0, bevel.getY(), juce::Colour (0xff0e0e0e), 0, bevel.getBottom(), false));
    g.fillRect (bevel);
    g.setColour (juce::Colours::white.withAlpha (0.35f + kr.nextFloat() * 0.1f));
    g.drawHorizontalLine ((int) bevel.getY(), bevel.getX() + 1, bevel.getRight() - 1);
}

//==============================================================================
// Wheel
Wheel::Wheel (std::atomic<float>& t, bool s, const juce::String& l, const Palette& p)
    : value (t), spring (s), label (l), pal (p)
{
    shown = value.load();
    startTimerHz (60);
}

void Wheel::mouseDown (const juce::MouseEvent&) { held = true; startVal = value.load(); }
void Wheel::mouseDrag (const juce::MouseEvent& e)
{
    const float range = (float) getHeight() - 26.0f;
    float v = startVal - (float) e.getDistanceFromDragStartY() / range * (spring ? 2.0f : 1.0f);
    v = spring ? juce::jlimit (-1.0f, 1.0f, v) : juce::jlimit (0.0f, 1.0f, v);
    value.store (v);
}
void Wheel::mouseUp (const juce::MouseEvent&) { held = false; }

void Wheel::timerCallback()
{
    if (spring && ! held)
    {
        const float v = value.load();
        if (std::abs (v) > 0.001f) value.store (std::abs (v) < 0.01f ? 0.0f : v * 0.75f);
    }
    const float v = value.load();
    if (std::abs (v - shown) > 0.0005f) { shown = v; repaint(); }
}

void Wheel::paint (juce::Graphics& g)
{
    // Prophet-5 wheel: a dark rubber-grey cylinder in a deep black slot, seen from above. The finger notch
    // (a raised ridge across the wheel) rolls with the value; pitch rests with the notch in the middle,
    // mod starts with it at the bottom.
    auto b = getLocalBounds().toFloat();
    const auto lab = b.removeFromBottom (14);
    const auto slot = b.reduced (5.0f, 2.0f);
    const float pi = juce::MathConstants<float>::pi;
    // slot: black recess with a slight inner shadow at the top
    g.setColour (juce::Colour (0xff020202)); g.fillRoundedRectangle (slot.expanded (2.5f), 2.5f);
    g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (slot.expanded (2.5f), 2.5f, 0.8f);
    const auto wheel = slot.reduced (2.5f, 3.0f);
    const float cy = wheel.getCentreY(), hh = wheel.getHeight() * 0.5f;
    // cylinder shading: light where the surface faces up, dark towards both ends
    {
        juce::ColourGradient cyl (juce::Colour (0xff070707), 0, wheel.getY(), juce::Colour (0xff070707), 0, wheel.getBottom(), false);
        cyl.addColour (0.16, juce::Colour (0xff2a2a29));
        cyl.addColour (0.42, juce::Colour (0xff52524f));
        cyl.addColour (0.58, juce::Colour (0xff4a4a47));
        cyl.addColour (0.84, juce::Colour (0xff262625));
        g.setGradientFill (cyl); g.fillRect (wheel);
        // side edges of the wheel are slightly rounded
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), wheel.getX(), cy, juce::Colours::transparentBlack, wheel.getX() + wheel.getWidth() * 0.25f, cy, false));
        g.fillRect (wheel);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), wheel.getRight(), cy, juce::Colours::transparentBlack, wheel.getRight() - wheel.getWidth() * 0.3f, cy, false));
        g.fillRect (wheel);
    }
    const float norm = spring ? (shown * 0.5f + 0.5f) : shown;
    // angle of the notch on the cylinder: pitch -> centre at rest; mod -> bottom at 0, top at 1
    const float span = 1.15f;   // radians either side of the top
    const float th = spring ? (0.5f - norm) * 2.0f * span : (1.0f - norm - 0.5f) * 2.0f * span;
    auto yAt = [&] (float ang) { return cy + std::sin (juce::jlimit (-pi * 0.5f, pi * 0.5f, ang)) * hh; };
    // fine moulding lines across the wheel, rolling with it
    for (int i = -40; i <= 40; ++i)
    {
        const float ang = th + (float) i * 0.075f;
        if (std::abs (ang) > pi * 0.5f) continue;
        const float y = yAt (ang), lit = std::cos (ang);
        g.setColour (juce::Colours::black.withAlpha (0.28f * lit)); g.drawHorizontalLine ((int) y, wheel.getX() + 1, wheel.getRight() - 1);
    }
    // the raised notch: two ridges with a dip between them
    const float half = 0.17f;
    if (std::abs (th) < pi * 0.5f + half)
    {
        const float y0 = yAt (th - half), y1 = yAt (th + half);
        const float lit = juce::jlimit (0.0f, 1.0f, std::cos (th));
        const auto band = juce::Rectangle<float> (wheel.getX(), juce::jmin (y0, y1), wheel.getWidth(), std::abs (y1 - y0)).getIntersection (wheel);
        if (! band.isEmpty())
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a7a76).withMultipliedBrightness (0.55f + 0.45f * lit), 0, band.getY(),
                                                     juce::Colour (0xff1d1d1c), 0, band.getBottom(), false));
            g.fillRect (band);
            // dip in the middle of the notch
            const auto dip = band.reduced (0, band.getHeight() * 0.33f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141414), 0, dip.getY(), juce::Colour (0xff4a4a47).withMultipliedBrightness (0.6f + 0.4f * lit), 0, dip.getBottom(), false));
            g.fillRect (dip);
            g.setColour (juce::Colours::white.withAlpha (0.25f * lit)); g.drawHorizontalLine ((int) band.getY(), band.getX() + 1, band.getRight() - 1);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawHorizontalLine ((int) band.getBottom(), band.getX(), band.getRight());
            // side shading over the notch too
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.4f), wheel.getRight(), cy, juce::Colours::transparentBlack, wheel.getRight() - wheel.getWidth() * 0.3f, cy, false));
            g.fillRect (band);
        }
    }
    g.setColour (pal.series == 1 ? pal.paperInk : pal.silk); g.setFont (DroneLookAndFeel::font (9.0f, true));
    g.drawText (label, lab, juce::Justification::centred);
}

//==============================================================================
// Patina
void Patina::paint (juce::Graphics& g)
{
    currentSkinIndex() = skin;
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    if (cache.isNull() || std::abs ((float) cache.getWidth() - (float) getWidth() * scale) > 1.0f)
    {
        auto& shared = textureCache ((juce::String ("s") + juce::String (currentSkinIndex()) + "/") + (isSynth ? "patina/synth/" : "patina/fx/") + juce::String (scale, 2));
        if (shared.isValid()) { cache = shared; g.drawImage (cache, getLocalBounds().toFloat()); return; }
        cache = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
        juce::Graphics cg (cache);
        cg.addTransform (juce::AffineTransform::scale (scale));
        render (cg, scale);
        // film grain baked into the same layer
        juce::Image::BitmapData bd (cache, juce::Image::BitmapData::readWrite);
        juce::Random gr (99);
        for (int y = 0; y < bd.height; ++y)
            for (int x = 0; x < bd.width; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                const float n = gr.nextFloat();
                if (n < 0.5f) continue;
                const auto grain = (n > 0.75f ? juce::Colours::white : juce::Colours::black).withAlpha (0.012f * (n - 0.5f) * 4.0f);
                bd.setPixelColour (x, y, c.getAlpha() == 0 ? grain : c.overlaidWith (grain));
            }
        shared = cache;
    }
    g.drawImage (cache, getLocalBounds().toFloat());
}

void Patina::render (juce::Graphics& g, float)
{
    const auto b = getLocalBounds().toFloat();
    juce::Random rnd (2024);
    // one spot lamp above the panel, slightly left of centre: a bright pool, the edges fall away into the dark
    {
        const juce::Point<float> lamp (b.getWidth() * 0.42f, b.getHeight() * 0.18f);
        const float edge = nightSkin() ? 0.16f : 0.10f;
        juce::ColourGradient fall (juce::Colours::black.withAlpha (0.0f), lamp.x, lamp.y,
                                   juce::Colours::black.withAlpha (edge), lamp.x + b.getWidth() * 0.72f, lamp.y, true);
        fall.addColour (0.26, juce::Colours::black.withAlpha (0.0f));
        fall.addColour (0.50, juce::Colours::black.withAlpha (edge * 0.32f));
        fall.addColour (0.75, juce::Colours::black.withAlpha (edge * 0.75f));
        g.setGradientFill (fall);
        g.fillRect (b);
        // hot spot of the lamp on the panel
        juce::ColourGradient hot (juce::Colour (0x00fff0dc), lamp.x, lamp.y,
                                  juce::Colour (0x00fff0dc), lamp.x + 380.0f, lamp.y, true);
        g.setGradientFill (hot);
        g.fillEllipse (juce::Rectangle<float> (760.0f, 520.0f).withCentre (lamp));
        // the light also falls off towards the player (bottom), like a lamp hanging behind the instrument
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0, b.getHeight() * 0.55f,
                                                 juce::Colours::black.withAlpha (nightSkin() ? 0.10f : 0.06f), 0, b.getBottom(), false));
        g.fillRect (b);
    }
    // a few faint scratches and some dust on the ledges, nothing more
    for (int i = 0; i < 30; ++i)
    {
        const float x = rnd.nextFloat() * b.getWidth(), y = rnd.nextFloat() * b.getHeight(), a = rnd.nextFloat() * 3.14f, l = 4.0f + rnd.nextFloat() * 22.0f;
        g.setColour (juce::Colours::white.withAlpha (0.018f + rnd.nextFloat() * 0.02f));
        g.drawLine (x, y, x + std::cos (a) * l, y + std::sin (a) * l, 0.45f);
    }
    for (int i = 0; i < 900; ++i)
    {
        const float s = 0.5f + rnd.nextFloat() * 0.8f;
        g.setColour (juce::Colour (0xffcfc9bb).withAlpha (0.03f + rnd.nextFloat() * 0.08f));
        g.fillEllipse (rnd.nextFloat() * b.getWidth(), rnd.nextFloat() * b.getHeight(), s, s);
    }
    for (float ledge : { 356.0f, 372.0f, 606.0f })
        for (int i = 0; i < 160; ++i)
        {
            const float s = 0.5f + rnd.nextFloat() * 0.8f;
            g.setColour (juce::Colour (0xffcfc9bb).withAlpha (0.04f + rnd.nextFloat() * 0.08f));
            g.fillEllipse (20 + rnd.nextFloat() * (b.getWidth() - 40), ledge - rnd.nextFloat() * rnd.nextFloat() * 6.0f, s, s);
        }
    juce::ignoreUnused (isSynth, knobCentres);
}

//==============================================================================
// Editor
static juce::PropertiesFile& settings()
{
    static std::unique_ptr<juce::PropertiesFile> f;
    if (! f)
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "drONE"; o.folderName = "drONE"; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        f = std::make_unique<juce::PropertiesFile> (o);
    }
    return *f;
}

void DroneEditor::setNightSetting (bool night)
{
    setSkinSetting (true, night ? 1 : 0);
    setSkinSetting (false, night ? 1 : 2);
}

void DroneEditor::setSkinSetting (bool synth, int index)
{
    if (currentSeries() != Series::Analog)
    {   // Ink: 0 = day, 1 = night (the Mythic series has one skin)
        settings().setValue (juce::String ("skin.") + seriesName (currentSeries()).toLowerCase() + (synth ? ".synth" : ".fx"), juce::jlimit (0, 1, index));
        settings().saveIfNeeded();
        return;
    }
    settings().setValue (synth ? "skin.synth" : "skin.fx", index);
    settings().saveIfNeeded();
}

int DroneEditor::skinSetting (bool synth)
{
    if (currentSeries() == Series::Mythic) return 0;
    if (currentSeries() == Series::Ink)
        return juce::jlimit (0, 1, settings().getIntValue (juce::String ("skin.ink") + (synth ? ".synth" : ".fx"), 0));
    // the instrument starts on Classic, drONE FX on its own Ivory panel
    const int def = synth ? (settings().getBoolValue ("night", false) ? 1 : 0) : 2;
    return juce::jlimit (0, (int) skins().size() - 1, settings().getIntValue (synth ? "skin.synth" : "skin.fx", def));
}

DroneEditor::DroneEditor (ProcessorBase& p)
    : AudioProcessorEditor (&p),
      H (p.series == Series::Ink ? (p.synth ? 798 : inkgeo::face + infoH) : (p.synth ? faceH + keysH : faceH) + infoH), proc (p)
{
    addAndMakeVisible (root);
    root.setBounds (0, 0, W, H);
    curH = H;
    build();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / (double) curH);
    setResizeLimits (W * 7 / 10, curH * 7 / 10, W * 2, curH * 2);
    setSize (W, curH);
    sized = true;
    startTimer (450);   // groups parameter changes into undo steps
}

DroneEditor::~DroneEditor()
{
    root.removeAllChildren();
    setLookAndFeel (nullptr);
}

void DroneEditor::build()
{
    // tear down (skin switch rebuilds everything with the new palette)
    root.removeAllChildren();
    inkDrop.reset(); inkLib.reset(); inkLife.reset();
    browser.reset(); info.reset(); patina.reset(); cables.reset(); modWheel.reset(); pitchWheel.reset(); keys.reset();
    deck.reset(); holdBtn.reset(); freezeBtn.reset(); faceKnobs.clear(); scope.reset(); bar.reset();
    setLookAndFeel (nullptr);
    currentSkinIndex() = skinSetting (proc.synth);
    lnf = std::make_unique<DroneLookAndFeel> (paletteFor (currentSkinIndex()));
    setLookAndFeel (lnf.get());
    root.cache = {};
    const auto& pal = lnf->pal;

    bar = std::make_unique<PresetBar> (proc, pal);
    root.addAndMakeVisible (*bar);
    bar->setBounds (0, 0, W, pal.series == 1 ? inkgeo::barH : geo::barH);
    bar->onOpenBrowser = [this] { browser->refresh(); browser->setVisible (true); browser->toFront (false); };
    bar->onHome = [this]
    {   // the start page: library closed, first page of the deck
        if (browser) browser->setVisible (false);
        if (deck) deck->show (0);
        setInfo ("drONE", "Start page");
    };

    if (pal.series == 1)
        inkLife = std::make_unique<InkLife> (root, proc.synth, [this] { return proc.getOutputLevel(); }, [this] { return (curH > 0 ? curH : H) - infoH; });
    scope = std::make_unique<Scope> (proc, pal);
    root.addAndMakeVisible (*scope);
    scope->setBounds (pal.series == 1 ? inkgeo::print() : (pal.series != 0 ? seriesCentreRect (proc.synth) : geo::get (proc.synth).screen));

    struct F { const char* id; const char* label; };
    F left[6], right[6];
    if (proc.synth)
    {
        F l[6] { { "waveA", "WAVE" }, { "detuneA", "DETUNE" }, { "cutoff", "TONE" }, { "attack", "ATTACK" }, { "hpf", "HPF" }, { "lpf", "LPF" } };
        F r[6] { { "gSize", "GRAIN" }, { "harmony", "HARMONY" }, { "shimmer", "SHIMMER" }, { "mix", "SPACE" }, { "releaseEnv", "RELEASE" }, { "out", "OUTPUT" } };
        std::copy (l, l + 6, left); std::copy (r, r + 6, right);
    }
    else
    {
        F l[6] { { "stretch", "STRETCH" }, { "gSize", "SIZE" }, { "density", "DENSITY" }, { "pitchScatter", "JITTER" }, { "hpf", "HPF" }, { "lpf", "LPF" } };
        F r[6] { { "harmony", "HARMONY" }, { "formant", "FORMANT" }, { "shimmer", "SHIMMER" }, { "decay", "DECAY" }, { "mix", "SPACE" }, { "out", "OUTPUT" } };
        std::copy (l, l + 6, left); std::copy (r, r + 6, right);
    }
    faceWindowIds.clear();
    for (int i = 0; i < 6; ++i)
    {
        if (juce::String (left[i].id) != "out") faceWindowIds[proc.synth ? "SOURCE" : "PROCESSOR"].add (left[i].id);
        if (juce::String (right[i].id) != "out") faceWindowIds[proc.synth || pal.series == 1 ? "TEXTURE" : "PROCESSOR"].add (right[i].id);
    }
    const auto& lay = geo::get (proc.synth);
    const int rowY[2] { 92, 212 };
    for (int i = 0; i < 6 && pal.series == 1; ++i)
    {   // Ink: two columns, three rows in each frame
        const int row = i / 2, col = i % 2;
        addKnob (left[i].id, left[i].label, "black", { inkgeo::cols[col] - 42, inkgeo::rows[row], 84, 106 }, pal.paperInk, true, 54);
        addKnob (right[i].id, right[i].label, "black", { inkgeo::cols[col + 2] - 42, inkgeo::rows[row], 84, 106 }, pal.paperInk, true, 54);
    }
    for (int i = 0; i < 6 && pal.series != 1; ++i)
    {
        const int row = i / 3, col = i % 3;
        addKnob (left[i].id, left[i].label, "black", { lay.cols[(size_t) col] - 42, rowY[row], 84, 104 }, pal.series ? pal.paperInk : pal.silk, true, 54);
        addKnob (right[i].id, right[i].label, "black", { lay.cols[(size_t) col + 3] - 42, rowY[row], 84, 104 }, pal.series ? pal.paperInk : pal.silk, true, 54);
    }
    addKnob ("one", "drONE", "scope", pal.series == 1 ? inkgeo::one() : juce::Rectangle<int> { lay.oneX - 46, 296, 92, 102 }, pal.creamInk, true, 60);

    freezeBtn = std::make_unique<LedButton> (proc.apvts, "freeze", "RUN/STOP", "scope");
    holdBtn = std::make_unique<LedButton> (proc.apvts, "infinite", "HOLD", "scope");
    root.addAndMakeVisible (*freezeBtn); root.addAndMakeVisible (*holdBtn);
    freezeBtn->setBounds (pal.series == 1 ? inkgeo::freeze() : lay.freezeB);
    holdBtn->setBounds (pal.series == 1 ? inkgeo::hold() : lay.holdB);

    using D = Deck::Display;
    std::vector<Deck::Page> pages;
    auto page = [&pages] (Deck::Page p, int row) { p.row = row; pages.push_back (std::move (p)); };
    auto& pr = proc;
    const Palette* pp = &lnf->pal;
    if (proc.synth)
    {
        page ({ "OSC A", { { "waveA", "WAVE" }, { "levelA", "LEVEL" }, { "octA", "OCTAVE" }, { "unisonA", "UNISON" }, { "detuneA", "DETUNE" } }, {}, {} }, 0);
        page ({ "OSC B", { { "waveB", "WAVE" }, { "levelB", "LEVEL" }, { "octB", "OCTAVE" }, { "semiB", "SEMI" }, { "unisonB", "UNISON" }, { "detuneB", "DETUNE" } }, {}, {} }, 0);
        page ({ "SUB/NOISE", { { "sub", "SUB" }, { "noise", "NOISE" }, { "noiseColor", "COLOR" }, { "oscDrift", "DRIFT" } }, {}, {} }, 0);
        page ({ "SAMPLE", { { "smpLevel", "LEVEL" }, { "smpStart", "START" }, { "smpRoot", "ROOT" } }, {}, { { "smpLoop", "LOOP" } }, D::Sample, 300 }, 0);
        page ({ "FILTER", { { "cutoff", "CUTOFF" }, { "reso", "RESONANCE" }, { "fEnv", "ENV AMT" }, { "lfoRate", "LFO RATE" }, { "lfoDepth", "LFO DEPTH" } }, {}, {} }, 0);
        page ({ "AMP ENV", { { "attack", "ATTACK" }, { "decayEnv", "DECAY" }, { "sustain", "SUSTAIN" }, { "releaseEnv", "RELEASE" }, { "ampCurve", "CURVE" }, { "velSens", "VELOCITY" } },
                {}, {}, D::AmpEnv, 316 }, 0);
        page ({ "FILT ENV", { { "fAttack", "ATTACK" }, { "fDecay", "DECAY" }, { "fSustain", "SUSTAIN" }, { "fRelease", "RELEASE" }, { "fCurve", "CURVE" }, { "fEnv", "AMOUNT" } },
                {}, {}, D::FiltEnv, 316 }, 0);
        page ({ "ARP/VOICE", { { "glide", "GLIDE" }, { "arpOct", "OCTAVES" }, { "arpGate", "GATE" } },
                { { "voiceMode", "VOICE MODE" }, { "chordMode", "CHORD" }, { "arpMode", "ARP MODE" }, { "arpRate", "ARP RATE" } },
                { { "arpOn", "ARP" }, { "arpLatch", "LATCH" } } }, 0);
    }
    else
    {
        page ({ "CAPTURE", { { "capLen", "LENGTH" }, { "direct", "DIRECT" }, { "position", "POSITION" }, { "drift", "DRIFT" } }, {}, {}, D::Sample, 300 }, 0);
    }
    page ({ "GRAIN", { { "gSize", "SIZE" }, { "density", "DENSITY" }, { "stretch", "STRETCH" }, { "position", "POSITION" },
                       { "posScatter", "SCATTER" }, { "spread", "SPREAD" }, { "drift", "DRIFT" } }, {}, { { "bypGrain", "OFF" } } }, proc.synth ? 1 : 0);
    page ({ "HARMONY", { { "harmony", "AMOUNT" }, { "transpose", "PITCH" }, { "pitchScatter", "JITTER" } },
                       { { "chord", "CHORD" }, { "scale", "SCALE LOCK" } }, {} }, proc.synth ? 1 : 0);
    page ({ "FORMANT", { { "formant", "SHIFT" }, { "fWidth", "WIDTH" }, { "vowel", "VOWEL" }, { "vowelAmt", "VOWEL AMT" } }, {}, {}, D::Formant, 250 }, proc.synth ? 1 : 0);
    page ({ "PITCHMAP", { { "tuneAmt", "TUNE" }, { "tuneRef", "A4 REF" }, { "shiftHz", "FREQ SHIFT" }, { "warp", "WARP" } },
                        { { "tuneKey", "KEY" }, { "tuneScale", "SCALE" } }, { { "tuneFormant", "KEEP FMT" } }, D::Lamps, 236 }, proc.synth ? 1 : 0);
    page ({ "SPECTRAL", { { "thresh", "THRESHOLD" }, { "gRange", "DEPTH" }, { "tilt", "TILT" }, { "motion", "MOTION" },
                          { "tame", "TAME" }, { "gRelease", "RELEASE" }, { "blur", "BLUR" } },
                        { { "fftSize", "FFT SIZE" } }, { { "specFreeze", "FREEZE" }, { "bypSpec", "OFF" } }, D::Spectrum, 200 }, proc.synth ? 1 : 0);
    page ({ "ECHO", { { "echoTime", "TIME" }, { "echoFb", "FEEDBACK" }, { "echoTone", "TONE" }, { "echoWow", "WOW" }, { "echoMix", "MIX" } },
                    { { "echoDiv", "DIVISION" } }, { { "echoSync", "SYNC" } } }, 1);
    {
        Deck::Page sp { "SPACE", { { "mix", "MIX" }, { "decay", "DECAY" }, { "vSize", "SIZE" }, { "damp", "DAMP" }, { "shimmer", "SHIMMER" }, { "vMod", "MOD" }, { "duck", "DUCK" } },
                        { { "spaceType", "TYPE" }, { "shimPitch", "INTERVAL" } }, { { "infinite", "INFINITE" }, { "bypSpace", "OFF" } } };
        if (! proc.synth) sp.combos.push_back ({ "duckSrc", "DUCK SOURCE" });
        page (sp, 1);
    }
    page ({ "TAPE", { { "tapeWow", "WOW" }, { "tapeFlutter", "FLUTTER" }, { "tapeSat", "SATURATE" }, { "tapeHiss", "HISS" }, { "tapeCrackle", "CRACKLE" }, { "tapeAge", "AGE" } },
                    {}, { { "bypTape", "OFF" } }, D::Meter, 190 }, 1);
    { Deck::Page p; p.title = "KEY";    p.custom = [&pr, pp] { return std::unique_ptr<juce::Component> (new KeyPage (pr, *pp)); };    page (p, 0); }
    { Deck::Page p; p.title = "LFO";    p.custom = [&pr, pp] { return std::unique_ptr<juce::Component> (new LfoPage (pr, *pp)); };    page (p, 1); }
    { Deck::Page p; p.title = "MATRIX"; p.custom = [&pr, pp] { return std::unique_ptr<juce::Component> (new MatrixPage (pr, *pp)); }; page (p, 1); }
    { Deck::Page p; p.title = "MACROS"; p.custom = [&pr, pp] { return std::unique_ptr<juce::Component> (new MacrosPage (pr, *pp)); }; page (p, 1); }

    deck = std::make_unique<Deck> (proc, pal, std::move (pages));
    root.addAndMakeVisible (*deck);
    if (pal.series == 1) deck->setBounds (geo::cheek, inkgeo::deckY, W - 2 * geo::cheek, inkgeo::deckH);
    else deck->setBounds (geo::cheek, geo::deckY, W - 2 * geo::cheek, faceH - geo::deckY);

    if (proc.synth)
    {
        keys = std::make_unique<Keys> (proc.keyboardState, pal);
        root.addAndMakeVisible (*keys);
        const int kTop = pal.series == 1 ? inkgeo::face + 8 : faceH + 20;
        keys->setBounds (112, kTop, W - 112 - geo::cheek - 2, H - infoH - kTop - 2);
        pitchWheel = std::make_unique<Wheel> (proc.uiPitch, true, "PITCH", pal);
        modWheel   = std::make_unique<Wheel> (proc.uiMod, false, "MOD", pal);
        root.addAndMakeVisible (*pitchWheel); root.addAndMakeVisible (*modWheel);
        pitchWheel->setBounds (28, kTop + 2, 38, H - infoH - kTop - 8);
        modWheel->setBounds (68, kTop + 2, 38, H - infoH - kTop - 8);
    }

    cables = std::make_unique<Cables> (pal, proc.synth);
    root.addAndMakeVisible (*cables);
    cables->setBounds (geo::get (proc.synth).cableArea);

    std::vector<juce::Point<float>> centres;
    for (auto& k : faceKnobs) centres.push_back (k->getBounds().toFloat().getCentre().translated (0, -8.0f - (float) geo::barH));
    patina = std::make_unique<Patina> (std::move (centres), proc.synth);
    root.addAndMakeVisible (*patina);
    patina->setBounds (0, geo::barH, W, H - geo::barH - infoH);
    if (exportMode()) { patina->setVisible (false); cables->setVisible (false); if (keys) keys->setVisible (false); }
    if (pal.series != 0) { patina->setVisible (false); cables->setVisible (false); }

    info = std::make_unique<InfoBar> (proc, pal);
    root.addAndMakeVisible (*info);
    info->setBounds (0, H - infoH, W, infoH);
    info->onSkinChosen = [this] (int index)
    {
        setSkinSetting (proc.synth, index);
        juce::Component::SafePointer<DroneEditor> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->build(); safe->resized(); } });
    };

    browser = std::make_unique<PresetBrowser> (proc, pal);
    root.addChildComponent (*browser);
    browser->setBounds (geo::cheek, geo::barH, W - 2 * geo::cheek, H - geo::barH - infoH);
    browser->onClose = [this] { browser->setVisible (false); };
    if (pal.series == 1)
    {   // Ink: the drop-down and the library of prints replace the classic library
        inkLib = std::make_unique<InkLibrary> (proc, pal);
        root.addChildComponent (*inkLib);
        inkLib->setBounds (geo::cheek, inkgeo::barH, W - 2 * geo::cheek, inkgeo::deckY - inkgeo::barH + 4);
        inkLib->onClose = [this] { inkLib->setVisible (false); };
        inkDrop = std::make_unique<InkDropdown> (proc, pal);
        root.addChildComponent (*inkDrop);
        inkDrop->setBounds (0, 0, W, H);
        auto openLib = [this]
        {
            if (inkDrop) inkDrop->setVisible (false);
            inkLib->refresh(); inkLib->setVisible (true); inkLib->toFront (true);
        };
        inkDrop->onOpenLibrary = openLib;
        bar->onOpenBrowser = openLib;
        bar->onOpenDropdown = [this] (juce::Rectangle<int> r) { if (inkLib) inkLib->setVisible (false); inkDrop->open (r); };
    }
    buildSections();
    layoutSections();
    if (inkLife)
    {   // the sketched frames around SOURCE / PROCESSOR and TEXTURE; the strokes keep clear of everything on the panel
        const std::vector<juce::Rectangle<float>> frames { { 26.0f, 52.0f, 200.0f, 372.0f }, { 734.0f, 52.0f, 200.0f, 372.0f } };
        inkLife->setFrames (frames, [this, frames]
        {
            std::vector<juce::Rectangle<float>> obs;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
            {
                for (auto* k : c.getChildren())
                {
                    if (! k->isVisible()) continue;
                    const auto b = root.getLocalArea (k, k->getLocalBounds()).toFloat();
                    bool container = b.getWidth() > 600.0f;
                    for (auto& f : frames) container = container || b.contains (f);
                    if (! container) obs.push_back (b);
                    walk (*k);
                }
            };
            walk (root);
            // the titles are printed on the paper (background), not components
            for (auto& f : frames) obs.push_back ({ f.getCentreX() - 42.0f, f.getY() + 13.0f, 84.0f, 13.0f });
            return obs;
        });
    }
}

void DroneEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::StringArray presetFiles;
    for (auto& f : files) if (PresetManager::isPresetFile (juce::File (f))) presetFiles.add (f);
    if (! presetFiles.isEmpty())
    {
        juce::Component::SafePointer<DroneEditor> ed (this);
        fileops::importPresetFiles (proc, presetFiles, [ed] (const juce::String& t, const juce::String& m) { if (ed) ed->setInfo (t, m); });
        if (browser && browser->isVisible()) browser->refresh();
        return;
    }
    for (auto& f : files)
        if (proc.loadAudioFile (juce::File (f)))
        {
            showPage (proc.synth ? "SAMPLE" : "CAPTURE");
            setInfo ("Sample", "Loaded " + juce::File (f).getFileName());
            return;
        }
    setInfo ("Sample", "This file could not be read as audio.");
}

Knob& DroneEditor::addKnob (const juce::String& id, const juce::String& label, const juce::String& kind,
                            juce::Rectangle<int> b, juce::Colour ink, bool numbers, int knobSize)
{
    faceKnobs.push_back (std::make_unique<Knob> (proc, id, label, kind, ink, numbers, knobSize));
    root.addAndMakeVisible (*faceKnobs.back());
    faceKnobs.back()->setBounds (b);
    return *faceKnobs.back();
}

void DroneEditor::resized()
{
    root.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W));
    root.cache = {};
}

juce::Image& DroneEditor::backgroundFor (float scale)
{
    scale = std::ceil (scale * 4.0f) / 4.0f;     // a few sizes only
    currentSkinIndex() = lnf->pal.skin;
    auto& shared = textureCache ((juce::String ("s") + juce::String (lnf->pal.series) + "." + juce::String (currentSkinIndex()) + "/") + (proc.synth ? "root/synth/" : "root/fx/") + juce::String (scale, 2));
    if (shared.isNull())
    {
        shared = juce::Image (juce::Image::RGB, juce::roundToInt ((float) W * scale), juce::roundToInt ((float) H * scale), true);
        juce::Graphics cg (shared);
        cg.addTransform (juce::AffineTransform::scale (scale));
        renderBackground (cg, scale);
    }
    return shared;
}

void DroneEditor::Root::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    cache = ed.backgroundFor (scale);
    g.drawImage (cache, juce::Rectangle<float> (0.0f, 0.0f, (float) W, (float) ed.H));
    if (ed.inkLife) ed.inkLife->paint (g, cache, ed.lnf->pal.night);
    if (ed.collapsedMask() != 0)
    {   // modules are rearranged: the bare steel chassis shows between them
        const juce::Rectangle<float> area ((float) geo::cheek, (float) geo::barH, (float) (W - 2 * geo::cheek), (float) (ed.curH - geo::barH - infoH));
        g.setColour (juce::Colour (0xff0b0b0b)); g.fillRect (area);
        for (int i = 0; i < 60; ++i)
        {
            const float y = area.getY() + area.getHeight() * (float) i / 60.0f;
            g.setColour (juce::Colours::white.withAlpha (0.012f)); g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
        }
    }
}

void DroneEditor::Section::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    auto& img = ed.backgroundFor (scale);
    const float k = (float) img.getWidth() / (float) W;
    g.drawImage (img, 0, 0, getWidth(), getHeight(),
                 juce::roundToInt ((float) design.getX() * k), juce::roundToInt ((float) design.getY() * k),
                 juce::roundToInt ((float) design.getWidth() * k), juce::roundToInt ((float) design.getHeight() * k));
    if (ed.inkLife && getLocalBounds() == design.withZeroOrigin())
    {   // Ink: the living grass and numbers, in the design coordinates of the whole panel
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::translation ((float) -design.getX(), (float) -design.getY()));
        ed.inkLife->paint (g, img, ed.lnf->pal.night);
    }
    if (ed.collapsedMask() != 0)
    {   // a module standing on its own gets a thin shadow line around it
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRect (getLocalBounds(), 1);
    }
}

void DroneEditor::Rail::paint (juce::Graphics& g)
{
    juce::Random rnd (name.hashCode());
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRect (b.translated (0, 2));
    mat::aluminium (g, b, rnd, 1.0f);
    // "unfold" symbol (chevron down out of a bar, the fold key's symbol upside down) + the module's name
    auto drawLabel = [&] (juce::Rectangle<float> area)
    {
        const auto font = DroneLookAndFeel::font (9.5f, true);
        const juce::String t = name + "   SHOW";
        const float tw = juce::GlyphArrangement::getStringWidth (font, t), iw = 14.0f, total = iw + 8.0f + tw;
        const float x0 = area.getCentreX() - total * 0.5f, cy = area.getCentreY();
        g.setColour (juce::Colour (0xffc22a18));
        g.fillRect (juce::Rectangle<float> (iw, 2.0f).withCentre ({ x0 + iw * 0.5f, cy + 5.0f }));
        juce::Path chev;
        chev.startNewSubPath (x0 + 1.0f, cy - 4.5f); chev.lineTo (x0 + iw * 0.5f, cy + 1.5f); chev.lineTo (x0 + iw - 1.0f, cy - 4.5f);
        g.strokePath (chev, juce::PathStrokeType (2.0f));
        g.setColour (juce::Colour (0xff1c1b19)); g.setFont (font);
        g.drawText (t, juce::Rectangle<float> (x0 + iw + 8.0f, area.getY(), tw + 4.0f, area.getHeight()), juce::Justification::centredLeft);
    };
    if (vertical)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, b.getCentreX(), b.getCentreY()));
        drawLabel (juce::Rectangle<float> (b.getHeight(), b.getWidth()).withCentre (b.getCentre()));
    }
    else drawLabel (b);
    const juce::Point<float> screws[2] { vertical ? juce::Point<float> (b.getCentreX(), b.getY() + 9) : juce::Point<float> (b.getX() + 9, b.getCentreY()),
                                         vertical ? juce::Point<float> (b.getCentreX(), b.getBottom() - 9) : juce::Point<float> (b.getRight() - 9, b.getCentreY()) };
    for (auto pt : screws) mat::screw (g, pt, 5.5f, rnd);
}

void DroneEditor::buildSections()
{
    sections.clear(); rails.clear();
    struct Def { int row; juce::Rectangle<int> r; const char* name; juce::Point<int> fold; };
    std::vector<Def> defs;
    if (lnf->pal.series == 1)
    {   // Ink: frames 26..226 / 734..934; the lock + copy keys sit inside the frame's upper right corner
        defs = { { 0, { 20, 40, 214, 420 }, proc.synth ? "SOURCE" : "PROCESSOR", { 194, 23 } },
                 { 0, { 234, 40, 492, 420 }, "SCOPE",   { 0, 0 } },
                 { 0, { 726, 40, 214, 420 }, "TEXTURE", { 196, 23 } },
                 { 1, { 20, 460, 920, 200 }, "PAGES",   { 20, 28 } } };
        if (proc.synth) defs.push_back ({ 2, { 20, 660, 920, 116 }, "KEYBOARD", { 56, 1 } });
    }
    else if (proc.synth)
        defs = { { 0, { 20, 40, 298, 362 }, "SOURCE",    { 252, 17 } },
                 { 0, { 318, 40, 325, 362 }, "SCOPE",    { 216, 11 } },
                 { 0, { 643, 40, 297, 362 }, "TEXTURE",  { 252, 17 } },
                 { 1, { 20, 402, 920, 246 }, "PAGES",    { 20, 28 } },
                 { 2, { 20, 648, 920, 128 }, "KEYBOARD", { 56, 1 } } };
    else
        defs = { { 0, { 20, 40, 334, 362 }, "SCOPE",     { 236, 11 } },
                 { 0, { 354, 40, 586, 362 }, "PROCESSOR", { 548, 17 } },
                 { 1, { 20, 402, 920, 246 }, "PAGES",    { 20, 28 } } };
    // move the panel's parts into the module they sit in
    juce::Array<juce::Component*> kids;
    for (auto* c : root.getChildren()) kids.add (c);
    for (int i = 0; i < (int) defs.size(); ++i)
    {
        auto sec = std::make_unique<Section> (*this, i, defs[(size_t) i].row, defs[(size_t) i].r, defs[(size_t) i].name);
        sec->setComponentID (juce::String ("sec:") + defs[(size_t) i].name);   // used by the 3D export tools
        root.addAndMakeVisible (*sec);
        sec->toBack();
        sections.push_back (std::move (sec));
    }
    for (auto* c : kids)
    {
        if (c == bar.get() || c == info.get() || c == browser.get() || c == patina.get() || c == cables.get() || c == inkLib.get() || c == inkDrop.get()) continue;
        const auto centre = c->getBounds().getCentre();
        for (auto& sec : sections)
            if (sec->design.contains (centre))
            {
                const bool vis = c->isVisible();
                const auto bnd = c->getBounds() - sec->design.getPosition();
                sec->addChildComponent (c);
                c->setBounds (bnd); c->setVisible (vis);
                break;
            }
    }
    for (auto& sec : sections)
    {
        auto* s2 = sec.get();
        // no fold keys on the panel any more; a module that is still folded (older sessions) shows its rail,
        // and a click on the rail brings it back. Modules with settings carry the lock + copy keys instead.
        if (auto it = faceWindowIds.find (s2->name); it != faceWindowIds.end())
        {
            s2->keys = std::make_unique<WindowKeys> (proc);
            s2->keys->setWindow (s2->name, it->second);
            s2->addAndMakeVisible (*s2->keys);
            const auto fp = defs[(size_t) s2->index].fold;
            s2->keys->setBounds (fp.x - 40, fp.y - 1, 38, 17);   // clear of the screw at the right edge
        }
        auto rail = std::make_unique<Rail> (s2->name, s2->row == 0);
        rail->setComponentID ("rail");
        rail->onClick = [this, s2] { toggleSection (s2->index); };
        root.addChildComponent (*rail);
        rails.push_back (std::move (rail));
    }
    if (cables) cables->toFront (false);
    if (patina) patina->toFront (false);
    if (info) info->toFront (false);
    if (browser) browser->toFront (false);
    if (inkLib) inkLib->toFront (false);
    if (inkDrop) inkDrop->toFront (false);
}

void DroneEditor::toggleSection (int index)
{
    int m = collapsedMask() ^ (1 << index);
    proc.apvts.state.setProperty ("uiCollapsed", m, nullptr);
    layoutSections();
    root.repaint();
}

void DroneEditor::layoutSections()
{
    const int mask = collapsedMask();
    const juce::Rectangle<float> area ((float) geo::cheek, (float) geo::barH, (float) (W - 2 * geo::cheek), (float) (H - geo::barH - infoH));
    const float railV = 22.0f, railH = 20.0f, gap = 4.0f, maxScale = 2.2f;
    // rows: design size of what is still open in each row
    struct RowInfo { float w = 0, h = 0, rails = 0; bool open = false; float s = 1; };
    std::array<RowInfo, 3> rows {};
    for (auto& sec : sections)
    {
        auto& r = rows[(size_t) sec->row];
        if (mask & (1 << sec->index)) r.rails += railV;
        else { r.w += (float) sec->design.getWidth(); r.h = std::max (r.h, (float) sec->design.getHeight()); r.open = true; }
    }
    float availH = area.getHeight();
    int usedRows = 0;
    for (auto& r : rows)
    {
        if (r.w < 1.0f && r.rails < 1.0f) continue;
        ++usedRows;
        if (! r.open) availH -= railH;
    }
    // nothing folded: the panel is laid out exactly as designed (scale 1), so the parts drawn on top of the
    // modules (patch cables) meet their sockets; gaps between rows only exist once something is folded
    if (mask != 0) availH -= gap * (float) juce::jmax (0, usedRows - 1);
    // share the height: rows limited by their width keep that scale, the rest split what remains
    std::array<bool, 3> fixed {};
    for (int it = 0; it < 4; ++it)
    {
        float hFree = availH, dFree = 0;
        for (int i = 0; i < 3; ++i) if (rows[(size_t) i].open) { if (fixed[(size_t) i]) hFree -= rows[(size_t) i].h * rows[(size_t) i].s; else dFree += rows[(size_t) i].h; }
        const float sh = dFree > 0 ? hFree / dFree : 1.0f;
        bool changed = false;
        for (int i = 0; i < 3; ++i)
        {
            auto& r = rows[(size_t) i];
            if (! r.open || fixed[(size_t) i]) continue;
            const float wl = std::min (maxScale, (area.getWidth() - r.rails) / r.w);
            if (wl < sh) { r.s = wl; fixed[(size_t) i] = true; changed = true; } else r.s = sh;
        }
        if (! changed) break;
    }
    float used = 0;
    for (auto& r : rows) used += r.open ? r.h * r.s : (r.rails > 0 ? railH : 0.0f);
    const float gaps = mask == 0 ? 0.0f : gap * (float) juce::jmax (0, usedRows - 1);
    float y = area.getY() + (mask == 0 ? 0.0f : gap);
    for (int ri = 0; ri < 3; ++ri)
    {
        auto& r = rows[(size_t) ri];
        if (r.w < 1.0f && r.rails < 1.0f) continue;
        const float rowH = r.open ? r.h * r.s : railH;
        const float rowW = r.w * r.s + r.rails;
        float x = area.getX() + (area.getWidth() - rowW) * 0.5f;
        // a row that is folded completely: its modules become side-by-side horizontal rails
        int nClosed = 0; for (auto& sec : sections) if (sec->row == ri) ++nClosed;
        float hx = area.getX();
        const float hw = area.getWidth() / (float) juce::jmax (1, nClosed);
        for (auto& sec : sections)
        {
            if (sec->row != ri) continue;
            auto& rail = rails[(size_t) sec->index];
            if (mask & (1 << sec->index))
            {
                sec->setVisible (false);
                rail->vertical = r.open;
                rail->setBounds (r.open ? juce::Rectangle<float> (x, y, railV, rowH).toNearestInt()
                                        : juce::Rectangle<float> (hx, y, hw, railH).toNearestInt());
                rail->setVisible (true);
                if (r.open) x += railV; else hx += hw;
            }
            else
            {
                rail->setVisible (false);
                sec->setVisible (true);
                sec->setTransform (juce::AffineTransform::translation ((float) -sec->design.getX(), (float) -sec->design.getY())
                                       .scaled (r.s).translated (x, y));
                x += (float) sec->design.getWidth() * r.s;
            }
        }
        y += rowH + (mask == 0 ? 0.0f : gap);
    }
    // the window shrinks to what is left (like hiding the keyboard on a hardware-style synth)
    const int newH = mask == 0 ? H : juce::roundToInt ((float) geo::barH + used + gaps + 2.0f * gap + (float) infoH);
    if (newH != curH)
    {
        curH = newH;
        root.setSize (W, curH);
        if (info) info->setBounds (0, curH - infoH, W, infoH);
        if (browser) browser->setBounds (geo::cheek, geo::barH, W - 2 * geo::cheek, curH - geo::barH - infoH);
        if (sized)
        {
            getConstrainer()->setFixedAspectRatio ((double) W / (double) curH);
            setResizeLimits (W * 7 / 10, curH * 7 / 10, W * 2, curH * 2);
            setSize (getWidth(), juce::roundToInt ((float) getWidth() * (float) curH / (float) W));
        }
    }
    const bool full = mask == 0;
    const bool analog = lnf->pal.series == 0;
    if (cables) cables->setVisible (full && ! exportMode() && analog);
    if (patina) patina->setVisible (full && ! exportMode() && analog);
}

//==============================================================================
// Background: everything that does not move
static void drawWood (juce::Graphics& g, juce::Rectangle<float> r, bool vertical, juce::Random& rnd, float scale)
{
    if (vertical) surf::fill (g, r, scale, surf::wood ((uint32_t) rnd.nextInt()));
    else
    {   // render with vertical grain, then rotate into place so the grain runs along the rail
        auto img = surf::make ((int) std::ceil (r.getHeight()), (int) std::ceil (r.getWidth()), scale, surf::wood ((uint32_t) rnd.nextInt()));
        g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale).rotated (-juce::MathConstants<float>::halfPi)
                                         .translated (r.getX(), r.getY() + std::ceil (r.getWidth()) * 0.0f + r.getHeight()));
    }
    // satin lacquer on a rounded profile: dark flanks, a soft broad sheen and a narrow clear-coat glint
    if (vertical)
    {
        juce::ColourGradient prof (juce::Colours::black.withAlpha (0.45f), r.getX(), 0, juce::Colours::black.withAlpha (0.55f), r.getRight(), 0, false);
        prof.addColour (0.32, juce::Colours::white.withAlpha (0.10f));
        prof.addColour (0.42, juce::Colours::white.withAlpha (0.16f));
        prof.addColour (0.55, juce::Colours::white.withAlpha (0.02f));
        g.setGradientFill (prof); g.fillRect (r);
        // the reflection fades along the length (light comes from the top)
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0, r.getY(), juce::Colours::black.withAlpha (0.35f), 0, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawLine (r.getX() + r.getWidth() * 0.4f, r.getY(), r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.55f, 0.8f);
    }
    else
    {
        juce::ColourGradient prof (juce::Colours::white.withAlpha (0.16f), 0, r.getY(), juce::Colours::black.withAlpha (0.5f), 0, r.getBottom(), false);
        prof.addColour (0.35, juce::Colours::white.withAlpha (0.05f));
        g.setGradientFill (prof); g.fillRect (r);
        juce::ColourGradient spot (juce::Colours::white.withAlpha (0.0f), r.getX(), 0, juce::Colours::white.withAlpha (0.0f), r.getRight(), 0, false);
        spot.addColour (0.33, juce::Colours::white.withAlpha (0.14f));
        g.setGradientFill (spot); g.fillRect (r.withHeight (r.getHeight() * 0.4f));
    }
    g.setColour (juce::Colour (0xa0000000)); g.drawRect (r, 1.0f);
}

static void drawScrew (juce::Graphics& g, juce::Point<float> pt, float d, juce::Random& rnd)
{
    const auto sc = juce::Rectangle<float> (d, d).withCentre (pt);
    g.setColour (juce::Colour (0x70000000)); g.fillEllipse (sc.translated (0.8f, 1.0f).expanded (0.8f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9c8c3), sc.getX(), sc.getY(), juce::Colour (0xff4d4c48), sc.getRight(), sc.getBottom(), false));
    g.fillEllipse (sc);
    const float a = rnd.nextFloat() * 3.14f;   // every screw turned a bit differently
    g.setColour (juce::Colour (0xaa1a1a18));
    g.drawLine (pt.x - std::cos (a) * d * 0.36f, pt.y - std::sin (a) * d * 0.36f, pt.x + std::cos (a) * d * 0.36f, pt.y + std::sin (a) * d * 0.36f, 1.2f);
}

static void drawJackSocket (juce::Graphics& g, juce::Point<float> c, const juce::String& label, juce::Colour ink, bool labelLeft)
{
    // hex nut
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::pi / 3.0f * (float) i + 0.52f;
        const juce::Point<float> p (c.x + std::cos (a) * 11.0f, c.y + std::sin (a) * 11.0f);
        i == 0 ? hex.startNewSubPath (p) : hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd2d1cc), c.x - 10, c.y - 10, juce::Colour (0xff5a5955), c.x + 10, c.y + 10, false));
    g.fillPath (hex);
    g.setColour (juce::Colour (0x80000000)); g.strokePath (hex, juce::PathStrokeType (0.8f));
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (c));
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (9.5f, true));
    if (labelLeft) g.drawText (label, juce::Rectangle<float> (c.x - 112.0f, c.y - 6.0f, 94.0f, 12.0f), juce::Justification::centredRight);
    else           g.drawText (label, juce::Rectangle<float> (c.x + 18.0f, c.y - 6.0f, 94.0f, 12.0f), juce::Justification::centredLeft);
}

static void drawBncSocket (juce::Graphics& g, juce::Point<float> c, const juce::String& label, juce::Colour ink)
{
    g.setColour (juce::Colour (0x50000000)); g.fillEllipse (juce::Rectangle<float> (30, 30).withCentre (c.translated (1, 2)));
    juce::ColourGradient m (juce::Colour (0xffeeeeea), c.x - 13, c.y - 13, juce::Colour (0xff6a6a66), c.x + 13, c.y + 13, false);
    g.setGradientFill (m); g.fillEllipse (juce::Rectangle<float> (28, 28).withCentre (c));
    g.setColour (juce::Colour (0x60000000)); g.drawEllipse (juce::Rectangle<float> (20, 20).withCentre (c), 1.0f);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (9.5f, true));
    g.drawText (label, juce::Rectangle<float> (60, 12).withCentre (c.translated (0, -22)), juce::Justification::centred);
}

void DroneEditor::renderBackground (juce::Graphics& g, float scale)
{
    const auto& P = lnf->pal;
    if (P.series != 0)
    {   // Ink / Mythic: the panel art is pre-rendered (tools/design/series_assets.py)
        const juce::String name = P.series == 1 ? juce::String ("ink_") + (proc.synth ? "synth_" : "fx_") + (P.night ? "night" : "day")
                                                : juce::String ("myth_") + (proc.synth ? "synth" : "fx");
        const auto img = seriesImage (name);
        g.fillAll (P.series == 1 ? juce::Colour (P.night ? 0xff161819 : 0xfff2f2f0) : juce::Colour (0xff3a443e));
        if (img.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (img, juce::Rectangle<float> (0.0f, 0.0f, (float) W, (float) H), juce::RectanglePlacement::stretchToFit);
        }
        juce::ignoreUnused (scale);
        return;
    }
    juce::Random rnd (0x7d0e);

    // ---- layer 0: steel chassis (visible in the gaps between the modules) ----
    const juce::Rectangle<float> panel ((float) geo::cheek, (float) geo::barH, (float) (W - 2 * geo::cheek), (float) (faceH - geo::barH));
    mat::chassis (g, { panel.getX(), panel.getY(), panel.getWidth(), (float) geo::deckY - panel.getY() }, rnd, true, scale);

    // ---- layer 1: crinkle-finish module plates, screwed onto the chassis ----
    const auto& lay = geo::get (proc.synth);
    if (! lay.wide)
    {
        const auto plateL = lay.boxL.toFloat().expanded (8.0f, 6.0f), plateR = lay.boxR.toFloat().expanded (8.0f, 6.0f);
        mat::crinklePlate (g, plateL, rnd, scale);
        mat::crinklePlate (g, plateR, rnd, scale);
        mat::aluminium (g, { plateL.getX() + 18.0f, plateL.getY() + 7.0f, 132.0f, 18.0f }, rnd, scale, "SOURCE", 10.0f, juce::Justification::centredLeft);
        mat::aluminium (g, { plateR.getX() + 18.0f, plateR.getY() + 7.0f, 132.0f, 18.0f }, rnd, scale, "TEXTURE", 10.0f, juce::Justification::centredLeft);
        for (auto pr : { plateL, plateR })
        {
            g.setColour (P.silk.withAlpha (0.35f));
            g.drawLine (pr.getX() + 20.0f, 202.0f, pr.getRight() - 20.0f, 202.0f, 0.8f);
        }
        g.setColour (P.silkDim); g.setFont (DroneLookAndFeel::font (9.0f, true));
        g.drawText ("MODEL 1  AMBIENT DRONE SYNTHESIZER", juce::Rectangle<float> (46.0f, 380.0f, 240.0f, 10.0f), juce::Justification::centredLeft);
        g.drawText ("SER. NO. 0417", juce::Rectangle<float> ((float) lay.boxR.getX() + 60.0f, 380.0f, 200.0f, 10.0f), juce::Justification::centredRight);
    }
    else
    {   // drONE FX: one wide processor plate, two labelled sections with a printed divider
        const auto plate = lay.boxL.toFloat().expanded (8.0f, 6.0f);
        mat::crinklePlate (g, plate, rnd, scale);
        const float mid = (float) (lay.cols[2] + lay.cols[3]) * 0.5f;
        mat::aluminium (g, { plate.getX() + 18.0f, plate.getY() + 7.0f, 132.0f, 18.0f }, rnd, scale, "GRAIN", 10.0f, juce::Justification::centredLeft);
        mat::aluminium (g, { mid + 12.0f, plate.getY() + 7.0f, 132.0f, 18.0f }, rnd, scale, "SPACE", 10.0f, juce::Justification::centredLeft);
        g.setColour (P.silk.withAlpha (0.35f));
        g.drawLine (plate.getX() + 20.0f, 202.0f, mid - 14.0f, 202.0f, 0.8f);
        g.drawLine (mid + 14.0f, 202.0f, plate.getRight() - 20.0f, 202.0f, 0.8f);
        g.drawLine (mid, plate.getY() + 14.0f, mid, 330.0f, 0.8f);
        // signal flow arrows printed between the sections
        for (float y : { 140.0f, 260.0f })
        {
            juce::Path ar; ar.addTriangle (mid - 4.0f, y - 5.0f, mid - 4.0f, y + 5.0f, mid + 5.0f, y);
            g.setColour (P.silk.withAlpha (0.55f)); g.fillPath (ar);
        }
        g.setColour (P.silkDim); g.setFont (DroneLookAndFeel::font (9.0f, true));
        g.drawText ("MODEL 1-FX  TEXTURE PROCESSOR", juce::Rectangle<float> (plate.getX() + 20.0f, 380.0f, 240.0f, 10.0f), juce::Justification::centredLeft);
        g.drawText ("SER. NO. 0418", juce::Rectangle<float> (plate.getRight() - 220.0f, 380.0f, 200.0f, 10.0f), juce::Justification::centredRight);
    }
    drawJackSocket (g, lay.jackL, lay.jackLText, P.silk, lay.jackLLabelLeft);
    drawJackSocket (g, lay.jackR, lay.jackRText, P.silk, lay.jackRLabelLeft);

    // ---- oscilloscope module (aged beige casing, raised above the panel) ----
    {
        const auto body = lay.scopeBody.toFloat();
        juce::Path bp; bp.addRectangle (body);
        juce::DropShadow (juce::Colour (0xe8000000), 26, { 6, 14 }).drawForPath (g, bp);
        mat::contactShadow (g, body, 8.0f, 1.0f);
        // casing depth: the moulded side walls are visible below and to the right
        juce::Path side;
        side.startNewSubPath (body.getX() + 2, body.getBottom()); side.lineTo (body.getRight(), body.getBottom());
        side.lineTo (body.getRight() + 4, body.getY() + 6); side.lineTo (body.getRight() + 4, body.getBottom() + 6);
        side.lineTo (body.getX() + 6, body.getBottom() + 6); side.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (currentSkin().scopeAlt).darker (0.45f), body.getX(), body.getBottom(), juce::Colour (currentSkin().scopeAlt).darker (1.2f), body.getX(), body.getBottom() + 6, false));
        g.fillPath (side);
        surf::fill (g, body, scale, surf::plastic ((uint32_t) rnd.nextInt()));
        // gentle sun yellowing at the top, a soft semi-gloss reflection of the studio light
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x14806030), body.getX(), body.getY(), juce::Colour (0x00806030), body.getX(), body.getY() + 90, false));
        g.fillRect (body);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), body.getX() + body.getWidth() * 0.25f, body.getY() + 30,
                                                 juce::Colours::white.withAlpha (0.0f), body.getX() + body.getWidth() * 0.25f + 200, body.getY() + 30, true));
        g.fillRect (body);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), body.getX(), body.getCentreY(), juce::Colours::black.withAlpha (0.16f), body.getX(), body.getBottom(), false));
        g.fillRect (body);
        // bevel
        g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawLine (body.getX(), body.getY() + 0.5f, body.getRight(), body.getY() + 0.5f, 1.2f);
        g.drawLine (body.getX() + 0.5f, body.getY(), body.getX() + 0.5f, body.getBottom(), 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawLine (body.getX(), body.getBottom() - 0.5f, body.getRight(), body.getBottom() - 0.5f, 1.2f);
        g.drawLine (body.getRight() - 0.5f, body.getY(), body.getRight() - 0.5f, body.getBottom(), 1.2f);
        // moulded vent slots in the casing
        for (int v = 0; v < 18; ++v)
        {
            const float vx = body.getX() + 120.0f + (float) v * 5.0f;
            g.setColour (juce::Colour (0xff3a3630)); g.fillRect (vx, body.getY() + 4.0f, 2.2f, 9.0f);
            g.setColour (juce::Colours::white.withAlpha (0.4f)); g.drawVerticalLine ((int) vx + 2, body.getY() + 4.0f, body.getY() + 13.0f);
        }
        // label strip
        g.setColour (P.creamInk); g.setFont (DroneLookAndFeel::font (9.0f, true));
        g.drawText ("drONE  DS-01", juce::Rectangle<float> (body.getX() + 14, body.getY() + 3, 100, 12), juce::Justification::centredLeft);
        g.setColour (P.creamInk.withAlpha (0.7f));
        g.drawText ("2 CH  20MHz", juce::Rectangle<float> (body.getRight() - 110, body.getY() + 3, 96, 12), juce::Justification::centredRight);
        // CRT bezel (dark plastic, chamfered inwards)
        const auto bz = lay.bezel.toFloat();
        g.setColour (juce::Colour (0xff2a2927)); g.fillRect (bz);
        juce::ColourGradient ch (juce::Colour (0xff0c0c0b), bz.getX(), bz.getY(), juce::Colour (0xff3e3d3a), bz.getX(), bz.getBottom(), false);
        g.setGradientFill (ch); g.fillRect (bz.reduced (5.0f));
        g.setColour (juce::Colours::white.withAlpha (0.2f)); g.drawLine (bz.getX(), bz.getBottom(), bz.getRight(), bz.getBottom(), 1.0f);
        g.setColour (juce::Colour (0xff000000)); g.fillRoundedRectangle (lay.screen.toFloat().expanded (2.0f), 8.0f);
        // BNC inputs
        drawBncSocket (g, lay.bnc1, "CH1", P.creamInk);
        drawBncSocket (g, lay.bnc2, "CH2", P.creamInk);
        g.setColour (P.creamInk.withAlpha (0.75f)); g.setFont (DroneLookAndFeel::font (8.0f, true));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("1M\xce\xa9  300V CAT II")), juce::Rectangle<float> (lay.bnc2.x - 120, lay.bnc2.y + 6, 100, 10), juce::Justification::centredRight);
        // screws
        for (auto pt : { body.getTopLeft().translated (7, 7), body.getTopRight().translated (-7, 7),
                         body.getBottomLeft().translated (7, -7), body.getBottomRight().translated (-7, -7) })
            drawScrew (g, pt, 7.0f, rnd);
    }

    // ---- top bar is drawn by its component; wood cheeks run full height ----
    drawWood (g, { 0.0f, (float) geo::barH, (float) geo::cheek, (float) (H - geo::barH) }, true, rnd, scale);
    drawWood (g, { (float) (W - geo::cheek), (float) geo::barH, (float) geo::cheek, (float) (H - geo::barH) }, true, rnd, scale);

    // aluminium rail between the upper modules and the lower bay
    {
        const juce::Rectangle<float> rail ((float) geo::cheek, 402.0f, (float) (W - 2 * geo::cheek), 10.0f);
        mat::aluminium (g, rail, rnd, scale);
        for (float x : { rail.getX() + 12.0f, rail.getCentreX(), rail.getRight() - 12.0f }) mat::screw (g, { x, rail.getCentreY() }, 6.0f, rnd);
    }

    // ---- keyboard section (instrument) ----
    if (proc.synth)
    {
        const juce::Rectangle<float> rail ((float) geo::cheek, (float) faceH, (float) (W - 2 * geo::cheek), 16.0f);
        drawWood (g, rail, false, rnd, scale);
        // brushed nameplate on the wooden rail
        const auto plate = juce::Rectangle<float> (300, 11).withCentre (rail.getCentre());
        mat::aluminium (g, plate, rnd, scale, juce::String (juce::CharPointer_UTF8 ("drONE  \xc2\xb7  AMBIENT DRONE SYNTHESIZER  \xc2\xb7  MODEL 1")), 8.0f);
        for (float x : { plate.getX() + 5.0f, plate.getRight() - 5.0f }) mat::screw (g, { x, plate.getCentreY() }, 4.5f, rnd);
        const juce::Rectangle<float> low ((float) geo::cheek, (float) faceH + 16, (float) (W - 2 * geo::cheek), (float) keysH - 16);
        surf::fill (g, low, scale, surf::crinkle ((uint32_t) rnd.nextInt(), 0.0f));
        g.setColour (juce::Colour (0xff050505)); g.fillRect (110.0f, (float) faceH + 18, (float) W - 110 - geo::cheek, (float) keysH - 18);
        g.setColour (P.silkDim); g.setFont (DroneLookAndFeel::font (8.5f, true));
    }

}
} // namespace drone
