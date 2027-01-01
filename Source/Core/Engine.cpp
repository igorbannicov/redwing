#include "Engine.h"

#include "Effects.h"

namespace daw
{
namespace
{
void configureLayout (juce::AudioPluginInstance& p)
{
    auto layout = p.getBusesLayout();
    if (p.getBusCount (true) > 0)
        layout.getMainInputChannelSet() = juce::AudioChannelSet::stereo();
    if (p.getBusCount (false) > 0)
        layout.getMainOutputChannelSet() = juce::AudioChannelSet::stereo();
    if (p.checkBusesLayoutSupported (layout))
        p.setBusesLayout (layout);

    // A sidechain input is switched on, so that a track's sidechain input (channels 3 and 4 as in Reaper) reaches it
    for (int i = 1; i < p.getBusCount (true); ++i)
    {
        auto more = p.getBusesLayout();
        more.inputBuses.getReference (i) = juce::AudioChannelSet::stereo();
        if (p.checkBusesLayoutSupported (more))
            p.setBusesLayout (more);
    }

    // An instrument's extra outputs (separate drums and so on) start disabled: switch them on, so tracks can receive them
    if (p.acceptsMidi())
        for (int i = 1; i < p.getBusCount (false); ++i)
        {
            auto more = p.getBusesLayout();
            more.outputBuses.getReference (i) = juce::AudioChannelSet::stereo();
            if (p.checkBusesLayoutSupported (more))
                p.setBusesLayout (more);
        }
}

// Our plugins have their own switch (the parameter named "Power"): bypass here and in the plugin's window is that one switch
juce::AudioProcessorParameter* powerParameter (juce::AudioPluginInstance* p)
{
    if (p != nullptr && p->getPluginDescription().manufacturerName == "DarkRooms")
        for (auto* parameter : p->getParameters())
            if (parameter->getName (64) == "Power")
                return parameter;
    return nullptr;
}
}

Engine::Engine (Project& p, juce::AudioPluginFormatManager& f, MediaPool& m, const juce::KnownPluginList* list) : project (p), formats (f), media (m), knownPlugins (list)
{
    graph.setPlayConfigDetails (2, 2, sampleRate, blockSize);
    outNode = graph.addNode (std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor> (
        juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));
    auto strip = std::make_unique<Strip>();
    master = strip.get();
    masterNode = graph.addNode (std::move (strip));

    writerThread.startThread();
    project.listeners.add (this);
    project.syncClipPlugins = [this]
    {
        for (auto& t : project.tracks)
            for (auto& c : t->clips)
                syncChain (c.plugins);
    };
    rebuildGraph();
    prepare (sampleRate, blockSize);
    startTimerHz (10);
}

Engine::~Engine()
{
    project.syncClipPlugins = nullptr;
    *alive = false;
    stopTimer();
    cancelPendingUpdate();
    project.listeners.remove (this);
    deviceManager.removeMidiInputDeviceCallback ({}, this);
    deviceManager.removeAudioCallback (this);
    if (recording)
        finishRecording();   // NOSONAR: only running out of memory could throw here
    deviceManager.closeAudioDevice();
    writerThread.stopThread (3000);
}

juce::String Engine::start (const juce::XmlElement* savedDeviceState)
{
    juce::AudioDeviceManager::AudioDeviceSetup preferred;
    preferred.sampleRate = 48000.0;
    preferred.bufferSize = 256;
#if JUCE_LINUX
    std::unique_ptr<juce::XmlElement> closed;
    if (savedDeviceState != nullptr)
    {
        closed = std::make_unique<juce::XmlElement> (*savedDeviceState);
        closed->setAttribute ("audioDeviceInChans", "0");
    }
    auto error = deviceManager.initialise (0, 64, closed.get(), true, {}, savedDeviceState == nullptr ? &preferred : nullptr);
    applyInputGate();
#else
    auto error = deviceManager.initialise (64, 64, savedDeviceState, true, {}, savedDeviceState == nullptr ? &preferred : nullptr);
#endif
    deviceManager.addAudioCallback (this);
    for (auto& d : juce::MidiInput::getAvailableDevices())
        deviceManager.setMidiInputDeviceEnabled (d.identifier, true);
    deviceManager.addMidiInputDeviceCallback ({}, this);
    return error;
}

#if JUCE_LINUX
bool Engine::inputWanted() const
{
    for (auto& t : project.tracks)
        if (t->armed && t->input == Track::Input::audio)
            return true;
    return ! insertsInto (outNode).empty();
}

void Engine::applyInputGate()
{
    auto* device = deviceManager.getCurrentAudioDevice();
    auto* type = deviceManager.getCurrentDeviceTypeObject();
    if (recording)
        return;   // the timer tries again afterwards
    inputRequested = inputWanted();
    if (device == nullptr || type == nullptr)
        return;
    auto setup = deviceManager.getAudioDeviceSetup();
    const bool open = ! device->getActiveInputChannels().isZero();
    // the device keeps its input name while closed, so that the track menus can list the channels
    const bool unnamed = setup.inputDeviceName.isEmpty();
    if (open == inputRequested && ! unnamed)
        return;
    if (unnamed)
        setup.inputDeviceName = type->getDeviceNames (true)[type->getDefaultDeviceIndex (true)];
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    if (inputRequested)
        setup.inputChannels.setRange (0, 64, true);
    deviceManager.setAudioDeviceSetup (setup, false);   // false: the saved choice stays the user's
}
#endif

// ---------------------------------------------------------------- transport

void Engine::togglePlay()
{
    if (recording)
        finishRecording();
    if (! rt.playing.load())
        playStart = getPositionSeconds();
    auditioned.publish (nullptr);
    rt.playing = ! rt.playing.load();
}

void Engine::stop()
{
    if (recording)
        finishRecording();
    rt.playing = false;
}

void Engine::audition (std::shared_ptr<const juce::AudioBuffer<float>> piece)
{
    if (piece != nullptr)
        stop();
    auditioned.publish (std::move (piece));
}

void Engine::setPosition (double seconds)
{
    rt.pos = (juce::int64) std::llround (juce::jmax (0.0, seconds) * sampleRate);
}

double Engine::recordingLength() const
{
    return recording ? (double) recordedSamples.load() / sampleRate : 0.0;
}

std::vector<float> Engine::recordingPeaks (const juce::Uuid& trackId) const
{
    std::vector<float> out;
    const juce::ScopedLock sl (recLock);
    for (auto& r : recorders)
        if (r->trackId == trackId)
        {
            const int n = r->numPeaks.load();
            out.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
                out[(size_t) i] = r->peaks[i].load();
        }
    return out;
}

bool Engine::startRecording()
{
    if (recording)
        return true;

    std::vector<std::unique_ptr<Recorder>> list;
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
    project.mediaFolder().createDirectory();
    bool anyArmed = false;

    for (auto& t : project.tracks)
    {
        if (! t->armed)
            continue;
        anyArmed = true;
        if (t->input != Track::Input::audio)
            continue;

        auto r = std::make_unique<Recorder>();
        r->trackId = t->id;
        r->channel = t->inputChannel;
        r->numChannels = t->inputStereo ? 2 : 1;
        r->inputStereo = t->inputStereo;
        r->more = t->moreInputs;
        for (auto& tap : r->more)
            if (tap.stereo)
                r->numChannels = 2;
        if (! r->more.empty())
            for (auto& m : r->mix)
                m.assign (silence.size(), 0.0f);
        r->file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (t->name) + " " + stamp, ".wav");

        auto writer = makeAudioWriter (r->file, sampleRate, r->numChannels);
        if (writer == nullptr)
            continue;
        r->writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), writerThread, 1 << 16);
        list.push_back (std::move (r));
    }
    if (! anyArmed)
        return false;

    {
        const juce::ScopedLock sl (recLock);
        recorders = std::move (list);
        midiEvents.clear();
    }
    recordStart = rt.pos.load();
    recordEnd = 0;
    punched = false;
    if (project.punchOn && project.punchEnd > project.punchStart)   // writes only from the punch-in to the punch-out; before it the project plays (the pre-roll)
    {
        const auto ps = (juce::int64) std::llround (project.punchStart * sampleRate), pe = (juce::int64) std::llround (project.punchEnd * sampleRate);
        if (recordStart >= pe)
            recordStart = rt.pos = ps;
        recordStart = juce::jmax (recordStart, ps);
        recordEnd = pe;
        punched = true;
    }
    countInEnd = rt.pos.load();
    if (project.countInBars > 0)   // clicks for some bars first, then the project plays up to recordStart
        rt.pos = countInEnd - (juce::int64) std::llround (project.tempoAt ((double) countInEnd / sampleRate).secondsPerBar() * project.countInBars * sampleRate);
    recordWallStart = juce::Time::getMillisecondCounterHiRes() + (double) (recordStart - rt.pos.load()) / sampleRate * 1000.0;   // the wall time at which the recording itself starts
    recordedSamples = 0;
    {
        // Recording from inside the loop goes round it, every lap a take
        const auto ls = (juce::int64) std::llround (project.loopStart * sampleRate), le = (juce::int64) std::llround (project.loopEnd * sampleRate);
        const bool laps = ! punched && project.loopOn && le > ls && recordStart >= ls && recordStart < le;
        recLoopStart = laps ? ls : 0;
        recLoopEnd = laps ? le : 0;
    }
    recording = true;
    rt.playing = true;
    return true;
}

namespace
{
// A punch replaces what was there: the audio clips of the track lose the stretch [from, to); one that spans it is cut in two
void carveAudio (Track& track, double from, double to)
{
    std::vector<Clip> keep;
    for (auto& c : track.clips)
    {
        if (c.type != Clip::Type::audio || c.end() <= from + 1.0e-4 || c.start >= to - 1.0e-4)
        {
            keep.push_back (std::move (c));
            continue;
        }
        if (c.start < from - 1.0e-4)   // what is before the punch-in stays
        {
            Clip left = c;
            left.length = from - c.start;
            left.fadeOut = 0.005;
            std::erase_if (left.stretch, [&] (auto& m) { return m.pos >= left.length; });
            keep.push_back (std::move (left));
        }
        if (c.end() > to + 1.0e-4)   // and what is after the punch-out
        {
            Clip right = c;
            right.renew();
            const double d = to - c.start;
            for (auto& tk : right.takes)
                if (tk.stretch.empty())
                    tk.offset += d;
            right.trimStart (d);
            right.fadeIn = 0.005;
            keep.push_back (std::move (right));
        }
    }
    track.clips = std::move (keep);
}
}

