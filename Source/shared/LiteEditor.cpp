#include "LiteEditor.h"
#include "Materials.h"
#include "Surface.h"
#include "DroneEditor.h"

namespace drone
{
static const float kStart = juce::MathConstants<float>::pi * 1.25f, kEnd = juce::MathConstants<float>::pi * 2.75f;
static const juce::Point<float> kCentre { 260.0f, 232.0f };   // centre of the knob cap
static constexpr float kSize = 150.0f;

LiteEditor::LiteEditor (ProcessorBase& p) : AudioProcessorEditor (&p), proc (p), skin (p.synth ? 0 : 2)
{
    if (p.series != Series::Analog) skin = DroneEditor::skinSetting (p.synth);
    currentSkinIndex() = skin;
    lnf = std::make_unique<DroneLookAndFeel> (paletteFor (skin));
    setLookAndFeel (lnf.get());
    if (p.series != Series::Analog) art = std::make_unique<CentreArt> (p, true);
    if (p.series == Series::Ink)
    {   // day / night
        skinB.getProperties().set ("style", "small");
        skinB.setButtonText (skin == 1 ? "DAY" : "NIGHT");
        skinB.setTooltip ("Day: black ink on white paper. Night: light ink on black paper");
        skinB.onClick = [this] { DroneEditor::setSkinSetting (proc.synth, skin == 1 ? 0 : 1); applySkin(); };
    }
    addAndMakeVisible (content);
    content.setBounds (0, 0, W, H);
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters (kStart, kEnd, true);
    knob.getProperties().set ("kind", "scope");
    knob.getProperties().set ("seed", 77);
    knob.setComponentID ("liteKnob");
    knob.setMouseDragSensitivity (360);
    knob.setDoubleClickReturnValue (true, 0.0);
    knob.setTooltip ("drONE: turn right to dissolve the sound into a drone atmosphere");
    content.addAndMakeVisible (knob);
    knob.setBounds ((int) (kCentre.x - (kSize + 6) * 0.5f), (int) (kCentre.y - (kSize + 6) * 0.5f), (int) kSize + 6, (int) kSize + 6 + 44);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "drone", knob);
    knob.onValueChange = [this] { content.repaint(); };
    logo = std::make_unique<DustLogo> (54.0f, ! p.synth, lnf->pal.series ? lnf->pal.paperInk : lnf->pal.silk);
    // character selector: which drone the knob turns the sound into
    nameBox = { (int) kCentre.x - 92, 97, 184, 18 };
    for (auto* b : { &prevB, &nextB }) { b->getProperties().set ("style", "small"); content.addAndMakeVisible (*b); }
    prevB.setBounds (nameBox.getX() - 26, nameBox.getY(), 24, nameBox.getHeight());
    nextB.setBounds (nameBox.getRight() + 2, nameBox.getY(), 24, nameBox.getHeight());
    prevB.onClick = [this] { step (-1); };
    nextB.onClick = [this] { step (1); };
    prevB.setTooltip ("Previous drone character"); nextB.setTooltip ("Next drone character");
    content.addAndMakeVisible (stopB);
    stopB.setBounds (nextB.getRight() + 8, nameBox.getY() - 1, 26, nameBox.getHeight() + 3);
    stopB.onClick = [this] { proc.panic(); };
    if (p.series == Series::Ink) { content.addAndMakeVisible (skinB); skinB.setBounds (W - 66, 12, 52, 18); }
    proc.liteProgramChanged.addChangeListener (this);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / (double) H);
    setResizeLimits (W * 7 / 10, H * 7 / 10, W * 2, H * 2);
    setSize (W, H);
    startTimerHz (30);
}

LiteEditor::~LiteEditor() { proc.liteProgramChanged.removeChangeListener (this); setLookAndFeel (nullptr); }

void LiteEditor::applySkin()
{
    skin = DroneEditor::skinSetting (proc.synth);
    currentSkinIndex() = skin;
    setLookAndFeel (nullptr);
    lnf = std::make_unique<DroneLookAndFeel> (paletteFor (skin));
    setLookAndFeel (lnf.get());
    skinB.setButtonText (skin == 1 ? "DAY" : "NIGHT");
    logo = std::make_unique<DustLogo> (54.0f, ! proc.synth, lnf->pal.series ? lnf->pal.paperInk : lnf->pal.silk);
    bg = {};
    content.repaint();
}

void LiteEditor::step (int d)
{
    const int n = proc.getNumPrograms();
    proc.setLiteProgram ((proc.liteProgram.load() + d + n) % n);
    content.repaint();
}

void LiteEditor::showMenu()
{
    juce::PopupMenu m;
    for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.liteProgram.load());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&content).withTargetScreenArea (content.localAreaToGlobal (nameBox)),
                     [this] (int r) { if (r > 0) { proc.setLiteProgram (r - 1); content.repaint(); } });
}

