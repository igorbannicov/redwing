#pragma once

#include "Dsp.h"
#include <juce_audio_processors/juce_audio_processors.h>

class LoFiProcessor final : public juce::AudioProcessor
{
public:
    LoFiProcessor();

    const juce::String getName() const override { return "Lo-Fi"; }
    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    decay::Params currentParams() const;

    juce::AudioProcessorValueTreeState apvts;
    decay::Engine engine;

private:
    std::atomic<float>* pVinyl, *pCrackle, *pGlitch, *pWarp, *pChaos, *pWow, *pTone, *pMix, *pLevel, *pSeed, *pSync;
    std::atomic<float>* pType[decay::numTypes];
    bool wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoFiProcessor)
};