void Engine::finishRecording (bool keepPlaying)
{
    recording = false;
    rt.playing = keepPlaying && rt.playing.load();
    recordEnd = 0;

    std::vector<std::unique_ptr<Recorder>> done;
    std::vector<MidiEvent> events;
    {
        const juce::ScopedLock sl (recLock);
        done = std::move (recorders);
        recorders.clear();
        events = std::move (midiEvents);
        midiEvents.clear();
    }

    const double startSec = (double) recordStart / sampleRate;
    const double totalSec = (double) recordedSamples.load() / sampleRate;
    project.checkpoint();

    for (auto& r : done)
    {
        r->writer.reset();   // flushes to disk
        const auto written = r->written.load();
        auto* track = project.findTrack (r->trackId);
        if (track == nullptr || written < (juce::int64) (sampleRate * 0.02))
        {
            r->file.deleteFile();
            continue;
        }

        // The passes of the recording, oldest first: one, or one per lap when it ran over the loop
        std::vector<Clip> passes;
        auto pass = [&] (double start, double length, double offset)
        {
            Clip c;
            c.type = Clip::Type::audio;
            c.id = juce::Uuid();
            c.file = r->file;
            c.name = r->file.getFileNameWithoutExtension();
            if (start < 0.0)
            {
                offset -= start;
                length += start;
                start = 0.0;
            }
            c.start = start;
            c.length = length;
            c.offset = offset;
            passes.push_back (std::move (c));
        };
        const double latency = (double) inputLatency / sampleRate;   // the input arrived late by the device latency
        const double fileSec = (double) written / sampleRate;
        const auto ls = recLoopStart.load(), le = recLoopEnd.load();
        if (le > ls)
        {
            const double lapStart = (double) ls / sampleRate, lapLength = (double) (le - ls) / sampleRate;
            double wrapAt = (double) (le - recordStart) / sampleRate;   // in the file: where the first lap ends
            pass (startSec, juce::jmin (wrapAt, fileSec - latency), latency);
            for (; fileSec - (wrapAt + latency) > 0.05; wrapAt += lapLength)
                pass (lapStart, juce::jmin (lapLength, fileSec - (wrapAt + latency)), wrapAt + latency);
        }
        else
            pass (startSec - latency, fileSec, 0.0);

        if (punched)   // the punch replaces what was under it
        {
            for (auto& c : passes)
                if (c.length >= 0.02)
                {
                    carveAudio (*track, c.start, c.start + c.length);
                    c.fadeIn = c.fadeOut = 0.005;
                    track->clips.push_back (std::move (c));
                }
            continue;
        }

        // A pass over a clip is added as a new take of it (the one that plays); the clip must begin inside the pass. So the
        // laps of a loop recording end up as the takes of one clip.
        for (auto& c : passes)
        {
            if (c.length < 0.02)
                continue;
            Clip* base = nullptr;
            for (auto& e : track->clips)
                if (e.type == Clip::Type::audio && e.start >= c.start - 0.05 && e.start < c.start + c.length - 0.05)
                {
                    base = &e;
                    break;
                }
            if (base != nullptr)
            {
                base->takes.insert (base->takes.begin(), { base->file, base->offset, base->stretch, base->pitch, base->edits });
                base->file = c.file;
                base->offset = c.offset + juce::jmax (0.0, base->start - c.start);
                base->stretch.clear();
                base->pitch = 0.0;
                base->edits.clear();
                track->takeLanes = true;
            }
            else
                track->clips.push_back (std::move (c));
        }
    }

    std::map<juce::String, std::vector<MidiEvent>> byTrack;
    for (auto& e : events)
        byTrack[e.trackId.toString()].push_back (e);

    for (auto& [key, list] : byTrack)
    {
        auto* track = project.findTrack (juce::Uuid (key));
        if (track == nullptr)
            continue;

        Clip c;
        c.type = Clip::Type::midi;
        c.id = juce::Uuid();
        c.name = track->name + " take";
        c.start = startSec;
        c.length = juce::jmax (totalSec, project.secondsPerBeat());

        std::map<int, std::pair<double, int>> open;   // note -> start, velocity
        for (auto& e : list)
        {
            const double t = e.time - startSec;
            const auto& m = e.message;
            if (m.isNoteOn())
                open[m.getNoteNumber()] = { t, (int) m.getVelocity() };
            else if (m.isNoteOff())
                if (auto it = open.find (m.getNoteNumber()); it != open.end())
                {
                    c.notes.push_back ({ it->second.first, juce::jmax (0.02, t - it->second.first), it->first, it->second.second });
                    open.erase (it);
                }
        }
        for (auto& [note, v] : open)
            c.notes.push_back ({ v.first, juce::jmax (0.02, c.length - v.first), note, v.second });
        track->clips.push_back (std::move (c));
    }

    project.sendClips();
    if (onRecordingFinished)
        onRecordingFinished();
}

// ---------------------------------------------------------------- graph

void Engine::connectAudio (const Node::Ptr& src, const Node::Ptr& dst, int dstChannel)
{
    const int nOut = src->getProcessor()->getTotalNumOutputChannels();
    const int nIn = dst->getProcessor()->getTotalNumInputChannels();
    if (nOut == 0 || nIn == 0)
        return;
    for (int c = 0; c < 2; ++c)
        graph.addConnection ({ { src->nodeID, juce::jmin (c, nOut - 1) }, { dst->nodeID, juce::jmin (dstChannel + c, nIn - 1) } });
}

int Engine::connectionsInto (const juce::Uuid& slotId) const
{
    auto node = pluginNodes.find (slotId.toString());
    if (node == pluginNodes.end())
        return 0;
    int n = 0;
    for (auto& c : graph.getConnections())
        if (c.destination.nodeID == node->second->nodeID)
            ++n;
    return n;
}

int Engine::latencyInto (const Node::Ptr& node) const
{
    const auto connections = graph.getConnections();
    std::map<juce::uint32, int> found;
    std::function<int (juce::AudioProcessorGraph::NodeID)> into = [&] (juce::AudioProcessorGraph::NodeID id)
    {
        if (auto it = found.find (id.uid); it != found.end())
            return it->second;
        int latency = 0;
        for (auto& c : connections)
            if (c.destination.nodeID == id)
                latency = juce::jmax (latency, into (c.source.nodeID) + graph.getNodeForId (c.source.nodeID)->getProcessor()->getLatencySamples());
        return found[id.uid] = latency;
    };
    return into (node->nodeID);
}

std::vector<HardwareInsert*> Engine::insertsInto (const Node::Ptr& node) const
{
    const auto connections = graph.getConnections();
    std::vector<HardwareInsert*> found;
    std::set<juce::AudioProcessorGraph::NodeID> seen { node->nodeID };
    std::vector<juce::AudioProcessorGraph::NodeID> todo { node->nodeID };
    while (! todo.empty())
    {
        const auto id = todo.back();
        todo.pop_back();
        if (auto* n = graph.getNodeForId (id))
            if (auto* hardware = dynamic_cast<HardwareInsert*> (n->getProcessor()); hardware != nullptr && hardware->chosen())
                found.push_back (hardware);
        for (auto& c : connections)
            if (c.destination.nodeID == id && seen.insert (c.source.nodeID).second)
                todo.push_back (c.source.nodeID);
    }
    return found;
}

PluginSlot* Engine::findSlot (const juce::String& slotId) const
{
    PluginSlot* found = nullptr;
    project.eachChain ([&] (auto& chain)
    {
        for (auto& s : chain)
            if (found == nullptr && s.id.toString() == slotId)
                found = &s;
    });
    return found;
}

juce::StringArray Engine::extraOutputs (const juce::Uuid& trackId) const
{
    juce::StringArray names;
    if (auto* t = project.findTrack (trackId))
        for (auto& s : t->plugins)
            if (auto* p = getPluginInstance (s.id); p != nullptr && p->acceptsMidi() && p->getBusCount (false) > 1)
            {
                for (int i = 1; i < p->getBusCount (false); ++i)
                    names.add (p->getBus (false, i)->getName());
                break;
            }
    return names;
}

void Engine::setUpPlugin (juce::AudioPluginInstance& instance, PluginSlot& s)
{
    configureLayout (instance);
    if (s.state.getSize() > 0)
        instance.setStateInformation (s.state.getData(), (int) s.state.getSize());
    else
        for (auto& [name, value] : s.initial)
            for (auto* p : instance.getParameters())
                if (p->getName (100) == name)
                    p->setValueNotifyingHost (p->getValueForText (juce::String (value)));
    if (auto* power = powerParameter (&instance); power != nullptr && s.bypassed)
    {
        power->setValueNotifyingHost (0.0f);   // bypassed in an older session: that is its own switch now
        s.bypassed = false;
    }
}

juce::String Engine::clipChains() const
{
    juce::String all;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (! c.plugins.empty())
            {
                all << t->id.toString() << c.id.toString();
                for (auto& s : c.plugins)
                    all << s.id.toString();
            }
    return all;
}

const ClipSleep* Engine::clipSleep (const juce::Uuid& clipId) const
{
    auto it = clipNodes.find (clipId.toString());
    return it == clipNodes.end() ? nullptr : it->second.sleep.get();
}

std::optional<juce::PluginDescription> Engine::scanned (const juce::PluginDescription& wanted) const
{
    if (wanted.pluginFormatName == HardwareInsertFormat::formatName)
        return HardwareInsert::description();
    std::optional<juce::PluginDescription> found;
    int best = 0;
    if (knownPlugins != nullptr)
        for (auto& d : knownPlugins->getTypes())
        {
            const bool same = d.pluginFormatName == wanted.pluginFormatName
                && ((d.uniqueId != 0 && d.uniqueId == wanted.uniqueId) || (d.deprecatedUid != 0 && d.deprecatedUid == wanted.deprecatedUid));
            // two copies of one plugin: the one the session was made with
            const int score = ! same ? 0 : d.fileOrIdentifier == wanted.fileOrIdentifier ? 3 : d.name == wanted.name ? 2 : 1;
            if (score > best)
            {
                best = score;
                found = d;
            }
        }
    return found;
}

void Engine::retryPlugins()
{
    if (failedPlugins.empty())
        return;
    failedPlugins.clear();
    project.sendStructure();
}

void Engine::loadPlugin (const PluginSlot& slot)
{
    const auto key = slot.id.toString();
    loadingPlugins.insert (key);
    bool onClip = false;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            onClip = onClip || std::any_of (c.plugins.begin(), c.plugins.end(), [&] (auto& s) { return s.id == slot.id; });
    const auto desc = scanned (slot.desc);
    if (! desc || (onClip && desc->pluginFormatName == HardwareInsertFormat::formatName))
    {
        juce::MessageManager::callAsync ([this, token = alive, key]
        {
            if (! *token)
                return;
            loadingPlugins.erase (key);
            if (findSlot (key) == nullptr)
                return;
            failedPlugins.insert (key);
            project.sendStructure();
            if (onPluginMissing)
                onPluginMissing();
        });
        return;
    }
    formats.createPluginInstanceAsync (*desc, sampleRate, blockSize,
        [this, token = alive, key] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String&)
        {
            if (! *token)
                return;
            loadingPlugins.erase (key);
            auto* s = findSlot (key);
            if (s == nullptr)
                return;
            if (instance == nullptr)
            {
                failedPlugins.insert (key);
                project.sendStructure();
                return;
            }
            setUpPlugin (*instance, *s);
            if (auto* hardware = dynamic_cast<HardwareInsert*> (instance.get()))
                hardware->attach (rt);
            instance->addListener (this);
            pluginNodes[key] = graph.addNode (std::move (instance));
            rebuildGraph();
            rebuildAutomation();
            project.sendStructure();
        });
}

