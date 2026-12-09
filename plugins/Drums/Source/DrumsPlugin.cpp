#include "DrumsPlugin.h"
#include "Ui/Editor.h"

juce::AudioProcessor::BusesProperties DrumsPlugin::buses()
{
    auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (int i = 1; i < DrumsCore::maxBuses; ++i)
        b = b.withOutput ("Out " + juce::String (i + 1), juce::AudioChannelSet::stereo(), false);
    return b;
}

DrumsPlugin::DrumsPlugin() : AudioProcessor (buses())
{
    for (int i = 0; i < Pid::count; ++i)
    {
        params.push_back (new DrumsParam (Params::def (i)));
        addParameter (params.back());
    }

    core = std::make_unique<DrumsCore> (*this);   // starts loading the default kit
    quiet = false;
    startTimerHz (30);
}

DrumsPlugin::~DrumsPlugin()
{
    stopTimer();
    core.reset();   // stops a kit loader that may still be setting parameters
}

bool DrumsPlugin::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (const auto& out : layouts.outputBuses)
        if (! out.isDisabled() && out != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

void DrumsPlugin::set (int index, float value)
{
    auto& p = param (index);
    const auto normalised = p.def.toNormalised (p.def.snap (value));
    if (quiet)
    {
        p.setValue (normalised);
        return;
    }

    p.beginChangeGesture();
    p.setValueNotifyingHost (normalised);
    p.endChangeGesture();
}

void DrumsPlugin::prepareToPlay (double sampleRate, int maxBlock)
{
    core->prepare (sampleRate, std::max (maxBlock, 64));
}

void DrumsPlugin::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    int numNotes = 0;
    for (const auto meta : midi)
    {
        const auto message = meta.getMessage();
        if (message.isNoteOn() && message.getVelocity() > 0 && numNotes < (int) notes.size())
            notes[(size_t) numNotes++] = { meta.samplePosition, message.getNoteNumber(), (float) message.getVelocity() / 127.0f };
    }

    // Outputs the host hasn't enabled (aux buses are off by default) are given as nullptr
    std::array<float*, 2 * DrumsCore::maxBuses> outs {};
    for (int b = 0; b < DrumsCore::maxBuses && b < getBusCount (false); ++b)
        if (getBus (false, b)->isEnabled())
        {
            auto bus = getBusBuffer (buffer, false, b);
            if (bus.getNumChannels() >= 2)
            {
                outs[(size_t) (2 * b)] = bus.getWritePointer (0);
                outs[(size_t) (2 * b + 1)] = bus.getWritePointer (1);
            }
        }

    // The standalone app has no transport: the groove runs on its own clock
    Transport transport;
    if (wrapperType != wrapperType_Standalone)
    {
        transport.freeRunning = false;
        if (auto* head = getPlayHead())
            if (auto position = head->getPosition())
            {
                transport.bpm = position->getBpm().orFallback (0.0);
                transport.playing = position->getIsPlaying();
                if (auto ppq = position->getPpqPosition())
                {
                    transport.hasPpq = true;
                    transport.ppq = *ppq;
                }
            }
    }

    core->process (outs.data(), buffer.getNumSamples(), notes.data(), numNotes, transport);
    midi.clear();
}

// The state is the core's XML behind its length; plain XML is read too
std::optional<juce::String> DrumsPlugin::getNameForMidiNoteNumber (int note, int)
{
    const auto kit = core->getKit();
    if (kit == nullptr || note < 0 || note > 127)
        return {};
    const auto drum = core->getDrumMap()[(size_t) note];
    const auto instrument = drum >= 0 ? kit->noteToInstrument[(size_t) drum] : -1;
    if (instrument < 0)
        return {};
    return juce::String::fromUTF8 (kit->instruments[(size_t) instrument].name.c_str());
}

void DrumsPlugin::getStateInformation (juce::MemoryBlock& dest)
{
    const auto xml = core->saveState();
    const auto length = (int32_t) xml.size();
    dest.append (&length, 4);
    dest.append (xml.data(), xml.size());
}

void DrumsPlugin::setStateInformation (const void* data, int size)
{
    std::string state ((const char*) data, (size_t) std::max (0, size));
    int32_t length = 0;
    if (state.size() >= 4)
        std::memcpy (&length, state.data(), 4);
    const auto prefixed = length > 0 && 4 + (size_t) length <= state.size() && state.compare (4, 1, "<") == 0;   // the XML starts with its <?xml declaration
    quiet = true;
    core->loadState (prefixed ? state.substr (4, (size_t) length) : state);
    quiet = false;
}

juce::AudioProcessorEditor* DrumsPlugin::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumsPlugin(); }
