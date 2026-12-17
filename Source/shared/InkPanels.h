#pragma once
// Ink series: the preset drop-down below the preset card and the library of prints.
#include "SeriesArt.h"

namespace drone
{
/** Shared data of the Ink preset panels: categories, favourites, sound DNA and print thumbnails per preset. */
class InkPresetData
{
public:
    explicit InkPresetData (ProcessorBase& p);
    juce::StringArray categories() const;                 // in a fixed, musical order; only those that exist
    int count (const juce::String& category) const;       // "All", "Favourites", "Mine" or a category
    bool inCategory (int entry, const juce::String& category) const;
    PrintDNA dna (int entry);                             // from the factory values or the user preset file
    juce::Image thumb (int entry, int w, int h, bool night);
    bool isFav (int entry) const;
    void toggleFav (int entry);
    static float alike (const PrintDNA& a, const PrintDNA& b);   // 0..1
    static juce::String inkCategory (const juce::String& family);  // a category of the family, for its ink colour
    ProcessorBase& proc;
private:
    juce::String favKey (int entry) const;
    juce::File favFile() const;
    juce::StringArray favs;
    std::map<juce::String, PrintDNA> dnaCache;
    std::map<juce::String, juce::Image> thumbCache;
};

/** The drop-down below the preset card: categories with counts on the left, their presets (with prints) on the right. */
class InkDropdown : public juce::Component
{
public:
    InkDropdown (ProcessorBase&, const Palette&);
    void open (juce::Rectangle<int> below);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void()> onOpenLibrary;
private:
    juce::Rectangle<int> catRow (int i) const;
    juce::Rectangle<int> presetRow (int i) const;
    std::vector<int> presetsOf (const juce::String& cat) const;
    InkPresetData data;
    const Palette& pal;
    juce::Rectangle<int> panel;
    juce::StringArray cats;
    juce::String cat;
    int scroll = 0, hoverCat = -1, hoverRow = -1;
    bool hoverFooter = false;
};

/** The library: categories, a grid of prints (A-Z or by likeness), the selected preset large with its sound DNA. */
class InkLibrary : public juce::Component, private juce::ChangeListener
{
public:
    InkLibrary (ProcessorBase&, const Palette&);
    ~InkLibrary() override;
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;
    InkPresetData data;
private:
    class Grid;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void exportPrint();
    juce::Rectangle<int> catRow (int i) const;
    juce::Rectangle<int> detail() const;
    juce::Rectangle<int> favKey() const, exportKey() const;
    const Palette& pal;
    juce::TextButton azB { "A-Z" }, likeB { "BY LIKENESS" }, closeB { "CLOSE" };
    juce::TextEditor search;
    juce::Viewport view;
    std::unique_ptr<Grid> grid;
    juce::StringArray cats;
    juce::String cat = "All";
    bool byLikeness = true;
    std::vector<int> shown;
    std::vector<float> likeness;
    int selected = -1;
    juce::Image big; int bigFor = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace drone
