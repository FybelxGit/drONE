// drONE Lite – one-knob instrument
#include "../shared/ProcessorBase.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (true, true); }
