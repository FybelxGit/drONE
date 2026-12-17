// drONE FX – audio effect (VST3 / AU)
#include "../shared/ProcessorBase.h"

#ifndef DRONE_SERIES
 #define DRONE_SERIES 0   // 0 Analog, 1 Ink, 2 Mythic (set per target in CMakeLists.txt)
#endif

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (false, false, (drone::Series) DRONE_SERIES); }
