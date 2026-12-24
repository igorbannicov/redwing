#include "HardwareInsert.h"

namespace daw
{
namespace
{
constexpr int numPairs = 16, numSingles = 32;
constexpr double quietSeconds = 0.1, listenSeconds = 1.0;
constexpr float clickLevel = 0.5f;

// "Off", then the pairs, then the single channels
juce::StringArray channelNames()
{
    juce::StringArray names { "Off" };
    for (int i = 0; i < numPairs; ++i)
        names.add (juce::String (2 * i + 1) + "/" + juce::String (2 * i + 2));
    for (int i = 0; i < numSingles; ++i)
        names.add (juce::String (i + 1));
    return names;
}
}

HardwareInsert::Channels HardwareInsert::channelsOf (int choice)
{
    if (choice <= 0)
        return {};
    if (choice <= numPairs)
        return { 2 * (choice - 1), 2 };
    return { choice - numPairs - 1, 1 };
}

HardwareInsert::HardwareInsert()
    : AudioPluginInstance (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo()))
{
    const auto add = [this] (auto parameter)
    {
        auto* p = parameter.get();
        addHostedParameter (std::move (parameter));
        return p;
    };
    const auto db = juce::NormalisableRange<float> (-40.0f, 24.0f, 0.1f);
    const auto level = juce::AudioParameterFloatAttributes().withLabel ("dB");
    const auto fixed = juce::AudioParameterChoiceAttributes().withAutomatable (false);
    send = add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("send", 1), "Send to output", channelNames(), 0, fixed));
    comeback = add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("return", 1), "Return from input", channelNames(), 0, fixed));
    sendDb = add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID ("sendDb", 1), "Send level", db, 0.0f, level));
    returnDb = add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID ("returnDb", 1), "Return level", db, 0.0f, level));
    latency = add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID ("latency", 1), "Latency (0: as the device says)", 0, 48000, 0,
                                                              juce::AudioParameterIntAttributes().withLabel ("samples").withAutomatable (false)));
    measure = add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("measure", 1), "Measure the latency", false,
                                                               juce::AudioParameterBoolAttributes().withAutomatable (false)));
}

juce::PluginDescription HardwareInsert::description()
{
    juce::PluginDescription d;
    d.name = d.descriptiveName = "Hardware Insert";
    d.pluginFormatName = HardwareInsertFormat::formatName;
    d.category = "Utility";
    d.manufacturerName = "DarkRooms";
    d.version = "1.0";
    d.fileOrIdentifier = "hardware-insert";
    d.uniqueId = d.deprecatedUid = 0x48574931;
    d.numInputChannels = d.numOutputChannels = 2;
    return d;
}

