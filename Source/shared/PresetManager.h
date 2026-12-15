#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "FactoryPresets.h"

namespace drone
{
/** Factory + user presets. User presets live in Documents/drONE/Presets/(Synth|FX)/<name>.drone (XML). */
class PresetManager : public juce::ChangeBroadcaster
{
public:
    struct Entry { juce::String name, category; int factoryIndex = -1; juce::File file; };

    PresetManager (juce::AudioProcessorValueTreeState& s, bool isSynth);

    void rescan();
    const juce::Array<Entry>& getEntries() const noexcept { return entries; }
    const std::vector<PresetDef>& factory() const;

    void load (int entryIndex);
    void loadFactory (int factoryIndex);
    void step (int delta);
    bool saveUser (const juce::String& name);
    void initPatch() { loadFactory (0); }

    juce::String getCurrentName() const;
    juce::String getCurrentCategory() const;
    int getCurrentIndex() const noexcept { return current; }
    juce::File getUserFolder() const;

    // ---- sharing ----
    /** "drONE" or "drONE FX": written into every preset file so a preset is never loaded into the wrong plugin. */
    juce::String pluginTag() const { return synth ? "drONE" : "drONE FX"; }
    /** Writes the current sound as a preset file anywhere (to send to someone). */
    bool exportTo (const juce::File& file) const;
    /** Copies .drone files (or every .drone inside a .zip pack) into the user folder.
        Files made for the other plugin are skipped. Returns the imported names; the first one is loaded. */
    juce::StringArray importFiles (const juce::Array<juce::File>& files, juce::StringArray* skipped = nullptr);
    /** All user presets in one .zip pack. Returns the number of presets written (0 = nothing to export or error). */
    int exportPack (const juce::File& zip) const;
    static bool isPresetFile (const juce::File& f) { return f.hasFileExtension ("drone;zip"); }

    /** Restores name/index after setStateInformation. */
    void syncFromState();

private:
    void applyDefaultsAnd (const std::vector<std::pair<const char*, float>>& values);
    void setCurrent (int idx, const juce::String& name, const juce::String& cat);
    juce::ValueTree presetTree (const juce::String& name) const;
    /** valid preset for this plugin? (old files without tag are accepted when their root type matches) */
    bool accepts (const juce::XmlElement& xml) const;
    juce::File uniqueUserFile (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& state;
    bool synth;
    juce::Array<Entry> entries;
    int current = 0;
};
} // namespace drone
