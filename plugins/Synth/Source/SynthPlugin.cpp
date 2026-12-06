#include "SynthPlugin.h"
#include "Ui/Editor.h"

SynthPlugin::SynthPlugin() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < Pid::count; ++i)
    {
        params.push_back (new SynthParam (Params::def (i)));
        addParameter (params.back());
    }

    model = std::make_unique<Model> (*this, engine);   // loads the startup preset
    quiet = false;
    startTimerHz (30);
}

SynthPlugin::~SynthPlugin()
{
    stopTimer();
}

bool SynthPlugin::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SynthPlugin::setNormalised (int index, float value)
{
    auto& p = param (index);
    if (quiet)
    {
        p.setValue (value);
        return;
    }

    p.beginChangeGesture();
    p.setValueNotifyingHost (value);
    p.endChangeGesture();
}

void SynthPlugin::prepareToPlay (double sampleRate, int maxBlock)
{
    for (int i = 0; i < Pid::count; ++i)
        engine.values[i] = param (i).units();
    engine.prepare (sampleRate, std::max (maxBlock, 64));
    keyState.reset();
    midiList.clear();
}

void SynthPlugin::sendNote (int note, int velocity)
{
    if (velocity > 0)
        keyState.noteOn (1, note, (float) velocity / 127.0f);
    else
        keyState.noteOff (1, note, 0.0f);
}

void SynthPlugin::setNoteDown (int note, bool down)
{
    auto& word = notesDown[(note >> 5) & 3];
    const auto bit = 1u << (note & 31);
    if (down) word.fetch_or (bit, std::memory_order_relaxed);
    else      word.fetch_and (~bit, std::memory_order_relaxed);
}

void SynthPlugin::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const auto num = buffer.getNumSamples();
    keyState.processNextMidiBuffer (midi, 0, num, true);

    for (const auto meta : midi)
    {
        if (meta.numBytes < 1 || meta.numBytes > 3)
            continue;
        MidiEvent e { meta.samplePosition, meta.data[0], meta.numBytes > 1 ? meta.data[1] : (uint8_t) 0, meta.numBytes > 2 ? meta.data[2] : (uint8_t) 0 };

        if (e.isNoteOn())       setNoteDown (e.data1 & 127, true);
        else if (e.isNoteOff()) setNoteDown (e.data1 & 127, false);
        else if (e.isAllNotesOff() || e.isAllSoundOff())
            for (auto& w : notesDown) w = 0;

        // MIDI learn: the next CC binds to the parameter being learned; learned CCs move their parameter
        if (e.isController())
        {
            const auto cc = e.data1 & 127;
            if (const auto l = model->learning.exchange (-1); l >= 0)
            {
                for (auto& c : model->ccMap)   // one CC per parameter
                    if (c == l) c = -1;
                model->ccMap[cc] = l;
            }

            if (const auto index = model->ccMap[cc].load(); index >= 0 && index < Pid::count)
            {
                param (index).setValue ((float) e.data2 / 127.0f);
                learnedChange[index] = true;
            }
        }

        midiList.add (e);
    }

    for (int i = 0; i < Pid::count; ++i)
        engine.values[i] = param (i).units();

    Transport transport;
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (auto position = head->getPosition())
            {
                transport.bpm = position->getBpm().orFallback (0.0);
                transport.hasTempo = transport.bpm > 0.0;
                transport.playing = position->getIsPlaying();
                transport.ppq = position->getPpqPosition().orFallback (0.0);
            }

    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), num, midiList, transport);
    midiList.clear();
    midi.clear();
}

// Message thread: parameters moved by MIDI learn are told to the host
void SynthPlugin::timerCallback()
{
    for (int i = 0; i < Pid::count; ++i)
        if (learnedChange[i].exchange (false))
        {
            auto& p = param (i);
            p.beginChangeGesture();
            p.setValueNotifyingHost (p.getValue());
            p.endChangeGesture();
        }
}

void SynthPlugin::getStateInformation (juce::MemoryBlock& dest)
{
    const auto xml = model->saveState();
    dest.append (xml.data(), xml.size());
}

void SynthPlugin::setStateInformation (const void* data, int size)
{
    quiet = true;
    model->loadState (std::string ((const char*) data, (size_t) std::max (0, size)));
    quiet = false;
}

juce::AudioProcessorEditor* SynthPlugin::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SynthPlugin(); }
