#pragma once

#include "Processor.h"
#include "Soft.h"
#include "../../Shared/HostKey.h"

class TransientShaperEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TransientShaperEditor (TransientShaperProcessor&);
    ~TransientShaperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

private:
    void timerCallback() override;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    TransientShaperProcessor& proc;
    soft::LookAndFeel look;
    soft::Knob attack { "Attack", soft::orange }, sustain { "Sustain", soft::orange }, output { "Output", soft::orange }, mix { "Mix", soft::orange };
    juce::TextButton speedButtons[3], clipButton { "Soft clip" };
    std::unique_ptr<juce::ParameterAttachment> speedAttach;
    std::vector<std::unique_ptr<SA>> sliderAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> clipAttach;
    juce::Rectangle<float> screenArea, shapeCard, outputCard;
    bool wasDark = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransientShaperEditor)
};
