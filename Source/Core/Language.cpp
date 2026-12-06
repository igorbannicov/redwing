#include "Language.h"
#include <BinaryData.h>

namespace daw::language
{
namespace
{
juce::File settingsFile()
{
    const auto moved = juce::SystemStats::getEnvironmentVariable ("DAW_FX_APPDATA", {});   // test runs use their own
    const auto root = moved.isNotEmpty() ? juce::File (moved) : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    return root.getChildFile ("Redwing").getChildFile ("plugins.ini");
}
}

juce::StringArray codes() { return { "en", "ru", "ro", "de", "es", "fr" }; }

juce::StringArray names()
{
    return { "English", juce::String::fromUTF8 ("Русский"), juce::String::fromUTF8 ("Română"), "Deutsch",
             juce::String::fromUTF8 ("Español"), juce::String::fromUTF8 ("Français") };
}

juce::String chosen()
{
    for (auto& line : juce::StringArray::fromLines (settingsFile().loadFileAsString()))
        if (line.trim().startsWithIgnoreCase ("language="))
            return line.fromFirstOccurrenceOf ("=", false, false).trim();
    return {};
}

void choose (const juce::String& code)
{
    settingsFile().getParentDirectory().createDirectory();
    settingsFile().replaceWithText (code.isEmpty() ? juce::String ("[General]\n") : "[General]\nlanguage=" + code + "\n", false, false, "\n");
}

void load()
{
    auto code = chosen();
    if (code.isEmpty())
        code = juce::SystemStats::getUserLanguage().substring (0, 2).toLowerCase();
    int size = 0;
    if (auto* data = BinaryData::getNamedResource ((code + "_txt").toRawUTF8(), size))
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (juce::String::fromUTF8 (data, size), false));
}
}
