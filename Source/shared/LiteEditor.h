#pragma once
// drONE Lite / drONE FX Lite: one big knob. Turning it moves the whole engine from the raw sound
// to a drone atmosphere; the logo above it dissolves into dust along with it.
#include "IconButton.h"
#include "ProcessorBase.h"
#include "DroneLookAndFeel.h"
#include "DustLogo.h"
#include "SeriesArt.h"

namespace drone
{
class LiteEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit LiteEditor (ProcessorBase&);
    ~LiteEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int W = 520, H = 400;

private:
    struct Content : juce::Component
    {
        explicit Content (LiteEditor& e) : ed (e) { setOpaque (true); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (ed.nameBox.contains (e.getPosition())) ed.showMenu(); }
        LiteEditor& ed;
    };
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { content.repaint(); }
    void step (int d);
    void showMenu();
    juce::TextButton prevB { "<" }, nextB { ">" }, skinB;
    IconButton stopB { IconButton::Kind::Stop, "Stop", "Stop all sound now: cuts the long drone tail" };
    float level = 0.0f;            // smoothed output level: the dust logo breathes with the sound
    double logoTime = 0.0, lastTick = 0.0;
    juce::Rectangle<int> nameBox;
    void renderBackground (juce::Graphics&, float scale);
    void paintSeries (juce::Graphics&);
    void applySkin();
    std::unique_ptr<CentreArt> art;   // Ink / Mythic: the print / sigil in place of the dust logo

    ProcessorBase& proc;
    std::unique_ptr<DroneLookAndFeel> lnf;
    int skin;
    Content content { *this };
    juce::Slider knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    std::unique_ptr<DustLogo> logo;
    juce::Image bg;
    double t0 = juce::Time::getMillisecondCounterHiRes();
    juce::TooltipWindow tips { this, 500 };
};
} // namespace drone