void Engine::rebuildGraph()
{
    {
        const juce::ScopedLock sl (midiLock);   // the MIDI thread must not use players that are about to go away
        armedMidi.clear();
    }

    builtChains = clipChains();
    std::set<juce::String> liveTracks, liveSlots, liveSends, liveClips, liveSums;
    for (auto& t : project.tracks)
    {
        const auto key = t->id.toString();
        liveTracks.insert (key);
        for (auto& send : t->sends)
        {
            const auto sk = send.id.toString();
            liveSends.insert (sk);
            if (sendNodes.count (sk) == 0)
                sendNodes[sk] = graph.addNode (std::make_unique<SendGain>());
        }
        if (trackNodes.count (key) == 0)
        {
            auto player = std::make_unique<TrackPlayer> (rt);
            auto strip = std::make_unique<Strip>();
            TrackNodes tn;
            tn.p = player.get();
            tn.s = strip.get();
            tn.player = graph.addNode (std::move (player));
            tn.strip = graph.addNode (std::move (strip));
            trackNodes[key] = tn;
        }
        for (auto& c : t->clips)
            if (! c.plugins.empty())
            {
                const auto ck = c.id.toString();
                liveClips.insert (ck);
                liveSums.insert (key);
                if (clipNodes.count (ck) == 0)
                {
                    auto player = std::make_unique<TrackPlayer> (rt);
                    ClipNodes cn;
                    cn.p = player.get();
                    cn.player = graph.addNode (std::move (player));
                    cn.sleep = std::make_shared<ClipSleep>();
                    clipNodes[ck] = cn;
                }
                if (sumNodes.count (key) == 0)
                    sumNodes[key] = graph.addNode (std::make_unique<SendGain>());
            }
    }

    project.eachChain ([&] (auto& chain)
    {
        for (auto& s : chain)
            liveSlots.insert (s.id.toString());
    });
    for (auto& id : project.branchSlotIds())   // plugins of the other branches stay loaded, so switching to them is quick
        liveSlots.insert (id);
    for (auto& send : project.masterSends)
    {
        const auto sk = send.id.toString();
        liveSends.insert (sk);
        if (sendNodes.count (sk) == 0)
            sendNodes[sk] = graph.addNode (std::make_unique<SendGain>());
    }

    for (auto it = trackNodes.begin(); it != trackNodes.end();)
    {
        if (liveTracks.count (it->first) == 0)
        {
            graph.removeNode (it->second.player->nodeID);
            graph.removeNode (it->second.strip->nodeID);
            it = trackNodes.erase (it);
        }
        else
            ++it;
    }
    for (auto it = sendNodes.begin(); it != sendNodes.end();)
    {
        if (liveSends.count (it->first) == 0)
        {
            graph.removeNode (it->second->nodeID);
            it = sendNodes.erase (it);
        }
        else
            ++it;
    }
    for (auto it = pluginNodes.begin(); it != pluginNodes.end();)
    {
        if (liveSlots.count (it->first) == 0)
        {
            if (onPluginGoing)
                onPluginGoing (juce::Uuid (it->first));
            graph.removeNode (it->second->nodeID);
            it = pluginNodes.erase (it);
        }
        else
            ++it;
    }

    for (auto it = clipNodes.begin(); it != clipNodes.end();)
    {
        if (liveClips.count (it->first) == 0)
        {
            graph.removeNode (it->second.player->nodeID);
            it->second.sleep->attach ({});
            it = clipNodes.erase (it);
        }
        else
            ++it;
    }
    for (auto it = sumNodes.begin(); it != sumNodes.end();)
    {
        if (liveSums.count (it->first) == 0)
        {
            graph.removeNode (it->second->nodeID);
            it = sumNodes.erase (it);
        }
        else
            ++it;
    }

    project.eachChain ([&] (auto& chain)
    {
        for (auto& s : chain)
        {
            const auto key = s.id.toString();
            if (pluginNodes.count (key) == 0 && loadingPlugins.count (key) == 0 && failedPlugins.count (key) == 0)
                loadPlugin (s);
        }
    });

    for (auto& n : graph.getNodes())
        graph.disconnectNode (n->nodeID);

    // Each track: player -> plugins -> strip. Sends and outputs are connected afterwards, once every track's entry point is known.
    std::map<juce::String, Node::Ptr> head, tail;   // where a track's sound comes in, and what feeds its strip
    std::map<juce::String, std::pair<Node::Ptr, Node::Ptr>> multiOut;   // instrument with extra outputs, and what follows it
    std::map<juce::String, std::vector<Node::Ptr>> chain;               // the plugins of a track that play
    std::vector<GraphRunner::SleepingChain> sleeping;
    for (auto& t : project.tracks)
    {
        auto& tn = trackNodes[t->id.toString()];
        Node::Ptr prev = tn.player;
        if (auto sum = sumNodes.find (t->id.toString()); sum != sumNodes.end())
        {
            connectAudio (tn.player, sum->second);
            prev = sum->second;
            for (auto& c : t->clips)
            {
                auto cn = clipNodes.find (c.id.toString());
                if (c.plugins.empty() || cn == clipNodes.end())
                    continue;
                std::vector<Node::Ptr> plugins;
                GraphRunner::SleepingChain nodes { cn->second.sleep, { cn->second.player->nodeID } };
                auto last = cn->second.player;
                for (auto& s : c.plugins)
                    if (auto it = pluginNodes.find (s.id.toString()); it != pluginNodes.end() && ! s.bypassed)
                    {
                        connectAudio (last, it->second);
                        last = it->second;
                        plugins.push_back (last);
                        nodes.nodes.push_back (last->nodeID);
                    }
                if (! t->frozen)   // the file of a frozen track has them: they sleep all the time
                    connectAudio (last, sum->second);
                cn->second.sleep->attach (std::move (plugins));
                sleeping.push_back (std::move (nodes));
            }
        }
        Node::Ptr first, instrument, afterInstrument;
        for (auto& s : t->plugins)
        {
            auto it = pluginNodes.find (s.id.toString());
            if (it == pluginNodes.end() || s.bypassed || t->frozen)
                continue;
            auto& plugin = it->second;
            connectAudio (prev, plugin);
            chain[t->id.toString()].push_back (plugin);
            if (plugin->getProcessor()->acceptsMidi())
                graph.addConnection ({ { tn.player->nodeID, juce::AudioProcessorGraph::midiChannelIndex },
                                       { plugin->nodeID, juce::AudioProcessorGraph::midiChannelIndex } });
            if (first == nullptr)
                first = plugin;
            if (instrument != nullptr && prev == instrument)
                afterInstrument = plugin;
            if (instrument == nullptr && plugin->getProcessor()->acceptsMidi() && plugin->getProcessor()->getBusCount (false) > 1)
                instrument = plugin;
            prev = plugin;
        }
        connectAudio (prev, tn.strip);
        if (instrument != nullptr)
            multiOut[t->id.toString()] = { instrument, afterInstrument != nullptr ? afterInstrument : tn.strip };
        head[t->id.toString()] = first != nullptr ? first : tn.strip;
        tail[t->id.toString()] = prev;
    }

    // An instrument's extra outputs go to the tracks that receive them; one nobody receives stays in the instrument's track
    for (auto& [key, nodes] : multiOut)
    {
        auto& [instrument, next] = nodes;
        auto* p = instrument->getProcessor();
        for (int b = 1; b < p->getBusCount (false); ++b)
        {
            if (p->getChannelCountOfBus (false, b) < 2)
                continue;
            const int channel = p->getChannelIndexInProcessBlockBuffer (false, b, 0);
            auto connect = [&] (const Node::Ptr& dst)
            {
                for (int c = 0; c < 2; ++c)
                    graph.addConnection ({ { instrument->nodeID, channel + c }, { dst->nodeID, c } });
            };
            bool received = false;
            if (auto* owner = project.findTrack (juce::Uuid (key)))   // a send of this output takes it away from the track as well
                for (auto& send : owner->sends)
                    if (send.srcBus == b)
                        received = true;
            for (auto& t : project.tracks)
                if (t->fedBy.toString() == key && t->fedBus == b)
                {
                    received = true;
                    if (! t->frozen)   // a frozen track plays its file instead
                        connect (head[t->id.toString()]);
                }
            if (! received)
                connect (next);
        }
    }

    // The master's plugins sit between the tracks and the master strip (before its fader, as in Reaper)
    Node::Ptr masterHead = masterNode;
    {
        Node::Ptr prev;
        for (auto& s : project.masterTrack.plugins)
        {
            auto it = pluginNodes.find (s.id.toString());
            if (it == pluginNodes.end() || s.bypassed)
                continue;
            if (prev != nullptr)
                connectAudio (prev, it->second);
            else
                masterHead = it->second;
            prev = it->second;
        }
        if (prev != nullptr)
            connectAudio (prev, masterNode);
    }

    masterPair = hwPair (project.masterOut);

    // One send: its source (the track's sound, before or after the fader, or an extra output of its instrument), a gain node, its destination
    auto wireSend = [&] (const juce::String& key, const Send& send, const Node::Ptr& post, const Node::Ptr& pre)
    {
        auto found = sendNodes.find (send.id.toString());
        if (found == sendNodes.end())
            return;
        auto& node = found->second;
        Node::Ptr src;
        int first = 0;
        if (send.srcBus == 0)
            src = send.preFader ? pre : post;
        else if (auto m = multiOut.find (key); m != multiOut.end())
        {
            auto* p = m->second.first->getProcessor();
            if (send.srcBus < p->getBusCount (false) && p->getChannelCountOfBus (false, send.srcBus) >= 2)
            {
                src = m->second.first;
                first = p->getChannelIndexInProcessBlockBuffer (false, send.srcBus, 0);
            }
        }
        if (src == nullptr)
            return;
        auto into = [&] (int from, int to) { graph.addConnection ({ { src->nodeID, from }, { node->nodeID, to } }); };
        if (send.mono == 0)
        {
            into (first, 0);
            into (first + 1, 1);
        }
        else
        {
            const int c = first + send.mono - 1;
            into (c, 0);
            if (send.to != Send::To::hardware)
                into (c, 1);
        }
        auto out = [&] (const Node::Ptr& dst, int from, int to)
        {
            if (to < dst->getProcessor()->getTotalNumInputChannels())
                graph.addConnection ({ { node->nodeID, from }, { dst->nodeID, to } });
        };
        if (send.to == Send::To::master)
            connectAudio (node, masterHead);
        else if (send.to == Send::To::hardware)
        {
            out (outNode, 0, send.toChannel);
            if (send.mono == 0)
                out (outNode, 1, send.toChannel + 1);
        }
        else if (send.toChannel == 0)
        {
            if (auto dest = head.find (send.dest.toString()); dest != head.end())
                connectAudio (node, dest->second);
        }
        else   // the sidechain input of the plugins of the track
            for (auto& plugin : chain[send.dest.toString()])
            {
                auto* p = plugin->getProcessor();
                if (p->getBusCount (true) > 1 && p->getChannelCountOfBus (true, 1) >= 1)
                {
                    const int base = p->getChannelIndexInProcessBlockBuffer (true, 1, 0);
                    const bool stereo = p->getChannelCountOfBus (true, 1) >= 2;
                    out (plugin, 0, base);
                    out (plugin, 1, stereo ? base + 1 : base);   // a mono sidechain input (ours) hears both sides together
                }
            }
    };

    for (auto& t : project.tracks)
    {
        const auto key = t->id.toString();
        auto& strip = trackNodes[key].strip;
        if (t->out.kind == Output::Kind::track && head.count (t->out.track.toString()) > 0)
            connectAudio (strip, head[t->out.track.toString()]);
        else if (t->out.kind == Output::Kind::hardware)
            connectAudio (strip, outNode, hwPair (t->out.channel));
        else if (t->out.kind == Output::Kind::master)
            connectAudio (strip, masterHead);

        for (auto& send : t->sends)
            wireSend (key, send, strip, tail[key]);
    }
    for (auto& send : project.masterSends)   // the master's strip is its own post-fader source
    {
        // a track can get back into the master later (its bus was deleted): that cable stays silent rather than loop
        if (send.to == Send::To::track && ! project.canRoute (Project::masterTrackId(), send.dest))
            continue;
        wireSend ({}, send, masterNode, masterNode);
    }
    connectAudio (masterNode, outNode, masterPair.load());
    runner.setSleeping (std::move (sleeping));
    runner.update (graph, blockSize, this);
    auto hardware = std::make_shared<std::vector<Node::Ptr>>();
    for (auto& [key, node] : pluginNodes)
        if (dynamic_cast<HardwareInsert*> (node->getProcessor()) != nullptr)
            hardware->push_back (node);
    inserts.publish (std::move (hardware));
}

