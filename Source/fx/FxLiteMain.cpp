// drONE FX Lite – one-knob effect
#include "../shared/ProcessorBase.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (false, true); }
