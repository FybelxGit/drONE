#include "InkPanels.h"

namespace drone
{
static juce::Colour paperOf (const Palette& pal) { return pal.night ? juce::Colour (0xff1b1d1c) : juce::Colour (0xfff5f4f0); }
static juce::Colour inkOf (const Palette& pal)   { return pal.paperInk; }
static juce::Colour onInk (const Palette& pal)   { return pal.night ? juce::Colour (0xff141614) : juce::Colour (0xfff5f4f0); }

//==============================================================================
InkPresetData::InkPresetData (ProcessorBase& p) : proc (p)
{
    favs = juce::StringArray::fromLines (favFile().loadFileAsString());
    favs.removeEmptyStrings();
}

juce::File InkPresetData::favFile() const
{   // the same file as the classic library, so favourites are shared between the series
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("drONE").getChildFile ("favorites.txt");
}

juce::String InkPresetData::favKey (int e) const { return juce::String (proc.synth ? "Synth|" : "FX|") + proc.presets.getEntries()[e].name; }
bool InkPresetData::isFav (int e) const { return favs.contains (favKey (e)); }

void InkPresetData::toggleFav (int e)
{
    favs = juce::StringArray::fromLines (favFile().loadFileAsString()); favs.removeEmptyStrings();
    const auto k = favKey (e);
    if (favs.contains (k)) favs.removeString (k); else favs.add (k);
    favFile().getParentDirectory().createDirectory();
    favFile().replaceWithText (favs.joinIntoString ("\n"));
}

// the preset categories, gathered into a few families (as on the printed library)
static const std::vector<std::pair<juce::String, juce::StringArray>>& families()
{
    static const std::vector<std::pair<juce::String, juce::StringArray>> f {
        { "Pads",         { "Pad", "Atmos", "Cloud", "Space", "Freeze" } },
        { "Drones",       { "Drone", "Character", "Init" } },
        { "Textures",     { "Texture", "Spectral", "Experimental" } },
        { "Keys & Bells", { "Keys", "Bells" } },
        { "Bass",         { "Bass" } },
        { "Leads",        { "Lead", "Guitar" } },
        { "Voices",       { "Vocal", "Cinematic" } },
        { "Lo-Fi",        { "Lo-Fi", "Tape", "Echo" } },
        { "Rhythmic",     { "Arp", "Pluck", "Drums" } } };
    return f;
}

static juce::String familyOf (const juce::String& category)
{
    for (auto& f : families()) if (f.second.contains (category)) return f.first;
    return category;   // a category of its own (e.g. in drONE FX)
}

juce::String InkPresetData::inkCategory (const juce::String& family)
{
    for (auto& f : families()) if (f.first == family) return f.second[0];
    return family;
}

juce::StringArray InkPresetData::categories() const
{
    juce::StringArray present;
    for (auto& e : proc.presets.getEntries()) if (e.factoryIndex >= 0) present.addIfNotAlreadyThere (familyOf (e.category));
    juce::StringArray out;
    for (auto& f : families()) if (present.contains (f.first)) out.add (f.first);
    for (auto& c : present) if (! out.contains (c)) out.add (c);
    return out;
}

bool InkPresetData::inCategory (int e, const juce::String& c) const
{
    const auto& en = proc.presets.getEntries()[e];
    if (c == "All") return true;
    if (c == "Favourites") return isFav (e);
    if (c == "Mine") return en.factoryIndex < 0;
    return en.factoryIndex >= 0 && familyOf (en.category) == c;
}

int InkPresetData::count (const juce::String& c) const
{
    int n = 0;
    for (int i = 0; i < proc.presets.getEntries().size(); ++i) if (inCategory (i, c)) ++n;
    return n;
}

PrintDNA InkPresetData::dna (int e)
{
    const auto& en = proc.presets.getEntries()[e];
    const auto key = en.name + "|" + en.category + "|" + juce::String (en.factoryIndex) + "|" + juce::String (en.file.getLastModificationTime().toMilliseconds());
    if (auto it = dnaCache.find (key); it != dnaCache.end()) return it->second;
    PrintDNA d;
    if (en.factoryIndex >= 0 && en.factoryIndex < (int) proc.presets.factory().size())
        d = presetDNA (proc.apvts, proc.synth, proc.presets.factory()[(size_t) en.factoryIndex].values);
    else if (auto xml = juce::XmlDocument::parse (en.file))
    {   // a user preset: the parameter values from its file
        std::vector<juce::String> ids; std::vector<float> vals;
        for (auto* c : xml->getChildIterator())
            if (c->hasAttribute ("id")) { ids.push_back (c->getStringAttribute ("id")); vals.push_back ((float) c->getDoubleAttribute ("value")); }
        std::vector<std::pair<const char*, float>> v;
        for (size_t i = 0; i < ids.size(); ++i) v.push_back ({ ids[i].toRawUTF8(), vals[i] });
        d = presetDNA (proc.apvts, proc.synth, v);
    }
    return dnaCache[key] = d;
}

juce::Image InkPresetData::thumb (int e, int w, int h, bool night)
{
    const auto& en = proc.presets.getEntries()[e];
    const auto key = en.name + "|" + en.category + "|" + juce::String (w) + "x" + juce::String (h) + (night ? "n" : "d");
    auto& img = thumbCache[key];
    if (img.isNull())
    {
        const auto ink = categoryInk (en.factoryIndex >= 0 ? en.category : juce::String ("Drone"), night);
        img = renderInkPrint (dna (e), printSeed (en.name), w * 2, h * 2, ink);
        if (w >= 60) img = shadeInkPrint (img, ink);
    }
    return img;
}

float InkPresetData::alike (const PrintDNA& a, const PrintDNA& b)
{
    return juce::jlimit (0.0f, 1.0f, 1.0f - a.distance (b) / 1.6f);
}

//==============================================================================
InkDropdown::InkDropdown (ProcessorBase& p, const Palette& pl) : data (p), pal (pl)
{
    setInterceptsMouseClicks (true, false);
    setWantsKeyboardFocus (false);
}

void InkDropdown::open (juce::Rectangle<int> below)
{
    cats = data.categories();
    cats.insert (0, "All");
    if (data.count ("Favourites") > 0) cats.add ("Favourites");
    if (data.count ("Mine") > 0) cats.add ("Mine");
    const auto cur = familyOf (data.proc.presets.getCurrentCategory());
    cat = cats.contains (cur) ? cur : (data.proc.presets.getCurrentCategory() == "User" ? juce::String ("Mine") : juce::String ("All"));
    panel = { below.getX(), below.getY(), juce::jmax (below.getWidth(), 440), 348 };
    scroll = 0;
    // start with the current preset in view
    const auto list = presetsOf (cat);
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == data.proc.presets.getCurrentIndex()) scroll = juce::jmax (0, (int) i - 3);
    setVisible (true);
    toFront (false);
    repaint();
}

