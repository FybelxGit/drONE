#pragma once
#include <map>
#include "ProcessorBase.h"
#include "DroneLookAndFeel.h"
#include "Displays.h"
#include "Pages.h"
#include "IconButton.h"
#include "SeriesArt.h"
#include "InkPanels.h"

namespace drone
{
/** Panel knob: printed scale, silkscreen label, modulation LED ring, drop target for modulation jacks,
    right-click menu (MIDI learn, remove modulation, reset). */
class Knob : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    Knob (ProcessorBase&, const juce::String& paramId, const juce::String& label,
          const juce::String& kind, juce::Colour ink, bool numbers, int knobSize);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("modsrc:"); }
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails& d) override;

    juce::Slider slider;
    const juce::String paramId;
    void showMenu();
    int getKnobSize() const { return knobSize; }
    juce::String getKind() const { return kind; }
private:
    void timerCallback() override;
    ProcessorBase& proc;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    juce::String label, kind;
    juce::Colour ink;
    bool numbers, dropHover = false;
    int knobSize, defIdx;
    float lastOffset = 0, lastDepth = 0; bool lastLearning = false;
};

/** Hardware key with LED above, bound to a bool parameter. style: "prophet", "scope" or "small". */
class LedButton : public juce::TextButton
{
public:
    LedButton (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& buttonText, const juce::String& style);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** Oscilloscope CRT: CH1 = output wave, CH2 = spectral gate (FFT), grain dots, XY cursors (Texture × Space). */
class Scope : public juce::Component, private juce::Timer
{
public:
    Scope (ProcessorBase&, const Palette&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void setPad (juce::Point<float> local);
    void applyPad (float x, float y);
    juce::Rectangle<float> grid() const;
    ProcessorBase& proc;
    const Palette& pal;
    struct Dot { float x, y, life; };
    std::vector<Dot> dots;
    std::vector<float> gate, scope;
    std::array<float, 96> fft {};
    std::array<nw::GrainEvt, 128> evtBuf {};
    uint32_t evtRead = 0;
    float scopeGain = 1.0f;
    bool dragging = false;
    juce::StringArray padTargets;
    std::unique_ptr<CentreArt> art;   // Ink / Mythic: print or sigil instead of the oscilloscope
};

class Cables : public juce::Component
{
public:
    Cables (const Palette& p, bool synthLayout) : pal (p), synth (synthLayout) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    const Palette& pal;
    bool synth;
};

/** Top bar: logo (click = home), undo/redo, 7-segment program number, library key, preset name (drop-down by category),
    browse, stop, save, A/B, dice. */
class PresetBar : public juce::Component, public juce::SettableTooltipClient, private juce::ChangeListener, private juce::Timer
{
public:
    PresetBar (ProcessorBase&, const Palette&);
    ~PresetBar() override;
    void paint (juce::Graphics&) override;
    void paintSeries (juce::Graphics&);
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    std::function<void()> onOpenBrowser, onHome;
    std::function<void (juce::Rectangle<int>)> onOpenDropdown;   // Ink: category overview below the preset card
private:
    void paintInk (juce::Graphics&);
    void resizedInk();
    void wholeSoundMenu();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void timerCallback() override;
    void askSave();
    void diceMenu();
    void presetMenu();
    juce::Rectangle<int> logoArea() const { return { 14, 6, 158, getHeight() - 12 }; }
    ProcessorBase& proc;
    const Palette& pal;
    juce::TextButton undoB { "UNDO" }, redoB { "REDO" }, prev { "<" }, next { ">" }, save { "SAVE" },
                     a { "A" }, b { "B" }, copy { "A>B" }, locksB { "LOCKS" };
    IconButton libraryB { IconButton::Kind::Library, "Library", "Open the preset library (search, tags, favourites)" },
               stopB { IconButton::Kind::Stop, "Stop", "Stop all sound now: cuts the long drone tails (before you pick the next preset)" },
               dice { IconButton::Kind::Dice, "Dice", "Roll the dice: randomise all unlocked sections" };
    // Ink: frameless icons instead of the text keys
    IconButton undoI { IconButton::Kind::Undo, "Undo", "Undo" }, redoI { IconButton::Kind::Redo, "Redo", "Redo" },
               saveI { IconButton::Kind::Save, "Save", "Save the preset (also export, import, render to WAV)" },
               lockI { IconButton::Kind::Lock, "Locks", "Lock windows: a locked window keeps its settings when the dice rolls" },
               copyI { IconButton::Kind::Copy, "Copy", "Copy or paste the whole sound, also into another drONE" };
    struct ABKey : public juce::Button
    {
        ABKey() : juce::Button ("A/B") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onCopy) onCopy(); return; } juce::Button::mouseDown (e); }
        std::function<void()> onCopy;
        int slot = 0;
    } abB;
    juce::Rectangle<int> card, ddArea, countArea;
    juce::Rectangle<int> nameArea, segArea;
    juce::Image libPrint; juce::String libPrintKey; bool libHover = false;   // Ink: the library key shows the current preset's print
    int tick = 0;
    float level = 0.0f;          // smoothed output level, moves the dust logo
    double logoTime = 0.0, lastTick = 0.0;
};

