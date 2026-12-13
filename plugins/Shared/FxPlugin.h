#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Effect.h"

// A parameter of an effect as the host sees it: normalised 0..1 along the ParamDef's travel (skew, steps)
class FxParam final : public juce::AudioProcessorParameter
{
public:
    explicit FxParam (const ParamDef& d) : def (d), norm (d.toNormalised (d.def)) {}

    const ParamDef def;

    float getValue() const override { return norm.load(); }
    void setValue (float v) override { norm = v; }
    float getDefaultValue() const override { return def.toNormalised (def.def); }
    juce::String getName (int maxLength) const override { return juce::String::fromUTF8 (def.name.c_str()).substring (0, maxLength); }
    juce::String getLabel() const override { return juce::String::fromUTF8 (def.unit.c_str()); }
    juce::String getText (float v, int maxLength) const override { return juce::String::fromUTF8 (def.text (def.fromNormalised (v)).c_str()).substring (0, maxLength); }
    float getValueForText (const juce::String& text) const override
    {
        for (size_t i = 0; i < def.labels.size(); ++i)
            if (text.equalsIgnoreCase (juce::String::fromUTF8 (def.labels[i].c_str())))
                return def.toNormalised ((float) i);
        if (def.kind == ParamDef::boolean)
            return text.equalsIgnoreCase ("on") || text.getFloatValue() >= 0.5f ? 1.0f : 0.0f;
        return def.toNormalised (def.snap (text.getFloatValue()));
    }
    int getNumSteps() const override
    {
        return def.kind == ParamDef::boolean ? 2 : def.kind == ParamDef::integer ? (int) (def.max - def.min) + 1 : juce::AudioProcessor::getDefaultNumParameterSteps();
    }
    bool isDiscrete() const override { return def.kind != ParamDef::real; }
    bool isBoolean() const override { return def.kind == ParamDef::boolean; }

    float units() const { return def.fromNormalised (norm.load()); }

private:
    std::atomic<float> norm;
};

// Every effect plugin is this class: JUCE around an Effect (guitar mono or stereo in, stereo out; with
// DAW_FX_SIDECHAIN also a mono sidechain input). The plugin's own source defines createEffect() and buildUi().
class FxPlugin final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    FxPlugin();

    std::unique_ptr<Effect> fx;
    DualMono dual;   // for a stereo input to an effect that dualMono()

    FxParam& param (int index) const { return *params[(size_t) index]; }
    float value (int index) const { return param (index).units(); }
    void set (int index, float units);   // message thread: one complete change, told to the host

    void beginGesture (int index) { param (index).beginChangeGesture(); }
    void changeDuringGesture (int index, float normalised) { param (index).setValueNotifyingHost (normalised); }
    void endGesture (int index) { param (index).endChangeGesture(); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    static BusesProperties buses();

    std::vector<FxParam*> params;   // owned by the processor
    std::vector<float> values;
    std::vector<float> sidechainCopy;
    bool hasSidechain = false;

private:
    void handleAsyncUpdate() override { setLatencySamples (fx->latency()); }
};

class FxUi;
// Each plugin's UI: lays out its controls on the editor
void buildUi (FxUi&);
