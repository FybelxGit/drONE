#include "Pages.h"
#include "SeriesArt.h"
#include "DroneEditor.h"
#include "Materials.h"
#include "ParamInfo.h"
#include "FileOps.h"

namespace drone
{
static void infoToEditor (juce::Component* c, const juce::String& t, const juce::String& s)
{
    if (auto* ed = c->findParentComponentOfClass<DroneEditor>()) ed->setInfo (t, s);
}

//==============================================================================
// Source jack
SourceJack::SourceJack (ProcessorBase& p, int s, const juce::String& l, const Palette& pl) : proc (p), source (s), label (l), pal (pl)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    startTimerHz (20);
}

void SourceJack::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const juce::Point<float> c (b.getX() + 15.0f, b.getCentreY());
    // hex nut + socket
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::pi / 3.0f * (float) i + 0.52f;
        const juce::Point<float> pnt (c.x + std::cos (a) * 10.0f, c.y + std::sin (a) * 10.0f);
        i == 0 ? hex.startNewSubPath (pnt) : hex.lineTo (pnt);
    }
    hex.closeSubPath();
    juce::DropShadow (juce::Colour (0x90000000), 4, { 1, 2 }).drawForPath (g, hex);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd2d1cc), c.x - 9, c.y - 9, juce::Colour (0xff5a5955), c.x + 9, c.y + 9, false));
    g.fillPath (hex);
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (juce::Rectangle<float> (8.5f, 8.5f).withCentre (c));
    // activity LED + label
    const float v = proc.getSourceValue (source);
    const float lit = juce::jlimit (0.0f, 1.0f, std::abs (v));
    const juce::Point<float> lc (c.x + 19.0f, c.y - 6.0f);
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (juce::Rectangle<float> (7.5f, 7.5f).withCentre (lc));
    g.setColour (pal.modRing.withAlpha (0.15f + 0.85f * lit)); g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (lc));
    if (lit > 0.3f) { g.setColour (pal.modRing.withAlpha (0.25f * lit)); g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (lc)); }
    g.setColour (pal.silk); g.setFont (DroneLookAndFeel::font (9.5f, true));
    g.drawText (label, juce::Rectangle<float> (c.x + 26.0f, b.getY(), b.getWidth() - 40.0f, b.getHeight()), juce::Justification::centredLeft);
}

void SourceJack::mouseEnter (const juce::MouseEvent&)
{
    infoToEditor (this, label, "Drag this jack onto any knob to modulate it (or right-click a knob > Modulate with).");
}

void SourceJack::mouseDown (const juce::MouseEvent&) { dragging = false; }

void SourceJack::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        // drag image: a patch plug in the source colour
        juce::Image img (juce::Image::ARGB, 28, 28, true);
        { juce::Graphics g (img);
          g.setColour (juce::Colour (0xff1a1a1a)); g.fillEllipse (2, 2, 24, 24);
          g.setColour (pal.modRing); g.drawEllipse (3, 3, 22, 22, 2.0f); g.fillEllipse (11, 11, 6, 6); }
        dc->startDragging ("modsrc:" + juce::String (source), this, juce::ScaledImage (img), true);
    }
}

//==============================================================================
// LFO
LfoStrip::LfoStrip (ProcessorBase& p, int index, const Palette& pl) : proc (p), idx (index), pal (pl)
{
    const juce::String k ("lfo" + juce::String (idx + 1));
    jack = std::make_unique<SourceJack> (p, 1 + idx, "LFO " + juce::String (idx + 1), pal);
    rate = std::make_unique<Knob> (p, k + "Rate", "RATE", "black", pal.silk, false, 38);
    addAndMakeVisible (*jack); addAndMakeVisible (*rate);
    for (auto* cb : { &shape, &div }) addAndMakeVisible (*cb);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (k + "Shape"))) shape.addItemList (c->choices, 1);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (k + "Div"))) div.addItemList (c->choices, 1);
    shapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, k + "Shape", shape);
    divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, k + "Div", div);
    sync.getProperties().set ("style", "tab"); sync.setClickingTogglesState (true);
    addAndMakeVisible (sync);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, k + "Sync", sync);
}

void LfoStrip::resized()
{
    auto r = getLocalBounds().withTrimmedRight (8);
    auto top = r.removeFromTop (26);
    jack->setBounds (top.removeFromLeft (76));
    shape.setBounds (top.reduced (0, 2));
    r.removeFromTop (6);
    rate->setBounds (r.removeFromLeft (r.getWidth() / 2).withHeight (juce::jmin (r.getHeight(), 84)));
    sync.setBounds (r.getX() + 2, r.getY() + 12, r.getWidth() - 4, 22);
    div.setBounds (r.getX() + 2, r.getY() + 44, r.getWidth() - 4, 22);
}

void LfoStrip::paint (juce::Graphics& g)
{
    g.setColour (pal.silk.withAlpha (0.3f));
    g.drawVerticalLine (getWidth() - 1, 4.0f, (float) getHeight() - 4.0f);
}

LfoPage::LfoPage (ProcessorBase& p, const Palette& pal)
{
    for (int i = 0; i < 4; ++i) { strips.push_back (std::make_unique<LfoStrip> (p, i, pal)); addAndMakeVisible (*strips.back()); }
    rndJack = std::make_unique<SourceJack> (p, 5, "RANDOM", pal);
    rndRate = std::make_unique<Knob> (p, "rndRate", "RATE", "black", pal.silk, false, 38);
    rndSmooth = std::make_unique<Knob> (p, "rndSmooth", "SMOOTH", "black", pal.silk, false, 38);
    addAndMakeVisible (*rndJack); addAndMakeVisible (*rndRate); addAndMakeVisible (*rndSmooth);
}

void LfoPage::resized()
{
    auto r = getLocalBounds();
    const int sw = (r.getWidth() - 170) / 4;
    for (auto& s : strips) s->setBounds (r.removeFromLeft (sw).reduced (6, 0));
    r.removeFromLeft (10);
    rndJack->setBounds (r.removeFromTop (28));
    r.removeFromTop (6);
    rndRate->setBounds (r.removeFromLeft (r.getWidth() / 2).withHeight (juce::jmin (r.getHeight(), 84)));
    rndSmooth->setBounds (r.withHeight (juce::jmin (r.getHeight(), 84)));
}

