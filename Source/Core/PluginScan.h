#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace daw
{
// Scans the default plugin folders of every registered format plus the extra folders, adding what it finds to the list.
// progress gets the file being scanned and 0..1 and returns false to stop. Plugins that crash or fail to load are returned in
// failed. Returns the number of plugins found by this scan.
int scanForPlugins (juce::AudioPluginFormatManager& formats, juce::KnownPluginList& list, const juce::StringArray& extraFolders,
                    const juce::File& deadMansPedal, const std::function<bool (const juce::String&, float)>& progress,
                    juce::StringArray& failed);
}
