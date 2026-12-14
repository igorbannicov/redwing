#pragma once

#include "SamplerProcessor.h"
#include "Soft.h"
#include "../HostKey.h"

namespace db
{
class SamplerEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SamplerEditor (SamplerProcessor&);
    ~SamplerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

private:
    void timerCallback() override;
    void refreshLists();
    void showCatalog();

    SamplerProcessor& proc;
    soft::LookAndFeel look;
    juce::ComboBox libraryBox, presetBox;
    juce::TextButton getButton { "Get samples" }, folderButton { "Folder" };
    juce::Label statusLabel;
    soft::Knob drive { "Drive", soft::orange }, tone { "Tone", soft::orange }, level { "Level", soft::teal };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttach, toneAttach, levelAttach;
    std::vector<LibraryInfo> libs;
    juce::String listSignature;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> screenArea, toneCard, outputCard, infoCard;
    bool wasDark = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplerEditor)
};
}
