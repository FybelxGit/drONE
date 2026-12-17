// drONE – instrument (VST3i / AU / Standalone)
#include "../shared/ProcessorBase.h"

#ifndef DRONE_SERIES
 #define DRONE_SERIES 0   // 0 Analog, 1 Ink, 2 Mythic (set per target in CMakeLists.txt)
#endif

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new drone::ProcessorBase (true, false, (drone::Series) DRONE_SERIES); }
