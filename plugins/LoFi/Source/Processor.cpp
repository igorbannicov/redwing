#include "Processor.h"
#include "Editor.h"

namespace
{
const char* const typeIds[decay::numTypes] = { "stutter", "reverse", "crush", "stop", "gate" };
const char* const typeNames[decay::numTypes] = { "Stutter", "Reverse", "Bit crush", "Tape stop", "Gate" };

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    using PID = ParameterID;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto twoDecimals = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); });
    auto unit = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (PID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def, twoDecimals));
    };
    unit ("vinyl", "Vinyl", 0.2f);
    unit ("crackle", "Crackle", 0.2f);
    unit ("wow", "Wow", 0.15f);
    unit ("warp", "Warp", 0.2f);
    unit ("tone", "Tone", 0.8f);
    unit ("glitch", "Glitch", 0.3f);
    unit ("chaos", "Chaos", 0.4f);
    unit ("mix", "Mix", 1.0f);
    l.add (std::make_unique<AudioParameterFloat> (PID { "level", 1 }, "Level", NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterInt> (PID { "seed", 1 }, "Seed", 0, 999, 1));
    l.add (std::make_unique<AudioParameterBool> (PID { "sync", 1 }, "Sync", true));
    for (int k = 0; k < decay::numTypes; ++k)
        l.add (std::make_unique<AudioParameterBool> (PID { typeIds[k], 1 }, typeNames[k], true));
    return l;
}
}

LoFiProcessor::LoFiProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "State", makeLayout())
{
    pVinyl = apvts.getRawParameterValue ("vinyl");
    pCrackle = apvts.getRawParameterValue ("crackle");
    pGlitch = apvts.getRawParameterValue ("glitch");
    pWarp = apvts.getRawParameterValue ("warp");
    pChaos = apvts.getRawParameterValue ("chaos");
    pWow = apvts.getRawParameterValue ("wow");
    pTone = apvts.getRawParameterValue ("tone");
    pMix = apvts.getRawParameterValue ("mix");
    pLevel = apvts.getRawParameterValue ("level");
    pSeed = apvts.getRawParameterValue ("seed");
    pSync = apvts.getRawParameterValue ("sync");
    for (int k = 0; k < decay::numTypes; ++k)
        pType[k] = apvts.getRawParameterValue (typeIds[k]);
}

decay::Params LoFiProcessor::currentParams() const
{
    decay::Params p;
    p.vinyl = *pVinyl; p.crackle = *pCrackle; p.glitch = *pGlitch; p.warp = *pWarp; p.chaos = *pChaos; p.wow = *pWow;
    p.tone = *pTone; p.mix = *pMix; p.levelDb = *pLevel; p.seed = (int) *pSeed; p.sync = *pSync > 0.5f;
    for (int k = 0; k < decay::numTypes; ++k)
        p.on[k] = *pType[k] > 0.5f;
    return p;
}

void LoFiProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (engine.latency());
    wasPlaying = false;
}

void LoFiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;

    double ppq = 0.0, bpm = 120.0;
    bool host = false, playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition())
            {
                ppq = *q;
                host = playing;
            }
            if (auto b = pos->getBpm())
                bpm = *b;
        }
    if (playing && ! wasPlaying)
        engine.reset();   // playback starts: the same seed gives the same glitches every time
    wasPlaying = playing;

    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, currentParams(), ppq, bpm, host);
}

juce::AudioProcessorEditor* LoFiProcessor::createEditor() { return new LoFiEditor (*this); }

void LoFiProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void LoFiProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
