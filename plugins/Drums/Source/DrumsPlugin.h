#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Core.h"
#include "Ui/KitDownload.h"

// A parameter as the host sees it: normalised 0..1 along the ParamDef's travel (skew, steps); the id is the index
class DrumsParam final : public juce::AudioProcessorParameter
{
public:
    explicit DrumsParam (const ParamDef& d) : def (d), norm (d.toNormalised (d.def)) {}

    const ParamDef def;

    float getValue() const override { return norm.load(); }
    void setValue (float v) override { norm = v; }
    float getDefaultValue() const override { return def.toNormalised (def.def); }
    juce::String getName (int maxLength) const override { return juce::String::fromUTF8 (def.name.c_str()).substring (0, maxLength); }
    juce::String getLabel() const override { return juce::String::fromUTF8 (def.unit.c_str()); }
    juce::String getText (float v, int maxLength) const override { return juce::String::fromUTF8 (def.text (def.fromNormalised (v)).c_str()).substring (0, maxLength); }
    float getValueForText (const juce::String& text) const override { return def.toNormalised (def.snap (def.parse (text.toStdString()))); }
    int getNumSteps() const override
    {
        return def.kind == ParamDef::boolean ? 2 : def.kind == ParamDef::choice ? (int) def.choices.size() : juce::AudioProcessor::getDefaultNumParameterSteps();
    }
    bool isDiscrete() const override { return def.kind != ParamDef::real; }
    bool isBoolean() const override { return def.kind == ParamDef::boolean; }

    float units() const { return def.fromNormalised (norm.load()); }

private:
    std::atomic<float> norm;
};

// The plugin: JUCE around the core. The parameters are DrumsParams in Pid order; the core reads them through ParamAccess.
// Outputs: Main plus up to 8 stereo aux outs ("Out 2".."Out 9", off until the host enables them).
class DrumsPlugin final : public juce::AudioProcessor, public ParamAccess, private juce::Timer
{
public:
    DrumsPlugin();
    ~DrumsPlugin() override;

    // ParamAccess
    float get (int index) const override { return param (index).units(); }
    void set (int index, float value) override;

    DrumsParam& param (int index) const { return *params[(size_t) index]; }

    // Gestures from the editor's controls (normalised values)
    void beginGesture (int index) { param (index).beginChangeGesture(); }
    void changeDuringGesture (int index, float normalised) { param (index).setValueNotifyingHost (normalised); }
    void endGesture (int index) { param (index).endChangeGesture(); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    std::optional<juce::String> getNameForMidiNoteNumber (int note, int channel) override;

    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    std::unique_ptr<DrumsCore> core;
    juce::SharedResourcePointer<KitDownload> download;

private:
    static BusesProperties buses();
    void timerCallback() override { core->idle(); }

    std::vector<DrumsParam*> params;   // owned by the processor
    std::array<NoteIn, 512> notes {};  // this block's note-ons
    bool quiet = true;                 // constructing / restoring: set parameters without telling the host
};