//==============================================================================
// Matrix
MatrixPage::MatrixPage (ProcessorBase& p, const Palette& pl) : pal (pl)
{
    for (int i = 0; i < kModSlots; ++i)
    {
        auto s = std::make_unique<Slot>();
        const juce::String n (i + 1);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("modSrc" + n))) s->src.addItemList (c->choices, 1);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("modDst" + n))) s->dst.addItemList (c->choices, 1);
        s->srcAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "modSrc" + n, s->src);
        s->dstAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "modDst" + n, s->dst);
        s->amt = std::make_unique<Knob> (p, "modAmt" + n, "", "black", pal.silk, false, 22);
        addAndMakeVisible (s->src); addAndMakeVisible (s->dst); addAndMakeVisible (*s->amt);
        slots.push_back (std::move (s));
    }
}

void MatrixPage::resized()
{
    const int cols = 4, rows = 4;
    const int cw = getWidth() / cols, rh = (getHeight() - 14) / rows;
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        const int c = i / rows, r = i % rows;
        juce::Rectangle<int> cell (c * cw + 16, 14 + r * rh + 3, cw - 22, rh - 6);
        auto& s = *slots[(size_t) i];
        s.src.setBounds (cell.removeFromLeft (66));
        cell.removeFromLeft (10);
        s.dst.setBounds (cell.removeFromLeft (cell.getWidth() - 34));
        cell.removeFromLeft (2);
        s.amt->setBounds (cell.getX(), cell.getY() - 8, cell.getWidth(), cell.getHeight() + 12);
    }
}

void MatrixPage::paint (juce::Graphics& g)
{
    const int cols = 4, rows = 4;
    const int cw = getWidth() / cols, rh = (getHeight() - 14) / rows;
    g.setFont (DroneLookAndFeel::font (8.5f, true));
    for (int c = 0; c < cols; ++c)
    {
        g.setColour (pal.silkDim);
        g.drawText ("SOURCE", c * cw + 16, 0, 70, 12, juce::Justification::centredLeft);
        g.drawText ("TARGET", c * cw + 92, 0, 90, 12, juce::Justification::centredLeft);
        g.drawText ("AMT", c * cw + cw - 50, 0, 44, 12, juce::Justification::centredLeft);
        if (c > 0) { g.setColour (pal.silk.withAlpha (0.25f)); g.drawVerticalLine (c * cw + 2, 2.0f, (float) getHeight() - 2.0f); }
        for (int r = 0; r < rows; ++r)
        {
            g.setColour (pal.silk);
            g.drawText (juce::String (c * rows + r + 1), c * cw, 14 + r * rh, 14, rh, juce::Justification::centredRight);
            g.setColour (pal.silk.withAlpha (0.6f));
            g.drawText (">", c * cw + 82, 14 + r * rh, 10, rh, juce::Justification::centred);
        }
    }
}

//==============================================================================
// Macros
MacrosPage::MacrosPage (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    static const char* names[] { "BLOOM", "MOTION", "DARK", "TEXTURE" };
    for (int m = 0; m < 4; ++m)
    {
        macros.push_back (std::make_unique<Knob> (p, "macro" + juce::String (m + 1), names[m], "black", pal.silk, true, 58));
        jacks.push_back (std::make_unique<SourceJack> (p, 6 + m, "OUT", pal));
        addAndMakeVisible (*macros.back()); addAndMakeVisible (*jacks.back());
    }
    static const char* other[] { "MOD WHEEL", "VELOCITY", "ENV FOLLOW", "SIDECHAIN" };
    for (int i = 0; i < 4; ++i)
    {
        if (i == 3 && p.synth) continue;
        others.push_back (std::make_unique<SourceJack> (p, 10 + i, other[i], pal));
        addAndMakeVisible (*others.back());
    }
    startTimerHz (4);
}

void MacrosPage::resized()
{
    auto r = getLocalBounds();
    auto right = r.removeFromRight (200);
    const int w = r.getWidth() / 4;
    for (int m = 0; m < 4; ++m)
    {
        auto cell = r.withX (r.getX() + m * w).withWidth (w);
        macros[(size_t) m]->setBounds (cell.getX(), cell.getY() - 4, 88, 100);
        jacks[(size_t) m]->setBounds (cell.getX() + 88, cell.getY() + 2, 76, 28);
    }
    right.removeFromLeft (14); right.removeFromTop (14);
    for (size_t i = 0; i < others.size(); ++i)
        others[i]->setBounds (right.getX(), right.getY() + (int) i * 28, right.getWidth(), 26);
}

void MacrosPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    auto right = r.removeFromRight (200);
    g.setColour (pal.silk.withAlpha (0.3f)); g.drawVerticalLine (right.getX(), 4.0f, (float) getHeight() - 4.0f);
    g.setColour (pal.silkDim); g.setFont (DroneLookAndFeel::font (8.5f, true));
    g.drawText ("OTHER SOURCES", right.getX() + 14, 0, 160, 12, juce::Justification::centredLeft);
    const int w = r.getWidth() / 4;
    // list where each macro is routed (read from the matrix)
    for (int m = 0; m < 4; ++m)
    {
        juce::StringArray tg;
        for (int s = 0; s < kModSlots; ++s)
        {
            const juce::String n (s + 1);
            const int src = (int) proc.apvts.getRawParameterValue ("modSrc" + n)->load();
            const int dst = (int) proc.apvts.getRawParameterValue ("modDst" + n)->load();
            const float amt = proc.apvts.getRawParameterValue ("modAmt" + n)->load();
            if (src == 6 + m && dst > 0 && dst <= (int) proc.getModTargets().size())
                tg.add (juce::String (paramDefs()[(size_t) proc.getModTargets()[(size_t) dst - 1]].name) + (amt >= 0 ? " +" : " ") + juce::String ((int) std::lround (amt * 100)) + "%");
        }
        g.setColour (pal.silk.withAlpha (0.8f)); g.setFont (DroneLookAndFeel::font (8.5f, false));
        int y = 38;
        for (auto& t : tg) { g.drawFittedText (t, r.getX() + m * w + 90, y, w - 92, 11, juce::Justification::centredLeft, 1, 0.85f); y += 12; if (y > getHeight() - 10) break; }
        if (tg.isEmpty()) g.drawText ("not routed", r.getX() + m * w + 90, y, w - 92, 11, juce::Justification::centredLeft);
    }
}

