// Draws Drums's editor into PNGs without a window on screen: UiShot <dir> [scale]. One picture per page, once the kit has loaded.
#include <juce_gui_extra/juce_gui_extra.h>
#include "../Source/DrumsPlugin.h"
#include "../Source/Ui/Editor.h"

void showStandaloneAudioSettings() {}   // the standalone app only

int main (int argc, char** argv)
{
    if (argc < 2)
        return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (juce::String::fromUTF8 (argv[1]));
    dir.createDirectory();
    const auto scale = argc > 2 ? (float) std::atof (argv[2]) : 1.0f;

    DrumsPlugin plugin;
    if (std::getenv ("DRUMS_DL"))
    {
        plugin.download->start (3);
        std::unique_ptr<juce::AudioProcessorEditor> e (plugin.createEditor());
        for (int i = 0; i < 36000 && (plugin.download->busy() || plugin.core->getLoadedKit() == nullptr); ++i)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
            if (i % 100 == 0) { std::printf ("status: %s | %s\n", plugin.download->status().c_str(), plugin.core->getKitStatus().c_str()); std::fflush (stdout); }
            if (! plugin.download->busy() && i > 6000) break;
        }
    }
    plugin.prepareToPlay (48000.0, 512);
    for (int i = 0; i < 600 && plugin.core->getLoadedKit() == nullptr; ++i)   // up to a minute for the kit
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    }
    std::printf ("kit: %s\n", plugin.core->getKitStatus().c_str());

    // A snare hit through processBlock: the notes, the buses and the state must reach the core
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        for (int block = 0; block < 100; ++block)
        {
            buffer.clear();
            midi.clear();
            if (block == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 38, (juce::uint8) 100), 10);
            plugin.processBlock (buffer, midi);
            peak = std::max (peak, buffer.getMagnitude (0, 512));
        }
        std::printf ("snare peak: %.3f\n", peak);
        juce::MemoryBlock state;
        plugin.getStateInformation (state);
        plugin.setStateInformation (state.getData(), (int) state.getSize());
        std::printf ("state: %d bytes\n", (int) state.getSize());
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());
    editor->setSize ((int) (Editor::baseWidth * scale), (int) (Hud::windowHeight (Editor::baseHeight) * scale));
    auto* ed = dynamic_cast<Editor*> (editor.get());
    const char* pages[] { "kit", "mixer", "grooves", "map" };
    for (int p = 0; p < 4; ++p)
    {
        ed->showPage (p);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (juce::String (pages[p]) + ".png"));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    }
    ed->showAbout();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    {
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile ("about.png"));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    }
    editor.reset();
    return 0;
}