/** The two keys on a window's title plate: padlock (the dice leaves this window alone) and copy (copy / paste its
    settings, also into another drONE instance, through the clipboard). */
class WindowKeys : public juce::Component, private juce::Timer
{
public:
    explicit WindowKeys (ProcessorBase&);
    void setWindow (const juce::String& name, const juce::StringArray& ids);
    const juce::String& getWindowName() const { return name; }
    void resized() override;
private:
    void timerCallback() override;
    void copyMenu();
    ProcessorBase& proc;
    juce::String name;
    juce::StringArray ids;
    IconButton lock { IconButton::Kind::Lock, "Lock", "" }, copy { IconButton::Kind::Copy, "Copy", "" };
};

/** Lower section: two rows of page keys on an aluminium strip, the active page as a module plate. */
class Deck : public juce::Component
{
public:
    enum Display { None, AmpEnv, FiltEnv, Spectrum, Lamps, Formant, Sample, Meter };
    struct Page
    {
        juce::String title;
        std::vector<std::pair<juce::String, juce::String>> knobs;
        std::vector<std::pair<juce::String, juce::String>> combos;
        std::vector<std::pair<juce::String, juce::String>> toggles;
        Display display = None;
        int displayW = 0;
        std::function<std::unique_ptr<juce::Component>()> custom;   // full-plate custom content
        int row = 0;
    };
    Deck (ProcessorBase&, const Palette&, std::vector<Page>);
    void paint (juce::Graphics&) override;
    void resized() override;
    void show (int idx);
    int pageIndex (const juce::String& title) const;
    /** the parameters a page shows (for locks and copy / paste); empty for pages without settings */
    juce::StringArray pageIds (int idx) const;
    int numPages() const { return (int) pages.size(); }
    juce::String pageTitle (int idx) const { return pages[(size_t) idx].title; }
    static constexpr int stripH = 64;

private:
    /** Ink: the page keys sit on a white strip of paper, 44 px; the page itself is shorter */
    int strip() const { return pal.series == 1 ? 44 : stripH; }
    juce::Rectangle<float> plate() const
    {
        if (pal.series == 1) return { 6.0f, (float) strip() + 6.0f, (float) getWidth() - 12.0f, (float) getHeight() - (float) strip() - 10.0f };
        return { 10.0f, (float) stripH + 8.0f, (float) getWidth() - 20.0f, (float) getHeight() - (float) stripH - 16.0f };
    }
    void renderPage (juce::Graphics&, int idx, float scale);
    struct Built
    {
        std::unique_ptr<juce::Component> display, custom;
        juce::Rectangle<int> displayBounds;
        juce::Image cache;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::vector<std::unique_ptr<juce::ComboBox>> combos;
        std::vector<juce::String> comboLabels;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;
        std::vector<std::unique_ptr<LedButton>> toggles;
    };
    ProcessorBase& proc;
    std::vector<Page> pages;
    std::unique_ptr<WindowKeys> pageKeys;
    std::vector<Built> built;
    std::vector<std::unique_ptr<juce::TextButton>> tabs;
    int current = 0;
    const Palette& pal;
};

class Keys : public juce::MidiKeyboardComponent
{
public:
    Keys (juce::MidiKeyboardState& st, const Palette& p);
    void resized() override;
protected:
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;
private:
    const Palette& pal;
};