void Engine::handleAsyncUpdate()
{
    graph.rebuild();
    runner.update (graph, blockSize, this);
}

std::shared_ptr<TrackRT> Engine::buildTrackRT (const std::vector<Clip>& clips)
{
    const double sr = sampleRate;
    auto rtTrack = std::make_shared<TrackRT>();
    for (auto& c : clips)
    {
        ClipRT r;
        r.type = c.type;
        r.start = (juce::int64) std::llround (c.start * sr);
        r.end = (juce::int64) std::llround (c.end() * sr);
        r.offset = c.offset;
        r.gain = c.gain;
        r.id = c.id.hash();
        r.fadeInShape = c.fadeInShape;
        r.fadeOutShape = c.fadeOutShape;
        r.lowPassIn = c.fadeInLowPass;
        r.lowPassOut = c.fadeOutLowPass;
        const auto half = (r.end - r.start) / 2;
        r.fadeIn = juce::jmin (half, (juce::int64) std::llround (c.fadeIn * sr));
        r.fadeOut = juce::jmin (half, (juce::int64) std::llround (c.fadeOut * sr));
        std::vector<CcEvent> effectsCc;   // the pitch bend that a tab's effects make
        if (c.type == Clip::Type::audio)
        {
            const auto stretched = ! c.processed() ? juce::File() : project.stretchFile (c);   // made in the background after an edit
            r.media = media.get (stretched.existsAsFile() ? stretched : c.file);
            if (stretched.existsAsFile())
                r.offset = 0.0;
            r.loop = c.audioLoops();
        }
        else
        {
            auto addNote = [&] (const Note& n)
            {
                const auto on = (juce::int64) std::llround ((c.start + n.start) * sr);
                if (on >= r.end)
                    return;
                const auto off = juce::jmin (r.end, on + juce::jmax<juce::int64> (1, (juce::int64) std::llround (n.length * sr)));
                r.notes.push_back ({ on, off, n.note, n.velocity });
            };
            auto played = c.notes;
            for (auto& n : c.repeatedNotes())   // a clip pulled out past its pattern repeats it
                played.push_back (n);
            if (effects::anyEffects (played))   // a tab: bends, slides, hammer-ons ... become what MIDI can say
            {
                const auto segs = project.tempoSegments();
                const double clipStart = c.start;
                auto spq = [&segs, clipStart] (double t)
                {
                    const double at = clipStart + t;
                    for (auto& s : segs)
                        if (at < s.end)
                            return 60.0 / s.bpm;
                    return segs.empty() ? 0.5 : 60.0 / segs.back().bpm;
                };
                std::vector<Note> realized;
                effects::realize (played, spq, realized, effectsCc);
                played = std::move (realized);
            }
            for (auto& n : played)
                addNote (n);
        }
        if (c.type == Clip::Type::midi)
        {
            auto addCc = [&] (const CcEvent& e)
            {
                const auto at = (juce::int64) std::llround ((c.start + e.time) * sr);
                if (at < r.end)
                    r.ccs.push_back ({ at, e.controller, e.value });
            };
            for (auto& e : c.cc)
                addCc (e);
            for (auto& e : c.repeatedCc())
                addCc (e);
            for (auto& e : effectsCc)
                addCc (e);
        }
        rtTrack->clips.push_back (std::move (r));
    }

    // Two audio clips that overlap at the end of the first and the start of the second crossfade over the overlap
    std::vector<ClipRT*> audio;
    for (auto& c : rtTrack->clips)
        if (c.type == Clip::Type::audio)
            audio.push_back (&c);
    std::sort (audio.begin(), audio.end(), [] (auto* a, auto* b) { return a->start < b->start; });
    for (size_t i = 0; i < audio.size(); ++i)
        for (size_t j = i + 1; j < audio.size(); ++j)
        {
            auto& a = *audio[i];
            auto& b = *audio[j];
            if (b.start >= a.end)
                break;
            if (b.start > a.start && b.end > a.end)
            {
                const auto length = a.end - b.start;
                if (a.fadeOut <= length)
                {
                    a.fadeOut = length;
                    a.crossfadeOut = true;
                }
                if (b.fadeIn <= length)
                {
                    b.fadeIn = length;
                    b.crossfadeIn = true;
                }
            }
        }
    return rtTrack;
}

void Engine::rebuildSnapshots()
{
    for (auto& t : project.tracks)
    {
        auto it = trackNodes.find (t->id.toString());
        if (it == trackNodes.end())
            continue;
        if (t->frozen && t->frozenFile.existsAsFile())   // a frozen track plays its rendered sound
        {
            Clip frozen;
            frozen.type = Clip::Type::audio;
            frozen.file = t->frozenFile;
            frozen.start = 0.0;
            frozen.length = t->frozenLength;
            frozen.fadeIn = frozen.fadeOut = 0.0;
            it->second.p->snapshot.publish (buildTrackRT ({ frozen }));
            for (auto& c : t->clips)
                if (auto cn = clipNodes.find (c.id.toString()); cn != clipNodes.end())
                    cn->second.sleep->start = cn->second.sleep->end = 0;
        }
        else
        {
            auto all = buildTrackRT (t->clips);   // one ClipRT for each clip, in the same order; the crossfades need all of them
            auto own = std::make_shared<TrackRT>();
            for (size_t i = 0; i < t->clips.size(); ++i)
            {
                auto cn = t->clips[i].plugins.empty() ? clipNodes.end() : clipNodes.find (t->clips[i].id.toString());
                if (cn == clipNodes.end())
                {
                    own->clips.push_back (std::move (all->clips[i]));
                    continue;
                }
                cn->second.sleep->rate = sampleRate;
                cn->second.sleep->start = all->clips[i].start;
                cn->second.sleep->end = all->clips[i].end;
                auto one = std::make_shared<TrackRT>();
                one->clips.push_back (std::move (all->clips[i]));
                cn->second.p->snapshot.publish (std::move (one));
            }
            it->second.p->snapshot.publish (std::move (own));
        }
    }
}

bool Engine::renderClips (const std::vector<Clip>& clips, double startSec, double endSec, const juce::File& outFile, double maxTail, double* tail)
{
    auto rt = buildTrackRT (clips);
    for (auto& c : rt->clips)
        if (c.type == Clip::Type::audio && (c.media == nullptr || c.media->failed))
            return false;
    for (int i = 0; i < 2000; ++i)   // clips on the timeline are loaded already; give a fresh import a moment
    {
        bool ready = true;
        for (auto& c : rt->clips)
            ready = ready && (c.type != Clip::Type::audio || c.media->ready);
        if (ready)
            break;
        juce::Thread::sleep (5);
    }
    for (auto& c : rt->clips)
        if (c.type == Clip::Type::audio && ! c.media->ready)
            return false;

    auto writer = makeAudioWriter (outFile, sampleRate, 2);
    if (writer == nullptr)
        return false;

    // One player for the clips without plugins, and one with a chain for each of the others. A chain runs ahead by its latency
    constexpr int block = 512;
    struct Voice
    {
        explicit Voice (double sr) : player (ctx)
        {
            ctx.sampleRate = sr;
            ctx.playing = true;
            player.setPlayConfigDetails (0, 2, sr, block);
            player.prepareToPlay (sr, block);
        }

        void run (juce::AudioBuffer<float>& out, juce::int64 pos, int n)
        {
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), 0, n);
            view.clear();
            juce::AudioBuffer<float> sides (buffer.getArrayOfWritePointers(), 2, 0, n);
            ctx.pos = pos;
            midi.clear();
            player.processBlock (sides, midi);
            view.setNotClear();   // it was written through the other buffer
            for (auto& p : plugins)
            {
                midi.clear();
                p->processBlock (view, midi);
                if (p->getTotalNumOutputChannels() == 1)
                    view.copyFrom (1, 0, view, 0, 0, n);
                for (int ch = 2; ch < view.getNumChannels(); ++ch)
                    view.clear (ch, 0, n);
            }
            for (int ch = 0; ch < 2; ++ch)
                out.addFrom (ch, 0, view, ch, 0, n);
        }

        RtContext ctx;
        TrackPlayer player;
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> plugins;
        juce::AudioBuffer<float> buffer { 2, block };
        juce::MidiBuffer midi;
        int latency = 0;
    };
    const auto first = (juce::int64) std::llround (startSec * sampleRate), last = (juce::int64) std::llround (endSec * sampleRate);
    juce::AudioBuffer<float> mix (2, block);
    std::vector<std::unique_ptr<Voice>> voices;
    voices.push_back (std::make_unique<Voice> (sampleRate));
    auto dry = std::make_shared<TrackRT>();
    for (size_t i = 0; i < clips.size(); ++i)
    {
        if (clips[i].plugins.empty())
        {
            dry->clips.push_back (std::move (rt->clips[i]));
            continue;
        }
        auto voice = std::make_unique<Voice> (sampleRate);
        int channels = 2;
        for (auto slot : clips[i].plugins)
        {
            juce::String error;
            const auto desc = scanned (slot.desc);
            auto p = slot.bypassed || ! desc || ! canHost (clips[i].id, *desc) ? nullptr : formats.createPluginInstance (*desc, sampleRate, block, error);
            if (p == nullptr)   // a missing plugin lets the sound through, as in playback
                continue;
            setUpPlugin (*p, slot);
            p->setNonRealtime (true);
            p->prepareToPlay (sampleRate, block);
            voice->latency += p->getLatencySamples();
            channels = juce::jmax (channels, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
            voice->plugins.push_back (std::move (p));
        }
        voice->buffer.setSize (channels, block);
        auto one = std::make_shared<TrackRT>();
        one->clips.push_back (std::move (rt->clips[i]));
        voice->player.snapshot.publish (std::move (one));
        for (int done = 0; done < voice->latency;)
        {
            const int n = juce::jmin (block, voice->latency - done);
            voice->run (mix, first + done, n);   // thrown away
            done += n;
        }
        voices.push_back (std::move (voice));
    }
    voices.front()->player.snapshot.publish (std::move (dry));

    const auto limit = last + (juce::int64) std::llround (maxTail * sampleRate), hush = (juce::int64) (ClipSleep::silence * sampleRate);
    auto loud = last;   // where the last sound of the tail is
    for (auto pos = first; pos < (voices.size() > 1 ? juce::jmin (limit, loud + hush) : last);)
    {
        const auto stop = pos < last ? last : limit;
        const int n = (int) juce::jmin ((juce::int64) block, stop - pos);
        juce::AudioBuffer<float> view (mix.getArrayOfWritePointers(), 2, 0, n);
        view.clear();
        for (auto& v : voices)
            v->run (view, pos + v->latency, n);
        writer->writeFromAudioSampleBuffer (view, 0, n);
        pos += n;
        if (pos > last && view.getMagnitude (0, n) > 1.0e-5f)
            loud = pos;
    }
    if (tail != nullptr)
        *tail = (double) (loud - last) / sampleRate;
    return true;
}

