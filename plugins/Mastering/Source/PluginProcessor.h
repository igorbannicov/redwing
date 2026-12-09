#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Dsp/Dither.h"
#include "Dsp/Eq.h"
#include "Dsp/Imager.h"
#include "Dsp/Limiter.h"
#include "Dsp/Loudness.h"
#include "Dsp/Monitor.h"
#include "Dsp/Multiband.h"
#include "Dsp/Reference.h"
#include "Dsp/Saturator.h"
#include "Dsp/TruePeak.h"
#include "Params.h"

class MasteringProcessor : public juce::AudioProcessor
{
public:
    MasteringProcessor();

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Mastering"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- read by the editor ----
    juce::UndoManager undoManager;   // before apvts, which keeps a pointer to it
    juce::AudioProcessorValueTreeState apvts;
    mst::LoudnessMeter inLoud, outLoud;
    mst::Eq eq;
    mst::Multiband multiband;
    mst::Imager imager;
    mst::Saturator saturator;
    mst::Limiter limiter;
    std::atomic<float> correlation { 1.f };      // L/R phase correlation of the signal going into the limiter, -1..1
    std::atomic<float> tpCur[2] { 0.f, 0.f };    // output true peak since the editor last took it (linear)

    void resetMeters() { resetFlag = true; }

    // listening aids: not parameters, not saved, ignored in an offline export
    std::atomic<bool> monBypass { false }, monMatch { false }, monDelta { false }, monRef { false };
    mst::Monitor monitor;
    mst::Reference reference;
    bool loadReference(const juce::File& f);

    // undo: changes made after this call are undone separately from the ones before it
    void newUndoStep();
    void undo();
    void redo();
    void setValues(const std::vector<std::pair<juce::String, float>>& normalised);   // one undo step

    // what the assistant last set (real values, not saved with the session), so it can be applied only partly
    std::vector<std::pair<juce::String, float>> assistantValues;
    float assistantAmount = 1.f;
    void setAssistantAmount(float amount);   // 0..1: tone, dynamics, width and saturation; the loudness settings stay

    // A/B: two sets of settings; switching starts a fresh undo history
    int abSlot() const { return slot; }
    void switchSlot(int to);
    void copyToOtherSlot() { otherSlot = snapshot(); }

    // Master Assistant: records the input (after the trim, before the chain) for up to 20 seconds
    static constexpr int captureSeconds = 20;
    void startCapture() { if (!capturing.load()) { capLen.store(0); capturing.store(true); } }
    void stopCapture() { capturing.store(false); }
    bool isCapturing() const { return capturing.load(); }
    int capturedSamples() const { return capLen.load(std::memory_order_acquire); }
    void copyCapture(std::vector<float>& l, std::vector<float>& r) const;
    void copySpectrumInput(float* dest, int count) const;   // the last `count` output samples (mono)
    double currentSampleRate() const { return sr; }

private:
    float param(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    float eqParam(int b, const char* name) const { return apvts.getRawParameterValue(mst::eqId(b, name))->load(); }
    float bandParam(int b, const char* name) const { return apvts.getRawParameterValue(mst::bandId(b, name))->load(); }

    void processChunk(float* l, float* r, int n);
    std::vector<float> snapshot() const;

    mst::Dither dither;
    std::vector<float> otherSlot;   // normalised values of the slot not in use; empty until it has been used
    int slot = 0;
    int chunkSize = 512;
    double sr = 48000;
    std::atomic<bool> resetFlag { false };
    juce::SmoothedValue<float> trimSm, limGainSm;
    mst::TruePeak outTp[2];
    std::vector<float> capL, capR;
    std::atomic<bool> capturing { false };
    std::atomic<int> capLen { 0 };
    double corrLR = 0, corrLL = 0, corrRR = 0;

    static constexpr int specSize = 16384;
    std::array<float, specSize> specRing {};
    std::atomic<int> specPos { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasteringProcessor)
};
