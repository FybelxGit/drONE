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

    /** Restores name/index after setStateInformation. */
    void syncFromState();

private:
    void applyDefaultsAnd (const std::vector<std::pair<const char*, float>>& values);
    void setCurrent (int idx, const juce::String& name, const juce::String& cat);

    juce::AudioProcessorValueTreeState& state;
    bool synth;
    juce::Array<Entry> entries;
    int current = 0;
};
} // namespace drone
