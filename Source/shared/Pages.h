#pragma once
#include "ProcessorBase.h"
#include "DroneLookAndFeel.h"

namespace drone
{
class Knob;

/** A patch jack you can drag onto any knob to route a modulation source to it. Its LED shows the live value. */
class SourceJack : public juce::Component, private juce::Timer
{
public:
    SourceJack (ProcessorBase& p, int source, const juce::String& label, const Palette& pal);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    ProcessorBase& proc; int source; juce::String label; const Palette& pal;
    bool dragging = false;
};

/** One LFO: jack, shape, rate, sync, division. */
class LfoStrip : public juce::Component
{
public:
    LfoStrip (ProcessorBase& p, int index, const Palette& pal);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    ProcessorBase& proc; int idx; const Palette& pal;
    std::unique_ptr<SourceJack> jack;
    std::unique_ptr<Knob> rate;
    juce::ComboBox shape, div;
    juce::TextButton sync { "SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> shapeAtt, divAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt;
};

class LfoPage : public juce::Component
{
public:
    LfoPage (ProcessorBase& p, const Palette& pal);
    void resized() override;
private:
    std::vector<std::unique_ptr<LfoStrip>> strips;
    std::unique_ptr<SourceJack> rndJack;
    std::unique_ptr<Knob> rndRate, rndSmooth;
};

/** 16-slot modulation matrix. */
class MatrixPage : public juce::Component
{
public:
    MatrixPage (ProcessorBase& p, const Palette& pal);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    struct Slot
    {
        juce::ComboBox src, dst;
        std::unique_ptr<Knob> amt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> srcAtt, dstAtt;
    };
    std::vector<std::unique_ptr<Slot>> slots;
    const Palette& pal;
};

/** Four macros (each a modulation source with factory routing) + the other sources. */
class MacrosPage : public juce::Component, private juce::Timer
{
public:
    MacrosPage (ProcessorBase& p, const Palette& pal);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ProcessorBase& proc; const Palette& pal;
    std::vector<std::unique_ptr<Knob>> macros;
    std::vector<std::unique_ptr<SourceJack>> jacks, others;
};

/** Key detector page (like Auto-Key): a VFD-style readout of key, scale, A4 reference and cents,
    the pitch-class histogram, and the DETECT / RESET / SEND TO PITCHMAP keys. */
class KeyPage : public juce::Component, private juce::Timer
{
public:
    KeyPage (ProcessorBase& p, const Palette& pal);
    ~KeyPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    ProcessorBase& proc; const Palette& pal;
    juce::TextButton detect { "DETECT" }, reset { "RESET" }, send { "SEND TO PITCHMAP" };
    juce::Rectangle<int> screen;
    float shownCents = 0.0f;
    int sentFlash = 0;
};

/** Waveform of the imported sample (instrument) or capture file (FX), with LOAD / CLEAR soft keys. */
class SampleDisplay : public juce::Component, private juce::Timer
{
public:
    SampleDisplay (ProcessorBase& p, const Palette& pal);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static void chooseFile (ProcessorBase& p, juce::Component* parent);
private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> loadKey() const, clearKey() const;
    ProcessorBase& proc; const Palette& pal;
};

/** Analog VU meter (output level), needle with ballistics. */
class VuMeter : public juce::Component, private juce::Timer
{
public:
    VuMeter (ProcessorBase& p, const Palette& pal);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    ProcessorBase& proc; const Palette& pal;
    float needle = 0.0f, vel = 0.0f;
    std::vector<float> buf;
};

/** Preset library: search, categories, tags, favourites, random. */
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    PresetBrowser (ProcessorBase& p, const Palette& pal);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();
    std::function<void()> onClose;

private:
    void paintSeries (juce::Graphics&);
    juce::Colour seriesFg() const;
    std::map<juce::String, juce::Image> thumbs;   // Ink: print thumbnails per preset

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    juce::StringArray tagsFor (int entryIndex) const;
    juce::File favFile() const;
public:
    /** favourites shared by browser and drop-down: "Synth|name" / "FX|name" */
    static juce::StringArray readFavourites();
private:
    void loadFavs(); void saveFavs();
    juce::String favKey (int entryIndex) const;

    ProcessorBase& proc; const Palette& pal;
    juce::TextEditor search;
    juce::ListBox list { "presets", this };
    juce::TextButton randomBtn { "RANDOM" }, importBtn { "IMPORT" }, closeBtn { "CLOSE" };
    juce::StringArray filters, tagFilters;
    juce::String filter = "All", tagFilter;
    std::vector<int> rows;
    juce::StringArray favs;
    std::vector<juce::Rectangle<int>> filterRects, tagRects;
};

/** Bottom info bar: description of the hovered control, MIDI learn status, CPU, quality, skin. */
class InfoBar : public juce::Component, private juce::Timer
{
public:
    InfoBar (ProcessorBase& p, const Palette& pal);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setInfo (const juce::String& title, const juce::String& text) { infoTitle = title; info = text; repaint(); }
    std::function<void (int)> onSkinChosen;
private:
    void timerCallback() override
    {   // LIMIT lamp: on while the output limiter works (gain below -0.3 dB), held for half a second
        if (proc.takeLimiterGain() < 0.966f) limitHold = 2; else if (limitHold > 0) --limitHold;
        limiting = limitHold > 0;
        repaint (cpuArea);
    }
    int limitHold = 0;
    bool limiting = false;
    ProcessorBase& proc; const Palette& pal;
    juce::String infoTitle, info;
    juce::ComboBox quality;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qAtt;
    juce::TextButton skin;
    juce::Rectangle<int> cpuArea;
};
} // namespace drone
