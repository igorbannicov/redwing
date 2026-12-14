#include "Processor.h"
#include "Editor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    using PID = ParameterID;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (PID { "guitar", 1 }, "Guitar", StringArray { "Gretsch (green)", "Hofner (black)" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "art", 1 }, "Articulation", StringArray { "Sustain", "Staccato", "Hammer-on" }, 0));
    l.add (std::make_unique<AudioParameterBool> (PID { "legato", 1 }, "Legato hammer-on", true));
    const auto twoDecimals = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); });
    l.add (std::make_unique<AudioParameterFloat> (PID { "noise", 1 }, "String noise", NormalisableRange<float> (0.0f, 1.0f), 0.6f, twoDecimals));
    l.add (std::make_unique<AudioParameterFloat> (PID { "crunch", 1 }, "Crunch", NormalisableRange<float> (0.0f, 1.0f), 0.25f, twoDecimals));
    l.add (std::make_unique<AudioParameterFloat> (PID { "tone", 1 }, "Tone", NormalisableRange<float> (0.0f, 1.0f), 0.6f, twoDecimals));
    l.add (std::make_unique<AudioParameterBool> (PID { "cab", 1 }, "Cabinet", true));
    l.add (std::make_unique<AudioParameterFloat> (PID { "level", 1 }, "Level", NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f));
    return l;
}
}

GuitarProcessor::GuitarProcessor()
    : InstrumentProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "State", makeLayout())
{
    pGuitar = apvts.getRawParameterValue ("guitar");
    pArt = apvts.getRawParameterValue ("art");
    pLegato = apvts.getRawParameterValue ("legato");
    pNoise = apvts.getRawParameterValue ("noise");
    pCrunch = apvts.getRawParameterValue ("crunch");
    pTone = apvts.getRawParameterValue ("tone");
    pCab = apvts.getRawParameterValue ("cab");
    pLevel = apvts.getRawParameterValue ("level");
    apvts.addParameterListener ("guitar", this);
    startLoad();
}

GuitarProcessor::~GuitarProcessor()
{
    cancelPendingUpdate();
    apvts.removeParameterListener ("guitar", this);
    cancelLoad = true;
    loader.stopThread (30000);
}

juce::File GuitarProcessor::libraryFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Redwing").getChildFile ("Guitar").getChildFile ("Library");
}

juce::File GuitarProcessor::samplesRoot() const
{
    juce::Array<juce::File> candidates;
    // the folder is kept in the project state, which may come from someone else: only a local folder is taken (no network share)
    if (auto saved = apvts.state.getProperty ("samplesRoot").toString(); saved.isNotEmpty() && juce::File::isAbsolutePath (saved) && saved[0] != '/' && saved[0] != '\\')
        candidates.add (juce::File (saved));
    if (auto env = juce::SystemStats::getEnvironmentVariable ("DAW_GUITAR_SAMPLES", {}); env.isNotEmpty())
        candidates.add (juce::File (env));
    candidates.add (libraryFolder());
    for (auto& c : candidates)
        if (dg::rootIsValid (c))
            return c;
    return {};
}

void GuitarProcessor::setSamplesRoot (const juce::File& f)
{
    apvts.state.setProperty ("samplesRoot", f.getFullPathName(), nullptr);
    startLoad();
}

void GuitarProcessor::startLoad()
{
    const auto root = samplesRoot();
    const int guitar = (int) pGuitar->load();
    const auto key = root.getFullPathName() + "|" + juce::String (guitar);
    if (root == juce::File())
    {
        cancelLoad = true;
        loader.stopThread (30000);
        loadedKey = {};
        statusValue = Status::noSamples;
        return;
    }
    if (key == loadedKey)
        return;

    cancelLoad = true;
    loader.stopThread (30000);
    cancelLoad = false;
    loadedKey = key;
    progress = 0.0f;
    statusValue = Status::loading;
    loader.root = root;
    loader.guitar = guitar;
    loader.startThread();
}

void GuitarProcessor::Loader::run()
{
    std::shared_ptr<dg::Bank> trash;
    {
        const juce::SpinLock::ScopedLockType l (owner.handOver);   // an old bank the audio thread swapped out is freed here, not there
        trash = std::move (owner.pending);
        owner.fresh = false;
    }
    trash.reset();

    auto bank = dg::loadBank (root, guitar, owner.cancelLoad, &owner.progress);
    if (bank == nullptr || threadShouldExit())
        return;
    {
        const juce::SpinLock::ScopedLockType l (owner.handOver);
        owner.pending = std::move (bank);
        owner.fresh = true;
    }
    owner.statusValue = Status::ready;
}

void GuitarProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    engine.prepare (sampleRate);
    {
        const juce::SpinLock::ScopedLockType l (handOver);
        if (active != nullptr)
            engine.setBank (active.get());
    }
    tone.prepare (sampleRate);
    mono.assign ((size_t) std::max (maxBlock, 1), 0.0f);
}

void GuitarProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    {
        const juce::SpinLock::ScopedTryLockType l (handOver);
        if (l.isLocked() && fresh)
        {
            std::swap (active, pending);
            fresh = false;
            engine.setBank (active.get());
        }
    }

    engine.setOptions ((int) pArt->load(), pLegato->load() > 0.5f, pNoise->load());

    const int total = buffer.getNumSamples();
    buffer.clear();
    int block = 0;
    while (block < total)
    {
        const int n = std::min (total - block, (int) mono.size());
        std::fill (mono.begin(), mono.begin() + n, 0.0f);

        int done = 0;
        for (const auto meta : midi)
        {
            const int pos = std::clamp (meta.samplePosition - block, 0, n);
            if (meta.samplePosition < block || meta.samplePosition >= block + n)
                continue;
            engine.render (mono.data() + done, pos - done);
            done = pos;
            const auto m = meta.getMessage();
            if (m.isNoteOn())
                engine.noteOn (m.getNoteNumber(), m.getVelocity());
            else if (m.isNoteOff())
                engine.noteOff (m.getNoteNumber());
            else if (m.isPitchWheel())
                engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                engine.allOff();
        }
        engine.render (mono.data() + done, n - done);

        tone.process (mono.data(), n, pCrunch->load(), pTone->load(), pCab->load() > 0.5f, pLevel->load());
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            juce::FloatVectorOperations::copy (buffer.getWritePointer (ch) + block, mono.data(), n);
        block += n;
    }
}

juce::AudioProcessorEditor* GuitarProcessor::createEditor() { return new GuitarEditor (*this); }

void GuitarProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void GuitarProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            triggerAsyncUpdate();   // the guitar and the samples folder may have changed
        }
}
