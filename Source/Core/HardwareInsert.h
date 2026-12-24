#pragma once

#include "Nodes.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace daw
{
// A place in a plugin chain for real gear: what comes in leaves through an output of the audio device, and what comes back on
// an input goes on down the chain. It is a plugin like any other to the rest of the program (slots, bypass, state, automation).
// The time the sound spends outside is reported as latency, so the graph lines the other tracks up with it.
class HardwareInsert : public juce::AudioPluginInstance
{
public:
    HardwareInsert();

    static juce::PluginDescription description();

    void attach (const RtContext& context) { ctx = &context; }   // before the first block: the engine's transport and device channels

    // Message thread
    bool chosen() const { return send->getIndex() > 0 && comeback->getIndex() > 0; }   // an output and an input are set
    bool usable() const;                 // ... and the device has them. If not, the sound goes past untouched
    juce::String poll();                 // now and then: takes over a new latency; returns what a measurement found, once

    // Audio thread, around the processing of the graph for each block
    void beginBlock() { at = 0; }
    void addSend (juce::AudioBuffer<float>& device);   // puts what goes out on the device's channels

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioPluginInstance::processBlock;

    void fillInPluginDescription (juce::PluginDescription& d) const override { d = description(); }
    const juce::String getName() const override { return "Hardware Insert"; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return false; }   // the window shows the parameters
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    struct Channels { int first = -1, count = 0; };   // count 1: one channel for both sides
    static Channels channelsOf (int choice);
    void updateLatency();
    void measureStep (juce::AudioBuffer<float>& buffer, Channels in);

    const RtContext* ctx = nullptr;
    juce::AudioParameterChoice *send, *comeback;
    juce::AudioParameterFloat *sendDb, *returnDb;
    juce::AudioParameterInt* latency;
    juce::AudioParameterBool* measure;

    juce::AudioBuffer<float> out;        // what goes to the device in this block
    int at = 0;                          // how much of the block is processed: an insert with moving controls runs in pieces

    // The measurement: a while of silence to hear the noise, one click, then the loudest sample that comes back
    int step = -1;                       // samples since it began; -1: none is running
    float noise = 0.0f, loudest = 0.0f;
    int loudestAt = 0;
    static constexpr int nothing = -1, waiting = -2;
    std::atomic<int> found { waiting };  // samples, for poll()
};

// Makes hardware inserts for the plugin loader. There is nothing to scan
class HardwareInsertFormat : public juce::AudioPluginFormat
{
public:
    static constexpr const char* formatName = "Redwing";

    juce::String getName() const override { return formatName; }
    void findAllTypesForFile (juce::OwnedArray<juce::PluginDescription>&, const juce::String&) override {}
    bool fileMightContainThisPluginType (const juce::String& id) override { return id == HardwareInsert::description().fileOrIdentifier; }
    juce::String getNameOfPluginFromIdentifier (const juce::String& id) override { return id; }
    bool pluginNeedsRescanning (const juce::PluginDescription&) override { return false; }
    bool doesPluginStillExist (const juce::PluginDescription&) override { return true; }
    bool canScanForPlugins() const override { return false; }
    bool isTrivialToScan() const override { return true; }
    juce::StringArray searchPathsForPlugins (const juce::FileSearchPath&, bool, bool) override { return {}; }
    juce::FileSearchPath getDefaultLocationsToSearch() override { return {}; }
    bool requiresUnblockedMessageThreadDuringCreation (const juce::PluginDescription&) const override { return false; }

private:
    void createPluginInstance (const juce::PluginDescription&, double, int, PluginCreationCallback callback) override
    {
        callback (std::make_unique<HardwareInsert>(), {});
    }
};
}