class Wheel : public juce::Component, private juce::Timer
{
public:
    Wheel (std::atomic<float>& target, bool bipolarSpringBack, const juce::String& label, const Palette& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    std::atomic<float>& value;
    bool spring;
    juce::String label;
    const Palette& pal;
    float startVal = 0, shown = 0;
    bool held = false;
};

class Patina : public juce::Component
{
public:
    Patina (std::vector<juce::Point<float>> knobs, bool synth) : knobCentres (std::move (knobs)), isSynth (synth), skin (currentSkinIndex())
    { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
private:
    void render (juce::Graphics&, float scale);
    std::vector<juce::Point<float>> knobCentres;
    bool isSynth;
    int skin;
    juce::Image cache;
};

class DroneEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer,
                    public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit DroneEditor (ProcessorBase&);
    ~DroneEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override {}

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void setInfo (const juce::String& title, const juce::String& text) { if (info) info->setInfo (title, text); }
    void showPage (const juce::String& title) { if (deck) deck->show (deck->pageIndex (title)); }
    InkLife* life() const noexcept { return inkLife.get(); }   // Ink: the living panel (tests)
    /** every window with settings (modules on the panel and deck pages): name + parameter ids */
    std::vector<std::pair<juce::String, juce::StringArray>> windowList() const;
    void openBrowser() { if (bar && bar->onOpenBrowser) bar->onOpenBrowser(); }
    void openDropdown() { if (bar && bar->onOpenDropdown) bar->onOpenDropdown ({ 296, 52, 368, 42 }); }   // Ink: the category overview
    void closeBrowser() { if (browser) browser->setVisible (false); }
    /** fold modules by bit mask (same as clicking their "-" keys) */
    void setFoldMask (int mask) { proc.apvts.state.setProperty ("uiCollapsed", mask, nullptr); layoutSections(); root.repaint(); }
    /** switch the skin of this plugin (same as the SKIN menu) */
    void applySkin (int index) { setSkinSetting (proc.synth, index); build(); resized(); }
    /** Day / night panel, stored per user (also used by the docs tool). */
    static void setNightSetting (bool night);
    /** Skin for this plugin type (index into skins()), stored per user. */
    static void setSkinSetting (bool synth, int index);
    static int skinSetting (bool synth);

    static constexpr int W = 960, faceH = 648, keysH = 128, infoH = 22;
    const int H;          // full design height
    int curH = 0;         // current height: smaller when rows are folded away
    bool sized = false;

private:
    struct Root : public juce::Component
    {
        explicit Root (DroneEditor& e) : ed (e) { setOpaque (true); }
        void paint (juce::Graphics&) override;
        DroneEditor& ed;
        juce::Image cache;
    };
    /** A module of the panel that can be folded away; the remaining ones grow to use the space. */
    struct Section : public juce::Component
    {
        Section (DroneEditor& e, int i, int r, juce::Rectangle<int> d, const juce::String& n) : ed (e), index (i), row (r), design (d), name (n)
        { setBounds (d); }
        void paint (juce::Graphics&) override;
        DroneEditor& ed; int index, row; juce::Rectangle<int> design; juce::String name;
        std::unique_ptr<WindowKeys> keys;
    };
    /** What is left of a folded module: an aluminium rail with its name; click to unfold. */
    struct Rail : public juce::Component
    {
        Rail (const juce::String& n, bool v) : name (n), vertical (v) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        juce::String name; bool vertical; std::function<void()> onClick;
    };
    std::map<juce::String, juce::StringArray> faceWindowIds;   // SOURCE / TEXTURE / PROCESSOR -> the knobs on them
    void build();
    void buildSections();
    void layoutSections();
    void toggleSection (int index);
    int collapsedMask() const { return (int) proc.apvts.state.getProperty ("uiCollapsed", 0); }
    juce::Image& backgroundFor (float scale);
    std::vector<std::unique_ptr<Section>> sections;
    std::vector<std::unique_ptr<Rail>> rails;
    void timerCallback() override { proc.undo.beginNewTransaction(); }
    void renderBackground (juce::Graphics&, float scale);
    Knob& addKnob (const juce::String& id, const juce::String& label, const juce::String& kind,
                   juce::Rectangle<int> b, juce::Colour ink, bool numbers, int knobSize);

    ProcessorBase& proc;
    std::unique_ptr<DroneLookAndFeel> lnf;
    Root root { *this };
    std::unique_ptr<PresetBar> bar;
    std::unique_ptr<Scope> scope;
    std::unique_ptr<Cables> cables;
    std::unique_ptr<Deck> deck;
    std::unique_ptr<InkLife> inkLife;   // Ink: the lower half glitches, the numbers at the edges change
    std::vector<std::unique_ptr<Knob>> faceKnobs;
    std::unique_ptr<LedButton> freezeBtn, holdBtn;
    std::unique_ptr<Keys> keys;
    std::unique_ptr<Wheel> pitchWheel, modWheel;
    std::unique_ptr<Patina> patina;
    std::unique_ptr<InfoBar> info;
    std::unique_ptr<InkDropdown> inkDrop;   // Ink: category overview below the preset card
    std::unique_ptr<InkLibrary> inkLib;     // Ink: the library of prints
    std::unique_ptr<PresetBrowser> browser;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DroneEditor)
};
} // namespace drone
