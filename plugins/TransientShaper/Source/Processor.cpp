#include "Processor.h"
#include "Editor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    using PID = ParameterID;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto db = [&] (const char* id, const char* name, float range)
    {
        l.add (std::make_unique<AudioParameterFloat> (PID { id, 1 }, name, NormalisableRange<float> (-range, range, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    };
    db ("attack", "Attack", 15.0f);
    db ("sustain", "Sustain", 15.0f);
    db ("output", "Output", 18.0f);
    l.add (std::make_unique<AudioParameterFloat> (PID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    l.add (std::make_unique<AudioParameterChoice> (PID { "speed", 1 }, "Speed", StringArray { "Fast", "Normal", "Slow" }, 1));
    l.add (std::make_unique<AudioParameterBool> (PID { "clip", 1 }, "Soft clip", false));
    return l;
}
}

TransientShaperProcessor::TransientShaperProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "State", makeLayout())
{
}

void TransientShaperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 1)
        return;
    auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    ares::Params p;
    p.attackDb = value ("attack"); p.sustainDb = value ("sustain"); p.outputDb = value ("output"); p.mix = value ("mix");
    p.speed = (int) value ("speed"); p.clip = value ("clip") > 0.5f;

    if (buffer.getNumChannels() > 1)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples(), p);
    else
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float l = buffer.getSample (0, i), r = l;
            engine.process (&l, &r, 1, p);
            buffer.setSample (0, i, l);
        }
}

juce::AudioProcessorEditor* TransientShaperProcessor::createEditor() { return new TransientShaperEditor (*this); }

void TransientShaperProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TransientShaperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