std::vector<int> InkDropdown::presetsOf (const juce::String& c) const
{
    std::vector<int> v;
    for (int i = 0; i < data.proc.presets.getEntries().size(); ++i) if (data.inCategory (i, c)) v.push_back (i);
    return v;
}

juce::Rectangle<int> InkDropdown::catRow (int i) const { return { panel.getX() + 10, panel.getY() + 10 + i * 24, 150, 22 }; }
juce::Rectangle<int> InkDropdown::presetRow (int i) const { return { panel.getX() + 172, panel.getY() + 8 + i * 32, panel.getWidth() - 182, 30 }; }

void InkDropdown::paint (juce::Graphics& g)
{
    const auto ink = inkOf (pal), paper = paperOf (pal);
    const auto p = panel.toFloat();
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.045f));
        g.fillRoundedRectangle (p.translated (0.0f, 2.0f + (float) i * 1.5f).expanded ((float) i), 3.0f + (float) i);
    }
    g.setColour (paper); g.fillRoundedRectangle (p, 3.0f);
    g.setColour (ink.withAlpha (0.14f)); g.drawRoundedRectangle (p.reduced (0.5f), 3.0f, 1.0f);
    // categories
    const int visibleCats = juce::jmin (cats.size(), 12);
    for (int i = 0; i < visibleCats; ++i)
    {
        const auto r = catRow (i).toFloat();
        const bool sel = cats[i] == cat;
        if (sel) { g.setColour (ink); g.fillRect (r); }
        else if (i == hoverCat) { g.setColour (ink.withAlpha (0.07f)); g.fillRect (r); }
        g.setColour (sel ? onInk (pal) : ink); g.setFont (DroneLookAndFeel::font (11.5f, sel));
        g.drawText (cats[i], r.withTrimmedLeft (10.0f), juce::Justification::centredLeft);
        g.setColour ((sel ? onInk (pal) : ink).withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (9.0f, false));
        g.drawText (juce::String (data.count (cats[i])) + "  >", r.withTrimmedRight (8.0f), juce::Justification::centredRight);
    }
    g.setColour (ink.withAlpha (0.18f));
    g.drawVerticalLine (panel.getX() + 165, (float) panel.getY() + 10.0f, (float) panel.getBottom() - 36.0f);
    // the presets of the category, each with its print
    const auto list = presetsOf (cat);
    const int rows = 9;
    for (int i = 0; i < rows && scroll + i < (int) list.size(); ++i)
    {
        const int e = list[(size_t) (scroll + i)];
        const auto r = presetRow (i).toFloat();
        const bool cur = e == data.proc.presets.getCurrentIndex();
        if (cur) { g.setColour (ink.withAlpha (0.10f)); g.fillRect (r); }
        else if (i == hoverRow) { g.setColour (ink.withAlpha (0.06f)); g.fillRect (r); }
        g.setOpacity (1.0f); g.drawImage (data.thumb (e, 40, 26, pal.night), juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 2.0f, 40.0f, 26.0f), juce::RectanglePlacement::centred);
        g.setColour (ink); g.setFont (DroneLookAndFeel::font (12.0f, cur));
        g.drawText (data.proc.presets.getEntries()[e].name, r.withTrimmedLeft (56.0f).withTrimmedRight (24.0f), juce::Justification::centredLeft);
        if (data.isFav (e)) { g.setFont (DroneLookAndFeel::font (12.0f, true)); g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85")), r.withTrimmedRight (6.0f), juce::Justification::centredRight); }
    }
    if ((int) list.size() > rows)
    {   // a thin scroll mark
        const float frac = (float) rows / (float) list.size();
        const float top = (float) panel.getY() + 8.0f, hgt = (float) rows * 32.0f;
        g.setColour (ink.withAlpha (0.25f));
        g.fillRect ((float) panel.getRight() - 5.0f, top + hgt * (float) scroll / (float) list.size(), 2.0f, juce::jmax (12.0f, hgt * frac));
    }
    // footer
    g.setColour (ink.withAlpha (0.18f)); g.drawHorizontalLine (panel.getBottom() - 32, (float) panel.getX() + 10.0f, (float) panel.getRight() - 10.0f);
    const auto f = juce::Rectangle<float> ((float) panel.getX() + 14.0f, (float) panel.getBottom() - 30.0f, (float) panel.getWidth() - 28.0f, 28.0f);
    g.setColour (ink.withAlpha (hoverFooter ? 1.0f : 0.85f)); g.setFont (DroneLookAndFeel::font (11.5f, true));
    g.drawText ("Open the whole library", f, juce::Justification::centredLeft);
    g.setColour (ink.withAlpha (0.55f)); g.setFont (DroneLookAndFeel::font (10.0f, false));
    g.drawText (juce::String ((int) list.size()) + " " + cat, f, juce::Justification::centredRight);
}

