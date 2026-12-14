// drONE FX – audio effect (VST3 / AU)
#include "../shared/ProcessorBase.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (false); }
