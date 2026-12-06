#include "PluginScan.h"

namespace daw
{
int scanForPlugins (juce::AudioPluginFormatManager& formats, juce::KnownPluginList& list, const juce::StringArray& extraFolders,
                    const juce::File& deadMansPedal, const std::function<bool (const juce::String&, float)>& progress,
                    juce::StringArray& failed)
{
    const int before = list.getNumTypes();
    const int numFormats = formats.getNumFormats();

    for (int f = 0; f < numFormats; ++f)
    {
        auto& format = *formats.getFormat (f);
        auto path = format.getDefaultLocationsToSearch();
        for (auto& folder : extraFolders)
            if (juce::File (folder).isDirectory())
                path.addIfNotAlreadyThere (juce::File (folder));

        juce::PluginDirectoryScanner scanner (list, format, path, true, deadMansPedal, true);
        juce::String name;
        bool go = true;
        while (go && scanner.scanNextFile (true, name))
            go = ! progress || progress (name, (scanner.getProgress() + (float) f) / (float) numFormats);
        failed.addArray (scanner.getFailedFiles());
        if (! go)
            break;
    }
    return list.getNumTypes() - before;
}
}