//==============================================================================
// Key detector page
KeyPage::KeyPage (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    for (auto* b : { &detect, &reset, &send }) { b->getProperties().set ("style", "tab"); addAndMakeVisible (*b); }
    detect.setClickingTogglesState (true);
    detect.setToggleState (proc.keyDetector().isActive(), juce::dontSendNotification);
    detect.onClick = [this] { proc.setKeyDetect (detect.getToggleState()); };
    reset.onClick = [this] { const bool on = proc.keyDetector().isActive(); proc.keyDetector().reset(); proc.setKeyDetect (on); };
    send.onClick = [this]
    {
        if (proc.sendKeyToPitchmap()) sentFlash = 30;
        if (auto* c = findParentComponentOfClass<DroneEditor>())
            c->setInfo ("Key detector", proc.keyDetector().resultKey.load() >= 0 ? "Key, scale and A4 reference were sent to the PITCHMAP page."
                                                                                  : "Nothing detected yet: press DETECT and play the melody.");
    };
    detect.setTooltip ("Listen to what drONE plays out (detune, octaves and pitch included) and find its key, scale and tuning");
    send.setTooltip ("Set the Pitchmap key, scale and A4 reference to the detected values");
    startTimerHz (20);
}
KeyPage::~KeyPage() = default;

void KeyPage::timerCallback()
{
    const float target = proc.keyDetector().resultCents.load();
    shownCents += (target - shownCents) * 0.2f;
    if (sentFlash > 0) --sentFlash;
    if (detect.getToggleState() != proc.keyDetector().isActive()) detect.setToggleState (proc.keyDetector().isActive(), juce::dontSendNotification);
    repaint (screen);
}

void KeyPage::resized()
{
    auto r = getLocalBounds();
    auto right = r.removeFromRight (190);
    screen = r.withTrimmedRight (16).reduced (10, 9);
    right.removeFromTop (4);
    detect.setBounds (right.removeFromTop (30).reduced (6, 2)); right.removeFromTop (6);
    reset.setBounds (right.removeFromTop (30).reduced (6, 2)); right.removeFromTop (6);
    send.setBounds (right.removeFromTop (30).reduced (6, 2));
}

void KeyPage::paint (juce::Graphics& g)
{
    const auto b = screen.toFloat();
    mat::bezel (g, b, "KEY DETECTOR");
    mat::screenFace (g, b, inkSeries() ? juce::Colour (0xff2a2c2b) : juce::Colour (0xff3a3426), 8, 4);
    const juce::Colour amber (inkSeries() ? 0xfff1f0ec : 0xffffb347);   // Ink: white print
    auto& kd = proc.keyDetector();
    const int key = kd.resultKey.load();
    const bool on = kd.isActive();
    const auto in = b.reduced (12.0f, 8.0f);

    // status line
    g.setFont (DroneLookAndFeel::mono (10.0f));
    const bool blink = (juce::Time::getMillisecondCounter() / 400) % 2 == 0;
    g.setColour (amber.withAlpha (on ? (blink ? 1.0f : 0.45f) : 0.55f));
    const juce::String status = on ? (kd.level.load() < 1.0e-4f ? "LISTENING...  (NO SIGNAL)" : "LISTENING...")
                                   : (key >= 0 ? "HOLD  (LAST RESULT)" : "PRESS DETECT AND PLAY");
    g.drawText (status, juce::Rectangle<float> (in.getX(), in.getY(), 165, 12), juce::Justification::centredLeft);
    if (sentFlash > 0) { g.setColour (amber); g.drawText ("SENT TO PITCHMAP", juce::Rectangle<float> (in.getRight() - 160, in.getY(), 160, 12), juce::Justification::centredRight); }

    // big readout: key + scale
    const auto left = juce::Rectangle<float> (in.getX(), in.getY() + 16, in.getWidth() * 0.46f, in.getHeight() - 16);
    g.setColour (amber.withAlpha (key >= 0 ? 1.0f : 0.25f));
    g.setFont (DroneLookAndFeel::mono (40.0f));
    g.drawText (key >= 0 ? juce::String (keyNames()[(size_t) key]) : juce::String ("--"), left.withHeight (38), juce::Justification::centredLeft);
    g.setFont (DroneLookAndFeel::mono (15.0f));
    g.drawText (key >= 0 ? juce::String (nw::KeyDetector::scaleName (kd.resultScale.load())).toUpperCase() : juce::String ("SCALE --"),
                left.withTrimmedLeft (74).withHeight (38), juce::Justification::centredLeft);
    // tuning
    const float ref = kd.resultRef.load(), cents = shownCents;
    g.setFont (DroneLookAndFeel::mono (12.0f));
    g.drawText (juce::String ("A4 = ") + juce::String (ref, 1) + " HZ   " + (cents >= 0 ? "+" : "") + juce::String (kd.resultCents.load(), 1) + " CT",
                juce::Rectangle<float> (left.getX(), left.getY() + 38, left.getWidth() + 40, 14), juce::Justification::centredLeft);
    // cents meter -50 .. +50
    const auto meter = juce::Rectangle<float> (left.getX(), left.getY() + 55, left.getWidth() - 60, 8);
    g.setColour (amber.withAlpha (0.35f));
    for (int c = -50; c <= 50; c += 10)
    {
        const float x = meter.getX() + meter.getWidth() * (float) (c + 50) / 100.0f;
        g.drawVerticalLine ((int) x, meter.getY() + (c == 0 ? 0.0f : 4.0f), meter.getBottom());
    }
    const float mx = meter.getX() + meter.getWidth() * juce::jlimit (0.0f, 1.0f, (cents + 50.0f) / 100.0f);
    g.setColour (amber); g.fillRect (juce::Rectangle<float> (3.0f, meter.getHeight() + 4).withCentre ({ mx, meter.getCentreY() }));
    g.setFont (DroneLookAndFeel::mono (8.0f)); g.setColour (amber.withAlpha (0.6f));
    g.drawText ("-50", meter.translated (0, 9).withWidth (30), juce::Justification::centredLeft);
    g.drawText ("0 CT", meter.translated (0, 9), juce::Justification::centred);
    g.drawText ("+50", meter.translated (0, 9).withTrimmedLeft (meter.getWidth() - 30), juce::Justification::centredRight);

    // pitch-class histogram, scale tones highlighted
    const auto hist = juce::Rectangle<float> (in.getX() + in.getWidth() * 0.50f, in.getY() + 18, in.getWidth() * 0.50f, in.getHeight() - 22);
    const float bw = hist.getWidth() / 12.0f;
    const uint16_t mask = key >= 0 ? tuneMask (ProcessorBase::pitchmapScaleFor (kd.resultScale.load())) : 0;
    for (int i = 0; i < 12; ++i)
    {
        const float v = kd.chromaOut[(size_t) i].load();
        const int deg = key >= 0 ? ((i - key) % 12 + 12) % 12 : -1;
        const bool inScale = deg >= 0 && ((mask >> deg) & 1);
        const auto bar = juce::Rectangle<float> (hist.getX() + i * bw + 2, hist.getY(), bw - 4, hist.getHeight() - 14);
        g.setColour (amber.withAlpha (0.10f)); g.fillRect (bar);
        g.setColour (amber.withAlpha (inScale ? 0.95f : 0.4f));
        g.fillRect (bar.withTop (bar.getBottom() - bar.getHeight() * v));
        g.setColour (amber.withAlpha (i == key ? 1.0f : 0.7f));
        g.setFont (DroneLookAndFeel::mono (i == key ? 10.0f : 9.0f));
        g.drawText (keyNames()[(size_t) i], juce::Rectangle<float> (bar.getX() - 2, bar.getBottom() + 1, bar.getWidth() + 4, 12), juce::Justification::centred);
    }
    // confidence
    g.setColour (amber.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::mono (8.0f));
    g.drawText ("CONFIDENCE", juce::Rectangle<float> (in.getX() + 170, in.getY() + 1, 60, 10), juce::Justification::centredLeft);
    const auto cb = juce::Rectangle<float> (in.getX() + 232, in.getY() + 3, 50, 6);
    g.drawRect (cb, 1.0f); g.fillRect (cb.withWidth (cb.getWidth() * kd.confidence.load()));
    mat::glass (g, b);
}