void LiteEditor::resized() { content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W)); bg = {}; }
void LiteEditor::paint (juce::Graphics&) {}
void LiteEditor::timerCallback()
{
    const float target = proc.getOutputLevel();
    level += (target - level) * (target > level ? 0.45f : 0.08f);
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    const double dt = lastTick > 0.0 ? juce::jlimit (0.0, 0.2, now - lastTick) : 0.0;
    lastTick = now;
    logoTime += dt * (0.6 + 2.4 * (double) level);
    if (art) { art->tick ({}); content.repaint(); return; }
    content.repaint (0, 20, W, 76);
}

void LiteEditor::renderBackground (juce::Graphics& g, float scale)
{
    currentSkinIndex() = skin;
    const auto& P = lnf->pal;
    if (P.series != 0)
    {
        const auto img = seriesImage (P.series == 1 ? (P.night ? "ink_lite_night" : "ink_lite_day") : "myth_lite");
        g.fillAll (P.series == 1 ? juce::Colour (P.night ? 0xff161819 : 0xfff2f2f0) : juce::Colour (0xff3a443e));
        if (img.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (img, juce::Rectangle<float> (0.0f, 0.0f, (float) W, (float) H), juce::RectanglePlacement::stretchToFit);
        }
        juce::ignoreUnused (scale);
        return;
    }
    juce::Random rnd (0x11e);
    const juce::Rectangle<float> all (0, 0, (float) W, (float) H);
    surf::fill (g, all, scale, surf::chassis (1));
    // walnut cheeks
    for (float x : { 0.0f, (float) W - 18.0f })
    {
        const juce::Rectangle<float> r (x, 0, 18.0f, (float) H);
        surf::fill (g, r, scale, surf::wood ((uint32_t) rnd.nextInt()));
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRect (r, 1.0f);
    }
    // one crinkle plate carrying everything
    const juce::Rectangle<float> plate (26.0f, 10.0f, (float) W - 52.0f, (float) H - 20.0f);
    mat::crinklePlate (g, plate, rnd, scale);
    // scale around the knob, RAW and DRONE at the ends
    DroneLookAndFeel::drawScale (g, kCentre, kSize * 0.5f + 22.0f, kStart, kEnd, P.silk.withAlpha (0.85f), true);
    g.setColour (P.silk); g.setFont (DroneLookAndFeel::font (11.0f, true));
    const float rr = kSize * 0.5f + 50.0f;
    g.drawText ("RAW", juce::Rectangle<float> (70, 18).withCentre ({ kCentre.x + std::sin (kStart) * rr - 14, kCentre.y - std::cos (kStart) * rr + 10 }), juce::Justification::centred);
    g.drawText ("DRONE", juce::Rectangle<float> (70, 18).withCentre ({ kCentre.x + std::sin (kEnd) * rr + 14, kCentre.y - std::cos (kEnd) * rr + 10 }), juce::Justification::centred);
    g.setFont (DroneLookAndFeel::font (15.0f, true));
    g.drawText ("drONE", juce::Rectangle<float> (160, 22).withCentre ({ kCentre.x, kCentre.y + kSize * 0.5f + 52 }), juce::Justification::centred);
    // model line and LITE badge
    g.setColour (P.silkDim); g.setFont (DroneLookAndFeel::font (9.0f, true));
    g.drawText (proc.synth ? "MODEL 1 LITE  AMBIENT DRONE INSTRUMENT" : "MODEL 1-FX LITE  DRONE ATMOSPHERE",
                juce::Rectangle<float> (44, (float) H - 34, 300, 12), juce::Justification::centredLeft);
    mat::aluminium (g, { (float) W - 118.0f, (float) H - 38.0f, 72.0f, 18.0f }, rnd, scale, "LITE", 10.0f, juce::Justification::centred);
}