void Engine::updateMix()
{
    // A soloed track also keeps audible whatever it feeds (its output track and the tracks it sends to)
    std::set<juce::String> heard;
    std::vector<juce::Uuid> todo;
    bool anySolo = false;
    for (auto& t : project.tracks)
        if (t->solo)
        {
            anySolo = true;
            todo.push_back (t->id);
            for (auto& inside : project.tracks)   // soloing a folder solos the tracks inside it
                if (project.isInside (*inside, t->id))
                    todo.push_back (inside->id);
        }
    if (anySolo)
        for (auto& s : project.masterSends)   // and what plays the master stays audible
            if (s.to == Send::To::track)
                todo.push_back (s.dest);
    while (! todo.empty())
    {
        const auto id = todo.back();
        todo.pop_back();
        if (! heard.insert (id.toString()).second)
            continue;
        if (auto* t = project.findTrack (id))
        {
            if (t->out.kind == Output::Kind::track)
                todo.push_back (t->out.track);
            for (auto& s : t->sends)
                if (s.to == Send::To::track)
                    todo.push_back (s.dest);
        }
        for (auto& fed : project.tracks)   // and the tracks that play its instrument's outputs
            if (fed->fedBy == id)
                todo.push_back (fed->id);
    }

    for (auto& t : project.tracks)
    {
        auto it = trackNodes.find (t->id.toString());
        if (it == trackNodes.end())
            continue;
        auto& tn = it->second;
        const bool audible = ! t->mute && (! anySolo || heard.count (t->id.toString()) > 0);
        tn.s->volume = juce::Decibels::decibelsToGain (t->volumeDb, -100.0f);
        tn.s->pan = t->pan;
        for (int b = 0; b < maxEqBands; ++b)
        {
            const bool used = b < (int) t->eq.size();
            tn.s->eq[b].freq = used ? t->eq[(size_t) b].freq : 1000.0f;
            tn.s->eq[b].q = used ? t->eq[(size_t) b].q : 1.0f;
            tn.s->eq[b].gain = used ? t->eq[(size_t) b].gainDb : 0.0f;
        }
        tn.s->audible = audible ? 1.0f : 0.0f;
        tn.s->fuse = fuseLimit.load();
        if (tn.fuseReported && ! t->mute)
        {
            tn.fuseReported = false;
            tn.s->blown = false;
        }
        for (auto& send : t->sends)
            if (auto node = sendNodes.find (send.id.toString()); node != sendNodes.end())
            {
                auto* gainNode = static_cast<SendGain*> (node->second->getProcessor());
                gainNode->gain = audible && ! send.mute ? juce::Decibels::decibelsToGain (send.db, -100.0f) : 0.0f;
                gainNode->pan = send.pan;
            }
        tn.p->inputChannel = t->inputChannel;
        tn.p->inputStereo = t->inputStereo;
        tn.p->moreInputs = (int) t->moreInputs.size();
        for (size_t k = 0; k < t->moreInputs.size(); ++k)
        {
            tn.p->moreChannel[k] = t->moreInputs[k].channel;
            tn.p->moreStereo[k] = t->moreInputs[k].stereo;
        }
        tn.p->armed = t->armed;
        tn.p->inputMidi = t->input == Track::Input::midi;
    }
    for (auto& send : project.masterSends)
        if (auto node = sendNodes.find (send.id.toString()); node != sendNodes.end())
        {
            auto* gainNode = static_cast<SendGain*> (node->second->getProcessor());
            gainNode->gain = send.mute ? 0.0f : juce::Decibels::decibelsToGain (send.db, -100.0f);
            gainNode->pan = send.pan;
        }
    master->volume = juce::Decibels::decibelsToGain (project.masterDb, -100.0f);
    for (int b = 0; b < maxEqBands; ++b)
    {
        const bool used = b < (int) project.masterEq.size();
        master->eq[b].freq = used ? project.masterEq[(size_t) b].freq : 1000.0f;
        master->eq[b].q = used ? project.masterEq[(size_t) b].q : 1.0f;
        master->eq[b].gain = used ? project.masterEq[(size_t) b].gainDb : 0.0f;
    }
    rt.monitor = project.monitor;
#if JUCE_LINUX
    if (inputWanted() != inputRequested)   // later: restarting the device from inside a project notification is not safe
    {
        juce::MessageManager::callAsync ([this, weak = std::weak_ptr<bool> (alive)]
        {
            if (! weak.expired())
                applyInputGate();
        });
    }
#endif

    const juce::ScopedLock sl (midiLock);
    armedMidi.clear();
    for (auto& t : project.tracks)
        if (t->armed && t->input == Track::Input::midi)
            if (auto it = trackNodes.find (t->id.toString()); it != trackNodes.end())
                armedMidi.push_back ({ t->id, it->second.p });
}

void Engine::structureChanged()
{
    rebuildGraph();
    rebuildSnapshots();
    rebuildAutomation();
    updateMix();
}

namespace
{
// The loudness of a track as another track's LFO follows it: the loudest sample of each block, 0 (-60 dB) .. 1 (0 dB)
struct FollowerSink : ModSink
{
    explicit FollowerSink (juce::AudioProcessorGraph::Node::Ptr n) : node (std::move (n)), strip (static_cast<Strip*> (node->getProcessor())) {}

    void apply (juce::int64, int, int) override {}
    void idle() override { previous = current = 0.0f; strip->blockPeak = 0.0f; }
    void endBlock (int) override
    {
        const float peak = strip->blockPeak.exchange (0.0f);
        previous = current;
        current = peak > 1.0e-6f ? juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak) + 60.0f) / 60.0f) : 0.0f;
    }

    juce::AudioProcessorGraph::Node::Ptr node;
    Strip* strip;
    float previous = 0.0f, current = 0.0f;   // the last two blocks' levels: a block ramps from one to the other
};

// One LFO (or follower) setting one control between the pieces of a block
struct TargetSink : ModSink
{
    TargetSink (const Modulator& modulator, juce::AudioProcessorGraph::Node::Ptr n, int paramIndex_, double rate, const std::atomic<const TempoMapRT*>& tempoMap,
                std::shared_ptr<FollowerSink> f)
        : m (modulator), node (std::move (n)), paramIndex (paramIndex_), sampleRate (rate), tempo (tempoMap), follower (std::move (f))
    {
        if (m.isParam())
            instance = dynamic_cast<juce::AudioPluginInstance*> (node->getProcessor());
        else
            strip = static_cast<Strip*> (node->getProcessor());
    }

    void apply (juce::int64 blockStart, int offset, int blockSamples) override
    {
        double v;
        if (follower != nullptr)
        {
            const double level = follower->previous + (follower->current - follower->previous) * ((double) offset / (double) juce::jmax (1, blockSamples));
            const double ms = level > smoothed ? m.attack : m.release;
            smoothed += (level - smoothed) * (1.0 - std::exp (-(double) GraphRunner::modulationStep / (sampleRate * ms * 0.001)));
            v = m.fromLevel (smoothed);
        }
        else
        {
            const auto pos = blockStart + offset;
            double cycles = (double) pos / sampleRate * m.rate;
            if (m.sync)
                if (auto* map = tempo.load(); map != nullptr)
                {
                    size_t si = 0;
                    while (si + 1 < map->segs.size() && map->segs[si + 1].startSample <= pos)
                        ++si;
                    auto& s = map->segs[si];
                    cycles = (s.startPpq + (double) (pos - s.startSample) / sampleRate * s.bpm / 60.0) / m.rate;
                }
            v = m.valueAt (cycles);
        }

        if (instance != nullptr)
        {
            auto& params = instance->getParameters();
            if (paramIndex >= 0 && paramIndex < params.size())
                if (auto* p = params[paramIndex]; std::abs (p->getValue() - (float) v) > 1.0e-5f)
                    p->setValue ((float) v);
        }
        else if (strip != nullptr)
        {
            if (m.target == "volume")
                strip->modGain = juce::Decibels::decibelsToGain ((float) v, -59.5f);
            else
                strip->modPan = (float) v;
            strip->tapOffset = offset;
        }
    }

    void idle() override
    {
        if (strip != nullptr)
        {
            strip->modGain = 1.0f;
            strip->modPan = 0.0f;
            strip->tapOffset = 0;
        }
        smoothed = 0.0;
    }

    Modulator m;
    juce::AudioProcessorGraph::Node::Ptr node;
    juce::AudioPluginInstance* instance = nullptr;
    Strip* strip = nullptr;
    int paramIndex = 0;
    double sampleRate;
    const std::atomic<const TempoMapRT*>& tempo;
    std::shared_ptr<FollowerSink> follower;
    double smoothed = 0.0;
};
}

