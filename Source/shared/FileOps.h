#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace drone
{
class ProcessorBase;

/** Everything that reads or writes files from the editor: sharing presets and rendering to WAV.
    All functions run asynchronously (file choosers, background render) and report through `report`. */
namespace fileops
{
using Report = std::function<void (const juce::String& title, const juce::String& text)>;

/** SAVE key menu: save, export, import, pack, folder, render. */
void showMenu (ProcessorBase&, juce::Component& anchor, std::function<void()> askSave, Report);

void exportPreset (ProcessorBase&, juce::Component& parent, Report);
void importPresets (ProcessorBase&, juce::Component& parent, Report);
void importPresetFiles (ProcessorBase&, const juce::StringArray& paths, Report);
void exportPack (ProcessorBase&, juce::Component& parent, Report);
void openUserFolder (ProcessorBase&);

struct RenderSettings
{
    double sampleRate = 48000.0;
    double seconds = 120.0;          // drONE: total length; drONE FX: tail after the input
    std::vector<int> notes;          // drONE: held notes (MIDI numbers)
    bool normalise = true;           // peak -1 dBFS
    juce::File input, output;        // drONE FX: input audio; both: 24-bit WAV target
};
/** The render itself (no UI): a private copy of `src` with the same sound renders into settings.output.
    progress (0..1) returns false to cancel. Runs on any thread except the audio thread. */
bool renderOffline (ProcessorBase& src, const RenderSettings&, std::function<bool (double, const juce::String&)> progress,
                    juce::String& error, double& secondsRendered);

/** drONE: holds a note (or the played chord) for a chosen length and renders it to a WAV file.
    drONE FX: runs a chosen audio file through the effect (plus its tail) into a WAV file. */
void renderToWav (ProcessorBase&, juce::Component& parent, Report);
} // namespace fileops
} // namespace drone