void LiteEditor::Content::paint (juce::Graphics& g)
{
    auto& e = ed;
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    if (e.bg.isNull() || std::abs ((float) e.bg.getWidth() - (float) W * scale) > 1.0f)
    {
        e.bg = juce::Image (juce::Image::RGB, juce::roundToInt ((float) W * scale), juce::roundToInt ((float) H * scale), true);
        juce::Graphics cg (e.bg);
        cg.addTransform (juce::AffineTransform::scale (scale));
        e.renderBackground (cg, scale);
    }
    g.drawImage (e.bg, getLocalBounds().toFloat());
    if (e.art) { e.paintSeries (g); return; }
    {   // character window
        const auto n = e.nameBox.toFloat();
        g.setColour (juce::Colour (0xff0c0c0c)); g.fillRect (n);
        g.setColour (juce::Colours::black); g.drawRect (n.expanded (1.0f), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawHorizontalLine ((int) n.getBottom() + 1, n.getX(), n.getRight());
        const int i = e.proc.liteProgram.load();
        g.setFont (DroneLookAndFeel::font (9.0f, true)); g.setColour (e.lnf->pal.led);
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2), n.withWidth (26.0f), juce::Justification::centred);
        g.setFont (DroneLookAndFeel::font (11.5f, true)); g.setColour (juce::Colour (0xffe6dfcc));
        g.drawText (e.proc.getProgramName (i).toUpperCase(), n.withTrimmedLeft (26.0f).withTrimmedRight (6.0f), juce::Justification::centred);
    }
    const float amount = (float) e.knob.valueToProportionOfLength (e.knob.getValue());
    // the knob dissolves the logo; the sound blows extra dust off and makes it drift faster
    e.logo->draw (g, { (float) W * 0.5f - e.logo->getWidth() * 0.5f - 20.0f, 40.0f },
                  juce::jlimit (0.0f, 1.0f, 0.10f + 0.72f * amount + 0.35f * e.level), exportMode() ? 0.0 : e.logoTime);
    // power lamp
    DroneLookAndFeel::drawLed (g, { (float) W - 50.0f, 28.0f }, 9.0f, true, e.lnf->pal);
    // the knob's shadow on the plate
    const auto c = e.knob.getBounds().toFloat().withHeight ((float) e.knob.getWidth()).getCentre();
    for (int i = 0; i < (exportMode() ? 0 : 10); ++i)   // soft, even contact shadow below the skirt
    {
        const float grow = 22.0f - (float) i * 2.2f;
        g.setColour (juce::Colours::black.withAlpha (0.045f));
        g.fillEllipse (juce::Rectangle<float> (kSize + grow, kSize + grow).withCentre (c.translated (4, 7)));
    }
}
/** Ink / Mythic Lite: the print (or sigil) above, the character name, the one knob with its marks. */
void LiteEditor::paintSeries (juce::Graphics& g)
{
    const auto& P = lnf->pal;
    const auto ink = lnf->inkFor (content);
    if (P.series == 1)
    {   // Ink: the logo top left, the print beside it
        drawInkLogo (g, { 16.0f, 14.0f }, 18.0f, ink, P.night ? juce::Colour (0xff161819) : juce::Colour (0xfff2f2f0), ! proc.synth);
        art->paint (g, { (float) W * 0.5f - 120.0f, 8.0f, 240.0f, 84.0f }, P);
    }
    else art->paint (g, { (float) W * 0.5f - 150.0f, 8.0f, 300.0f, 84.0f }, P);
    // the character
    const auto n = nameBox.toFloat();
    const int i = proc.liteProgram.load();
    g.setColour (ink.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (9.0f, true));
    g.drawText (juce::String (i + 1).paddedLeft ('0', 2), n.withWidth (26.0f), juce::Justification::centred);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (P.series == 2 ? 13.0f : 11.5f, true));
    g.drawText (P.series == 2 ? proc.getProgramName (i) : proc.getProgramName (i).toUpperCase(), n.withTrimmedLeft (26.0f).withTrimmedRight (6.0f), juce::Justification::centred);
    g.setColour (ink.withAlpha (0.35f)); g.drawHorizontalLine ((int) n.getBottom() + 1, n.getX(), n.getRight());
    // marks around the knob, RAW and DRONE at the ends, the name below
    const float amount = (float) knob.valueToProportionOfLength (knob.getValue());
    DroneLookAndFeel::drawSeriesScale (g, kCentre, kSize * 0.5f + 10.0f, amount, kStart, kEnd, ink, P);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (11.0f, true));
    const float rr = kSize * 0.5f + 46.0f;
    g.drawText ("RAW", juce::Rectangle<float> (70, 18).withCentre ({ kCentre.x + std::sin (kStart) * rr - 14, kCentre.y - std::cos (kStart) * rr + 10 }), juce::Justification::centred);
    g.drawText ("DRONE", juce::Rectangle<float> (70, 18).withCentre ({ kCentre.x + std::sin (kEnd) * rr + 14, kCentre.y - std::cos (kEnd) * rr + 10 }), juce::Justification::centred);
    g.setFont (DroneLookAndFeel::font (P.series == 2 ? 17.0f : 15.0f, true));
    if (P.series == 1)
    {   // Ink: the value under the knob, then the name
        g.setFont (DroneLookAndFeel::font (10.5f, false)); g.setColour (ink.withAlpha (0.75f));
        g.drawText (knob.getTextFromValue (knob.getValue()), juce::Rectangle<float> (200, 14).withCentre ({ kCentre.x, kCentre.y + kSize * 0.5f + 30 }), juce::Justification::centred);
        g.setFont (DroneLookAndFeel::font (14.0f, true)); g.setColour (ink);
        g.drawText (productName (proc.series, proc.synth, true), juce::Rectangle<float> (260, 20).withCentre ({ kCentre.x, kCentre.y + kSize * 0.5f + 50 }), juce::Justification::centred);
        return;
    }
    g.drawText (productName (proc.series, proc.synth, true), juce::Rectangle<float> (260, 22).withCentre ({ kCentre.x, kCentre.y + kSize * 0.5f + 52 }), juce::Justification::centred);
}
} // namespace drone
