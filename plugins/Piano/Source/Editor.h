#pragma once

#include "Processor.h"
#include "Soft.h"
#include "../../Shared/HostKey.h"

class PianoEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PianoEditor (PianoProcessor&);
    ~PianoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

private:
    void timerCallback() override;
    void refreshLists();
    void showCatalog();

    PianoProcessor& proc;
    soft::LookAndFeel look;
    juce::ComboBox libraryBox, presetBox;
    juce::TextButton getButton { "Get samples" }, folderButton { "Folder" };
    juce::Label statusLabel;
    soft::Knob drive { "Drive", soft::orange }, tone { "Tone", soft::orange }, level { "Level", soft::teal };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttach, toneAttach, levelAttach;
    std::vector<db::LibraryInfo> libs;
    juce::String listSignature;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> screenArea, toneCard, outputCard, infoCard;
    bool wasDark = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoEditor)
};
