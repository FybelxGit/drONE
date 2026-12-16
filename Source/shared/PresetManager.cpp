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

juce::ValueTree PresetManager::presetTree (const juce::String& name) const
{
    auto copy = state.copyState();
    copy.setProperty ("presetName", name, nullptr);
    copy.setProperty ("presetCategory", "User", nullptr);
    copy.setProperty ("plugin", pluginTag(), nullptr);
    copy.removeProperty ("samplePath", nullptr);   // a path on this computer means nothing elsewhere
    copy.removeProperty ("midiMap", nullptr);
    copy.removeChild (copy.getChildWithName ("LOCKS"), nullptr);   // dice locks belong to the session, not to a preset
    return copy;
}

bool PresetManager::accepts (const juce::XmlElement& xml) const
{
    if (! xml.hasTagName (state.state.getType())) return false;
    if (xml.hasAttribute ("plugin")) return xml.getStringAttribute ("plugin") == pluginTag();
    // no tag (older files): the instrument has oscillator parameters, the effect has none
    bool hasOsc = false;
    for (auto* c : xml.getChildIterator())
        if (c->getStringAttribute ("id") == "waveA") { hasOsc = true; break; }
    return hasOsc == synth;
}

juce::File PresetManager::uniqueUserFile (const juce::String& rawName) const
{
    auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) name = "Imported";
    return getUserFolder().getNonexistentChildFile (name, ".drone", false);
}

bool PresetManager::exportTo (const juce::File& file) const
{
    const auto name = file.getFileNameWithoutExtension();
    if (auto xml = presetTree (name).createXml()) return xml->writeTo (file);
    return false;
}

juce::StringArray PresetManager::importFiles (const juce::Array<juce::File>& files, juce::StringArray* skipped)
{
    juce::StringArray done;
    std::vector<juce::File> written;
    auto take = [&] (const juce::String& text, const juce::String& fallbackName)
    {
        auto xml = juce::XmlDocument::parse (text);
        if (xml == nullptr || ! accepts (*xml)) { if (skipped) skipped->add (fallbackName); return; }
        const auto name = xml->getStringAttribute ("presetName", fallbackName);
        auto target = getUserFolder().getChildFile (juce::File::createLegalFileName (name) + ".drone");
        if (target.existsAsFile() && target.loadFileAsString() == text) { done.add (name); written.push_back (target); return; }
        target = uniqueUserFile (name);
        xml->setAttribute ("presetName", target.getFileNameWithoutExtension());
        xml->setAttribute ("presetCategory", "User");
        xml->setAttribute ("plugin", pluginTag());
        if (xml->writeTo (target)) { done.add (target.getFileNameWithoutExtension()); written.push_back (target); }
    };
    for (auto& f : files)
    {
        if (f.hasFileExtension ("zip"))
        {
            juce::ZipFile zip (f);
            for (int i = 0; i < zip.getNumEntries(); ++i)
                if (auto* e = zip.getEntry (i); e != nullptr && e->filename.endsWithIgnoreCase (".drone"))
                    if (std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i)); in != nullptr)
                        take (in->readEntireStreamAsString(), juce::File::createFileWithoutCheckingPath ("/" + e->filename.fromLastOccurrenceOf ("/", false, false)).getFileNameWithoutExtension());
        }
        else if (f.hasFileExtension ("drone"))
            take (f.loadFileAsString(), f.getFileNameWithoutExtension());
    }
    rescan();
    if (! written.empty())
        for (int i = 0; i < entries.size(); ++i)
            if (entries[i].file == written.front()) { load (i); break; }
    sendChangeMessage();
    return done;
}

int PresetManager::exportPack (const juce::File& zipFile) const
{
    auto files = getUserFolder().findChildFiles (juce::File::findFiles, false, "*.drone");
    if (files.isEmpty()) return 0;
    files.sort();
    juce::ZipFile::Builder b;
    const auto folder = juce::String (synth ? "drONE" : "drONE FX") + " Presets/";
    for (auto& f : files) b.addFile (f, 9, folder + f.getFileName());
    zipFile.deleteFile();
    juce::FileOutputStream out (zipFile);
    if (! out.openedOk() || ! b.writeToStream (out, nullptr)) return 0;
    return files.size();
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto copy = presetTree (name);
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
