#pragma once

#include "Fade.h"
#include "Media.h"
#include "Model.h"
#include "RtSnapshot.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <bitset>
#include <cmath>

namespace daw
{
// Shared state the audio thread reads: where the transport is and what the device delivers this block
struct RtContext
{
    std::atomic<juce::int64> pos { 0 };   // samples
    std::atomic<bool> playing { false };
    std::atomic<bool> monitor { true };
    double sampleRate = 48000.0;
    const float* const* input = nullptr;
    int numInputs = 0;
    // what the device has; set while no block is running
    int deviceInputs = 0, deviceOutputs = 2;
    int roundTrip = 0;   // samples from an output back to an input, as the device reports them
};

struct ClipRT
{
    Clip::Type type = Clip::Type::audio;
    juce::int64 start = 0, end = 0;   // samples
    double offset = 0.0;              // seconds into the source file at the clip start
    float gain = 1.0f;
    juce::int64 fadeIn = 0, fadeOut = 0;
    bool crossfadeIn = false, crossfadeOut = false;   // the fade is a crossfade with a neighbour: equal-power curve
    int fadeInShape = 0, fadeOutShape = 0;
    bool lowPassIn = false, lowPassOut = false;
    bool loop = false;                // audio: the source file repeats past its end
    juce::uint64 id = 0;
    std::shared_ptr<Media> media;
    struct NoteRT { juce::int64 on, off; int note, velocity; };
    std::vector<NoteRT> notes;
    struct CcRT { juce::int64 at; int controller, value; };
    std::vector<CcRT> ccs;
};

struct TrackRT
{
    std::vector<ClipRT> clips;
};

// Too loud for the fuse (a NaN counts as too loud)
inline bool overLimit (const juce::AudioBuffer<float>& buffer, float limit)
{
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const auto* d = buffer.getReadPointer (c);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! (std::abs (d[i]) <= limit))
                return true;
    }
    return false;
}

class NodeBase : public juce::AudioProcessor
{
public:
    using juce::AudioProcessor::AudioProcessor;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

// Plays the clips of a track (audio into the buffer, MIDI notes into the MIDI buffer) and passes live input/MIDI of an armed track
class TrackPlayer : public NodeBase
{
public:
    explicit TrackPlayer (RtContext& c);

    const juce::String getName() const override { return "Track"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void prepareToPlay (double sr, int) override { midiIn.reset (sr); }

    RtSnapshot<TrackRT> snapshot;
    std::atomic<bool> armed { false };
    std::atomic<int> inputChannel { 0 };
    std::atomic<bool> inputStereo { false };
    std::atomic<int> moreInputs { 0 };                 // further monitored inputs: how many, and which
    std::atomic<int> moreChannel[maxInputTaps - 1] {};
    std::atomic<bool> moreStereo[maxInputTaps - 1] {};
    std::atomic<bool> inputMidi { false };   // recording input is MIDI (otherwise audio)
    juce::MidiMessageCollector midiIn;

private:
    void releaseHeld (juce::MidiBuffer&);

    struct LowPassState
    {
        juce::uint64 id = 0;
        juce::int64 lastSample = -2;
        float z[2] { 0.0f, 0.0f };
    };
    LowPassState* lowPassFor (juce::uint64 id);

    RtContext& ctx;
    LowPassState lowPass[16];
    int lowPassNext = 0;
    bool wasPlaying = false;
    juce::int64 expected = 0;
    std::bitset<128> held;
};

// Volume, balance, mute/solo and a peak meter
class Strip : public NodeBase
{
public:
    Strip() : NodeBase (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo())) {}

    const juce::String getName() const override { return "Strip"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void prepareToPlay (double sr, int) override { rate = sr; }

    // Bell cuts before the tap and the fader (the mix doctor's EQ): a band with a gain of 0 does nothing
    struct EqParams { std::atomic<float> freq { 1000.0f }, gain { 0.0f }, q { 1.0f }; };
    EqParams eq[maxEqBands];

    std::atomic<float> volume { 1.0f }, pan { 0.0f }, audible { 1.0f };
    std::atomic<float> autoGain { 1.0f }, autoPan { 0.0f }, autoMute { 0.0f };   // from the automation envelopes, on top of the fader
    std::atomic<juce::AudioBuffer<float>*> tap { nullptr };   // a render copies what comes in here (before the fader) to this
    std::atomic<bool> overrideVolume { false }, overridePan { false };           // ... or instead of it (Read, Touch, Latch, Write)
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };
    // The LFOs of the track (the engine's modulation sinks write them between the pieces of a block): on top of the fader and the pan knob
    std::atomic<float> modGain { 1.0f }, modPan { 0.0f };
    std::atomic<int> tapOffset { 0 };            // where in the block the piece being processed starts, for the tap
    std::atomic<float> blockPeak { 0.0f };       // the loudest sample since the engine last took it: what other tracks follow
    // The safety fuse: a level (linear, 0 = off) above which the strip goes silent and stays so until blown is cleared
    std::atomic<float> fuse { 0.0f };
    std::atomic<bool> blown { false };

private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float x1[2] {}, x2[2] {}, y1[2] {}, y2[2] {};
        float seenFreq = -1.0f, seenGain = 0.0f, seenQ = 0.0f;
    };
    Biquad bands[maxEqBands];
    double rate = 48000.0;
    float lastL = 1.0f, lastR = 1.0f;
};

// The level of a send, smoothed
class SendGain : public NodeBase
{
public:
    SendGain() : NodeBase (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo())) {}

    const juce::String getName() const override { return "Send"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const float g = gain.load(), p = pan.load();
        const float gl = g * juce::jmin (1.0f, 1.0f - p), gr = g * juce::jmin (1.0f, 1.0f + p);   // balance
        const int n = buffer.getNumSamples();
        buffer.applyGainRamp (0, 0, n, lastL, gl);
        if (buffer.getNumChannels() > 1)
            buffer.applyGainRamp (1, 0, n, lastR, gr);
        lastL = gl;
        lastR = gr;
    }

    std::atomic<float> gain { 1.0f }, pan { 0.0f };

private:
    float lastL = 1.0f, lastR = 1.0f;
};
}
