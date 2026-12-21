#pragma once

#include "Processor.h"
#include "Soft.h"
#include "../../Shared/HostKey.h"

class LoFiEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoFiEditor (LoFiProcessor&);
    ~LoFiEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

private:
    void timerCallback() override;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    LoFiProcessor& proc;
    soft::LookAndFeel look;
    soft::Knob vinyl { "Vinyl", soft::pink }, crackle { "Crackle", soft::pink }, wow { "Wow", soft::pink }, warp { "Warp", soft::pink }, tone { "Tone", soft::pink },
        glitch { "Glitch", soft::pink }, chaos { "Chaos", soft::pink }, mix { "Mix", soft::pink }, level { "Level", soft::pink };
    juce::TextButton typeButtons[decay::numTypes], syncButton { "Sync" }, rerollButton { "Reroll" };
    std::vector<std::unique_ptr<SA>> sliderAttach;
    std::vector<std::unique_ptr<BA>> buttonAttach;
    juce::Rectangle<float> screenArea, vinylCard, glitchCard, outputCard;
    juce::String status;
    bool wasDark = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoFiEditor)
};