//==============================================================================
// Sample display
SampleDisplay::SampleDisplay (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    startTimerHz (10);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> SampleDisplay::loadKey() const  { return { (float) getWidth() - 96.0f, 2.0f, 44.0f, 13.0f }; }
juce::Rectangle<float> SampleDisplay::clearKey() const { return { (float) getWidth() - 48.0f, 2.0f, 44.0f, 13.0f }; }

void SampleDisplay::chooseFile (ProcessorBase& p, juce::Component* parent)
{
    static std::unique_ptr<juce::FileChooser> fc;
    fc = std::make_unique<juce::FileChooser> ("Load audio file", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    juce::Component::SafePointer<juce::Component> safe (parent);
    fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [&p, safe] (const juce::FileChooser& c)
    {
        const auto f = c.getResult();
        if (f.existsAsFile() && p.loadAudioFile (f) && safe) safe->repaint();
    });
}

void SampleDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (clearKey().contains (e.position)) proc.clearSample();
    else chooseFile (proc, this);
    repaint();
}

void SampleDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    mat::screenFace (g, b, inkSeries() ? juce::Colour (0xff2a2c2b) : juce::Colour (0xff3a3426), 8, 4);
    const juce::Colour amber (inkSeries() ? 0xfff1f0ec : 0xffffb347);   // Ink: white print
    const auto& ov = proc.getSampleOverview();
    const auto plot = b.reduced (6.0f, 0.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f);
    if (! ov.empty())
    {
        juce::Path p;
        for (size_t i = 0; i < ov.size(); ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (ov.size() - 1), a = ov[i] * plot.getHeight() * 0.48f;
            g.setColour (amber.withAlpha (0.55f));
            g.drawVerticalLine ((int) x, plot.getCentreY() - a, plot.getCentreY() + a);
        }
        const float st = proc.synth ? proc.apvts.getRawParameterValue ("smpStart")->load() : proc.getHead();
        const float sx = plot.getX() + plot.getWidth() * st;
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.drawVerticalLine ((int) sx, plot.getY(), plot.getBottom());
        g.setFont (DroneLookAndFeel::mono (9.0f)); g.setColour (amber);
        g.drawText (proc.getSampleName().toUpperCase(), juce::Rectangle<float> (6, b.getBottom() - 13, b.getWidth() - 12, 11), juce::Justification::centredLeft);
        g.drawText (proc.synth ? "START" : "HEAD", juce::Rectangle<float> (sx + 3, plot.getY(), 40, 10), juce::Justification::centredLeft);
    }
    else
    {
        g.setFont (DroneLookAndFeel::mono (10.0f)); g.setColour (amber.withAlpha (0.8f));
        g.drawText ("DROP AN AUDIO FILE ON THE PLUGIN", plot, juce::Justification::centred);
        g.drawText ("OR PRESS LOAD", plot.translated (0, 14), juce::Justification::centred);
    }
    g.setFont (DroneLookAndFeel::mono (9.5f)); g.setColour (amber);
    g.drawText (proc.synth ? "SAMPLE OSC" : "CAPTURE FILE", juce::Rectangle<float> (6, 3, 120, 12), juce::Justification::centredLeft);
    for (auto [k, t] : { std::pair<juce::Rectangle<float>, const char*> { loadKey(), "LOAD" }, { clearKey(), "CLEAR" } })
    {
        g.setColour (amber.withAlpha (0.18f)); g.fillRect (k);
        g.setColour (amber); g.drawRect (k, 1.0f);
        g.drawText (t, k, juce::Justification::centred);
    }
    mat::glass (g, b);
}

//==============================================================================
// VU meter
// A real VU scale is linear in voltage, so the dB marks bunch up on the right.
static float vuPos (float vuDb)
{
    const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
    return (std::pow (10.0f, vuDb / 20.0f) - lo) / (hi - lo);
}