void InkDropdown::mouseMove (const juce::MouseEvent& e)
{
    int hc = -1, hr = -1;
    for (int i = 0; i < juce::jmin (cats.size(), 12); ++i) if (catRow (i).contains (e.getPosition())) hc = i;
    for (int i = 0; i < 9; ++i) if (presetRow (i).contains (e.getPosition())) hr = i;
    const bool hf = juce::Rectangle<int> (panel.getX(), panel.getBottom() - 32, panel.getWidth(), 32).contains (e.getPosition());
    if (hc != hoverCat || hr != hoverRow || hf != hoverFooter) { hoverCat = hc; hoverRow = hr; hoverFooter = hf; repaint (panel); }
    setMouseCursor (hc >= 0 || hr >= 0 || hf ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void InkDropdown::mouseUp (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (! panel.contains (pos)) { setVisible (false); return; }   // a click outside closes it
    for (int i = 0; i < juce::jmin (cats.size(), 12); ++i)
        if (catRow (i).contains (pos)) { cat = cats[i]; scroll = 0; repaint(); return; }
    const auto list = presetsOf (cat);
    for (int i = 0; i < 9; ++i)
        if (presetRow (i).contains (pos) && scroll + i < (int) list.size())
        {
            const int en = list[(size_t) (scroll + i)];
            if (pos.x > presetRow (i).getRight() - 26) { data.toggleFav (en); repaint(); return; }
            data.proc.presets.load (en);
            setVisible (false);
            return;
        }
    if (pos.y > panel.getBottom() - 32) { setVisible (false); if (onOpenLibrary) onOpenLibrary(); }
}

void InkDropdown::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int n = (int) presetsOf (cat).size();
    scroll = juce::jlimit (0, juce::jmax (0, n - 9), scroll - (w.deltaY > 0 ? 2 : -2));
    repaint (panel);
}

//==============================================================================
/** The grid of prints inside the library's viewport. */
class InkLibrary::Grid : public juce::Component
{
public:
    explicit Grid (InkLibrary& l) : lib (l) {}
    static constexpr int cw = 102, ch = 128;
    int cols() const { return juce::jmax (1, getWidth() / cw); }
    juce::Rectangle<int> cell (int i) const { return { (i % cols()) * cw, (i / cols()) * ch, cw, ch }; }
    void paint (juce::Graphics& g) override
    {
        const auto& pal = lib.pal;
        const auto ink = inkOf (pal);
        const auto clip = g.getClipBounds();
        for (int i = 0; i < (int) lib.shown.size(); ++i)
        {
            const auto r = cell (i);
            if (! r.intersects (clip)) continue;
            const int e = lib.shown[(size_t) i];
            const auto& en = lib.data.proc.presets.getEntries()[e];
            if (e == lib.selected) { g.setColour (ink); g.drawRect (r.reduced (3).toFloat(), 1.4f); }
            else if (i == hover) { g.setColour (ink.withAlpha (0.06f)); g.fillRect (r.reduced (3)); }
            g.setOpacity (1.0f); g.drawImage (lib.data.thumb (e, 84, 62, pal.night), juce::Rectangle<float> ((float) r.getX() + 9.0f, (float) r.getY() + 8.0f, 84.0f, 62.0f), juce::RectanglePlacement::centred);
            g.setColour (ink); g.setFont (DroneLookAndFeel::font (11.0f, false));
            g.drawFittedText (en.name, r.getX() + 4, r.getY() + 74, cw - 8, 15, juce::Justification::centred, 1);
            g.setColour (ink.withAlpha (0.75f)); g.setFont (DroneLookAndFeel::font (7.5f, true));
            g.drawText ((en.factoryIndex >= 0 ? en.category : juce::String ("Mine")).toUpperCase(), r.getX(), r.getY() + 90, cw, 11, juce::Justification::centred);
            if (lib.byLikeness && (size_t) i < lib.likeness.size() && e != lib.data.proc.presets.getCurrentIndex())
            {
                g.setColour (ink.withAlpha (0.55f)); g.setFont (DroneLookAndFeel::font (8.5f, false));
                g.drawText (juce::String (juce::roundToInt (lib.likeness[(size_t) i] * 100.0f)) + " % alike", r.getX(), r.getY() + 104, cw, 12, juce::Justification::centred);
            }
            if (lib.data.isFav (e)) { g.setColour (ink); g.setFont (DroneLookAndFeel::font (11.0f, true)); g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85")), r.getRight() - 20, r.getY() + 6, 14, 14, juce::Justification::centred); }
        }
    }
    int at (juce::Point<int> p) const
    {
        const int c = p.x / cw, r = p.y / ch;
        if (c >= cols()) return -1;
        const int i = r * cols() + c;
        return i < (int) lib.shown.size() ? i : -1;
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = at (e.getPosition());
        if (i < 0) return;
        lib.selected = lib.shown[(size_t) i];
        lib.data.proc.presets.load (lib.selected);   // a click plays it
        lib.repaint();
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (at (e.getPosition()) >= 0 && lib.onClose) lib.onClose(); }
    InkLibrary& lib;
    int hover = -1;
};

InkLibrary::InkLibrary (ProcessorBase& p, const Palette& pl) : data (p), pal (pl)
{
    grid = std::make_unique<Grid> (*this);
    view.setViewedComponent (grid.get(), false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (6);
    addAndMakeVisible (view);
    for (auto* b : { &azB, &likeB }) { b->getProperties().set ("style", "small"); b->setClickingTogglesState (true); b->setRadioGroupId (4242); addAndMakeVisible (*b); }
    closeB.getProperties().set ("style", "small"); addAndMakeVisible (closeB);
    likeB.setToggleState (true, juce::dontSendNotification);
    azB.onClick = [this] { byLikeness = false; refresh(); };
    likeB.onClick = [this] { byLikeness = true; refresh(); };
    likeB.setTooltip ("Sort by likeness: the prints closest to the sound you hear now come first");
    closeB.onClick = [this] { if (onClose) onClose(); };
    search.setTextToShowWhenEmpty ("search  -  mist, choir, slow ...", inkOf (pal).withAlpha (0.45f));
    search.setFont (DroneLookAndFeel::font (12.0f, false));
    search.setColour (juce::TextEditor::backgroundColourId, inkOf (pal).withAlpha (0.06f));
    search.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::focusedOutlineColourId, inkOf (pal).withAlpha (0.4f));
    search.setColour (juce::TextEditor::textColourId, inkOf (pal));
    search.onTextChange = [this] { refresh(); };
    search.onEscapeKey = [this] { if (onClose) onClose(); };
    addAndMakeVisible (search);
    getProperties().set ("bed", false);   // printed on its paper sheet
    data.proc.presets.addChangeListener (this);
    setWantsKeyboardFocus (true);
}

InkLibrary::~InkLibrary() { data.proc.presets.removeChangeListener (this); }

void InkLibrary::refresh()
{
    cats = data.categories();
    cats.insert (0, "All");
    cats.add ("Favourites");
    cats.add ("Mine");
    const auto q = search.getText().trim().toLowerCase();
    const auto& entries = data.proc.presets.getEntries();
    const int cur = data.proc.presets.getCurrentIndex();
    const auto ref = printDNA (data.proc.apvts, data.proc.synth);   // likeness to the sound as it is now
    std::vector<std::pair<float, int>> v;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (! data.inCategory (i, cat)) continue;
        if (q.isNotEmpty() && ! (entries[i].name.toLowerCase().contains (q) || entries[i].category.toLowerCase().contains (q))) continue;
        v.push_back ({ i == cur ? 2.0f : InkPresetData::alike (ref, data.dna (i)), i });
    }
    if (byLikeness) std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    else std::stable_sort (v.begin(), v.end(), [&entries] (auto& a, auto& b) { return entries[a.second].name.compareIgnoreCase (entries[b.second].name) < 0; });
    shown.clear(); likeness.clear();
    for (auto& x : v) { shown.push_back (x.second); likeness.push_back (juce::jmin (1.0f, x.first)); }
    if (selected < 0 || ! juce::isPositiveAndBelow (selected, entries.size())) selected = cur;
    if (cur >= 0) selected = cur;
    resized();
    repaint();
}

juce::Rectangle<int> InkLibrary::catRow (int i) const { return { 22, 72 + i * 26, 160, 24 }; }
juce::Rectangle<int> InkLibrary::detail() const { return { getWidth() - 236, 70, 214, getHeight() - 84 }; }
juce::Rectangle<int> InkLibrary::favKey() const { const auto d = detail(); return { d.getX(), d.getBottom() - 22, 90, 20 }; }
juce::Rectangle<int> InkLibrary::exportKey() const { const auto d = detail(); return { d.getX() + 100, d.getBottom() - 22, 110, 20 }; }

void InkLibrary::resized()
{
    azB.setBounds (180, 18, 46, 22);
    likeB.setBounds (230, 18, 92, 22);
    search.setBounds (getWidth() - 470, 17, 300, 24);
    closeB.setBounds (getWidth() - 70, 18, 52, 22);
    const auto gr = juce::Rectangle<int> (196, 64, detail().getX() - 210, getHeight() - 72);
    view.setBounds (gr);
    const int cols = juce::jmax (1, (gr.getWidth() - 6) / Grid::cw);
    grid->setSize (cols * Grid::cw, juce::jmax (gr.getHeight(), ((int) shown.size() + cols - 1) / cols * Grid::ch));
}

void InkLibrary::paint (juce::Graphics& g)
{
    const auto ink = inkOf (pal), paper = paperOf (pal);
    const auto b = getLocalBounds().toFloat();
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillRoundedRectangle (b.reduced (6.0f).translated (0.0f, 2.0f + (float) i * 1.5f).expanded ((float) i), 2.0f + (float) i);
    }
    g.setColour (paper); g.fillRoundedRectangle (b.reduced (6.0f), 2.0f);
    g.setColour (ink); g.setFont (DroneLookAndFeel::font (14.0f, true).withExtraKerningFactor (0.35f));
    g.drawText ("LIBRARY", 24, 17, 140, 24, juce::Justification::centredLeft);
    g.setColour (ink.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (9.5f, false));
    g.drawText ("sort:", 146, 17, 32, 24, juce::Justification::centredRight);
    // categories
    for (int i = 0; i < cats.size(); ++i)
    {
        const auto r = catRow (i).toFloat();
        if (r.getBottom() > b.getBottom() - 8.0f) break;
        const bool sel = cats[i] == cat;
        if (sel) { g.setColour (ink); g.fillRect (r); }
        const auto col = sel ? onInk (pal) : ink;
        if (i > 0 && i < cats.size() - 2)
        {   // a dot in the category's ink
            g.setColour (sel ? col : categoryInk (InkPresetData::inkCategory (cats[i]), pal.night)); g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
        }
        g.setColour (col); g.setFont (DroneLookAndFeel::font (11.5f, sel));
        g.drawText (cats[i], r.withTrimmedLeft (24.0f), juce::Justification::centredLeft);
        g.setColour (col.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (9.0f, false));
        g.drawText (juce::String (data.count (cats[i])), r.withTrimmedRight (8.0f), juce::Justification::centredRight);
    }
    g.setColour (ink.withAlpha (0.2f));
    g.drawVerticalLine (190, 64.0f, b.getBottom() - 14.0f);
    g.drawVerticalLine (detail().getX() - 10, 64.0f, b.getBottom() - 14.0f);
    // the selected preset, large
    const auto d = detail().toFloat();
    if (juce::isPositiveAndBelow (selected, data.proc.presets.getEntries().size()))
    {
        const auto& en = data.proc.presets.getEntries()[selected];
        if (bigFor != selected || big.isNull())
        {
            bigFor = selected;
            const auto inkC = categoryInk (en.factoryIndex >= 0 ? en.category : juce::String ("Drone"), pal.night);
            big = shadeInkPrint (renderInkPrint (data.dna (selected), printSeed (en.name), 420, 300, inkC), inkC);
        }
        g.setOpacity (1.0f); g.drawImage (big, d.withHeight (150.0f), juce::RectanglePlacement::centred);
        g.setColour (ink); g.setFont (DroneLookAndFeel::font (16.0f, true));
        g.drawFittedText (en.name, juce::Rectangle<float> (d.getX(), d.getY() + 154.0f, d.getWidth(), 22.0f).toNearestInt(), juce::Justification::centred, 1);
        g.setColour (ink.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (8.5f, true));
        g.drawText ((en.factoryIndex >= 0 ? en.category : juce::String ("Mine")).toUpperCase(), juce::Rectangle<float> (d.getX(), d.getY() + 176.0f, d.getWidth(), 12.0f), juce::Justification::centred);
        const auto dn = data.dna (selected);
        const std::pair<const char*, float> bars[] { { "BRIGHT", dn.bright }, { "SPACE", dn.space }, { "GRAIN", dn.grain }, { "HARMONY", dn.harmony }, { "RELEASE", dn.release } };
        float y = d.getY() + 198.0f;
        for (auto& bar : bars)
        {
            if (y + 12.0f > d.getBottom() - 26.0f) break;
            g.setColour (ink.withAlpha (0.75f)); g.setFont (DroneLookAndFeel::font (8.0f, true));
            g.drawText (bar.first, juce::Rectangle<float> (d.getX(), y, 70.0f, 12.0f), juce::Justification::centredLeft);
            const auto track = juce::Rectangle<float> (d.getX() + 74.0f, y + 5.0f, d.getWidth() - 78.0f, 3.0f);
            g.setColour (ink.withAlpha (0.15f)); g.fillRect (track);
            g.setColour (ink); g.fillRect (track.withWidth (track.getWidth() * bar.second));
            y += 18.0f;
        }
        g.setColour (ink); g.setFont (DroneLookAndFeel::font (10.5f, true));
        g.drawText (juce::String (juce::CharPointer_UTF8 (data.isFav (selected) ? "\xe2\x98\x85 favourite" : "\xe2\x98\x86 favourite")), favKey(), juce::Justification::centredLeft);
        g.drawText ("export print", exportKey(), juce::Justification::centredLeft);
    }
}

