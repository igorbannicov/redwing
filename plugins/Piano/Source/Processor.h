#pragma once

#include "Engine.h"
#include "Tone.h"
#include <juce_audio_processors/juce_audio_processors.h>

class PianoProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    PianoProcessor();
    ~PianoProcessor() override;

    const juce::String getName() const override { return "Piano"; }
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

    // Libraries: the installed ones, what is chosen, how the loading goes
    enum class Status { noLibraries, loading, ready };
    Status status() const { return statusValue.load(); }
    float loadProgress() const { return progress.load(); }
    int loadedMegabytes() const { return megabytes.load(); }
    int missingSamples() const { return missing.load(); }

    juce::File librariesRoot() const;
    void setLibrariesRoot (const juce::File&);
    std::vector<db::LibraryInfo> libraries() const { return db::scanLibraries (librariesRoot()); }
    juce::String selectedLibrary() const { return apvts.state.getProperty ("library").toString(); }
    juce::String selectedPreset() const { return apvts.state.getProperty ("preset").toString(); }   // the SFZ file, relative to the library folder

    // Chooses a library and preset and loads it in the background. Message thread only.
    void select (const juce::String& library, const juce::String& presetFile);
    void startLoad();

    // Downloads a catalog library; select() it when it is done
    db::Downloader downloader;

    juce::AudioProcessorValueTreeState apvts;

private:
    class Loader final : public juce::Thread
    {
    public:
        explicit Loader (PianoProcessor& p) : Thread ("Piano samples"), owner (p) {}
        void run() override;
        juce::File preset, library;

    private:
        PianoProcessor& owner;
    };

    void handleAsyncUpdate() override { startLoad(); }

    Loader loader { *this };
    std::atomic<bool> cancelLoad { false };
    std::atomic<float> progress { 0.0f };
    std::atomic<int> megabytes { 0 }, missing { 0 };
    std::atomic<Status> statusValue { Status::noLibraries };

    // The bank being played (audio thread) and the one just loaded (handed over under the lock; an old bank is freed on the loader thread)
    std::shared_ptr<db::Bank> active, pending;
    juce::SpinLock handOver;
    bool fresh = false;

    db::Engine engine;
    db::Tone tone;
    std::vector<float> left, right;
    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pLevel = nullptr;
    juce::String loadedKey;   // preset file of the last load

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoProcessor)
};
