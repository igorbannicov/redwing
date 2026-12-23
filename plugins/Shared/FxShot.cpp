// The editor of an effect plugin drawn into a PNG without a window on screen: <Name>Shot <out.png> ["Parameter=value" ...]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    if (argc < 2)
        return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> plugin (createPluginFilter());
    for (int i = 2; i < argc; ++i)
    {
        const auto setting = juce::String::fromUTF8 (argv[i]);
        for (auto* p : plugin->getParameters())
            if (p->getName (100) == setting.upToFirstOccurrenceOf ("=", false, false))
                p->setValue (p->getValueForText (setting.fromFirstOccurrenceOf ("=", false, false)));
    }
    plugin->prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorIfNeeded());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), out);
    return 0;
}
