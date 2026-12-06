#pragma once

#include "Processor.h"
#include "Soft.h"
#include "../../Shared/HostKey.h"

class GuitarEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GuitarEditor (GuitarProcessor&);
    ~GuitarEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

private:
    void timerCallback() override;
    void showSamplesMenu();

    GuitarProcessor& proc;
    soft::LookAndFeel look;
    juce::ComboBox guitarBox, artBox;
    juce::ToggleButton legatoButton { "Legato hammer-on" }, cabButton { "Cabinet" };
    juce::TextButton getButton { "Get samples" }, folderButton { "Folder" };
    juce::Label statusLabel;
    soft::Knob noise { "String noise", soft::blue }, crunch { "Crunch", soft::orange }, tone { "Tone", soft::orange }, level { "Level", soft::teal };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> guitarAttach, artAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> legatoAttach, cabAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> noiseAttach, crunchAttach, toneAttach, levelAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> screenArea, playingCard, ampCard, outputCard;
    bool wasDark = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuitarEditor)
};
