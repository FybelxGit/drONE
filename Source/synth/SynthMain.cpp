// drONE – instrument (VST3i / AU / Standalone)
#include "../shared/ProcessorBase.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (true); }
