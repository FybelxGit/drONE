// Renders a factory preset to WAV without a host (for trailers / demos).
// usage: drone_render <synth|fx> "<preset name>" <seconds> <out.wav> [midi notes ...] [--in input.wav]
#include <juce_audio_utils/juce_audio_utils.h>
#include "shared/ProcessorBase.h"
#include "shared/FileOps.h"
#include <cstdio>
using namespace drone;
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 5) { std::printf ("usage: drone_render <synth|fx> <preset> <seconds> <out.wav> [notes...] [--in file]\n"); return 2; }
    const bool synth = juce::String (argv[1]) == "synth";
    ProcessorBase p (synth);
    int idx = -1;
    for (int i = 0; i < p.presets.getEntries().size(); ++i) if (p.presets.getEntries()[i].name == juce::String (argv[2])) idx = i;
    if (idx < 0) { std::printf ("preset not found: %s\n", argv[2]); return 1; }
    p.presets.load (idx);
    fileops::RenderSettings s;
    s.seconds = juce::String (argv[3]).getDoubleValue();
    s.output = juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]);
    for (int a = 5; a < argc; ++a)
    {
        if (juce::String (argv[a]) == "--in" && a + 1 < argc) { s.input = juce::File::getCurrentWorkingDirectory().getChildFile (argv[++a]); continue; }
        s.notes.push_back (juce::String (argv[a]).getIntValue());
    }
    if (synth && s.notes.empty()) s.notes = { 48 };
    juce::String err; double secs = 0;
    const bool ok = fileops::renderOffline (p, s, [] (double, const juce::String&) { return true; }, err, secs);
    std::printf ("%s %s (%.1f s)\n", ok ? "wrote" : "FAILED", ok ? s.output.getFullPathName().toRawUTF8() : err.toRawUTF8(), secs);
    return ok ? 0 : 1;
}
