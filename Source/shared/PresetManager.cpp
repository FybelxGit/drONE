#include "PresetManager.h"
#include <cstring>
#include "ParamDefs.h"

namespace drone
{
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, bool isSynth) : state (s), synth (isSynth)
{
    rescan();
}

const std::vector<PresetDef>& PresetManager::factory() const { return synth ? synthPresets() : fxPresets(); }

juce::File PresetManager::getUserFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("drONE").getChildFile ("Presets").getChildFile (synth ? "Synth" : "FX");
    dir.createDirectory();
    return dir;
}

void PresetManager::rescan()
{
    entries.clear();
    const auto& f = factory();
    for (int i = 0; i < (int) f.size(); ++i) entries.add ({ f[(size_t) i].name, f[(size_t) i].category, i, {} });
    auto files = getUserFolder().findChildFiles (juce::File::findFiles, false, "*.drone");
    files.sort();
    for (auto& file : files) entries.add ({ file.getFileNameWithoutExtension(), "User", -1, file });
}

void PresetManager::applyDefaultsAnd (const std::vector<std::pair<const char*, float>>& values)
{
    // every parameter of the plugin back to its default (this includes the modulation matrix) ...
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }
    // ... then the preset's own values (plain units)
    for (auto& kv : values)
        if (auto* p = state.getParameter (kv.first))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
            p->endChangeGesture();
        }
}

void PresetManager::setCurrent (int idx, const juce::String& name, const juce::String& cat)
{
    current = idx;
    state.state.setProperty ("presetName", name, nullptr);
    state.state.setProperty ("presetCategory", cat, nullptr);
    state.state.setProperty ("padX", 0.35f, nullptr);
    state.state.setProperty ("padY", 0.45f, nullptr);
    sendChangeMessage();
}

void PresetManager::loadFactory (int i)
{
    const auto& f = factory();
    i = juce::jlimit (0, (int) f.size() - 1, i);
    applyDefaultsAnd (f[(size_t) i].values);
    setCurrent (i, f[(size_t) i].name, f[(size_t) i].category);
}

void PresetManager::load (int idx)
{
    if (! juce::isPositiveAndBelow (idx, entries.size())) return;
    const auto& e = entries.getReference (idx);
    if (e.factoryIndex >= 0) { loadFactory (e.factoryIndex); current = idx; return; }

    if (auto xml = juce::XmlDocument::parse (e.file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid())
        {
            // apply parameter values one by one so the host is notified (automation + undo)
            for (auto child : tree)
                if (child.hasProperty ("id"))
                    if (auto* p = state.getParameter (child["id"].toString()))
                        p->setValueNotifyingHost (p->convertTo0to1 ((float) child["value"]));
            setCurrent (idx, e.name, "User");
        }
    }
}

void PresetManager::step (int delta)
{
    if (entries.isEmpty()) return;
    load ((current + delta + entries.size()) % entries.size());
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto copy = state.copyState();
    copy.setProperty ("presetName", name, nullptr);
    copy.setProperty ("presetCategory", "User", nullptr);
    auto file = getUserFolder().getChildFile (name + ".drone");
    if (auto xml = copy.createXml(); xml && xml->writeTo (file))
    {
        rescan();
        for (int i = 0; i < entries.size(); ++i)
            if (entries[i].file == file) { setCurrent (i, name, "User"); break; }
        return true;
    }
    return false;
}

juce::String PresetManager::getCurrentName() const { return state.state.getProperty ("presetName", "Init").toString(); }
juce::String PresetManager::getCurrentCategory() const { return state.state.getProperty ("presetCategory", "Init").toString(); }

void PresetManager::syncFromState()
{
    const auto name = getCurrentName();
    for (int i = 0; i < entries.size(); ++i)
        if (entries[i].name == name) { current = i; break; }
    sendChangeMessage();
}
} // namespace drone
