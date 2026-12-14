#pragma once
#include "ProcessorBase.h"
#include "DroneLookAndFeel.h"

namespace drone
{
/** Base for small instrument displays that redraw when their parameters change. */
class ParamDisplay : public juce::Component, private juce::Timer
{
public:
    ParamDisplay (ProcessorBase& p, juce::StringArray ids, int hz) : proc (p), watch (std::move (ids)) { startTimerHz (hz); }
protected:
    float val (const juce::String& id) const;
    void set (const juce::String& id, float plain);
    void begin (const juce::String& id);
    void end (const juce::String& id);
    virtual bool alwaysRepaint() const { return false; }
    ProcessorBase& proc;
private:
    void timerCallback() override;
    juce::StringArray watch;
    std::vector<float> last;
};

/** Graphical ADSR editor (green vector display). Drag the points: attack peak, decay/sustain, release end;
    drag the small ring on the attack segment up/down to bend the curve. */
class EnvelopeDisplay : public ParamDisplay
{
public:
    EnvelopeDisplay (ProcessorBase&, const juce::String& title, juce::String a, juce::String d, juce::String s, juce::String r, juce::String curve);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    struct Geo { juce::Rectangle<float> plot; float x0, xA, xD, xS, xR, yTop, yBot, ySus; juce::Point<float> curveHandle; };
    Geo geo() const;
    int pointAt (juce::Point<float> p) const;
    float timeToW (float t, float tmax, float maxW) const { return maxW * std::sqrt (juce::jlimit (0.0f, 1.0f, t / tmax)); }
    float wToTime (float w, float tmax, float maxW) const { const float r = juce::jlimit (0.0f, 1.0f, w / maxW); return tmax * r * r; }

    juce::String title, idA, idD, idS, idR, idC;
    int hover = -1, drag = -1;
    float dragCurve0 = 0; juce::Point<float> dragStart;
};

/** Spectrum analyser: output level per bin, spectral-gate gain and threshold line. */
class SpectrumDisplay : public ParamDisplay
{
public:
    explicit SpectrumDisplay (ProcessorBase&);
    void paint (juce::Graphics&) override;
private:
    bool alwaysRepaint() const override { return true; }
    std::vector<float> lv, gate;
    std::array<float, 160> smooth {};
};

/** Pitchmap note lamps laid out like a keyboard: lit = note is in the scale, red = key. Click a lamp to set the key. */
class NoteLamps : public ParamDisplay
{
public:
    explicit NoteLamps (ProcessorBase&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> lamp (int note) const;
};

/** Formant display: vowel filter curve, shifted by the formant control. */
class FormantDisplay : public ParamDisplay
{
public:
    explicit FormantDisplay (ProcessorBase&);
    void paint (juce::Graphics&) override;
};
} // namespace drone