void Engine::rebuildAutomation()
{
    auto a = std::make_shared<AutoRT>();
    for (auto& t : project.tracks)
    {
        auto it = trackNodes.find (t->id.toString());
        if (it == trackNodes.end())
            continue;
        AutoRT::TrackAuto ta;
        ta.strip = it->second.strip;
        ta.absolute = t->autoMode != 0;
        for (auto& e : t->envelopes)
        {
            if (e.points.empty())
                continue;
            AutoRT::Lane lane;
            lane.env = e;
            if (e.target == "volume")
                lane.kind = 0;
            else if (e.target == "pan")
                lane.kind = 1;
            else if (e.target == "mute")
                lane.kind = 2;
            else if (e.isParam())
            {
                if (writtenParams.count (e.target) > 0)
                    continue;
                const auto parts = juce::StringArray::fromTokens (e.target, ":", "");
                auto node = parts.size() == 3 ? pluginNodes.find (parts[1]) : pluginNodes.end();
                if (node == pluginNodes.end())
                    continue;
                lane.kind = 3;
                lane.plugin = node->second;
                lane.paramIndex = parts[2].getIntValue();
            }
            else
                continue;
            ta.lanes.push_back (std::move (lane));
        }
        if (! ta.lanes.empty() || true)
            a->tracks.push_back (std::move (ta));
    }
    automation.publish (a);

    // the LFOs: a strip's LFO is cleared first, so that one that is gone stops
    for (auto& [id, tn] : trackNodes)
    {
        tn.s->modGain = 1.0f;
        tn.s->modPan = 0.0f;
        tn.s->tapOffset = 0;
    }
    auto table = std::make_shared<ModTable>();
    std::map<juce::String, std::shared_ptr<FollowerSink>> followers;
    for (auto& t : project.tracks)
        for (auto& m : t->modulators)
        {
            if (! m.on || m.depth <= 0.0)
                continue;
            juce::AudioProcessorGraph::Node::Ptr node;
            int paramIndex = 0;
            if (m.target == "volume" || m.target == "pan")
            {
                if (auto it = trackNodes.find (t->id.toString()); it != trackNodes.end())
                    node = it->second.strip;
            }
            else if (m.isParam())
            {
                const auto parts = juce::StringArray::fromTokens (m.target, ":", "");
                if (auto found = parts.size() == 3 ? pluginNodes.find (parts[1]) : pluginNodes.end(); found != pluginNodes.end())
                {
                    node = found->second;
                    paramIndex = parts[2].getIntValue();
                }
            }
            if (node == nullptr)
                continue;
            std::shared_ptr<FollowerSink> follower;
            if (m.source.isNotEmpty())
            {
                auto src = trackNodes.find (m.source);
                if (src == trackNodes.end() || m.source == t->id.toString())   // gone, or itself: nothing to follow
                    continue;
                auto& shared = followers[m.source];
                if (shared == nullptr)
                {
                    shared = std::make_shared<FollowerSink> (src->second.strip);
                    table->entries.push_back ({ nullptr, shared });
                }
                follower = shared;
            }
            table->entries.push_back ({ node->getProcessor(), std::make_shared<TargetSink> (m, node, paramIndex, sampleRate, blockTempo, std::move (follower)) });
        }
    runner.setModulation (std::move (table));
}

void Engine::applyAutomation (juce::int64 pos, bool playing)
{
    auto* a = automation.acquire();
    if (a == nullptr || (! playing && pos == lastAutoPos && a == lastAuto))   // stopped: only when something moved
        return;
    lastAuto = a;
    lastAutoPos = pos;
    const double t = (double) pos / sampleRate;
    for (auto& ta : a->tracks)
    {
        auto* strip = static_cast<Strip*> (ta.strip->getProcessor());
        float gain = 1.0f, pan = 0.0f, mute = 0.0f;
        bool hasVolume = false, hasPan = false;
        for (auto& lane : ta.lanes)
        {
            const double v = lane.env.valueAt (t);
            switch (lane.kind)
            {
                case 0: gain = juce::Decibels::decibelsToGain ((float) v, -59.5f); hasVolume = true; break;
                case 1: pan = (float) v; hasPan = true; break;
                case 2: mute = v > 0.5 ? 1.0f : 0.0f; break;
                default:
                    if (auto* instance = dynamic_cast<juce::AudioPluginInstance*> (lane.plugin->getProcessor()))
                    {
                        auto& params = instance->getParameters();
                        if (lane.paramIndex >= 0 && lane.paramIndex < params.size())
                            if (auto* p = params[lane.paramIndex]; std::abs (p->getValue() - (float) v) > 1.0e-4f)
                                p->setValue ((float) v);
                    }
                    break;
            }
        }
        strip->overrideVolume = ta.absolute && hasVolume;
        strip->overridePan = ta.absolute && hasPan;
        strip->autoGain = gain;
        strip->autoPan = pan;
        strip->autoMute = mute;
    }
}

void Engine::clipsChanged()
{
    if (clipChains() != builtChains)   // a clip with plugins came, went or changed its track
    {
        rebuildGraph();
        updateMix();   // the sums of the tracks are new nodes
    }
    rebuildSnapshots();
    updateLoop();
}

void Engine::updateLoop()
{
    const auto own = project.loopEnd > project.loopStart;
    loopOn = project.loopOn;
    loopStart = own ? (juce::int64) std::llround (project.loopStart * sampleRate) : 0;
    loopEnd = (juce::int64) std::llround ((own ? project.loopEnd : project.length()) * sampleRate);
}
void Engine::mixChanged() { updateMix(); }

void Engine::settingsChanged()
{
    updateLoop();
    metronome = project.metronome;
    clickAccent = project.clickAccent;
    clickSound = project.clickSound;
    clickOut = project.clickOut;
    clickPoly = project.clickPoly;
    clickGain = juce::Decibels::decibelsToGain (project.clickDb);
    const auto map = makeTempoMap (project, sampleRate);
    metronomeTempo.publish (map);
    hostTempo.publish (map);
    rt.monitor = project.monitor;
}

void Engine::setFuse (bool on, float db)
{
    fuseLimit = on ? juce::Decibels::decibelsToGain (db) : 0.0f;
    if (! on)
    {
        resetOutputFuse();
        for (auto& [key, tn] : trackNodes)
        {
            tn.s->blown = false;
            tn.fuseReported = false;
        }
    }
    updateMix();
}

void Engine::pollFuses()
{
    juce::StringArray muted;
    for (auto& t : project.tracks)
    {
        auto it = trackNodes.find (t->id.toString());
        if (it == trackNodes.end() || it->second.fuseReported || ! it->second.s->blown.load())
            continue;
        t->mute = true;
        it->second.fuseReported = true;
        muted.add (t->name);
    }
    if (! muted.isEmpty())
        project.sendMix();
    if (onFuse)
        for (auto& name : muted)
            onFuse (name);
    if (outputBlown.load() && ! outputReported)
    {
        outputReported = true;
        if (onFuse)
            onFuse ({});
    }
}

void Engine::timerCallback()
{
    pollFuses();
#if JUCE_LINUX
    if (inputWanted() != inputRequested)
        applyInputGate();
#endif
    for (auto& [key, tn] : trackNodes)
        tn.p->snapshot.collect();
    for (auto& [key, cn] : clipNodes)
        cn.p->snapshot.collect();
    if (recording && recordEnd.load() > 0 && rt.pos.load() >= recordEnd.load())
        finishRecording (true);   // the punch-out
    metronomeTempo.collect();
    hostTempo.collect();
    automation.collect();
    auditioned.collect();
    runner.collect();
    inserts.collect();
    liveRender.collect();
    for (auto& [key, node] : pluginNodes)
        if (auto* hardware = dynamic_cast<HardwareInsert*> (node->getProcessor()))
            if (const auto text = hardware->poll(); text.isNotEmpty() && onInsertMeasured)
                onInsertMeasured (text);
}

void Engine::prepare (double sr, int bs)
{
    sampleRate = sr;
    blockSize = juce::jmax (bs, 64);
    rt.sampleRate = sr;
    rt.deviceOutputs = numOutputs;
    const int big = juce::jmax (blockSize, 8192);
    scratch.setSize (numOutputs, big);
    silence.assign ((size_t) big, 0.0f);
    graph.setPlayConfigDetails (2, numOutputs, sr, blockSize);
    graph.prepareToPlay (sr, blockSize);
    runner.update (graph, blockSize, this);
    settingsChanged();
    rebuildSnapshots();
    rebuildAutomation();
    updateMix();
}

// ---------------------------------------------------------------- plugins

bool Engine::canHost (const juce::Uuid& owner, const juce::PluginDescription& desc) const
{
    return project.findClip (owner) == nullptr || desc.pluginFormatName != HardwareInsertFormat::formatName;
}

void Engine::addPlugin (const juce::Uuid& owner, const juce::PluginDescription& desc)
{
    const bool clip = project.findClip (owner) != nullptr;
    if (project.findChain (owner) == nullptr || ! canHost (owner, desc) || (clip && project.chainLocked (owner)))
        return;
    if (clip)
        project.checkpoint();
    PluginSlot s;
    s.desc = desc;
    project.findChain (owner)->push_back (std::move (s));
    project.sendStructure();
}

void Engine::removePlugin (const juce::Uuid& owner, const juce::Uuid& slotId)
{
    auto* chain = project.findChain (owner);
    if (chain == nullptr)
        return;
    if (project.findClip (owner) != nullptr)
        project.checkpoint();
    std::erase_if (*chain, [&] (auto& s) { return s.id == slotId; });
    failedPlugins.erase (slotId.toString());
    project.sendStructure();
}

void Engine::reorderPlugin (const juce::Uuid& owner, const juce::Uuid& slotId, int index)
{
    auto* chain = project.findChain (owner);
    if (chain == nullptr || index < 0 || index >= (int) chain->size())
        return;
    auto it = std::find_if (chain->begin(), chain->end(), [&] (auto& s) { return s.id == slotId; });
    if (it == chain->end() || it - chain->begin() == index)
        return;
    if (project.findClip (owner) != nullptr)
        project.checkpoint();
    auto moved = std::move (*it);
    chain->erase (it);
    chain->insert (chain->begin() + index, std::move (moved));
    project.sendStructure();
}

void Engine::movePlugin (const juce::Uuid& from, const juce::Uuid& slotId, const juce::Uuid& to, int index, bool copy, bool undoStep)
{
    auto* source = project.findChain (from);
    auto* target = project.findChain (to);
    if (source == nullptr || target == nullptr || project.chainLocked (from) || project.chainLocked (to))
        return;
    auto it = std::find_if (source->begin(), source->end(), [&] (auto& s) { return s.id == slotId; });
    if (it == source->end() || ! canHost (to, it->desc))
        return;
    const int old = (int) (it - source->begin());
    if (index < 0)
        index = (int) target->size();
    if (! copy && source == target && (index == old || index == old + 1))
        return;
    syncPluginStates();
    if (undoStep)
        project.checkpoint (true, false, true);
    auto slot = *it;
    if (copy)
        slot.id = juce::Uuid();   // a new instance, loaded with the same state
    else
    {
        source->erase (it);
        if (source == target && index > old)
            --index;
    }
    target->insert (target->begin() + juce::jlimit (0, (int) target->size(), index), std::move (slot));
    if (auto* a = project.findTrack (from); a != nullptr && ! copy && source != target)   // its envelopes and LFOs go along; a clip has none
    {
        auto* b = project.findTrack (to);
        const auto prefix = "plugin:" + slotId.toString() + ":";
        auto belongs = [&] (auto& e) { return e.target.startsWith (prefix); };
        if (b != nullptr)
        {
            for (auto& e : a->envelopes)
                if (belongs (e))
                    b->envelopes.push_back (e);
            for (auto& m : a->modulators)
                if (belongs (m))
                    b->modulators.push_back (m);
        }
        std::erase_if (a->envelopes, belongs);
        std::erase_if (a->modulators, belongs);
    }
    project.sendStructure();
    rebuildAutomation();
}

