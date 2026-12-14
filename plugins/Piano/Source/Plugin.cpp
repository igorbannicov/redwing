#include "SamplerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new db::SamplerProcessor(); }