VuMeter::VuMeter (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl) { buf.resize (1024); startTimerHz (30); }

void VuMeter::timerCallback()
{
    proc.readScope (buf.data(), (int) buf.size());
    double ss = 0; for (float v : buf) ss += v * v;
    const float db = 10.0f * std::log10 ((float) (ss / buf.size()) + 1e-10f);
    const float vu = db + 12.0f;                                   // 0 VU = -12 dBFS RMS: presets sit a few dB below 0 VU
    const float target = juce::jlimit (0.0f, 1.04f, vuPos (vu));
    // needle ballistics (mass + damping): ~300 ms
    vel += (target - needle) * 0.18f; vel *= 0.62f; needle += vel;
    repaint();
}

void VuMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // backlit cream dial
    g.setGradientFill (juce::ColourGradient (pal.night ? juce::Colour (0xffd9c48f) : juce::Colour (0xfff1e6c6), b.getCentreX(), b.getBottom(),
                                             pal.night ? juce::Colour (0xff8a7448) : juce::Colour (0xffcbbd98), b.getCentreX(), b.getY(), true));
    g.fillRect (b);
    const juce::Point<float> pivot (b.getCentreX(), b.getBottom() + b.getHeight() * 0.18f);
    const float R = b.getHeight() * 0.98f;
    auto angOf = [] (float v) { return -0.78f + 1.56f * v; };
    g.setFont (DroneLookAndFeel::font (8.5f, true));
    const float marks[] { -20, -10, -7, -5, -3, -1, 0, 1, 2, 3 };
    for (float m : marks)
    {
        const float v = vuPos (m), a = angOf (v);
        const bool red = m > 0;
        g.setColour (red ? juce::Colour (0xffb3261e) : juce::Colour (0xff1e1c18));
        g.drawLine (pivot.x + std::sin (a) * R * 0.86f, pivot.y - std::cos (a) * R * 0.86f, pivot.x + std::sin (a) * R * 0.95f, pivot.y - std::cos (a) * R * 0.95f, 1.2f);
        g.drawText (juce::String ((int) m), juce::Rectangle<float> (22, 10).withCentre ({ pivot.x + std::sin (a) * R * 0.78f, pivot.y - std::cos (a) * R * 0.78f }), juce::Justification::centred);
    }
    juce::Path red; red.addCentredArc (pivot.x, pivot.y, R * 0.92f, R * 0.92f, 0, angOf (vuPos (0.0f)), angOf (1.0f), true);
    g.setColour (juce::Colour (0xffb3261e)); g.strokePath (red, juce::PathStrokeType (3.0f));
    g.setColour (juce::Colour (0xff1e1c18)); g.setFont (DroneLookAndFeel::font (11.0f, true));
    g.drawText ("VU", juce::Rectangle<float> (b.getCentreX() - 20, b.getBottom() - 26, 40, 14), juce::Justification::centred);
    // needle with shadow on the dial
    const float a = angOf (juce::jlimit (0.0f, 1.05f, needle));
    const juce::Point<float> tip (pivot.x + std::sin (a) * R * 0.97f, pivot.y - std::cos (a) * R * 0.97f);
    g.setColour (juce::Colours::black.withAlpha (0.2f)); g.drawLine ({ pivot.translated (3, 2), tip.translated (3, 2) }, 1.6f);
    g.setColour (juce::Colour (0xff141210)); g.drawLine ({ pivot, tip }, 1.4f);
    // glass + cabinet shadow
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), b.getX(), b.getY(), juce::Colours::black.withAlpha (0.0f), b.getX(), b.getY() + 18, false));
    g.fillRect (b);
    mat::glass (g, b);
}

//==============================================================================
// Preset browser
PresetBrowser::PresetBrowser (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    search.setTextToShowWhenEmpty ("search name, category or tag", juce::Colour (0x88ffb347));
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff120d06));
    search.setColour (juce::TextEditor::textColourId, juce::Colour (0xffffc46b));
    search.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff5a4020));
    search.setFont (DroneLookAndFeel::mono (13.0f));
    if (pal.series != 0)
    {
        const auto fg = seriesFg();
        search.setTextToShowWhenEmpty ("search name, category or tag", fg.withAlpha (0.45f));
        search.setColour (juce::TextEditor::backgroundColourId, fg.withAlpha (0.06f));
        search.setColour (juce::TextEditor::textColourId, fg);
        search.setColour (juce::TextEditor::outlineColourId, fg.withAlpha (0.35f));
        search.setFont (DroneLookAndFeel::font (13.0f, false));
        if (pal.series == 1 && ! pal.night) getProperties().set ("bed", false);   // paper sheet: dark ink on it
        else getProperties().set ("bed", true);
    }
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);
    list.setRowHeight (pal.series == 1 ? 24 : 20);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0x00000000));
    addAndMakeVisible (list);
    for (auto* b : { &randomBtn, &importBtn, &closeBtn }) { b->getProperties().set ("style", "small"); addAndMakeVisible (*b); }
    importBtn.setTooltip ("Import .drone preset files or a .zip preset pack (or drop them onto the plug-in)");
    importBtn.onClick = [this]
    {
        juce::Component::SafePointer<PresetBrowser> me (this);
        fileops::importPresets (proc, *this, [me] (const juce::String& t, const juce::String& m)
        {
            if (me == nullptr) return;
            me->refresh();
            if (auto* ed = me->findParentComponentOfClass<DroneEditor>()) ed->setInfo (t, m);
        });
    };
    randomBtn.onClick = [this]
    {
        if (rows.empty()) return;
        const int r = juce::Random::getSystemRandom().nextInt ((int) rows.size());
        proc.presets.load (rows[(size_t) r]); list.selectRow (r); list.repaint();
    };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    loadFavs();
}

juce::File PresetBrowser::favFile() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("drONE").getChildFile ("favorites.txt");
}
juce::StringArray PresetBrowser::readFavourites()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("drONE").getChildFile ("favorites.txt");
    auto a = juce::StringArray::fromLines (f.loadFileAsString()); a.removeEmptyStrings(); return a;
}
void PresetBrowser::loadFavs() { favs = juce::StringArray::fromLines (favFile().loadFileAsString()); favs.removeEmptyStrings(); }
void PresetBrowser::saveFavs() { favFile().getParentDirectory().createDirectory(); favFile().replaceWithText (favs.joinIntoString ("\n")); }
juce::String PresetBrowser::favKey (int e) const { return juce::String (proc.synth ? "Synth|" : "FX|") + proc.presets.getEntries()[e].name; }