void Engine::moveChain (const juce::Uuid& from, const juce::Uuid& to, bool copy)
{
    auto* source = project.findChain (from);
    auto* target = project.findChain (to);
    if (source == nullptr || target == nullptr || source == target || source->empty() || project.chainLocked (from) || project.chainLocked (to))
        return;
    syncPluginStates();
    project.checkpoint (true, false, true);
    std::vector<juce::Uuid> slots;
    for (auto& s : *source)
        slots.push_back (s.id);
    for (auto& slot : slots)
        movePlugin (from, slot, to, -1, copy, false);
}

bool Engine::isSlotOn (const PluginSlot& slot) const
{
    auto* power = powerParameter (getPluginInstance (slot.id));
    return ! slot.bypassed && (power == nullptr || power->getValue() >= 0.5f);
}

void Engine::setBypassed (const juce::Uuid& slotId, bool bypassed)
{
    if (auto* s = findSlot (slotId.toString()))
    {
        auto* power = powerParameter (getPluginInstance (slotId));
        if (power != nullptr)
            power->setValueNotifyingHost (bypassed ? 0.0f : 1.0f);
        if (power == nullptr && s->bypassed != bypassed)   // a clip's chain is undone with the clip
            for (auto& t : project.tracks)
                for (auto& c : t->clips)
                    if (std::any_of (c.plugins.begin(), c.plugins.end(), [&] (auto& x) { return x.id == slotId; }))
                        project.checkpoint();
        s->bypassed = power == nullptr && bypassed;
        project.sendStructure();
    }
}

juce::AudioPluginInstance* Engine::getPluginInstance (const juce::Uuid& slotId) const
{
    auto it = pluginNodes.find (slotId.toString());
    return it == pluginNodes.end() ? nullptr : dynamic_cast<juce::AudioPluginInstance*> (it->second->getProcessor());
}

int Engine::lastTouchedParam (const juce::Uuid& slotId) const
{
    auto* p = getPluginInstance (slotId);
    return p != nullptr && p == touchedPlugin && touchedParam < p->getParameters().size() ? touchedParam.load() : -1;
}

void Engine::syncPluginStates()
{
    project.eachChain ([this] (auto& chain) { syncChain (chain); });
}

void Engine::syncChain (std::vector<PluginSlot>& chain) const
{
    for (auto& s : chain)
        if (auto* p = getPluginInstance (s.id))
        {
            s.state.reset();
            p->getStateInformation (s.state);
        }
}

void Engine::applyPluginStates()
{
    auto apply = [this] (const PluginSlot& s)
    {
        if (s.state.getSize() == 0)
            return;
        if (auto* p = getPluginInstance (s.id))
        {
            juce::MemoryBlock live;
            p->getStateInformation (live);
            if (live != s.state)
                p->setStateInformation (s.state.getData(), (int) s.state.getSize());
        }
    };
    project.eachChain ([&] (auto& chain)
    {
        for (auto& s : chain)
            apply (s);
    });
}

void Engine::duckMaster (bool on)
{
    master->audible = on ? 0.0f : 1.0f;
}

void Engine::sendLiveMidi (const juce::Uuid& trackId, juce::MidiMessage message)
{
    if (auto it = trackNodes.find (trackId.toString()); it != trackNodes.end())
    {
        message.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
        it->second.p->midiIn.addMessageToQueue (message);
    }
}

// ---------------------------------------------------------------- meters

std::pair<float, float> Engine::takePeaks (const juce::Uuid& trackId)
{
    auto it = trackNodes.find (trackId.toString());
    if (it == trackNodes.end())
        return {};
    return { it->second.s->peakL.exchange (0.0f), it->second.s->peakR.exchange (0.0f) };
}

std::pair<float, float> Engine::takeMasterPeaks()
{
    return { master->peakL.exchange (0.0f), master->peakR.exchange (0.0f) };
}

// ---------------------------------------------------------------- audio thread

void Engine::setNumOutputs (int n)
{
    numOutputs = juce::jlimit (2, 64, n);
    prepare (sampleRate, blockSize);
    rebuildGraph();
    updateMix();   // rebuildGraph empties the list of tracks that get live MIDI
}

void Engine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    inputLatency = device->getInputLatencyInSamples();
    rt.deviceInputs = device->getActiveInputChannels().countNumberOfSetBits();
    rt.roundTrip = inputLatency + device->getOutputLatencyInSamples();
    numOutputs = juce::jlimit (2, 64, device->getActiveOutputChannels().countNumberOfSetBits());
    prepare (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    rebuildGraph();
    updateMix();
    deviceRunning = true;
}

void Engine::audioDeviceStopped()
{
    deviceRunning = false;
}

void Engine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int numSamples,
                                               const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;
    numSamples = juce::jmin (numSamples, scratch.getNumSamples());

    bool playing = rt.playing.load();
    const bool rec = recording.load();
    const auto* live = liveRender.acquire();
    if (live != nullptr)
        live->taken = true;
    const auto* hardware = inserts.acquire();
    const float* inPtr[64];
    const int nIn = juce::jmin (numIn, 64);
    int done = 0;

    while (done < numSamples)
    {
        int chunk = juce::jmin (numSamples - done, blockSize);
        auto pos = rt.pos.load();

        if (playing && (rec ? recLoopEnd.load() > recLoopStart.load() : loopOn.load()))
        {
            const auto ls = rec ? recLoopStart.load() : loopStart.load(), le = rec ? recLoopEnd.load() : loopEnd.load();
            if (le > ls)
            {
                if (pos >= le)
                {
                    pos = ls;
                    rt.pos = pos;
                }
                chunk = (int) juce::jmin ((juce::int64) chunk, le - pos);
            }
        }

        for (int ch = 0; ch < nIn; ++ch)
            inPtr[ch] = in[ch] != nullptr ? in[ch] + done : silence.data();
        rt.input = inPtr;
        rt.numInputs = nIn;

        const bool countingIn = rec && pos < countInEnd;   // the clicks before a recording: nothing is recorded or played yet
        if (countingIn)
            chunk = (int) juce::jmin ((juce::int64) chunk, countInEnd - pos);
        const auto punchOut = recordEnd.load();
        const bool preRoll = rec && ! countingIn && pos < recordStart;   // a punch: the project plays up to the punch-in
        if (preRoll)
            chunk = (int) juce::jmin ((juce::int64) chunk, recordStart - pos);
        const bool punchedOut = rec && punchOut > 0 && pos >= punchOut;   // past the punch-out: playing only, until the message thread ends the recording
        if (rec && ! countingIn && ! preRoll && ! punchedOut && punchOut > 0)
            chunk = (int) juce::jmin ((juce::int64) chunk, punchOut - pos);

        if (rec && ! countingIn && ! preRoll && ! punchedOut)
        {
            const juce::ScopedTryLock tl (recLock);
            if (tl.isLocked())
            {
                for (auto& r : recorders)
                {
                    const float* ptrs[2];
                    for (int c = 0; c < r->numChannels; ++c)
                        ptrs[c] = r->channel + c < nIn ? inPtr[r->channel + c] : silence.data();   // NOSONAR: the channel is clamped to 0..62 wherever it is set
                    if (! r->more.empty())
                    {
                        // the inputs of the track are summed; a mono one plays on both sides of a stereo take
                        const auto side = [&] (int ch) { return ch < nIn ? inPtr[ch] : silence.data(); };
                        const float* own[2] = { ptrs[0], r->inputStereo ? ptrs[1] : ptrs[0] };
                        for (int c = 0; c < r->numChannels; ++c)
                            std::copy (own[c], own[c] + chunk, r->mix[c].begin());
                        for (auto& tap : r->more)
                            for (int c = 0; c < r->numChannels; ++c)
                            {
                                const float* src = side (tap.channel + (tap.stereo ? c : 0));
                                for (int i = 0; i < chunk; ++i)
                                    r->mix[c][(size_t) i] += src[i];
                            }
                        for (int c = 0; c < r->numChannels; ++c)
                            ptrs[c] = r->mix[c].data();
                    }
                    r->writer->write (ptrs, chunk);
                    r->written += chunk;
                    for (int i = 0; i < chunk; ++i)
                    {
                        for (int c = 0; c < r->numChannels; ++c)
                            r->acc = juce::jmax (r->acc, std::abs (ptrs[c][i]));
                        if (++r->accCount == peakStep)
                        {
                            const int n = r->numPeaks.load();
                            if (n < maxPeaks)
                            {
                                r->peaks[n].store (r->acc);
                                r->numPeaks.store (n + 1);
                            }
                            r->acc = 0.0f;
                            r->accCount = 0;
                        }
                    }
                }
                recordedSamples += chunk;
            }
        }

        juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), numOutputs, done, chunk);
        view.clear();
        applyAutomation (pos, playing);
        blockTempo = hostTempo.acquire();
        if (hardware != nullptr)
            for (auto& node : *hardware)
                static_cast<HardwareInsert*> (node->getProcessor())->beginBlock();
        runner.process (view, pos, playing);
        if (live != nullptr && playing)
            capture (*live, view, pos);
        if (hardware != nullptr)
            for (auto& node : *hardware)
                static_cast<HardwareInsert*> (node->getProcessor())->addSend (view);
        if (countingIn)
            view.clear();

        {
            const bool clicking = playing && live == nullptr && (metronome.load() || countingIn);
            const auto* map = clicking ? metronomeTempo.acquire() : nullptr;
            const int ownPair = clickOut.load(), clickPair = ownPair >= 0 && ownPair + 1 < numOutputs ? ownPair : masterPair.load();
            float* const to[] { view.getWritePointer (clickPair), view.getWritePointer (clickPair + 1) };
            clickVoice.render (map, pos, chunk, clickSound.load(), clickAccent.load(), clickGain.load(), to, 2);
            clickPolyVoice.render (clickPoly.load() && ! countingIn ? map : nullptr, pos, chunk, clickSound.load(), clickAccent.load(), clickGain.load(), to, 2);
        }

        if (auto* piece = auditioned.acquire(); piece != nullptr && piece->getNumSamples() > 0 && ! playing)
        {
            if (piece != lastAudition)
                auditionPos = 0;
            lastAudition = piece;
            for (int i = 0; i < chunk; ++i, ++auditionPos)
            {
                auditionPos %= piece->getNumSamples();
                for (int c = 0; c < 2; ++c)
                    view.addSample (masterPair.load() + c, i, piece->getSample (juce::jmin (c, piece->getNumChannels() - 1), auditionPos));
            }
        }
        else
            lastAudition = nullptr;

        if (playing)
            rt.pos = pos + chunk;
        if (live != nullptr && playing && (live->stop.load() || pos + chunk >= live->last))
        {
            rt.playing = playing = false;
            live->done = true;   // the last time this render is touched
        }
        done += chunk;
    }
    rt.input = nullptr;
    rt.numInputs = 0;

    // what a track's own fuse cannot see: many tracks together, the master's plugins, sends straight to the outputs
    if (const float limit = fuseLimit.load(); limit > 0.0f)
    {
        juce::AudioBuffer<float> all (scratch.getArrayOfWritePointers(), numOutputs, 0, done);
        if (outputBlown.load() || overLimit (all, limit))
        {
            outputBlown = true;
            all.clear();
        }
    }

    for (int ch = 0; ch < numOut; ++ch)
    {
        if (out[ch] == nullptr)
            continue;
        if (ch < numOutputs)
            juce::FloatVectorOperations::copy (out[ch], scratch.getReadPointer (ch), done);
        else
            juce::FloatVectorOperations::clear (out[ch], done);
    }
}