void InkLibrary::mouseUp (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    for (int i = 0; i < cats.size(); ++i)
        if (catRow (i).contains (pos)) { cat = cats[i]; refresh(); return; }
    if (selected >= 0 && favKey().contains (pos)) { data.toggleFav (selected); repaint(); grid->repaint(); return; }
    if (selected >= 0 && exportKey().contains (pos)) exportPrint();
}

bool InkLibrary::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

void InkLibrary::exportPrint()
{
    if (! juce::isPositiveAndBelow (selected, data.proc.presets.getEntries().size())) return;
    const auto en = data.proc.presets.getEntries()[selected];
    const int sel = selected;
    chooser = std::make_unique<juce::FileChooser> ("Export print", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                                       .getChildFile (juce::File::createLegalFileName (en.name) + ".png"), "*.png");
    juce::Component::SafePointer<InkLibrary> me (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [me, sel, en] (const juce::FileChooser& fc)
    {
        if (me == nullptr) return;
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("png");
        // the print on its paper, with its name: large enough for a cover
        const int W = 2400, H = 2400;
        juce::Image img (juce::Image::RGB, W, H, true);
        {
            juce::Graphics g (img);
            g.fillAll (me->pal.night ? juce::Colour (0xff161819) : juce::Colour (0xfff2f2f0));
            const auto inkC = categoryInk (en.factoryIndex >= 0 ? en.category : juce::String ("Drone"), me->pal.night);
            const auto pr = shadeInkPrint (renderInkPrint (me->data.dna (sel), printSeed (en.name), 1900, 1500, inkC), inkC);
            g.setOpacity (1.0f); g.drawImageAt (pr, (W - 1900) / 2, 260);
            g.setColour (me->pal.paperInk); g.setFont (DroneLookAndFeel::font (96.0f, true));
            g.drawText (en.name, 0, 1900, W, 140, juce::Justification::centred);
            g.setColour (me->pal.paperInk.withAlpha (0.6f)); g.setFont (DroneLookAndFeel::font (44.0f, false));
            g.drawText ("drONE Ink", 0, 2060, W, 70, juce::Justification::centred);
        }
        juce::PNGImageFormat png;
        f.deleteFile();
        juce::FileOutputStream out (f);
        if (out.openedOk()) png.writeImageToStream (img, out);
    });
}
} // namespace drone
