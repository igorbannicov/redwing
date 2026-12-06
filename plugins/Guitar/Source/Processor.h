#pragma once

#include "Download.h"
#include "Sampler.h"
#include "Tone.h"
#include <juce_audio_processors/juce_audio_processors.h>

class GuitarProcessor final : public juce::AudioProcessor,
                                   private juce::AudioProcessorValueTreeState::Listener,
                                   private juce::AsyncUpdater
{
public:
    GuitarProcessor();
    ~GuitarProcessor() override;

    const juce::String getName() const override { return "Guitar"; }
    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // The guitar samples: where they are and how far the loading has got
    enum class Status { noSamples, loading, ready };
    Status status() const { return statusValue.load(); }
    float loadProgress() const { return progress.load(); }
    juce::File samplesRoot() const;
    static juce::File libraryFolder();   // where the downloaded library goes: Documents\Guitar\Library

    // Downloads the CC0 library (459 MB) into libraryFolder(); startLoad() when it is done
    dg::Downloader downloader;
    void setSamplesRoot (const juce::File&);

    // Starts (re)loading the selected guitar in the background. Message thread only.
    void startLoad();

    juce::AudioProcessorValueTreeState apvts;

private:
    class Loader final : public juce::Thread
    {
    public:
        explicit Loader (GuitarProcessor& p) : Thread ("Guitar samples"), owner (p) {}
        void run() override;
        juce::File root;
        int guitar = 0;

    private:
        GuitarProcessor& owner;
    };

    void parameterChanged (const juce::String& id, float) override { if (id == "guitar") triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { startLoad(); }

    Loader loader { *this };
    std::atomic<bool> cancelLoad { false };
    std::atomic<float> progress { 0.0f };
    std::atomic<Status> statusValue { Status::noSamples };

    // The bank being played (audio thread) and the one just loaded (handed over under the lock; the old bank is freed on the message thread)
    std::shared_ptr<dg::Bank> active, pending;
    juce::SpinLock handOver;
    bool fresh = false;   // `pending` holds a bank the audio thread has not taken yet (under the lock)

    dg::Engine engine;
    dg::Tone tone;
    std::vector<float> mono;
    std::atomic<float>* pGuitar = nullptr;
    std::atomic<float>* pArt = nullptr;
    std::atomic<float>* pLegato = nullptr;
    std::atomic<float>* pNoise = nullptr;
    std::atomic<float>* pCrunch = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pCab = nullptr;
    std::atomic<float>* pLevel = nullptr;
    juce::String loadedKey;   // samples folder + guitar of the last load

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuitarProcessor)
};