bool HardwareInsert::isBusesLayoutSupported (const BusesLayout& layout) const
{
    return layout.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

bool HardwareInsert::usable() const
{
    const auto to = channelsOf (send->getIndex()), from = channelsOf (comeback->getIndex());
    return ctx != nullptr && to.count > 0 && from.count > 0 && to.first + to.count <= ctx->deviceOutputs && from.first + from.count <= ctx->deviceInputs;
}

void HardwareInsert::updateLatency()
{
    setLatencySamples (! usable() ? 0 : latency->get() > 0 ? latency->get() : ctx->roundTrip);
}

juce::String HardwareInsert::poll()
{
    juce::String text;
    if (measure->get() && ! usable())
    {
        *measure = false;
        text = TRANS ("Hardware Insert: choose an output and an input that the audio device has first.");
    }
    else if (const int samples = found.exchange (waiting); samples != waiting)
    {
        *measure = false;
        if (samples == nothing)
            text = TRANS ("Hardware Insert: nothing came back. Check the cables, the levels and the chosen channels.");
        else
        {
            *latency = juce::jlimit (1, latency->getRange().getEnd(), samples);
            text = TRANS ("Hardware Insert: the sound comes back after ") + juce::String (samples) + TRANS (" samples (")
                   + juce::String (samples * 1000.0 / getSampleRate(), 1) + TRANS (" ms). The other tracks wait for it.");
        }
    }
    updateLatency();
    return text;
}

void HardwareInsert::prepareToPlay (double, int maxBlock)
{
    out.setSize (2, maxBlock);
    out.clear();
    at = 0;
    step = -1;
    updateLatency();
}

void HardwareInsert::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int n = buffer.getNumSamples(), start = at;
    at += n;
    const auto to = channelsOf (send->getIndex()), from = channelsOf (comeback->getIndex());
    if (ctx == nullptr || to.count == 0 || from.count == 0 || to.first + to.count > ctx->deviceOutputs || from.first + from.count > ctx->deviceInputs
        || start + n > out.getNumSamples())
        return;   // the sound goes past untouched

    const float sent = juce::Decibels::decibelsToGain (sendDb->get()), back = juce::Decibels::decibelsToGain (returnDb->get());
    if (measure->get() && found.load() == waiting)
        measureStep (buffer, from);
    else
    {
        step = -1;
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, start, buffer, ch, 0, n);
    }
    out.applyGain (start, n, sent);

    for (int ch = 0; ch < 2; ++ch)
        if (const int in = from.first + (from.count == 2 ? ch : 0); ctx->input != nullptr && in < ctx->numInputs)
            juce::FloatVectorOperations::copyWithMultiply (buffer.getWritePointer (ch), ctx->input[in] + start, back, n);
        else
            buffer.clear (ch, 0, n);
}

void HardwareInsert::measureStep (juce::AudioBuffer<float>& buffer, Channels in)
{
    const int n = buffer.getNumSamples(), start = at - n;
    const int click = (int) (quietSeconds * getSampleRate()), end = click + (int) (listenSeconds * getSampleRate());
    if (step < 0)
    {
        step = 0;
        noise = loudest = 0.0f;
    }
    out.clear (start, n);
    for (int i = 0; i < n && step < end; ++i, ++step)
    {
        if (step == click)
            for (int ch = 0; ch < 2; ++ch)
                out.setSample (ch, start + i, clickLevel);
        float heard = 0.0f;
        for (int ch = in.first; ch < in.first + in.count; ++ch)
            if (ctx->input != nullptr && ch < ctx->numInputs)
                heard = juce::jmax (heard, std::abs (ctx->input[ch][start + i]));
        if (step < click)
            noise = juce::jmax (noise, heard);
        else if (heard > loudest)
        {
            loudest = heard;
            loudestAt = step - click;
        }
    }
    if (step >= end)
    {
        step = -1;
        found = loudest > juce::jmax (0.001f, noise * 4.0f) ? loudestAt : nothing;
    }
}

void HardwareInsert::addSend (juce::AudioBuffer<float>& device)
{
    const int n = juce::jmin (at, device.getNumSamples());   // nothing when the insert is not in the graph (bypassed)
    at = 0;
    const auto to = channelsOf (send->getIndex());
    if (n == 0 || to.count == 0 || channelsOf (comeback->getIndex()).count == 0 || to.first + to.count > device.getNumChannels())
        return;
    for (int ch = 0; ch < 2; ++ch)
        device.addFrom (to.first + (to.count == 2 ? ch : 0), 0, out, ch, 0, n, to.count == 2 ? 1.0f : 0.5f);
}

void HardwareInsert::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement xml ("HardwareInsert");
    for (auto* p : getParameters())
        if (auto* hosted = dynamic_cast<juce::RangedAudioParameter*> (p); hosted != nullptr && p != measure)
            xml.setAttribute (hosted->getParameterID(), (double) hosted->convertFrom0to1 (hosted->getValue()));
    copyXmlToBinary (xml, block);
}

void HardwareInsert::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        for (auto* p : getParameters())
            if (auto* hosted = dynamic_cast<juce::RangedAudioParameter*> (p); hosted != nullptr && xml->hasAttribute (hosted->getParameterID()))
                hosted->setValueNotifyingHost (hosted->convertTo0to1 ((float) xml->getDoubleAttribute (hosted->getParameterID())));
    updateLatency();
}
}