void Engine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    if (onMidiMessage)
        onMidiMessage (message);
    const juce::ScopedLock sl (midiLock);
    for (auto& [id, player] : armedMidi)
    {
        player->midiIn.addMessageToQueue (message);
        if (recording && rt.pos.load() >= recordStart && (recordEnd.load() == 0 || rt.pos.load() < recordEnd.load()))   // not during the count-in, nor outside a punch
        {
            const juce::ScopedLock rl (recLock);
            midiEvents.push_back ({ id, (double) recordStart / sampleRate + (juce::Time::getMillisecondCounterHiRes() - recordWallStart) / 1000.0, message });
        }
    }
}

juce::Optional<juce::AudioPlayHead::PositionInfo> Engine::getPosition() const
{
    PositionInfo info;
    const auto p = rt.pos.load();
    const double seconds = (double) p / sampleRate;
    info.setTimeInSamples (p);
    info.setTimeInSeconds (seconds);
    if (auto* map = blockTempo.load(); map != nullptr)
    {
        size_t si = 0;
        while (si + 1 < map->segs.size() && map->segs[si + 1].startSample <= p)
            ++si;
        auto& s = map->segs[si];
        info.setBpm (s.bpm);
        info.setTimeSignature (TimeSignature { s.num, s.den });
        info.setPpqPosition (s.startPpq + (double) (p - s.startSample) / sampleRate * s.bpm / 60.0);
    }
    info.setIsPlaying (rt.playing.load());
    info.setIsRecording (recording.load());
    info.setIsLooping (loopOn.load());
    return info;
}

// ---------------------------------------------------------------- offline render

void Engine::capture (const LiveRender& live, const juce::AudioBuffer<float>& view, juce::int64 pos)
{
    const int n = view.getNumSamples(), skip = (int) juce::jlimit ((juce::int64) 0, (juce::int64) n, live.first - pos);
    const int count = (int) juce::jmin ((juce::int64) n, live.last - pos) - skip;
    if (live.stop.load() || count <= 0)
        return;
    const auto& source = live.tapStrip != nullptr ? live.tap : view;
    const int left = live.tapStrip != nullptr ? 0 : masterPair.load();
    for (int ch = 0; ch < 2; ++ch)
    {
        live.mix.copyFrom (ch, 0, source, left + ch, skip, count);
        live.peak = juce::jmax (live.peak.load(), live.mix.getMagnitude (ch, 0, count));
        if (live.dithered)
            for (int i = 0; i < count; ++i)
                live.mix.getWritePointer (ch)[i] += (live.dither.nextFloat() - live.dither.nextFloat()) / 32768.0f;
    }
    if (! live.writer->write (live.mix.getArrayOfReadPointers(), count))
        live.lost = live.stop = true;
}

Engine::RenderResult Engine::renderLive (const juce::File& outFile, double startSec, double endSec, const std::function<bool (float)>& progress,
                                         const RenderFormat& format)
{
    RenderResult result;
    const auto tapped = format.tapTrack.isNull() ? trackNodes.end() : trackNodes.find (format.tapTrack.toString());
    const auto& endNode = tapped != trackNodes.end() ? tapped->second.strip : outNode;
    const auto hardware = insertsInto (endNode);
    if (! deviceRunning || ! std::all_of (hardware.begin(), hardware.end(), [] (auto* h) { return h->usable(); }))
        result.error = TRANS ("The sound goes through a Hardware Insert, but the audio device is off or does not have its channels. Switch the device on, or bypass the insert.");
    else if (format.sampleRate > 0.0 && std::abs (format.sampleRate - sampleRate) > 0.5)
        result.error = TRANS ("Through a Hardware Insert the render runs at the sample rate of the audio device. Choose this rate: ") + juce::String (sampleRate, 0) + " Hz";
    if (result.error.isNotEmpty())
        return result;

    outFile.deleteFile();
    auto file = makeAudioWriter (outFile, sampleRate, 2, format.bits);
    if (file == nullptr)
    {
        result.error = TRANS ("Cannot write ") + outFile.getFullPathName();
        return result;
    }
    const auto late = (juce::int64) latencyInto (endNode);   // as in the render below
    const auto start = (juce::int64) std::llround (startSec * sampleRate);
    auto live = std::make_shared<LiveRender>();
    live->writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (file.release(), writerThread, 1 << 17);
    live->first = start + late;
    live->last = (juce::int64) std::llround (endSec * sampleRate) + late;
    live->dithered = format.bits == 16;
    live->mix.setSize (2, blockSize);
    if (tapped != trackNodes.end())
    {
        live->tapStrip = tapped->second.s;
        live->tap.setSize (2, blockSize);
        live->tap.clear();
        live->tapStrip->tap = &live->tap;
    }

    // The safety fuse stays on, as this can be heard; but a track it silenced must not go missing from the file unnoticed
    const auto blown = [this] { return (int) outputBlown.load() + (int) std::count_if (trackNodes.begin(), trackNodes.end(), [] (auto& tn) { return tn.second.s->blown.load(); }); };
    const int blownBefore = blown();
    const auto oldPos = rt.pos.load();
    const bool looped = loopOn.exchange (false), monitored = rt.monitor.exchange (false);   // an armed track's input is not part of the mix
    rt.playing = false;
    rt.pos = start;
    liveRender.publish (live);
    auto seen = start;
    auto moved = juce::Time::getMillisecondCounter();
    while (! live->taken.load() && juce::Time::getMillisecondCounter() - moved < 3000)   // not a block may play before it is there
        juce::Thread::sleep (2);
    rt.playing = live->taken.load();

    bool cancelled = false;
    while (! live->done.load())
    {
        juce::Thread::sleep (20);
        const auto now = rt.pos.load();
        if (now != seen)
            moved = juce::Time::getMillisecondCounter();
        seen = now;
        if (juce::Time::getMillisecondCounter() - moved > 3000)
        {
            result.error = TRANS ("The audio device stopped during the render.");
            break;
        }
        if (! cancelled && progress && ! progress ((float) (now - start) / (float) (live->last - start)))
            cancelled = live->stop = true;
    }
    rt.playing = false;
    if (live->tapStrip != nullptr)
        live->tapStrip->tap = nullptr;
    liveRender.publish (nullptr);
    if (live->done.load())
        live->writer.reset();   // writes what is left
    if (live->lost.load())
        result.error = TRANS ("The disk was too slow for the render.");
    if (blown() > blownBefore || outputBlown.load())
        result.error = TRANS ("The safety fuse went off during the render. Turn the loud track down and render again.");
    rt.pos = oldPos;
    rt.monitor = monitored;
    loopOn = looped;
    result.peak = live->peak.load();
    result.ok = ! cancelled && result.error.isEmpty();
    if (! result.ok)
        outFile.deleteFile();
    return result;
}

Engine::RenderResult Engine::renderToFile (const juce::File& outFile, double startSec, double endSec, double tailSec,
                                           const std::function<bool (float)>& progress, RenderFormat format)
{
    RenderResult result;
    const auto tapped = format.tapTrack.isNull() ? trackNodes.end() : trackNodes.find (format.tapTrack.toString());
    if (! insertsInto (tapped != trackNodes.end() ? tapped->second.strip : outNode).empty())
        return renderLive (outFile, startSec, endSec + tailSec, progress, format);
    const bool wasRunning = deviceRunning;
    if (wasRunning)
        deviceManager.removeAudioCallback (this);

    const double sr = format.sampleRate > 0.0 ? format.sampleRate : wasRunning ? sampleRate : 48000.0;
    const auto oldPos = rt.pos.load();
    runner.collect();   // without a device callback nothing else would make room for the next graph
    prepare (sr, 512);
    rt.input = nullptr;
    rt.numInputs = 0;
    for (auto& [key, tn] : trackNodes)
        tn.s->fuse = 0.0f;   // a file may be as loud as it likes; updateMix() puts the fuses back

    outFile.deleteFile();
    auto writer = makeAudioWriter (outFile, sr, 2, format.bits);
    juce::Random dither;
    Strip* tapStrip = nullptr;
    juce::AudioBuffer<float> tapBuffer (2, 512);
    auto endNode = outNode;   // where the written sound is taken from
    if (! format.tapTrack.isNull())
        if (auto it = trackNodes.find (format.tapTrack.toString()); it != trackNodes.end())
        {
            tapStrip = it->second.s;
            endNode = it->second.strip;
            tapBuffer.clear();
            tapStrip->tap = &tapBuffer;
        }

    if (writer != nullptr)
    {
        const auto first = (juce::int64) std::llround (startSec * sr);
        const auto last = (juce::int64) std::llround ((endSec + tailSec) * sr);
        // the plugins' latency puts everything this late: render that much longer and drop the start
        const auto late = (juce::int64) latencyInto (endNode);
        auto pos = first;
        rt.playing = true;
        bool cancelled = false;

        juce::AudioBuffer<float> buf (numOutputs, 512);
        while (pos < last + late)
        {
            const int n = (int) juce::jmin ((juce::int64) 512, last + late - pos);
            rt.pos = pos;
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), numOutputs, 0, n);
            applyAutomation (pos, true);
            blockTempo = hostTempo.acquire();
            runner.process (view, pos, true);
            juce::AudioBuffer<float> mix (tapStrip != nullptr ? tapBuffer.getArrayOfWritePointers() : buf.getArrayOfWritePointers() + masterPair.load(), 2, 0, n);   // the master's channels, or the tapped track
            const int skip = (int) juce::jlimit ((juce::int64) 0, (juce::int64) n, first + late - pos);
            result.peak = juce::jmax (result.peak, mix.getMagnitude (skip, n - skip));
            if (format.bits == 16)   // triangular dither of one step of 16 bits
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < n; ++i)
                        mix.getWritePointer (ch)[i] += (dither.nextFloat() - dither.nextFloat()) / 32768.0f;
            writer->writeFromAudioSampleBuffer (mix, skip, n - skip);
            pos += n;
            if (((pos - first) / 512) % 32 == 0 && progress && ! progress ((float) (pos - first) / (float) (last + late - first)))
            {
                cancelled = true;
                break;
            }
        }
        rt.playing = false;
        writer.reset();
        result.ok = ! cancelled;
        if (cancelled)
            outFile.deleteFile();
    }

    if (tapStrip != nullptr)
        tapStrip->tap = nullptr;
    rt.pos = oldPos;
    updateMix();
    if (wasRunning)
        deviceManager.addAudioCallback (this);
    return result;
}
}