juce::StringArray PresetBrowser::tagsFor (int e) const
{
    const auto& en = proc.presets.getEntries()[e];
    if (en.factoryIndex < 0) return { "User" };
    const auto& pd = proc.presets.factory()[(size_t) en.factoryIndex];
    auto get = [&pd] (const char* id) { float v = findDef (id) ? findDef (id)->def : 0.0f; for (auto& kv : pd.values) if (std::strcmp (kv.first, id) == 0) v = kv.second; return v; };
    juce::StringArray t;
    if (get ("lpf") < 6000 || (proc.synth && get ("cutoff") < 900) || get ("damp") < 2600) t.add ("Dark");
    if ((proc.synth && get ("cutoff") > 3500) || get ("tilt") > 1.0f || get ("formant") > 3) t.add ("Bright");
    if (get ("motion") >= 0.5f || get ("drift") >= 0.5f || (proc.synth && get ("lfoDepth") >= 0.3f)) t.add ("Moving");
    if (get ("decay") >= 25) t.add ("Long");
    if (get ("gSize") <= 150) t.add ("Grainy");
    if (get ("gSize") >= 500) t.add ("Smooth");
    if (get ("shimmer") >= 0.4f) t.add ("Shimmer");
    if (get ("tuneAmt") > 0 || get ("harmony") >= 0.7f) t.add ("Tuned");
    if (get ("vowelAmt") > 0 || std::abs (get ("formant")) >= 4) t.add ("Vocal");
    if (get ("noise") >= 0.3f || get ("tapeHiss") > 0 || get ("tapeSat") > 0) t.add ("Lo-Fi");
    return t;
}

void PresetBrowser::refresh()
{
    proc.presets.rescan();
    filters.clearQuick(); filters.add ("All"); filters.add ("Favorites");
    for (auto& e : proc.presets.getEntries()) if (! filters.contains (e.category)) filters.add (e.category);
    tagFilters = { "Dark", "Bright", "Moving", "Long", "Grainy", "Smooth", "Shimmer", "Tuned", "Vocal", "Lo-Fi" };
    rows.clear();
    const auto q = search.getText().trim().toLowerCase();
    const auto& es = proc.presets.getEntries();
    for (int i = 0; i < es.size(); ++i)
    {
        const auto tags = tagsFor (i);
        if (filter == "Favorites" && ! favs.contains (favKey (i))) continue;
        if (filter != "All" && filter != "Favorites" && es[i].category != filter) continue;
        if (tagFilter.isNotEmpty() && ! tags.contains (tagFilter)) continue;
        if (q.isNotEmpty() && ! (es[i].name.toLowerCase().contains (q) || es[i].category.toLowerCase().contains (q) || tags.joinIntoString (" ").toLowerCase().contains (q))) continue;
        rows.push_back (i);
    }
    list.updateContent();
    for (size_t r = 0; r < rows.size(); ++r) if (rows[r] == proc.presets.getCurrentIndex()) list.selectRow ((int) r, false, true);
    resized();
    repaint();
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (26, 22);
    auto left = r.removeFromLeft (170);
    filterRects.clear();
    int y = left.getY() + 22;
    for (int i = 0; i < filters.size(); ++i) { filterRects.push_back ({ left.getX(), y, left.getWidth() - 10, 20 }); y += 22; }
    r.removeFromLeft (16);
    auto top = r.removeFromTop (28);
    search.setBounds (top.removeFromLeft (top.getWidth() - 290));
    randomBtn.setBounds (top.removeFromLeft (100).reduced (6, 2));
    importBtn.setBounds (top.removeFromLeft (100).reduced (6, 2));
    closeBtn.setBounds (top.reduced (6, 2));
    r.removeFromTop (8);
    auto tagRow = r.removeFromTop (22);
    tagRects.clear();
    int x = tagRow.getX();
    for (auto& t : tagFilters)
    {
        const int w = (int) juce::GlyphArrangement::getStringWidth (DroneLookAndFeel::mono (11.0f), t) + 16;
        tagRects.push_back ({ x, tagRow.getY(), w, 20 }); x += w + 6;
    }
    r.removeFromTop (8);
    r.removeFromBottom (22);   // footer line
    list.setBounds (r);
}

juce::Colour PresetBrowser::seriesFg() const
{
    return pal.series == 1 && ! pal.night ? pal.paperInk : pal.bedInk;
}

