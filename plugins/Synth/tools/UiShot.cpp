// Draws Synth's editor into PNGs without a window on screen: UiShot <dir> [scale]. One picture per page, one with the
// preset browser open, after a note through processBlock.
#include <juce_gui_extra/juce_gui_extra.h>
#include "../Source/SynthPlugin.h"
#include "../Source/Ui/Editor.h"

int main (int argc, char** argv)
{
    if (argc < 2)
        return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (juce::String::fromUTF8 (argv[1]));
    dir.createDirectory();
    const auto scale = argc > 2 ? (float) std::atof (argv[2]) : 1.0f;

    SynthPlugin plugin;
    plugin.prepareToPlay (48000.0, 512);

    // A chord through processBlock: the notes, the parameters and the state must reach the engine
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        for (int block = 0; block < 100; ++block)
        {
            buffer.clear();
            midi.clear();
            if (block == 0)
                for (auto note : { 60, 63, 67 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 10);
            plugin.processBlock (buffer, midi);
            peak = std::max (peak, buffer.getMagnitude (0, 512));
        }
        std::printf ("chord peak: %.3f\n", peak);
        juce::MemoryBlock state;
        plugin.getStateInformation (state);
        plugin.setStateInformation (state.getData(), (int) state.getSize());
        std::printf ("state: %d bytes\n", (int) state.getSize());
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());
    editor->setSize ((int) (Editor::baseWidth * scale), (int) (Hud::windowHeight (Editor::baseHeight) * scale));
    auto* ed = dynamic_cast<Editor*> (editor.get());
    auto shot = [&] (const char* name)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (juce::String (name) + ".png"));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    };
    const char* pages[] { "synth", "mod", "arp", "fx" };
    for (int p = 0; p < 4; ++p)
    {
        ed->showPage (p);
        shot (pages[p]);
    }
    ed->showPage (0);
    ed->toggleBrowser();
    shot ("browser");
    editor.reset();
    return 0;
}
