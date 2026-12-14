#include "SamplerProcessor.h"
#include "SamplerEditor.h"

namespace db
{

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    using PID = ParameterID;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto twoDecimals = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); });
    l.add (std::make_unique<AudioParameterFloat> (PID { "drive", 1 }, "Drive", NormalisableRange<float> (0.0f, 1.0f), 0.0f, twoDecimals));
    l.add (std::make_unique<AudioParameterFloat> (PID { "tone", 1 }, "Tone", NormalisableRange<float> (0.0f, 1.0f), 0.7f, twoDecimals));
    l.add (std::make_unique<AudioParameterFloat> (PID { "level", 1 }, "Level", NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f));
    return l;
}
}

SamplerProcessor::SamplerProcessor()
    : InstrumentProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "State", makeLayout())
{
    pDrive = apvts.getRawParameterValue ("drive");
    pTone = apvts.getRawParameterValue ("tone");
    pLevel = apvts.getRawParameterValue ("level");
    engine.loops = spec::loops;
    startLoad();
}

SamplerProcessor::~SamplerProcessor()
{
    cancelPendingUpdate();
    cancelLoad = true;
    loader.stopThread (60000);
}

juce::File SamplerProcessor::librariesRoot() const
{
    // the folder is kept in the project state, which may come from someone else: only a local folder is taken (no network share)
    if (auto saved = apvts.state.getProperty ("librariesRoot").toString(); saved.isNotEmpty() && juce::File::isAbsolutePath (saved)
                                                                           && saved[0] != '/' && saved[0] != '\\' && juce::File (saved).isDirectory())
        return juce::File (saved);
    if (auto env = juce::SystemStats::getEnvironmentVariable (spec::librariesVariable, {}); env.isNotEmpty())
        return juce::File (env);
    return defaultLibrariesRoot();
}

void SamplerProcessor::setLibrariesRoot (const juce::File& f)
{
    apvts.state.setProperty ("librariesRoot", f.getFullPathName(), nullptr);
    startLoad();
}

void SamplerProcessor::select (const juce::String& library, const juce::String& presetFile)
{
    apvts.state.setProperty ("library", library, nullptr);
    apvts.state.setProperty ("preset", presetFile, nullptr);
    startLoad();
}

void SamplerProcessor::startLoad()
{
    const auto root = librariesRoot();
    const auto libs = scanLibraries (root);
    if (libs.empty())
    {
        cancelLoad = true;
        loader.stopThread (60000);
        loadedKey = {};
        statusValue = Status::noLibraries;
        return;
    }

    // the chosen preset, or the first one of the first library when the choice is not there (any more)
    const LibraryInfo* lib = &libs.front();
    for (auto& l : libs)
        if (l.id == selectedLibrary())
            lib = &l;
    const PresetInfo* preset = &lib->presets.front();
    for (auto& p : lib->presets)
        if (p.file.getRelativePathFrom (root.getChildFile (lib->id)).replace ("\\", "/") == selectedPreset())
            preset = &p;
    apvts.state.setProperty ("library", lib->id, nullptr);
    apvts.state.setProperty ("preset", preset->file.getRelativePathFrom (root.getChildFile (lib->id)).replace ("\\", "/"), nullptr);

    const auto key = preset->file.getFullPathName();
    if (key == loadedKey)
        return;

    cancelLoad = true;
    loader.stopThread (60000);
    cancelLoad = false;
    loadedKey = key;
    progress = 0.0f;
    statusValue = Status::loading;
    loader.preset = preset->file;
    loader.library = root.getChildFile (lib->id);
    loader.startThread();
}

void SamplerProcessor::Loader::run()
{
    std::shared_ptr<Bank> trash;
    {
        const juce::SpinLock::ScopedLockType l (owner.handOver);   // an old bank the audio thread swapped out is freed here, not there
        trash = std::move (owner.pending);
        owner.fresh = false;
    }
    trash.reset();

    auto bank = loadBank (preset, library, owner.cancelLoad, &owner.progress);
    if (bank == nullptr || threadShouldExit())
        return;
    owner.megabytes = (int) (bank->bytes / 1048576);
    owner.missing = bank->missing;
    {
        const juce::SpinLock::ScopedLockType l (owner.handOver);
        owner.pending = std::move (bank);
        owner.fresh = true;
    }
    owner.statusValue = Status::ready;
}

void SamplerProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    engine.prepare (sampleRate);
    {
        const juce::SpinLock::ScopedLockType l (handOver);
        if (active != nullptr)
            engine.setBank (active.get());
    }
    tone.prepare (sampleRate);
    left.assign ((size_t) std::max (maxBlock, 1), 0.0f);
    right.assign ((size_t) std::max (maxBlock, 1), 0.0f);
}

void SamplerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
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

    const int total = buffer.getNumSamples();
    buffer.clear();
    int block = 0;
    while (block < total)
    {
        const int n = std::min (total - block, (int) left.size());
        std::fill (left.begin(), left.begin() + n, 0.0f);
        std::fill (right.begin(), right.begin() + n, 0.0f);

        int done = 0;
        for (const auto meta : midi)
        {
            if (meta.samplePosition < block || meta.samplePosition >= block + n)
                continue;
            const int pos = meta.samplePosition - block;
            engine.render (left.data() + done, right.data() + done, pos - done);
            done = pos;
            const auto m = meta.getMessage();
            if (m.isNoteOn())
                engine.noteOn (m.getNoteNumber(), m.getVelocity());
            else if (m.isNoteOff())
                engine.noteOff (m.getNoteNumber());
            else if (m.isPitchWheel())
                engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
            else if (spec::pedal && m.isController() && m.getControllerNumber() == 64)
                engine.sustain (m.getControllerValue() >= 64);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                engine.allOff();
        }
        engine.render (left.data() + done, right.data() + done, n - done);

        tone.process (left.data(), right.data(), n, pDrive->load(), pTone->load(), pLevel->load());
        if (buffer.getNumChannels() > 0)
            juce::FloatVectorOperations::copy (buffer.getWritePointer (0) + block, left.data(), n);
        if (buffer.getNumChannels() > 1)
            juce::FloatVectorOperations::copy (buffer.getWritePointer (1) + block, right.data(), n);
        block += n;
    }
}

juce::AudioProcessorEditor* SamplerProcessor::createEditor() { return new SamplerEditor (*this); }

void SamplerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SamplerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            triggerAsyncUpdate();   // the library and the folder may have changed
        }
}
}