void PresetBrowser::paintSeries (juce::Graphics& g)
{
    // Ink: a sheet of paper laid over the panel; Mythic: a pane of frosted glass
    const auto b = getLocalBounds().toFloat().reduced (6.0f);
    const auto fg = seriesFg();
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (b.translated (2, 4), 8.0f);
    g.setColour (pal.series == 1 ? (pal.night ? juce::Colour (0xfa191b1a) : juce::Colour (0xfaf3f2ee)) : juce::Colour (0xee1d2622));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (fg.withAlpha (0.3f)); g.drawRoundedRectangle (b, 8.0f, 1.0f);
    g.setFont (DroneLookAndFeel::font (10.0f, true));
    g.setColour (fg.withAlpha (0.6f));
    g.drawText ("CATEGORY", filterRects.empty() ? juce::Rectangle<int>() : filterRects[0].translated (0, -22), juce::Justification::centredLeft);
    for (int i = 0; i < (int) filterRects.size(); ++i)
    {
        const bool sel = filters[i] == filter;
        const auto fr = filterRects[(size_t) i].toFloat();
        if (sel) { g.setColour (fg.withAlpha (0.10f)); g.fillRoundedRectangle (fr, 3.0f); }
        if (pal.series == 1 && i > 1)
        {   // a dot in the category's ink
            g.setColour (categoryInk (filters[i], pal.night)); g.fillEllipse (fr.getX() + 4.0f, fr.getCentreY() - 3.5f, 7.0f, 7.0f);
        }
        g.setColour (sel ? fg : fg.withAlpha (0.72f)); g.setFont (DroneLookAndFeel::font (11.0f, sel));
        g.drawText (filters[i], fr.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
    }
    g.setFont (DroneLookAndFeel::font (9.5f, true));
    for (int i = 0; i < (int) tagRects.size(); ++i)
    {
        const bool sel = tagFilters[i] == tagFilter;
        const auto tr = tagRects[(size_t) i].toFloat();
        g.setColour (fg.withAlpha (sel ? 0.9f : 0.0f)); g.fillRoundedRectangle (tr, 3.0f);
        g.setColour (fg.withAlpha (sel ? 1.0f : 0.45f)); g.drawRoundedRectangle (tr, 3.0f, 1.0f);
        g.setColour (sel ? (fg.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff141614) : juce::Colour (0xfff4f3ef)) : fg);
        g.drawText (tagFilters[i].toUpperCase(), tr, juce::Justification::centred);
    }
    g.setColour (fg.withAlpha (0.5f)); g.setFont (DroneLookAndFeel::font (9.5f, false));
    g.drawText (juce::String ((int) rows.size()) + " presets   click = load, double-click = load + close, star = favourite, drop .drone / .zip files to import",
                juce::Rectangle<int> (list.getX(), (int) b.getBottom() - 20, list.getWidth(), 14), juce::Justification::centredLeft);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    if (pal.series != 0) { paintSeries (g); return; }
    // the library is shown on a large amber display set into the panel
    const auto b = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xf0101010));
    const auto scr = b.reduced (12.0f);
    mat::bezel (g, scr, "PRESET LIBRARY");
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1408), scr.getCentreX(), scr.getCentreY(), juce::Colour (0xff070503), scr.getRight(), scr.getBottom(), true));
    g.fillRect (scr);
    const juce::Colour amber (inkSeries() ? 0xfff1f0ec : 0xffffb347);   // Ink: white print
    g.setFont (DroneLookAndFeel::mono (12.0f));
    g.setColour (amber.withAlpha (0.7f));
    g.drawText ("CATEGORY", filterRects.empty() ? juce::Rectangle<int>() : filterRects[0].translated (0, -22), juce::Justification::centredLeft);
    for (int i = 0; i < (int) filterRects.size(); ++i)
    {
        const bool sel = filters[i] == filter;
        if (sel) { g.setColour (amber.withAlpha (0.2f)); g.fillRect (filterRects[(size_t) i]); }
        g.setColour (sel ? amber : amber.withAlpha (0.75f));
        g.drawText ((sel ? "> " : "  ") + filters[i].toUpperCase(), filterRects[(size_t) i], juce::Justification::centredLeft);
    }
    g.setFont (DroneLookAndFeel::mono (11.0f));
    for (int i = 0; i < (int) tagRects.size(); ++i)
    {
        const bool sel = tagFilters[i] == tagFilter;
        g.setColour (amber.withAlpha (sel ? 0.35f : 0.08f)); g.fillRect (tagRects[(size_t) i]);
        g.setColour (amber.withAlpha (sel ? 1.0f : 0.6f)); g.drawRect (tagRects[(size_t) i], 1);
        g.drawText (tagFilters[i].toUpperCase(), tagRects[(size_t) i], juce::Justification::centred);
    }
    g.setColour (amber.withAlpha (0.5f));
    g.drawText (juce::String ((int) rows.size()) + " PRESETS   click = load, double-click = load + close, star = favourite, drop .drone / .zip files to import",
                juce::Rectangle<int> (list.getX(), (int) scr.getBottom() - 18, list.getWidth(), 14), juce::Justification::centredLeft);
    mat::glass (g, scr);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size())) return;
    const int e = rows[(size_t) row];
    const auto& en = proc.presets.getEntries()[e];
    if (pal.series != 0)
    {
        const auto fg = seriesFg();
        if (selected) { g.setColour (fg.withAlpha (0.10f)); g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 3.0f); }
        const bool fav = favs.contains (favKey (e));
        g.setColour (fav ? pal.led : fg.withAlpha (0.3f)); g.setFont (DroneLookAndFeel::font (13.0f, true));
        g.drawText (fav ? "*" : ".", 4, 0, 18, h, juce::Justification::centred);
        int x = 28;
        if (pal.series == 1)
        {   // the preset's own print, small
            auto& th = thumbs[en.name + "|" + en.category];
            if (th.isNull())
            {
                PrintDNA d;
                if (en.factoryIndex >= 0 && en.factoryIndex < (int) proc.presets.factory().size())
                    d = presetDNA (proc.apvts, proc.synth, proc.presets.factory()[(size_t) en.factoryIndex].values);
                th = renderInkPrint (d, printSeed (en.name), 60, 36, categoryInk (en.category, pal.night));
            }
            g.setOpacity (1.0f); g.drawImage (th, juce::Rectangle<float> ((float) x, 1.0f, 30.0f, (float) h - 2.0f), juce::RectanglePlacement::centred);
            x += 38;
        }
        g.setColour (fg); g.setFont (DroneLookAndFeel::font (12.5f, selected));
        g.drawText (en.name, x, 0, 260 - (x - 28), h, juce::Justification::centredLeft);
        g.setColour (pal.series == 1 ? categoryInk (en.category, pal.night) : fg.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (10.5f, false));
        g.drawText (en.category, 290, 0, 110, h, juce::Justification::centredLeft);
        g.setColour (fg.withAlpha (0.55f));
        g.drawText (tagsFor (e).joinIntoString ("  ").toLowerCase(), 400, 0, w - 404, h, juce::Justification::centredLeft);
        return;
    }
    const juce::Colour amber (inkSeries() ? 0xfff1f0ec : 0xffffb347);   // Ink: white print
    if (selected) { g.setColour (amber.withAlpha (0.18f)); g.fillRect (0, 0, w, h); }
    const bool fav = favs.contains (favKey (e));
    g.setFont (DroneLookAndFeel::mono (13.0f));
    g.setColour (fav ? amber : amber.withAlpha (0.35f));
    g.drawText (fav ? "*" : ".", 4, 0, 18, h, juce::Justification::centred);
    g.setColour (selected ? juce::Colour (0xffffe0b0) : amber);
    g.drawText (en.name.toUpperCase(), 28, 0, 260, h, juce::Justification::centredLeft);
    g.setColour (amber.withAlpha (0.6f));
    g.drawText (en.category.toUpperCase(), 290, 0, 110, h, juce::Justification::centredLeft);
    g.drawText (tagsFor (e).joinIntoString (" ").toUpperCase(), 400, 0, w - 404, h, juce::Justification::centredLeft);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& ev)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size())) return;
    const int e = rows[(size_t) row];
    if (ev.x < 24)
    {
        const auto k = favKey (e);
        if (favs.contains (k)) favs.removeString (k); else favs.add (k);
        saveFavs(); list.repaintRow (row);
        return;
    }
    proc.presets.load (e);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (juce::isPositiveAndBelow (row, (int) rows.size())) { proc.presets.load (rows[(size_t) row]); if (onClose) onClose(); }
}

