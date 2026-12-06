#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Model.h"

// A parameter as the host sees it: normalised 0..1 along the ParamDef's travel (skew, steps); the id is the index
class SynthParam final : public juce::AudioProcessorParameter
{
public:
    explicit SynthParam (const ParamDef& d) : def (d), norm (d.toNormalised (d.def)) {}

    const ParamDef def;

    float getValue() const override { return norm.load(); }
    void setValue (float v) override { norm = v; }
    float getDefaultValue() const override { return def.toNormalised (def.def); }
    juce::String getName (int maxLength) const override { return juce::String::fromUTF8 (def.name.c_str()).substring (0, maxLength); }
    juce::String getLabel() const override { return {}; }
    juce::String getText (float v, int maxLength) const override { return juce::String::fromUTF8 (def.text (def.fromNormalised (v)).c_str()).substring (0, maxLength); }
    float getValueForText (const juce::String& text) const override { return def.toNormalised (def.snap (def.parse (text.toStdString()))); }
    int getNumSteps() const override
    {
        return def.kind == ParamDef::choice ? (int) def.choices.size()
             : def.kind == ParamDef::integer ? (int) (def.max - def.min) + 1
             : juce::AudioProcessor::getDefaultNumParameterSteps();
    }
    bool isDiscrete() const override { return def.kind != ParamDef::real; }

    float units() const { return def.fromNormalised (norm.load()); }

private:
    std::atomic<float> norm;
};

// The plugin: JUCE around the engine (audio thread) and the model (presets, tables, undo, MIDI learn).
// The parameters are SynthParams in Pid order; the engine gets a copy of their values every block.
class SynthPlugin final : public juce::AudioProcessor, public ParamAccess, private juce::Timer
{
public:
    SynthPlugin();
    ~SynthPlugin() override;

    // ParamAccess, for the model (message thread)
    float getNormalised (int index) const override { return param (index).getValue(); }
    void setNormalised (int index, float value) override;

    SynthParam& param (int index) const { return *params[(size_t) index]; }

    // Gestures from the editor's controls
    void beginGesture (int index) { param (index).beginChangeGesture(); }
    void changeDuringGesture (int index, float normalised) { param (index).setValueNotifyingHost (normalised); }
    void endGesture (int index) { param (index).endChangeGesture(); }

    // Notes played on the on-screen or the computer keyboard (velocity 0 = off)
    void sendNote (int note, int velocity);

    // Keys held on the on-screen keyboard or arriving as MIDI, for the keyboard display
    bool isNoteDown (int note) const { return (notesDown[note >> 5].load (std::memory_order_relaxed) >> (note & 31)) & 1u; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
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

    Engine engine;
    std::unique_ptr<Model> model;

private:
    void timerCallback() override;
    void setNoteDown (int note, bool down);

    std::vector<SynthParam*> params;   // owned by the processor
    juce::MidiKeyboardState keyState;     // notes from the editor, merged into the block's MIDI
    MidiList midiList;                    // this block's events
    std::atomic<uint32_t> notesDown[4] {};
    std::atomic<bool> learnedChange[Pid::count] {};   // set by MIDI learn on the audio thread, told to the host on the timer
    bool quiet = true;                    // constructing / restoring: set parameters without telling the host
};
