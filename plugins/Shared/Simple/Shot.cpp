// The editor of a small plugin drawn into a PNG without a window on screen: <Name>Shot <out.png>
#include <juce_gui_extra/juce_gui_extra.h>
#include "Processor.h"

int main (int argc, char** argv)
{
    if (argc < 2)
        return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    SHOT_PROCESSOR plugin;
    plugin.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);   // a sample library loads in the background
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), out);
    return 0;
}