void PresetBrowser::mouseUp (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) filterRects.size(); ++i) if (filterRects[(size_t) i].contains (e.getPosition())) { filter = filters[i]; refresh(); return; }
    for (int i = 0; i < (int) tagRects.size(); ++i)
        if (tagRects[(size_t) i].contains (e.getPosition())) { tagFilter = tagFilter == tagFilters[i] ? juce::String() : tagFilters[i]; refresh(); return; }
}

//==============================================================================
// Info bar
InfoBar::InfoBar (ProcessorBase& p, const Palette& pl) : proc (p), pal (pl)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("quality"))) quality.addItemList (c->choices, 1);
    qAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "quality", quality);
    quality.setTooltip ("Eco saves CPU, Ultra uses 4x oversampling on the tape stage");
    addAndMakeVisible (quality);
    skin.setButtonText (juce::String ("SKIN: ") + juce::String (skins()[(size_t) pal.skin].name).toUpperCase());
    skin.getProperties().set ("style", "small");
    skin.setTooltip ("Choose the colour scheme of the panel");
    if (pal.series == 2) getProperties().set ("bed", true);   // Mythic: the info line lies on the glass (Ink: on the white field)
    if (pal.series == 1)
    {   // Ink: one key flips between day (white paper) and night (black paper)
        skin.setButtonText (pal.night ? "DAY" : "NIGHT");
        skin.setTooltip (pal.night ? "Day: black ink on white paper" : "Night: light ink on black paper");
    }
    skin.setVisible (pal.series != 2);
    skin.onClick = [this]
    {
        if (this->pal.series == 1) { if (onSkinChosen) onSkinChosen (this->pal.night ? 0 : 1); return; }
        juce::PopupMenu m;
        m.addSectionHeader ("Skin");
        for (int i = 0; i < (int) skins().size(); ++i) m.addItem (i + 1, skins()[(size_t) i].name, true, i == this->pal.skin);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&skin).withParentComponent (getParentComponent()), [this] (int r)
        {
            if (r > 0 && onSkinChosen) onSkinChosen (r - 1);
        });
    };
    addChildComponent (skin);
    skin.setVisible (pal.series != 2);
    info = "Hover a control to see what it does. Drag audio onto the plugin to load a sample.";
    startTimerHz (4);
}

void InfoBar::resized()
{
    auto r = getLocalBounds().reduced (6, 2);
    skin.setBounds (r.removeFromRight (108));
    r.removeFromRight (6);
    quality.setBounds (r.removeFromRight (74));
    r.removeFromRight (6);
    cpuArea = r.removeFromRight (proc.synth ? 246 : 126);
}

void InfoBar::paint (juce::Graphics& g)
{
    const juce::Colour ink = pal.series == 1 ? pal.paperInk : (pal.series != 0 ? pal.bedInk : pal.barInk);
    const juce::Colour inkDim = pal.series != 0 ? ink.withAlpha (0.65f) : pal.barInkDim;
    if (pal.series == 0)
    {
        g.setColour (pal.bar); g.fillAll();
        g.setColour (juce::Colour (0xff000000)); g.drawHorizontalLine (0, 0, (float) getWidth());
    }
    else if (pal.series == 1)
    {   // Ink: a thin paper band over the glitched grass
        g.setColour ((pal.night ? juce::Colour (0xff161817) : juce::Colour (0xfff7f6f2)).withAlpha (0.88f)); g.fillAll();
        g.setColour (pal.paperInk.withAlpha (0.18f)); g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    }
    g.setFont (DroneLookAndFeel::font (9.5f, true)); g.setColour (ink);
    const int tw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), infoTitle.toUpperCase()) + 10;
    g.drawText (infoTitle.toUpperCase(), 10, 0, tw, getHeight(), juce::Justification::centredLeft);
    g.setFont (DroneLookAndFeel::font (10.0f, false)); g.setColour (inkDim);
    g.drawText (info, 10 + tw, 0, cpuArea.getX() - 20 - tw, getHeight(), juce::Justification::centredLeft);
    auto c = cpuArea;
    if (proc.synth)
    {
        g.setFont (DroneLookAndFeel::font (8.5f, true)); g.setColour (inkDim);
        g.drawText ("VOICES", c.removeFromLeft (44), juce::Justification::centredRight);
        c.removeFromLeft (6);
        const int v = proc.getActiveVoices();
        for (int i = 0; i < 8; ++i) DroneLookAndFeel::drawLed (g, { (float) c.getX() + 4.0f + (float) i * 10.0f, (float) c.getCentreY() }, 4.5f, i < v, pal);
        c.removeFromLeft (86);
    }
    {   // output limiter lamp (fixed -1 dBFS ceiling); lit while it is reducing the level
        g.setFont (DroneLookAndFeel::font (8.5f, true)); g.setColour (inkDim);
        auto lc = c.removeFromLeft (56);
        g.drawText ("LIMIT", lc.removeFromLeft (34), juce::Justification::centredRight);
        DroneLookAndFeel::drawLed (g, { (float) lc.getX() + 9.0f, (float) lc.getCentreY() }, 4.5f, limiting, pal);
    }
    g.setFont (DroneLookAndFeel::font (8.5f, true)); g.setColour (inkDim);
    g.drawText ("CPU " + juce::String (juce::roundToInt (proc.getCpuLoad())) + "%", c, juce::Justification::centredRight);
}
} // namespace drone
