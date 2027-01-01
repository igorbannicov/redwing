#include "AppState.h"
#include "Core/Gpif.h"
#include "Core/MusicXml.h"
#include "Core/TroubleSpot.h"

namespace daw
{
namespace
{
class ScanJob : public juce::ThreadWithProgressWindow
{
public:
    ScanJob (AppState& a, const juce::File& pedal) : ThreadWithProgressWindow (TRANS ("Scanning for plugins..."), true, true), app (a), pedalFile (pedal) {}

    void run() override
    {
        found = scanForPlugins (app.formats, app.knownPlugins, app.pluginFolders, pedalFile, [this] (const juce::String& name, float p)
        {
            setStatusMessage (name);
            setProgress (p);
            return ! threadShouldExit();
        }, failed);
    }

    AppState& app;
    juce::File pedalFile;
    int found = 0;
    juce::StringArray failed;
};

class RenderJob : public juce::ThreadWithProgressWindow
{
public:
    RenderJob (Engine& e, const juce::File& f, double start, double end, Engine::RenderFormat fmt)
        : ThreadWithProgressWindow (TRANS ("Rendering ") + f.getFileName() + "...", true, true), engine (e), file (f), startSec (start), endSec (end), format (fmt) {}

    void run() override
    {
        result = engine.renderToFile (file, startSec, endSec, 2.0, [this] (float p)
        {
            setProgress (p);
            return ! threadShouldExit();
        }, format);
    }

    Engine& engine;
    juce::File file;
    double startSec, endSec;
    Engine::RenderFormat format;
    Engine::RenderResult result;
};
}

AppState::AppState()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Redwing";
    options.filenameSuffix = ".settings";
    options.folderName = "Redwing";
    if (auto dir = juce::SystemStats::getEnvironmentVariable ("DAW_SETTINGS_DIR", {}); dir.isNotEmpty())
        options.folderName = dir;   // test runs use their own settings
    options.osxLibrarySubFolder = "Application Support";
    props.setStorageParameters (options);
    shortcuts.load (props.getUserSettings());
    midiControl.load (props.getUserSettings());

    if (auto root = props.getUserSettings()->getValue ("sessionsRoot"); root.isNotEmpty())
        Project::sessionsRoot() = juce::File (root);

    if (props.getUserSettings()->containsKey ("pluginFolders"))
        pluginFolders.addLines (props.getUserSettings()->getValue ("pluginFolders"));
    else
    {
        // First start: the plugin builds next to the other projects are the most likely place for the user's own plugins
        for (auto& dir : juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Projects").findChildFiles (juce::File::findDirectories, false))
            for (auto* sub : { "Builds/VST3", "Builds" })
                if (auto builds = dir.getChildFile (sub); builds.isDirectory() && ! builds.findChildFiles (juce::File::findFilesAndDirectories, false, "*.vst3").isEmpty())
                {
                    pluginFolders.add (builds.getFullPathName());
                    break;
                }
        savePluginFolders();
    }
    formats.addFormat (new juce::VST3PluginFormat());
    formats.addFormat (new HardwareInsertFormat());
    if (auto xml = props.getUserSettings()->getXmlValue ("knownPlugins"))
        knownPlugins.recreateFromXml (*xml);
    knownPlugins.addChangeListener (this);

    engine = std::make_unique<Engine>(project, formats, media);
    engine->onMidiMessage = [this] (const juce::MidiMessage& m) { midiControl.incoming (m); };
    engine->setKnownPlugins (&knownPlugins);
    engine->onPluginMissing = [this]
    {
        juce::StringArray missing;
        project.eachChain ([&] (auto& chain)
        {
            for (auto& s : chain)
                if (engine->pluginFailed (s.id) && ! engine->scanned (s.desc))
                    missing.addIfNotAlreadyThere (s.desc.name);
        });
        if (notify && ! missing.isEmpty())
            notify (TRANS ("Plugins not found, scan for plugins in Options: ") + missing.joinIntoString (", "));
    };
    engine->onPluginGoing = [this] (const juce::Uuid& slot) { if (releasePluginEditor) releasePluginEditor (slot); };
    engine->onInsertMeasured = [this] (const juce::String& text) { if (notify) notify (text); };
    media.onLoaded = [this] { mediaLoaded.sendChangeMessage(); };
    project.listeners.add (this);

    const auto device = props.getUserSettings()->getXmlValue ("audioDevice");
    deviceError = engine->start (device.get());

    applySessionOptions();
    const juce::File last (props.getUserSettings()->getValue ("lastSession"));
    if (sessionOption ("openLastSession") != 0 && last.existsAsFile())
        openSession (last);

    poller.tick = [this] { pollAutomation(); };
    poller.startTimerHz (25);
}

AppState::~AppState()
{
    *alive = false;
    poller.stopTimer();
    stretchPool.removeAllJobs (true, 20000);
    stopTimer();
    saveNow();
    if (auto device = engine->deviceManager.createStateXml())
        props.getUserSettings()->setValue ("audioDevice", device.get());
    props.saveIfNeeded();
    project.listeners.remove (this);
    knownPlugins.removeChangeListener (this);
}

void AppState::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto xml = knownPlugins.createXml())
        props.getUserSettings()->setValue ("knownPlugins", xml.get());
    props.saveIfNeeded();
}

namespace
{
struct SessionOptionDefault { const char* key; int value; };
constexpr SessionOptionDefault sessionOptionDefaults[] = { { "backupMinutes", 1 }, { "backupsKept", 40 }, { "autosaveSeconds", 3 }, { "undoDepth", 100 }, { "openLastSession", 1 }, { "fuseOn", 1 }, { "fuseDb", 6 } };
}

int AppState::sessionOption (const juce::String& key)
{
    for (auto& d : sessionOptionDefaults)
        if (key == d.key)
            return props.getUserSettings()->getIntValue (key, d.value);
    jassertfalse;
    return 0;
}

void AppState::setSessionOption (const juce::String& key, int value)
{
    props.getUserSettings()->setValue (key, value);
    props.saveIfNeeded();
    applySessionOptions();
}

void AppState::applySessionOptions()
{
    Project::backupIntervalSeconds = 60.0 * juce::jmax (1, sessionOption ("backupMinutes"));
    Project::backupsKept = juce::jmax (1, sessionOption ("backupsKept"));
    Project::undoDepth = juce::jmax (1, sessionOption ("undoDepth"));
    startTimer (1000 * juce::jmax (1, sessionOption ("autosaveSeconds")));
    engine->setFuse (sessionOption ("fuseOn") != 0, (float) sessionOption ("fuseDb"));
}

void AppState::timerCallback()
{
    if (dirty)
        saveNow();
}

// ---------------------------------------------------------------- automation recording

// Hears the controls of one plugin move (its own editor, a hardware controller): the parameter index says which
class AppState::SlotWatcher : public juce::AudioProcessorParameter::Listener
{
public:
    SlotWatcher (AppState& a, const juce::Uuid& t, const juce::Uuid& s) : app (a), track (t), slot (s) {}

    // The calls carry copies: the watcher may be gone (its plugin removed) before they run
    void parameterValueChanged (int index, float) override
    {
        juce::MessageManager::callAsync ([&app = app, track = track, slot = slot, weak = std::weak_ptr<bool> (app.alive), index]
        {
            if (auto a = weak.lock(); a != nullptr && *a)
                app.paramMoved (track, slot, index);
        });
    }

    void parameterGestureChanged (int index, bool starting) override
    {
        juce::MessageManager::callAsync ([&app = app, track = track, slot = slot, weak = std::weak_ptr<bool> (app.alive), index, starting]
        {
            if (auto a = weak.lock(); a != nullptr && *a)
                app.paramGesture (track, slot, index, starting);
        });
    }

    AppState& app;
    juce::Uuid track, slot;
};

void AppState::syncWatchers()
{
    std::set<juce::String> wanted;
    for (auto& t : project.tracks)
        if (t->autoMode >= 2)
            for (auto& slot : t->plugins)
                if (auto* instance = engine->getPluginInstance (slot.id))
                {
                    const auto key = slot.id.toString();
                    wanted.insert (key);
                    auto& w = watchers[key];
                    if (w == nullptr)
                        w = std::make_unique<SlotWatcher> (*this, t->id, slot.id);
                    for (auto* p : instance->getParameters())
                        p->addListener (w.get());   // adding twice does nothing
                }
    for (auto it = watchers.begin(); it != watchers.end();)
    {
        if (wanted.count (it->first) == 0)
        {
            if (auto* instance = engine->getPluginInstance (juce::Uuid (it->first)))
                for (auto* p : instance->getParameters())
                    p->removeListener (it->second.get());
            it = watchers.erase (it);
        }
        else
            ++it;
    }
}

double AppState::controlValue (const Track& t, const juce::String& target) const
{
    if (target == "volume")
        return t.volumeDb;
    if (target == "pan")
        return t.pan;
    if (target == "mute")
        return t.mute ? 1.0 : 0.0;
    const auto parts = juce::StringArray::fromTokens (target, ":", "");
    if (parts.size() == 3)
        if (auto* instance = engine->getPluginInstance (juce::Uuid (parts[1])))
        {
            auto& params = instance->getParameters();
            if (const int i = parts[2].getIntValue(); i >= 0 && i < params.size())
                return params[i]->getValue();
        }
    return 0.0;
}

void AppState::automationTouch (const juce::Uuid& trackId, const juce::String& target, bool down)
{
    auto* t = project.findTrack (trackId);
    if (t == nullptr || t->autoMode < 2 || ! (engine->isPlaying() || engine->isRecording()))
        return;
    auto& st = writers[trackId.toString() + "|" + target];
    if (down)
    {
        if (! st.active)
        {
            project.checkpoint();   // one undo step per pass
            st.active = true;
            st.lastTime = -1.0;
        }
        if (t->autoMode == 3)
            st.latched = true;
        holdWrittenParams();
    }
    else if (st.active && t->autoMode == 2)   // Touch: back to the envelope that was there
    {
        writeAutomationPoint (*t, target, engine->getPositionSeconds(), controlValue (*t, target), st, true);
        st.active = false;
        holdWrittenParams();
        project.sendAutomation();
    }
}

void AppState::holdWrittenParams()
{
    std::set<juce::String> now;
    for (auto& [key, st] : writers)
        if (const auto target = key.fromFirstOccurrenceOf ("|", false, false); st.active && target.startsWith ("plugin:"))
            now.insert (target);
    if (now == engine->writtenParams)
        return;
    engine->writtenParams = std::move (now);
    project.sendAutomation();
}

void AppState::paramMoved (const juce::Uuid& trackId, const juce::Uuid& slot, int index)
{
    auto* t = project.findTrack (trackId);
    if (t == nullptr || t->autoMode < 2)
        return;
    auto& st = writers[trackId.toString() + "|" + paramTarget (slot, index)];
    st.lastMove = juce::Time::getMillisecondCounter();
    if (! st.active && ! st.gesture)
        automationTouch (trackId, paramTarget (slot, index), true);
}

void AppState::paramGesture (const juce::Uuid& trackId, const juce::Uuid& slot, int index, bool down)
{
    writers[trackId.toString() + "|" + paramTarget (slot, index)].gesture = true;   // this plugin tells us when a control is grabbed
    automationTouch (trackId, paramTarget (slot, index), down);
}

void AppState::moveParam (const juce::Uuid& slot, int index, float value)
{
    auto* instance = engine->getPluginInstance (slot);
    if (instance == nullptr || index < 0 || index >= instance->getParameters().size())
        return;
    for (auto& t : project.tracks)
        for (auto& s : t->plugins)
            if (s.id == slot)
            {
                auto& st = writers[t->id.toString() + "|" + paramTarget (slot, index)];
                st.gesture = false;   // a controller never says it let go: a quiet one has
                st.lastMove = juce::Time::getMillisecondCounter();
                automationTouch (t->id, paramTarget (slot, index), true);   // before the move, or the envelope takes it back
            }
    instance->getParameters()[index]->setValueNotifyingHost (value);
}

void AppState::writeAutomationPoint (Track& t, const juce::String& target, double now, double value, WriterState& st, bool force)
{
    Envelope* env = nullptr;
    for (auto& e : t.envelopes)
        if (e.target == target)
            env = &e;
    if (env == nullptr)
    {
        Envelope e;
        e.target = target;
        e.name = target == "volume" ? "Volume" : target == "pan" ? "Pan" : target == "mute" ? "Mute" : target;
        if (target.startsWith ("plugin:"))
        {
            const auto parts = juce::StringArray::fromTokens (target, ":", "");
            if (parts.size() == 3)
                for (auto& slot : t.plugins)
                    if (slot.id.toString() == parts[1])
                        if (auto* instance = engine->getPluginInstance (slot.id); instance != nullptr && parts[2].getIntValue() < instance->getParameters().size())
                            e.name = slot.desc.name + ": " + instance->getParameters()[parts[2].getIntValue()]->getName (40);
        }
        t.envelopes.push_back (std::move (e));
        env = &t.envelopes.back();
    }
    value = juce::jlimit (env->minValue(), env->maxValue(), value);
    if (env->target == "mute")
        value = value > 0.5 ? 1.0 : 0.0;

    const double from = st.lastTime < 0.0 ? now : st.lastTime;
    std::erase_if (env->points, [from, now] (auto& p) { return p.time > from && p.time <= now; });   // the span just passed is replaced
    const double span = env->maxValue() - env->minValue();
    const bool changed = st.lastTime < 0.0 || std::abs (value - st.lastValue) > span * 0.002 || now - st.lastTime > 0.25;
    if (changed || force)
    {
        const EnvPoint p { now, value, env->target == "mute" ? 1 : 0 };
        env->points.insert (std::upper_bound (env->points.begin(), env->points.end(), p, [] (auto& a, auto& b) { return a.time < b.time; }), p);
        st.lastTime = now;
        st.lastValue = value;
    }
}

void AppState::pollAutomation()
{
    if (++pollCount % 25 == 0)
        syncWatchers();   // plugins that finished loading, modes that changed

    const bool playing = engine->isPlaying() || engine->isRecording();
    if (! playing)
    {
        for (auto& [key, st] : writers)
        {
            st.active = false;
            st.latched = false;
            st.lastTime = -1.0;
        }
        holdWrittenParams();
        return;
    }
    const double now = engine->getPositionSeconds();
    const auto tick = juce::Time::getMillisecondCounter();
    bool changed = false;
    for (auto& t : project.tracks)
    {
        if (t->autoMode < 2)
            continue;
        if (t->autoMode == 4)   // Write: every shown envelope, whether it is touched or not
            for (auto& e : t->envelopes)
                if (e.shown)
                {
                    auto& st = writers[t->id.toString() + "|" + e.target];
                    if (! st.active)
                    {
                        if (! changed)
                            project.checkpoint();
                        st.active = true;
                        st.lastTime = -1.0;
                    }
                }
        for (auto& [key, st] : writers)
        {
            if (! key.startsWith (t->id.toString() + "|") || ! st.active)
                continue;
            const auto target = key.fromFirstOccurrenceOf ("|", false, false);
            if (t->autoMode == 2 && ! st.gesture && target.startsWith ("plugin:") && tick - st.lastMove > 400)   // no gesture events: a quiet control is let go
            {
                automationTouch (t->id, target, false);
                continue;
            }
            writeAutomationPoint (*t, target, now, controlValue (*t, target), st, false);
            changed = true;
        }
    }
    holdWrittenParams();
    if (changed)
        project.sendAutomation();
}

// ---------------------------------------------------------------- selection

bool AppState::isSelected (const juce::Uuid& clip) const
{
    return std::find (selectedClips.begin(), selectedClips.end(), clip) != selectedClips.end();
}

void AppState::select (const juce::Uuid& clip, bool additive)
{
    const bool takeOut = additive && isSelected (clip);
    razor = {};
    if (! additive)
        selectedClips.clear();
    for (auto& id : groupClips (clip))
    {
        std::erase (selectedClips, id);
        if (! takeOut)
            selectedClips.push_back (id);
    }

    Track* owner = nullptr;
    if (project.findClip (clip, &owner) != nullptr && owner != nullptr)
    {
        selectedTrack = owner->id;
        selectedTracks.clear();
    }
    selectionChanged.sendChangeMessage();
}

std::vector<juce::Uuid> AppState::groupClips (const juce::Uuid& id) const
{
    std::vector<juce::Uuid> ids { id };
    Track* owner = nullptr;
    const auto* c = project.findClip (id, &owner);
    if (c != nullptr && owner != nullptr && owner->editGroup > 0)
        for (auto& t : project.tracks)
            if (t->id != owner->id && t->editGroup == owner->editGroup && ! t->frozen)
                for (auto& other : t->clips)
                    if (other.type == c->type && std::abs (other.start - c->start) < 0.02 && std::abs (other.end() - c->end()) < 0.02)
                    {
                        ids.push_back (other.id);
                        break;
                    }
    return ids;
}

std::vector<std::vector<juce::Uuid>> AppState::byGroup (const std::vector<juce::Uuid>& ids) const
{
    std::vector<std::vector<juce::Uuid>> groups;
    std::set<juce::Uuid> seen;
    for (auto& id : ids)
        if (seen.count (id) == 0)
        {
            groups.push_back (groupClips (id));
            seen.insert (groups.back().begin(), groups.back().end());
        }
    return groups;
}

juce::StringArray AppState::outputNames() const
{
    juce::StringArray names;
    if (auto* d = engine->deviceManager.getCurrentAudioDevice())
    {
        const auto all = d->getOutputChannelNames();
        const auto on = d->getActiveOutputChannels();
        for (int i = 0; i < all.size(); ++i)
            if (on[i])
                names.add (all[i]);
    }
    return names;
}

void AppState::clearSelection()
{
    selectedClips.clear();
    razor = {};
    selectionChanged.sendChangeMessage();
}

void AppState::selectTrack (const juce::Uuid& track)
{
    selectedTrack = track;
    selectedTracks.clear();
    selectionChanged.sendChangeMessage();
}

std::vector<juce::Uuid> AppState::trackSelection() const
{
    const bool several = std::find (selectedTracks.begin(), selectedTracks.end(), selectedTrack) != selectedTracks.end();
    std::vector<juce::Uuid> chosen;
    for (auto& t : project.tracks)
        if (several ? std::find (selectedTracks.begin(), selectedTracks.end(), t->id) != selectedTracks.end() : t->id == selectedTrack)
            chosen.push_back (t->id);
    return chosen;
}

bool AppState::isTrackSelected (const juce::Uuid& track) const
{
    const auto chosen = trackSelection();
    return std::find (chosen.begin(), chosen.end(), track) != chosen.end();
}

void AppState::toggleTrack (const juce::Uuid& track)
{
    auto chosen = trackSelection();
    if (auto it = std::find (chosen.begin(), chosen.end(), track); it != chosen.end())
    {
        chosen.erase (it);
        selectedTrack = chosen.empty() ? juce::Uuid::null() : chosen.back();
    }
    else
    {
        chosen.push_back (track);
        selectedTrack = track;
    }
    selectedTracks = chosen;
    selectionChanged.sendChangeMessage();
}

void AppState::selectTrackRange (const juce::Uuid& track)
{
    auto indexOf = [this] (const juce::Uuid& id) -> int
    {
        for (size_t i = 0; i < project.tracks.size(); ++i)
            if (project.tracks[i]->id == id)
                return (int) i;
        return -1;
    };
    const int from = indexOf (selectedTrack), to = indexOf (track);
    if (from < 0 || to < 0)
    {
        selectTrack (track);
        return;
    }
    selectedTracks.clear();
    for (int i = juce::jmin (from, to); i <= juce::jmax (from, to); ++i)
        if (! project.hiddenByFolder (*project.tracks[(size_t) i]))
            selectedTracks.push_back (project.tracks[(size_t) i]->id);
    selectedTracks.push_back (selectedTrack);   // the one the range starts from stays chosen, and the anchor of the next one
    selectionChanged.sendChangeMessage();
}

// ---------------------------------------------------------------- import

Clip* AppState::importAudio (const juce::File& file, Track& track, double atTime)
{
    std::unique_ptr<juce::AudioFormatReader> reader (media.formatManager().createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
    {
        if (notify)
            notify (TRANS ("Cannot read ") + file.getFileName());
        return nullptr;
    }

    auto dest = file;
    if (! file.isAChildOf (project.mediaFolder()))
    {
        project.mediaFolder().createDirectory();
        juce::File same;   // the same audio imported before: use that copy, so it is on disk and in memory once
        for (auto& f : project.mediaFolder().findChildFiles (juce::File::findFiles, false, "*" + file.getFileExtension()))
            if (f.getSize() == file.getSize() && f.hasIdenticalContentTo (file))
            {
                same = f;
                break;
            }
        if (same != juce::File())
            dest = same;
        else
        {
            dest = project.mediaFolder().getNonexistentChildFile (file.getFileNameWithoutExtension(), file.getFileExtension());
            if (! file.copyFileTo (dest))
                dest = file;
        }
    }

    project.checkpoint();
    Clip c;
    c.type = Clip::Type::audio;
    c.file = dest;
    c.name = file.getFileNameWithoutExtension();
    c.start = juce::jmax (0.0, atTime);
    c.length = (double) reader->lengthInSamples / reader->sampleRate;
    track.clips.push_back (std::move (c));
    project.sendClips();
    return &track.clips.back();
}

Track* AppState::importMidiFile (const juce::File& file, double atTime)
{
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in))
    {
        if (notify)
            notify (TRANS ("Cannot read ") + file.getFileName());
        return nullptr;
    }
    mf.convertTimestampTicksToSeconds();

    Clip c;
    c.type = Clip::Type::midi;
    c.name = file.getFileNameWithoutExtension();
    c.start = juce::jmax (0.0, atTime);
    double end = 0.0;
    for (int i = 0; i < mf.getNumTracks(); ++i)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (i));
        seq.updateMatchedPairs();
        for (auto* e : seq)
            if (e->message.isNoteOn() && e->noteOffObject != nullptr)
            {
                const double s = e->message.getTimeStamp(), l = e->noteOffObject->message.getTimeStamp() - s;
                c.notes.push_back ({ s, juce::jmax (0.01, l), e->message.getNoteNumber(), juce::jlimit (1, 127, (int) e->message.getVelocity()) });
                end = juce::jmax (end, s + l);
            }
            else if (e->message.isController() && c.cc.size() < 100000)
                c.cc.push_back ({ e->message.getTimeStamp(), e->message.getControllerNumber(), e->message.getControllerValue() });
            else if (e->message.isPitchWheel() && c.cc.size() < 100000)
                c.cc.push_back ({ e->message.getTimeStamp(), CcEvent::pitchBend, e->message.getPitchWheelValue() });
    }
    if (c.notes.empty())
    {
        if (notify)
            notify (TRANS ("No notes in ") + file.getFileName());
        return nullptr;
    }
    c.length = end;
    std::sort (c.cc.begin(), c.cc.end(), [] (auto& a, auto& b) { return a.time < b.time; });

    project.checkpoint();
    auto& t = project.addTrack();
    t.name = c.name;
    t.input = Track::Input::midi;
    t.clips.push_back (std::move (c));
    project.sendClips();
    return &t;
}

// ---------------------------------------------------------------- editing

// Cuts the clip at a time inside it and returns what follows the cut
static Clip cutClip (Clip& clip, double time)
{
    auto* c = &clip;
    if (c->type == Clip::Type::midi)
        c->bakeLoop();   // the repeats become notes, so that both halves keep what they play
    Clip right = *c;
    right.renew();
    const double d = time - c->start;
    right.start = time;
    right.length = c->length - d;
    right.fadeIn = 0.003;
    if (c->type == Clip::Type::audio)
    {
        Clip rest = *c;
        rest.trimStart (d);   // what is left of the clip after the cut: its own offset and markers
        right.offset = rest.offset;
        right.stretch = std::move (rest.stretch);
        for (auto& tk : right.takes)   // the other takes are cut at the same place
            if (tk.stretch.empty())
                tk.offset += d;
        std::erase_if (c->stretch, [d] (auto& m) { return m.pos >= d; });
    }
    else
    {
        right.notes.clear();
        right.cc.clear();
        right.offset += d;   // for the chords
        std::vector<CcEvent> leftCc;
        for (auto e : c->cc)
            if (e.time >= d)
            {
                e.time -= d;
                right.cc.push_back (e);
            }
            else
                leftCc.push_back (e);
        c->cc = std::move (leftCc);
        std::vector<Note> left;
        for (auto n : c->notes)
        {
            if (n.start >= d)
            {
                n.start -= d;
                right.notes.push_back (n);
            }
            else
            {
                n.length = juce::jmin (n.length, d - n.start);
                left.push_back (n);
            }
        }
        c->notes = std::move (left);
    }
    c->length = d;
    c->fadeOut = 0.003;
    return right;
}

bool AppState::splitOne (const juce::Uuid& id, double time, juce::Uuid& created)
{
    Track* owner = nullptr;
    auto* c = project.findClip (id, &owner);
    if (c == nullptr || time <= c->start + 0.01 || time >= c->end() - 0.01)
        return false;
    auto right = cutClip (*c, time);
    created = right.id;
    owner->clips.push_back (std::move (right));
    return true;
}

void AppState::splitAt (double time)
{
    std::vector<juce::Uuid> ids = selectedClips;
    if (ids.empty())
        for (auto& t : project.tracks)
            for (auto& c : t->clips)
                ids.push_back (c.id);
    std::vector<juce::Uuid> all;
    for (auto& group : byGroup (ids))
        all.insert (all.end(), group.begin(), group.end());
    ids = std::move (all);

    project.checkpoint();
    bool any = false;
    std::vector<juce::Uuid> created;
    for (auto& id : ids)
    {
        juce::Uuid right;
        if (splitOne (id, time, right))
        {
            created.push_back (right);
            any = true;
        }
    }
    if (any)
    {
        for (auto& id : created)
            selectedClips.push_back (id);
        project.sendClips();
        selectionChanged.sendChangeMessage();
    }
    else if (notify)
        notify (TRANS ("Nothing to split at the playhead"));
}

void AppState::deleteSelected()
{
    if (selectedClips.empty())
        return;
    project.checkpoint();
    struct Gone { juce::Uuid track; double start, end; };
    std::vector<Gone> gone;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (isSelected (c.id))
                gone.push_back ({ t->id, c.start, c.end() });
    for (auto& t : project.tracks)
        std::erase_if (t->clips, [&] (auto& c) { return isSelected (c.id); });
    std::sort (gone.begin(), gone.end(), [] (auto& a, auto& b) { return a.start > b.start; });   // from the right: earlier places do not move
    for (auto& g : gone)
        project.ripple (g.track, g.end, g.start - g.end);   // ripple editing closes the gap
    selectedClips.clear();
    project.sendClips();
    selectionChanged.sendChangeMessage();
}

void AppState::duplicateSelected()
{
    if (selectedClips.empty())
        return;
    double from = 1.0e12, to = 0.0;
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id))
        {
            from = juce::jmin (from, c->start);
            to = juce::jmax (to, c->end());
        }
    const double shift = to - from;

    project.checkpoint();
    std::vector<juce::Uuid> created;
    for (auto& id : selectedClips)
    {
        Track* owner = nullptr;
        if (auto* c = project.findClip (id, &owner))
        {
            Clip copy = *c;
            copy.renew();
            copy.start += shift;
            created.push_back (copy.id);
            owner->clips.push_back (std::move (copy));
        }
    }
    selectedClips = created;
    project.sendClips();
    selectionChanged.sendChangeMessage();
}

void AppState::copySelected()
{
    clipboard.clear();
    clipboardArea = {};
    engine->syncPluginStates();   // the clips' plugins are copied as they are set now
    for (auto& id : selectedClips)
    {
        Track* owner = nullptr;
        if (auto* c = project.findClip (id, &owner))
            clipboard.push_back ({ owner->id, *c });
    }
    if (notify && ! clipboard.empty())
        notify (juce::String ((int) clipboard.size()) + TRANS (" clip(s) copied"));
}

void AppState::cutSelected()
{
    copySelected();
    deleteSelected();
}

void AppState::glueSelected()
{
    if (selectedClips.empty())
    {
        if (notify)
            notify (TRANS ("Select the clips to glue first"));
        return;
    }
    renderStretchesNow();   // stretched clips are glued as they sound
    auto result = glueClips (project, *engine, selectedClips);
    if (! result.newClips.empty())
    {
        selectedClips = result.newClips;
        selectionChanged.sendChangeMessage();
    }
    if (notify)
        notify (result.error.isNotEmpty() ? result.error : TRANS ("Glued ") + juce::String (result.glued) + TRANS (" clip(s). Ctrl+Z undoes it."));
}

void AppState::healSelected()
{
    const int n = healSplits (project, selectedClips);
    if (notify)
        notify (n > 0 ? TRANS ("Healed ") + juce::String (n) + TRANS (" split(s)") : TRANS ("Nothing to heal: select neighbouring pieces of the same recording"));
}

void AppState::paste (double atTime)
{
    if (clipboard.empty())
        return;
    if (! clipboardArea.tracks.empty())
    {
        pasteRazor (atTime);
        return;
    }
    double from = 1.0e12;
    for (auto& [tid, c] : clipboard)
        from = juce::jmin (from, c.start);

    project.checkpoint();
    std::vector<juce::Uuid> created;
    for (auto& [tid, c] : clipboard)
    {
        Track* t = project.findTrack (tid);
        if (clipboard.size() == 1)
            if (auto* sel = project.findTrack (selectedTrack))
                t = sel;
        if (t == nullptr)
            continue;
        Clip copy = c;
        copy.renew();
        copy.start = juce::jmax (0.0, atTime + (c.start - from));
        created.push_back (copy.id);
        t->clips.push_back (std::move (copy));
    }
    selectedClips = created;
    project.sendClips();
    selectionChanged.sendChangeMessage();
}

// ---------------------------------------------------------------- razor area

// Takes the part between two times out of the clips and returns it. A piece shorter than 10 ms that a cut leaves is dropped
static std::vector<Clip> takeOut (std::vector<Clip>& clips, double from, double to)
{
    constexpr double tiny = 1.0e-4, sliver = 0.01;
    std::vector<Clip> inside, outside;
    for (auto& clip : clips)
    {
        if (clip.end() <= from + tiny || clip.start >= to - tiny)
        {
            outside.push_back (std::move (clip));
            continue;
        }
        if (clip.end() > to + tiny)
            if (auto after = cutClip (clip, to); after.length >= sliver)
                outside.push_back (std::move (after));
        if (clip.start < from - tiny)
        {
            auto part = cutClip (clip, from);
            if (clip.length >= sliver)
                outside.push_back (std::move (clip));
            if (part.length >= sliver)
                inside.push_back (std::move (part));
        }
        else
            inside.push_back (std::move (clip));
    }
    clips = std::move (outside);
    return inside;
}

bool AppState::setRazor (double start, double end, const std::vector<juce::Uuid>& tracks)
{
    std::set<int> groups;
    for (auto& t : project.tracks)
        if (t->editGroup > 0 && std::find (tracks.begin(), tracks.end(), t->id) != tracks.end())
            groups.insert (t->editGroup);
    razor = { juce::jmax (0.0, juce::jmin (start, end)), juce::jmax (0.0, start, end), {} };
    bool all = true;
    for (auto& t : project.tracks)
        if (groups.count (t->editGroup) > 0 || std::find (tracks.begin(), tracks.end(), t->id) != tracks.end())
        {
            if (t->frozen)
                all = false;
            else
                razor.tracks.push_back (t->id);
        }
    selectedClips.clear();   // the keys act on the area now
    selectionChanged.sendChangeMessage();
    return all;
}

void AppState::clearRazor()
{
    razor = {};
    selectionChanged.sendChangeMessage();
}

std::vector<juce::Uuid> AppState::razorTargets (int rows) const
{
    if (rows == 0)
        return razor.tracks;
    std::vector<juce::Uuid> targets;
    for (auto& id : razor.tracks)
        for (int i = 0; i < (int) project.tracks.size(); ++i)
            if (project.tracks[(size_t) i]->id == id)
            {
                const int row = project.visibleRow (i), to = row + rows;
                if (row < 0 || to < 0 || to >= project.visibleCount())
                    return {};
                const int index = project.trackAtRow (to);
                if (index < 0 || project.tracks[(size_t) index]->frozen)
                    return {};
                targets.push_back (project.tracks[(size_t) index]->id);
            }
    return targets;
}

bool AppState::razorMove (double delta, const std::vector<juce::Uuid>& targets, bool copy)
{
    if (! hasRazor() || targets.size() != razor.tracks.size())
        return false;
    delta = juce::jmax (delta, -razor.start);
    if (std::abs (delta) < 1.0e-9 && targets == razor.tracks)
        return true;
    project.checkpoint();
    std::vector<std::vector<Clip>> parts;   // all of them come out before any goes in: the two places may overlap
    bool any = false;
    for (auto& id : razor.tracks)
    {
        parts.emplace_back();
        if (auto* t = project.findTrack (id))
        {
            if (copy)
            {
                auto clips = t->clips;
                parts.back() = takeOut (clips, razor.start, razor.end);
                for (auto& c : parts.back())
                    c.renew();
            }
            else
                parts.back() = takeOut (t->clips, razor.start, razor.end);
        }
        any = any || ! parts.back().empty();
    }
    if (! any)
    {
        project.discardCheckpoint();
        return false;
    }
    for (size_t i = 0; i < targets.size(); ++i)
        if (auto* t = project.findTrack (targets[i]))
        {
            takeOut (t->clips, razor.start + delta, razor.end + delta);
            for (auto& c : parts[i])
            {
                c.start += delta;
                t->clips.push_back (std::move (c));
            }
        }
    razor.start += delta;
    razor.end += delta;
    razor.tracks = targets;
    project.sendClips();
    selectionChanged.sendChangeMessage();
    return true;
}

void AppState::razorDelete()
{
    if (! hasRazor())
        return;
    project.checkpoint();
    bool any = project.rippleMode != 0;
    for (auto& id : razor.tracks)
        if (auto* t = project.findTrack (id))
            any = ! takeOut (t->clips, razor.start, razor.end).empty() || any;
    for (auto& id : razor.tracks)
    {
        project.ripple (id, razor.end, razor.start - razor.end);
        if (project.rippleMode == 2)   // it moved every track already
            break;
    }
    if (any)
        project.sendClips();
    else
        project.discardCheckpoint();
    clearRazor();
}

void AppState::razorCopy()
{
    if (! hasRazor())
        return;
    engine->syncPluginStates();
    std::vector<std::pair<juce::Uuid, Clip>> found;
    for (auto& id : razor.tracks)
        if (auto* t = project.findTrack (id))
        {
            auto clips = t->clips;
            for (auto& c : takeOut (clips, razor.start, razor.end))
                found.push_back ({ id, std::move (c) });
        }
    if (found.empty())
    {
        if (notify)
            notify (TRANS ("There is nothing in the area"));
        return;
    }
    clipboard = std::move (found);
    clipboardArea = razor;
    if (notify)
        notify (TRANS ("The area is copied"));
}

void AppState::razorCut()
{
    razorCopy();
    razorDelete();
}

bool AppState::razorSplit()
{
    project.checkpoint();
    bool any = false;
    for (auto& id : razor.tracks)
        if (auto* t = project.findTrack (id))
            for (double time : { razor.end, razor.start })
            {
                std::vector<juce::Uuid> ids;
                for (auto& c : t->clips)
                    ids.push_back (c.id);
                juce::Uuid created;
                for (auto& clip : ids)
                    any = splitOne (clip, time, created) || any;
            }
    if (any)
        project.sendClips();
    else
        project.discardCheckpoint();
    return any;
}

void AppState::pasteRazor (double atTime)
{
    const double at = juce::jmax (0.0, atTime), length = clipboardArea.end - clipboardArea.start;
    const auto target = [this] (const juce::Uuid& from)   // one track goes to the chosen track, several to their own
    {
        auto* chosen = clipboardArea.tracks.size() == 1 ? project.findTrack (selectedTrack) : nullptr;
        auto* t = chosen != nullptr ? chosen : project.findTrack (from);
        return t != nullptr && ! t->frozen && t->id != project.masterTrackId() ? t : nullptr;
    };
    project.checkpoint();
    bool any = false;
    for (auto& id : clipboardArea.tracks)
        if (auto* t = target (id))
        {
            takeOut (t->clips, at, at + length);
            any = true;
        }
    if (! any)
    {
        project.discardCheckpoint();
        if (notify)
            notify (TRANS ("Nowhere to paste: the track is frozen or gone"));
        return;
    }
    std::vector<juce::Uuid> created;
    for (auto& [id, c] : clipboard)
        if (auto* t = target (id))
        {
            Clip copy = c;
            copy.renew();
            copy.start = at + c.start - clipboardArea.start;
            created.push_back (copy.id);
            t->clips.push_back (std::move (copy));
        }
    razor = {};
    selectedClips = created;
    project.sendClips();
    selectionChanged.sendChangeMessage();
}

void AppState::deleteTrack (const juce::Uuid& trackId, bool withContents)
{
    if (project.findTrack (trackId) == nullptr)
        return;
    engine->syncPluginStates();   // so the plugin settings come back with the track
    project.removeTrack (trackId, withContents);
    if (notify)
        notify (TRANS ("Track deleted. Ctrl+Z brings it back."));
}

void AppState::deleteTracks (const std::vector<juce::Uuid>& trackIds, bool withContents)
{
    if (trackIds.empty())
        return;
    engine->syncPluginStates();   // so the plugin settings come back with the tracks
    project.checkpoint (true);
    for (auto& id : trackIds)
        project.removeTrack (id, withContents, false);
    if (notify)
        notify (trackIds.size() > 1 ? TRANS ("Tracks deleted. Ctrl+Z brings them back.") : TRANS ("Track deleted. Ctrl+Z brings it back."));
}

std::vector<juce::Uuid> AppState::duplicateTracks (const std::vector<juce::Uuid>& trackIds)
{
    std::vector<size_t> at;   // positions in the track list, of the chosen tracks and the tracks inside the chosen folders
    for (size_t i = 0; i < project.tracks.size(); ++i)
    {
        auto& t = *project.tracks[i];
        const bool chosen = std::find (trackIds.begin(), trackIds.end(), t.id) != trackIds.end();
        const bool inside = std::any_of (trackIds.begin(), trackIds.end(), [&] (auto& f) { return project.isInside (t, f); });
        if (chosen || inside)
            at.push_back (i);
    }
    if (at.empty())
        return {};

    engine->syncPluginStates();   // the plugin settings as they are now
    project.checkpoint (true);
    std::map<juce::String, juce::Uuid> renamed;
    for (auto i : at)
        renamed[project.tracks[i]->id.toString()] = juce::Uuid();
    auto fresh = [&] (const juce::Uuid& id) { auto it = renamed.find (id.toString()); return it != renamed.end() ? it->second : id; };   // what is not copied stays as it was

    std::vector<std::unique_ptr<Track>> copies;
    std::vector<juce::Uuid> made;
    for (auto i : at)
    {
        auto& src = *project.tracks[i];
        auto t = std::make_unique<Track> (src);
        t->id = fresh (src.id);
        t->name = src.name + TRANS (" copy");
        t->armed = false;
        t->parent = fresh (src.parent);
        t->fedBy = fresh (src.fedBy);
        if (src.out.kind == Output::Kind::track)
            t->out.track = fresh (src.out.track);
        for (auto& slot : t->plugins)
            slot.id = juce::Uuid();
        for (auto& c : t->clips)
            c.renew();
        for (auto& e : t->envelopes)
            e.id = juce::Uuid();
        for (auto& s : t->sends)
        {
            s.id = juce::Uuid();
            s.dest = fresh (s.dest);
        }
        made.push_back (t->id);
        copies.push_back (std::move (t));
    }

    auto pos = project.tracks.begin() + (std::ptrdiff_t) at.back() + 1;
    for (auto& t : copies)
        pos = project.tracks.insert (pos, std::move (t)) + 1;

    selectedClips.clear();
    selectedTracks = made;
    selectedTrack = made.back();
    project.sendStructure();
    project.sendClips();
    project.sendMix();
    selectionChanged.sendChangeMessage();
    return made;
}

void AppState::separateStemsSelected (bool sixStems)
{
    const auto& model = stemModel (sixStems);
    std::vector<juce::Uuid> ids;
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
            ids.push_back (id);
    if (ids.empty())
    {
        if (notify)
            notify (TRANS ("Select an audio clip first"));
        return;
    }

    auto start = [this, sixStems, ids]
    {
        const auto& model = stemModel (sixStems);
        for (auto& id : ids)
        {
            auto* c = project.findClip (id);
            if (c == nullptr)
                continue;
            auto m = media.get (c->file);
            if (! m->ready)
            {
                if (notify)
                    notify (c->name + TRANS (" is still loading: try again in a moment"));
                continue;
            }
            const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
            project.mediaFolder().createDirectory();
            mlPool.addJob ([this, &model, m, folder = project.mediaFolder(), stamp, name = c->name, clipStart = c->start, offset = c->offset,
                            length = c->length, weak = std::weak_ptr<bool> (alive)]
            {
                auto say = [this, weak] (const juce::String& text)
                {
                    juce::MessageManager::callAsync ([this, weak, text]
                    {
                        if (auto a = weak.lock(); a != nullptr && *a && notify)
                            notify (text);
                    });
                };
                int lastPercent = -1;
                auto report = [&] (const juce::String& what, float p)
                {
                    const int percent = (int) (p * 100.0f);
                    if (percent != lastPercent)
                    {
                        lastPercent = percent;
                        say (what + ": " + juce::String (percent) + "%");
                    }
                    return true;
                };

                const int from = juce::jlimit (0, (int) m->length, (int) std::llround (offset * m->rate));
                const int count = juce::jlimit (0, (int) m->length - from, (int) std::llround (length * m->rate));
                Stems stems;
                const auto error = separateStems (model, m->data, from, count, m->rate, stems, [&] (float p) { return report (TRANS ("Separating ") + name, p); });
                if (error.isNotEmpty())
                {
                    say (error);
                    return;
                }

                std::vector<juce::File> files;
                for (size_t i = 0; i < stems.names.size(); ++i)
                {
                    const auto file = folder.getNonexistentChildFile (juce::File::createLegalFileName (name + " - " + stems.names[i] + " " + stamp), ".wav");
                    auto writer = makeAudioWriter (file, Stems::rate, 2);
                    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (stems.audio[i], 0, stems.audio[i].getNumSamples()))
                    {
                        say (TRANS ("Cannot write ") + file.getFileName());
                        return;
                    }
                    files.push_back (file);
                }
                const auto stemNames = stems.names;
                const double seconds = (double) stems.audio[0].getNumSamples() / Stems::rate;

                juce::MessageManager::callAsync ([this, weak, name, clipStart, seconds, files, stemNames]
                {
                    auto a = weak.lock();
                    if (a == nullptr || ! *a)
                        return;
                    project.checkpoint();
                    auto folderTrack = std::make_unique<Track>();
                    folderTrack->colour = Project::trackColour ((int) project.tracks.size());
                    folderTrack->name = name + TRANS (" stems");
                    const auto folderId = folderTrack->id;
                    const int first = (int) project.tracks.size() + 1;   // each stem gets its own colour, after the folder's
                    project.tracks.push_back (std::move (folderTrack));
                    for (size_t i = 0; i < files.size(); ++i)
                    {
                        auto t = std::make_unique<Track>();
                        t->colour = Project::trackColour (first + (int) i);
                        t->name = stemNames[i];
                        t->parent = folderId;
                        t->out.kind = Output::Kind::track;
                        t->out.track = folderId;
                        Clip c;
                        c.type = Clip::Type::audio;
                        c.file = files[i];
                        c.name = name + " - " + stemNames[i];
                        c.start = clipStart;
                        c.length = seconds;
                        t->clips.push_back (std::move (c));
                        project.tracks.push_back (std::move (t));
                    }
                    project.sendStructure();
                    project.sendClips();
                    if (notify)
                        notify (TRANS ("Stems of ") + name + TRANS (" are ready"));
                });
            });
        }
    };

    if (model.installed())
    {
        start();
        return;
    }
    if (downloadingStemModel)
    {
        if (notify)
            notify (TRANS ("The stem model is still downloading"));
        return;
    }
    // Not shipped with Redwing (the licence of its weights is unclear): fetched once, on the first use
    downloadingStemModel = true;
    if (notify)
        notify (TRANS ("Downloading the stem model, ") + juce::String (model.approxBytes / 1000000) + TRANS (" MB, once"));
    mlPool.addJob ([this, &model, start, weak = std::weak_ptr<bool> (alive)]
    {
        int lastPercent = -1;
        const auto error = downloadStemModel (model, [&] (float p)
        {
            const int percent = (int) (p * 100.0f);
            if (percent == lastPercent)
                return;
            lastPercent = percent;
            juce::MessageManager::callAsync ([this, weak, percent]
            {
                if (auto a = weak.lock(); a != nullptr && *a && notify)
                    notify (TRANS ("Downloading the stem model") + ": " + juce::String (percent) + "%");
            });
        });
        juce::MessageManager::callAsync ([this, weak, error, start]
        {
            auto a = weak.lock();
            if (a == nullptr || ! *a)
                return;
            downloadingStemModel = false;
            if (error.isNotEmpty())
            {
                if (notify)
                    notify (error);
                return;
            }
            start();
        });
    });
}

void AppState::audioToMidiSelected()
{
    bool any = false;
    for (auto& id : selectedClips)
    {
        auto* c = project.findClip (id);
        if (c == nullptr || c->type != Clip::Type::audio)
            continue;
        any = true;
        auto m = media.get (c->file);
        if (! m->ready)
        {
            if (notify)
                notify (c->name + TRANS (" is still loading: try again in a moment"));
            continue;
        }
        mlPool.addJob ([this, m, name = c->name, start = c->start, offset = c->offset, length = c->length, weak = std::weak_ptr<bool> (alive)]
        {
            const int from = juce::jlimit (0, (int) m->length, (int) std::llround (offset * m->rate));
            const int count = juce::jlimit (0, (int) m->length - from, (int) std::llround (length * m->rate));
            juce::String error;
            int lastPercent = -1;
            auto notes = audioToMidi (m->data, from, count, m->rate, error, [&] (float p)
            {
                const int percent = (int) (p * 100.0f);
                if (percent != lastPercent)
                {
                    lastPercent = percent;
                    juce::MessageManager::callAsync ([this, weak, name, percent]
                    {
                        if (auto a = weak.lock(); a != nullptr && *a && notify)
                            notify (TRANS ("Audio to MIDI, ") + name + ": " + juce::String (percent) + "%");
                    });
                }
                return true;
            });
            juce::MessageManager::callAsync ([this, weak, name, start, length, error, notes = std::move (notes)]
            {
                auto a = weak.lock();
                if (a == nullptr || ! *a)
                    return;
                if (error.isNotEmpty() || notes.empty())
                {
                    if (notify)
                        notify (error.isNotEmpty() ? error : TRANS ("No notes found in ") + name);
                    return;
                }
                Clip c;
                c.type = Clip::Type::midi;
                c.name = name + TRANS (" (MIDI)");
                c.start = start;
                c.length = length;
                for (auto& d : notes)
                    c.notes.push_back ({ d.start, d.length, d.note, d.velocity });
                auto& t = project.addTrack();
                t.name = c.name;
                t.input = Track::Input::midi;
                t.clips.push_back (std::move (c));
                project.sendClips();
                if (notify)
                    notify (TRANS ("Audio to MIDI: ") + juce::String ((int) notes.size()) + TRANS (" notes from ") + name);
            });
        });
    }
    if (! any && notify)
        notify (TRANS ("Select an audio clip first"));
}

void AppState::detectChords (const juce::Uuid& trackId)
{
    auto* t = project.findTrack (trackId);
    if (t == nullptr)
        return;

    struct Part { Clip clip; std::shared_ptr<Media> media; };
    std::vector<Part> parts;
    const bool midi = std::any_of (t->clips.begin(), t->clips.end(), [] (auto& c) { return c.type == Clip::Type::midi; });
    for (auto& c : t->clips)
    {
        if (c.type != Clip::Type::audio)
            continue;
        auto m = media.get (c.file);
        if (! m->ready)
        {
            if (notify)
                notify (c.name + TRANS (" is still loading: try again in a moment"));
            return;
        }
        parts.push_back ({ c, m });
    }
    if (midi)
    {
        project.checkpoint();
        for (auto& c : t->clips)
            if (c.type == Clip::Type::midi)
            {
                c.showChords = true;
                c.chords.clear();
            }
        project.sendClips();
    }
    if (parts.empty())
    {
        if (! midi && notify)
            notify (TRANS ("No clips on ") + t->name);
        return;
    }

    mlPool.addJob ([this, trackId, parts = std::move (parts), name = t->name, weak = std::weak_ptr<bool> (alive)]
    {
        auto say = [this, weak] (const juce::String& text)
        {
            juce::MessageManager::callAsync ([this, weak, text]
            {
                if (auto a = weak.lock(); a != nullptr && *a && notify)
                    notify (text);
            });
        };
        std::vector<std::vector<DetectedNote>> found;   // per part, in seconds of its file
        int lastPercent = -1;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const auto& c = parts[i].clip;
            const auto& m = *parts[i].media;
            const int from = juce::jlimit (0, (int) m.length, (int) std::llround (c.offset * m.rate));
            const int count = juce::jlimit (0, (int) m.length - from, (int) std::llround ((c.sourceAt (c.length) - c.offset) * m.rate));
            juce::String error;
            auto notes = audioToMidi (m.data, from, count, m.rate, error, [&] (float p)
            {
                const int percent = (int) (((float) i + p) * 100.0f / (float) parts.size());
                if (percent != lastPercent)
                {
                    lastPercent = percent;
                    say (TRANS ("Chords, ") + name + ": " + juce::String (percent) + "%");
                }
                return true;
            });
            if (error.isNotEmpty())
            {
                say (error);
                return;
            }
            for (auto& n : notes)
                n.start += c.offset;
            found.push_back (std::move (notes));
        }
        juce::MessageManager::callAsync ([this, weak, trackId, parts, name, found = std::move (found)]
        {
            auto a = weak.lock();
            if (a == nullptr || ! *a || project.findTrack (trackId) == nullptr)
                return;
            project.checkpoint();
            int total = 0;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                const auto file = parts[i].clip.file;
                auto* c = project.findClip (parts[i].clip.id);
                if (c == nullptr || c->file != file)
                    continue;
                std::vector<DetectedNote> notes;   // in seconds of the project, as the clip plays them
                for (auto& n : found[i])
                {
                    const double start = c->start + c->posAt (n.start);
                    notes.push_back ({ start, c->start + c->posAt (n.start + n.length) - start,
                                       juce::jlimit (0, 127, n.note + juce::roundToInt (c->pitch)), n.velocity });
                }
                std::erase_if (c->chords, [&] (auto& m) { return m.file == file; });
                for (auto& ch : chordsFromNotes (notes, beatsBetween (project, c->start, c->end())))
                {
                    const double from = juce::jmax (0.0, ch.start - c->start), to = juce::jmin (c->length, ch.end - c->start);
                    if (to - from < 0.05)
                        continue;
                    c->chords.push_back ({ file, c->sourceAt (from), c->sourceAt (to), ch.name });
                    ++total;
                }
            }
            if (total == 0)
                project.discardCheckpoint();
            project.sendClips();
            if (notify)
                notify (total > 0 ? TRANS ("Chords, ") + name + ": " + juce::String (total) + TRANS (" found") : TRANS ("No chords found on ") + name);
        });
    });
}

void AppState::removeChords (const juce::Uuid& trackId)
{
    auto* t = project.findTrack (trackId);
    if (t == nullptr)
        return;
    project.checkpoint();
    for (auto& c : t->clips)
    {
        c.chords.clear();
        c.showChords = false;
    }
    project.sendClips();
}

void AppState::setChord (const juce::Uuid& clipId, double pos, const juce::String& name)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr)
        return;
    project.checkpoint();
    daw::setChord (project, *c, pos, name.trim());
    project.sendClips();
}

void AppState::normalizeSelected()
{
    project.checkpoint();
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
        {
            auto m = media.get (c->file);
            if (! m->ready)
                continue;
            const auto from = (int) juce::jlimit (0.0, (double) m->data.getNumSamples(), c->offset * m->rate);
            const auto to = (int) juce::jlimit (0.0, (double) m->data.getNumSamples(), c->sourceAt (c->length) * m->rate);
            float peak = 0.0f;
            for (int ch = 0; ch < m->data.getNumChannels(); ++ch)
                peak = juce::jmax (peak, m->data.getMagnitude (ch, from, juce::jmax (0, to - from)));
            if (peak > 1.0e-4f)
                c->gain = 0.97f / peak;
        }
    project.sendClips();
}

void AppState::reverseSelectedAsTake()
{
    project.checkpoint();
    project.mediaFolder().createDirectory();
    int done = 0;
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
        {
            auto m = media.get (c->file);
            if (! m->ready)
                continue;
            const auto from = (int) juce::jlimit (0.0, (double) m->data.getNumSamples(), c->offset * m->rate);
            const auto to = (int) juce::jlimit (0.0, (double) m->data.getNumSamples(), c->sourceAt (c->length) * m->rate);
            const int n = to - from;
            if (n <= 0)
                continue;
            juce::AudioBuffer<float> reversed (m->data.getNumChannels(), n);
            for (int ch = 0; ch < reversed.getNumChannels(); ++ch)
                for (int i = 0; i < n; ++i)
                    reversed.setSample (ch, i, m->data.getSample (ch, to - 1 - i));
            const auto file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (c->name) + TRANS (" reversed"), ".wav");
            auto writer = makeAudioWriter (file, m->rate, reversed.getNumChannels());
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (reversed, 0, n))
                continue;
            writer.reset();
            c->takes.insert (c->takes.begin(), { c->file, c->offset, c->stretch, c->pitch, c->edits });
            c->file = file;
            c->offset = 0.0;
            c->stretch.clear();
            c->pitch = 0.0;
            ++done;
        }
    project.sendClips();
    if (notify)
        notify (done > 0 ? TRANS ("Reversed as a new take (Next take switches back)") : TRANS ("Select an audio clip that has loaded"));
}

namespace
{
// Renders the stretched sound of a clip into its cache file; true when it is there afterwards
bool renderStretchFile (const Clip& clip, const Media& m, const juce::File& file)
{
    const auto buffer = stretchRender (m.data, m.rate, clip);
    file.getParentDirectory().createDirectory();
    const auto tmp = file.withFileExtension ("tmp");
    {
        auto writer = makeAudioWriter (tmp, m.rate, buffer.getNumChannels());
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
            return false;
    }
    if (! tmp.moveFileTo (file))
        return false;
    for (auto& old : file.getParentDirectory().findChildFiles (juce::File::findFiles, false, "stretch-" + clip.id.toString().substring (0, 8) + "-*.wav"))
        if (old != file)
            old.deleteFile();
    return true;
}
}

void AppState::scheduleStretch (int delayMs)
{
    const int generation = ++stretchGeneration;   // only the last edit of a burst starts the rendering
    juce::Timer::callAfterDelay (delayMs, [this, generation, weak = std::weak_ptr<bool> (alive)]
    {
        if (auto a = weak.lock(); a != nullptr && *a && generation == stretchGeneration)
            renderStretches (false);
    });
}

void AppState::renderStretches (bool wait)
{
    bool waitingForMedia = false, madeAny = false;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
        {
            if (c.type != Clip::Type::audio || ! c.processed())
                continue;
            const auto file = project.stretchFile (c);
            if (file.existsAsFile() || stretchBusy.count (file.getFullPathName()) > 0)
                continue;
            auto m = media.get (c.file);
            for (int i = 0; wait && i < 2000 && ! m->ready && ! m->failed; ++i)
                juce::Thread::sleep (5);
            if (m->failed)
                continue;
            if (! m->ready)
            {
                waitingForMedia = true;
                continue;
            }
            if (wait)
            {
                madeAny = renderStretchFile (c, *m, file) || madeAny;
                continue;
            }
            stretchBusy.insert (file.getFullPathName());
            stretchPool.addJob ([this, clip = c, m, file, weak = std::weak_ptr<bool> (alive)]
            {
                const bool ok = renderStretchFile (clip, *m, file);
                juce::MessageManager::callAsync ([this, weak, path = file.getFullPathName(), ok]
                {
                    if (auto a = weak.lock(); a != nullptr && *a)
                    {
                        stretchBusy.erase (path);
                        if (ok)
                            project.sendClips();   // the engine and the timeline pick the rendered sound up
                    }
                });
            });
        }
    if (waitingForMedia)
        scheduleStretch (600);
    if (wait)
    {
        while (stretchPool.getNumJobs() > 0)
            juce::Thread::sleep (20);
        if (madeAny)
            project.sendClips();
    }
}

void AppState::renderStretchesNow() { renderStretches (true); }

void AppState::insertMarker (double time)
{
    project.checkpoint();
    project.markers.push_back ({ juce::Uuid(), juce::jmax (0.0, time), 0.0, TRANS ("Marker ") + juce::String ((int) project.markers.size() + 1) });
    std::sort (project.markers.begin(), project.markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    project.sendSettings();
}

void AppState::insertRegion()
{
    if (! hasTimeSelection())
    {
        if (notify)
            notify (TRANS ("Select a time range on the ruler first"));
        return;
    }
    project.checkpoint();
    project.markers.push_back ({ juce::Uuid(), selStart, selEnd, TRANS ("Region ") + juce::String ((int) project.markers.size() + 1) });
    std::sort (project.markers.begin(), project.markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    project.sendSettings();
}

void AppState::goToMarker (bool next)
{
    const double now = engine->getPositionSeconds();
    double best = -1.0;
    for (auto& m : project.markers)
        for (double t : { m.time, m.isRegion() ? m.end : m.time })
            if (next ? (t > now + 0.001 && (best < 0.0 || t < best)) : (t < now - 0.001 && t > best))
                best = t;
    if (best >= 0.0)
        engine->setPosition (best);
}

void AppState::addStretchMarker (double time)
{
    bool checkpointed = false;
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
        {
            const double pos = time - c->start;
            const bool room = pos > 0.02 && pos < c->length - 0.02
                              && std::none_of (c->stretch.begin(), c->stretch.end(), [pos] (auto& m) { return std::abs (m.pos - pos) < 0.02; });
            if (! room)
                continue;
            if (! checkpointed)
            {
                project.checkpoint();
                checkpointed = true;
            }
            const StretchMarker added { c->sourceAt (pos), pos };   // where it sounds now
            c->stretch.insert (std::upper_bound (c->stretch.begin(), c->stretch.end(), added, [] (auto& a, auto& b) { return a.pos < b.pos; }), added);
        }
    if (checkpointed)
        project.sendClips();
}

void AppState::setItemProperties (double rate, double pitch)
{
    rate = juce::jlimit (0.1, 10.0, rate);
    bool any = false;
    for (auto& id : selectedClips)
        if (project.findClip (id) != nullptr)
            any = true;
    if (! any)
    {
        if (notify)
            notify (TRANS ("Select a clip first"));
        return;
    }
    project.checkpoint();
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id))
        {
            if (std::abs (rate - 1.0) > 1.0e-6)
            {
                const double f = 1.0 / rate, newLength = c->length * f;
                if (c->type == Clip::Type::audio)
                {
                    const double endSrc = c->sourceAt (c->length);
                    for (auto& m : c->stretch)
                        m.pos *= f;
                    if (c->stretch.empty() || c->stretch.back().pos < newLength - 0.01)
                        c->stretch.push_back ({ endSrc, newLength });
                }
                else
                    for (auto& n : c->notes)
                    {
                        n.start *= f;
                        n.length *= f;
                    }
                c->length = newLength;
            }
            if (c->type == Clip::Type::audio)
                c->pitch = juce::jlimit (-24.0, 24.0, pitch);
        }
    project.sendClips();
}

juce::String AppState::exportMusicXml (const juce::File& dest, const std::vector<juce::Uuid>& clips)
{
    std::vector<musicxml::PartScore> parts;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (c.type == Clip::Type::midi && std::find (clips.begin(), clips.end(), c.id) != clips.end())
                if (auto score = notation::build (project, c); ! score.bars.empty())
                    parts.push_back ({ t->name, std::move (score) });
    if (parts.empty())
        return TRANS ("Select a MIDI clip with notes first");
    const auto xml = musicxml::write (dest.getFileNameWithoutExtension(), parts);
    if (! dest.replaceWithText (xml))
        return TRANS ("Cannot write ") + dest.getFileName();
    return {};
}

juce::String AppState::importMusicXml (const juce::File& file, double atTime, std::vector<Track*>* created)
{
    musicxml::Imported in;
    if (auto error = musicxml::read (file, in); error.isNotEmpty())
        return error;
    return importScore (in, file.getFileNameWithoutExtension(), atTime, created);
}

juce::String AppState::importGuitarPro (const juce::File& file, double atTime, std::vector<Track*>* created)
{
    musicxml::Imported in;
    if (auto error = gpif::readAny (file, in); error.isNotEmpty())
        return error;
    return importScore (in, file.getFileNameWithoutExtension(), atTime, created);
}

juce::String AppState::exportTab (const juce::File& dest, const std::vector<juce::Uuid>& clips)
{
    std::vector<gpif::TabPart> parts;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (c.type == Clip::Type::midi && std::find (clips.begin(), clips.end(), c.id) != clips.end())
            {
                gpif::TabPart part { t->name, notation::build (project, c, true), tab::tuningOf (*t) };
                if (part.score.bars.empty())
                    continue;
                tab::finger (part.score, part.tuning);
                parts.push_back (std::move (part));
            }
    if (parts.empty())
        return TRANS ("Select a MIDI clip with notes first");
    return gpif::write (dest, dest.getFileNameWithoutExtension(), parts);
}

juce::String AppState::importScore (const musicxml::Imported& in, const juce::String& fallbackName, double atTime, std::vector<Track*>* created)
{
    project.checkpoint();
    bool tempoTaken = false;   // an empty project takes the tempo of the file; one with music keeps its own
    if (in.bpm >= 20.0 && in.bpm <= 400.0 && project.tempoMarkers.empty())
    {
        bool empty = true;
        for (auto& t : project.tracks)
            empty = empty && t->clips.empty();
        if (empty)
        {
            project.bpm = std::round (in.bpm * 100.0) / 100.0;
            project.sendSettings();
            tempoTaken = true;
        }
    }
    const auto segs = project.tempoSegments();
    auto quartersAt = [&segs] (double t)   // seconds -> quarter notes through the tempo map
    {
        double q = 0.0;
        for (auto& s : segs)
        {
            if (t <= s.start)
                break;
            q += (juce::jmin (t, s.end) - s.start) * s.bpm / 60.0;
        }
        return q;
    };
    auto secondsAt = [&segs] (double q)
    {
        double t = 0.0;
        for (auto& s : segs)
        {
            const double span = (s.end - s.start) * s.bpm / 60.0;
            if (q <= span || &s == &segs.back())
                return s.start + q * 60.0 / s.bpm;
            q -= span;
        }
        return t;
    };
    const double start = juce::jmax (0.0, atTime), q0 = quartersAt (start);
    std::vector<juce::Uuid> drumTracks;
    for (auto& part : in.parts)
    {
        Clip c;
        c.type = Clip::Type::midi;
        c.name = part.name.isNotEmpty() ? part.name : fallbackName;
        c.start = start;
        double end = 0.0;
        for (auto& n : part.notes)
        {
            const double s = secondsAt (q0 + n.start) - start, e = secondsAt (q0 + n.start + n.length) - start;
            Note note { s, juce::jmax (0.01, e - s), n.note, 96 };
            note.string = n.string;
            note.fret = n.fret;
            note.fx = n.fx;
            c.notes.push_back (note);
            end = juce::jmax (end, e);
        }
        c.length = end;
        auto& t = project.addTrack();
        t.name = c.name;
        t.input = Track::Input::midi;
        if (! part.drums && part.tuning != tab::presets().front().pitches)
            t.tuning = part.tuning;
        if (part.drums)
            drumTracks.push_back (t.id);
        t.clips.push_back (std::move (c));
        if (created != nullptr)
            created->push_back (&t);
    }
    project.sendClips();
    if (! drumTracks.empty())   // the notes are General MIDI drum notes: our Drums plugin plays them as they are
    {
        const juce::PluginDescription* drums = nullptr;
        auto types = knownPlugins.getTypes();
        for (auto& d : types)
            if (d.isInstrument && d.name == "Drums" && drums == nullptr)
                drums = &d;
        if (drums != nullptr && engine != nullptr)
            for (auto& id : drumTracks)
                engine->addPlugin (id, *drums);
        else if (notify)
            notify (TRANS ("The Drums plugin was not found: the drum tracks have no instrument"));
    }
    if (notify && ! tempoTaken && in.bpm > 0.0 && std::abs (in.bpm - project.bpm) > 0.5)
        notify (TRANS ("The file is at ") + juce::String (in.bpm, 0) + TRANS (" bpm; the project stays at ") + juce::String (project.bpm, 0));
    return {};
}

juce::String AppState::exportMidi (const juce::File& dest)
{
    constexpr int ticksPerQuarter = 960;
    const auto segs = project.tempoSegments();
    // seconds -> quarter notes through the tempo map
    auto quarters = [&] (double t)
    {
        double q = 0.0;
        for (auto& s : segs)
        {
            if (t <= s.start)
                break;
            q += (juce::jmin (t, s.end) - s.start) * s.bpm / 60.0;
        }
        return q;
    };

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ticksPerQuarter);
    juce::MidiMessageSequence conductor;
    for (auto& s : segs)
    {
        auto tempo = juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / s.bpm));
        tempo.setTimeStamp (quarters (s.start) * ticksPerQuarter);
        conductor.addEvent (tempo);
        if (s.joined)
            continue;
        auto sig = juce::MidiMessage::timeSignatureMetaEvent (s.num, s.den);
        sig.setTimeStamp (quarters (s.start) * ticksPerQuarter);
        conductor.addEvent (sig);
    }
    file.addTrack (conductor);

    int clips = 0;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (c.type == Clip::Type::midi && isSelected (c.id))
            {
                juce::MidiMessageSequence seq;
                seq.addEvent (juce::MidiMessage::textMetaEvent (3, t->name));
                auto notes = c.notes;
                auto ccs = c.cc;
                if (effects::anyEffects (notes))   // a tab: the MIDI file plays as the project does
                {
                    const auto clipStart = c.start;
                    std::vector<Note> realized;
                    std::vector<CcEvent> made;
                    effects::realize (notes, [&] (double t)
                                      {
                                          const double at = clipStart + t;
                                          for (auto& s : segs)
                                              if (at < s.end)
                                                  return 60.0 / s.bpm;
                                          return 60.0 / segs.back().bpm;
                                      }, realized, made);
                    notes = std::move(realized);
                    ccs.insert (ccs.end(), made.begin(), made.end());
                }
                for (auto& n : notes)
                {
                    auto on = juce::MidiMessage::noteOn (1, n.note, (juce::uint8) n.velocity);
                    on.setTimeStamp (quarters (c.start + n.start) * ticksPerQuarter);
                    auto off = juce::MidiMessage::noteOff (1, n.note);
                    off.setTimeStamp (quarters (c.start + n.start + n.length) * ticksPerQuarter);
                    seq.addEvent (on);
                    seq.addEvent (off);
                }
                for (auto& e : ccs)
                {
                    auto m = e.controller == CcEvent::pitchBend ? juce::MidiMessage::pitchWheel (1, e.value) : juce::MidiMessage::controllerEvent (1, e.controller, e.value);
                    m.setTimeStamp (quarters (c.start + e.time) * ticksPerQuarter);
                    seq.addEvent (m);
                }
                seq.sort();
                seq.updateMatchedPairs();
                file.addTrack (seq);
                ++clips;
            }
    if (clips == 0)
        return TRANS ("Select a MIDI clip first");
    dest.deleteFile();
    juce::FileOutputStream out (dest);
    if (out.failedToOpen() || ! file.writeTo (out))
        return TRANS ("Cannot write ") + dest.getFileName();
    return {};
}

void AppState::freezeTrack (const juce::Uuid& id)
{
    auto* t = project.findTrack (id);
    if (t == nullptr || t->frozen)
        return;
    double end = 0.0;
    for (auto& c : t->clips)
        end = juce::jmax (end, c.end());
    if (end <= 0.0)
    {
        if (notify)
            notify (TRANS ("Nothing to freeze: the track has no clips"));
        return;
    }
    engine->stop();
    renderStretchesNow();
    engine->syncPluginStates();
    project.mediaFolder().createDirectory();
    const auto file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (t->name) + TRANS (" frozen ") + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"), ".wav");
    Engine::RenderFormat format;
    format.bits = 32;   // as it comes out of the plugins, not rounded
    format.tapTrack = id;
    RenderJob job (*engine, file, 0.0, end, format);
    job.runThread();
    if (! job.result.ok)
    {
        if (notify)
            notify (job.result.error.isNotEmpty() ? job.result.error : TRANS ("Freeze cancelled"));
        return;
    }
    project.checkpoint();
    if (auto* tr = project.findTrack (id))
    {
        tr->frozenFile = file;
        tr->frozenLength = end + 2.0;   // the tail the render added
        tr->frozen = true;
    }
    project.sendStructure();   // the plugins drop out of the chain
    project.sendClips();
    if (notify)
        notify (TRANS ("Track frozen (right click the track to unfreeze it)"));
}

void AppState::stackTrack (const juce::Uuid& id)
{
    auto* t = project.findTrack (id);
    if (t == nullptr)
        return;
    const auto name = t->name;
    const auto colour = t->colour;
    const auto out = t->out;
    auto& stack = project.addTrack();   // the undo step
    const auto stackId = stack.id;
    stack.name = name + TRANS (" stack");
    stack.colour = colour;
    stack.out = out;
    project.moveBeside (stackId, id, false);   // where the track was
    project.setFolder (id, stackId);
    project.sendStructure();
    project.sendMix();
    selectTrack (stackId);
    if (notify)
        notify (TRANS ("Stack made: drag more tracks onto it; its fader, plugins, mute and solo act on all of them"));
}

Track* AppState::addClickTrack (double start, double end)
{
    if (end <= start)
        end = project.length() > start ? project.length() : start + 300.0;   // nothing recorded yet: five minutes to play to
    if (! (end - start <= 36000.0))   // a clip far away in a damaged session must not fill the disk
    {
        if (notify)
            notify (TRANS ("A click track can be ten hours long at most: select a shorter range"));
        return nullptr;
    }
    const double rate = engine->getSampleRate();
    const auto map = makeTempoMap (project, rate);
    project.mediaFolder().createDirectory();
    const auto file = project.mediaFolder().getNonexistentChildFile ("Click", ".wav");
    auto writer = makeAudioWriter (file, rate, 1);
    bool ok = writer != nullptr;
    constexpr float gain = 0.5f;   // room for the beats of both signatures together; the fader makes up for it
    ClickVoice first, second { true };
    juce::AudioBuffer<float> block (1, 512);
    const auto last = (juce::int64) std::llround (end * rate);
    for (auto pos = (juce::int64) std::llround (start * rate); ok && pos < last; pos += 512)
    {
        const int n = (int) juce::jmin ((juce::int64) 512, last - pos);
        block.clear();
        first.render (map.get(), pos, n, project.clickSound, project.clickAccent, gain, block.getArrayOfWritePointers(), 1);
        second.render (map.get(), pos, n, project.clickSound, project.clickAccent, gain, block.getArrayOfWritePointers(), 1);
        ok = writer->writeFromAudioSampleBuffer (block, 0, n);
    }
    writer.reset();
    if (! ok)
    {
        file.deleteFile();
        if (notify)
            notify (TRANS ("Cannot write ") + file.getFullPathName());
        return nullptr;
    }

    auto& t = project.addTrack();   // the undo step
    const auto id = t.id;
    t.name = "Click";
    t.volumeDb = juce::jlimit (-60.0f, 12.0f, project.clickDb - juce::Decibels::gainToDecibels (gain));   // as loud as the metronome
    Clip c;
    c.type = Clip::Type::audio;
    c.file = file;
    c.name = t.name;
    c.start = start;
    c.length = end - start;
    c.fadeIn = 0.0;   // the first click keeps its attack
    t.clips.push_back (std::move (c));
    project.sendClips();
    project.sendMix();
    selectTrack (id);
    return project.findTrack (id);
}

void AppState::bounceInPlace (const juce::Uuid& id)
{
    auto* t = project.findTrack (id);
    if (t == nullptr)
        return;
    double start = 0.0, end = 0.0;
    if (hasTimeSelection())
    {
        start = selStart;
        end = selEnd;
    }
    else
        for (auto& c : t->clips)
            end = juce::jmax (end, c.end());
    if (end - start <= 0.0)
    {
        if (notify)
            notify (TRANS ("Nothing to bounce: the track has no clips"));
        return;
    }
    engine->stop();
    renderStretchesNow();
    engine->syncPluginStates();
    project.mediaFolder().createDirectory();
    const auto file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (t->name) + TRANS (" bounced"), ".wav");
    Engine::RenderFormat format;
    format.bits = 32;
    format.tapTrack = id;   // with its plugins, before the fader
    RenderJob job (*engine, file, start, end, format);
    job.runThread();
    if (! job.result.ok)
    {
        if (notify)
            notify (job.result.error.isNotEmpty() ? job.result.error : TRANS ("Bounce cancelled"));
        return;
    }

    const auto name = t->name;
    const auto out = t->out;
    const auto colour = t->colour;
    auto& nt = project.addTrack();   // the undo step
    const auto newId = nt.id;
    nt.name = name + TRANS (" bounced");
    nt.colour = colour;
    nt.out = out;
    Clip c;
    c.type = Clip::Type::audio;
    c.file = file;
    c.name = file.getFileNameWithoutExtension();
    c.start = start;
    c.length = end - start + 2.0;   // the tail the render added
    nt.clips.push_back (std::move (c));
    project.moveBeside (newId, id, true);
    if (auto* src = project.findTrack (id))
        src->mute = true;   // the bounced track plays instead
    project.sendStructure();
    project.sendClips();
    project.sendMix();
    if (notify)
        notify (TRANS ("Bounced to a new track; the original is muted"));
}

void AppState::unfreezeTrack (const juce::Uuid& id)
{
    auto* t = project.findTrack (id);
    if (t == nullptr || ! t->frozen)
        return;
    project.checkpoint();
    t->frozen = false;
    project.sendStructure();
    project.sendClips();
}

void AppState::changeMasterGain (float deltaDb, bool newUndoStep)
{
    if (newUndoStep)
        project.checkpoint (false, true);
    project.masterDb = juce::jlimit (-60.0f, 12.0f, project.masterDb + deltaDb);
    project.sendMix();
}

void AppState::balanceMix (const MixReport& report)
{
    const auto faders = autoBalance (report.signals);
    project.checkpoint (false, true);
    for (size_t i = 0; i < faders.size() && i < report.trackIds.size(); ++i)
        if (auto* t = project.findTrack (report.trackIds[i]))
            t->volumeDb = faders[i];
    project.masterDb = 0.0f;
    project.sendMix();
}

void AppState::addMarkers (const juce::String& name, const std::vector<float>& times, double offset)
{
    project.checkpoint();
    for (auto time : times)
    {
        Marker m;
        m.time = offset + time;
        m.name = name;
        project.markers.push_back (m);
    }
    std::sort (project.markers.begin(), project.markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    project.sendSettings();
}

namespace
{
void putBand (std::vector<EqBand>& bands, EqBand band, bool accumulate = false)
{
    for (auto& b : bands)
        if (b.freq > band.freq * 0.8f && b.freq < band.freq * 1.25f)
        {
            if (accumulate)
                band.gainDb = juce::jlimit (-12.0f, 9.0f, b.gainDb + band.gainDb);
            b = band;
            return;
        }
    if ((int) bands.size() < maxEqBands)
        bands.push_back (band);
    else
        bands.back() = band;
}
}

void AppState::addTrackEq (const juce::Uuid& id, EqBand band)
{
    if (auto* t = project.findTrack (id))
    {
        project.checkpoint (false, true);
        putBand (t->eq, band);
        project.sendMix();
    }
}

void AppState::addMasterEq (EqBand band, bool accumulate, bool newUndoStep)
{
    if (newUndoStep)
        project.checkpoint (false, true);
    putBand (project.masterEq, band, accumulate);
    project.sendMix();
}

juce::String AppState::matchMasterEq (const SignalMetrics& reference, MixReport& current, MatchResult& result)
{
    result = {};
    result.before = spectrumCurve (current.master);
    result.after = result.before;
    auto now = current.master;
    float distance = fitEq (now, reference).rmsBefore;
    result.rmsBefore = result.rmsAfter = distance;
    project.checkpoint (false, true);
    for (int pass = 0; pass < 3; ++pass)
    {
        const auto fit = fitEq (now, reference);
        if (fit.bands.empty())
            break;
        const auto saved = project.masterEq;
        for (auto& band : fit.bands)
            addMasterEq (band, true, false);
        MixReport measured;
        const auto error = analyzeMix (measured, true);
        if (error.isNotEmpty())
        {
            project.masterEq = saved;
            project.sendMix();
            return error;
        }
        const float next = fitEq (measured.master, reference).rmsBefore;
        if (next > distance - 0.05f)   // no better: take this round back and stop
        {
            project.masterEq = saved;
            project.sendMix();
            break;
        }
        distance = next;
        now = measured.master;
        result.after = spectrumCurve (now);
        result.rmsAfter = distance;
        result.bands += (int) fit.bands.size();
    }
    if (result.bands == 0)
        project.discardCheckpoint();   // nothing was changed: no empty undo step
    return {};
}

void AppState::clearTrackEq (const juce::Uuid& id)
{
    if (auto* t = project.findTrack (id); t != nullptr && ! t->eq.empty())
    {
        project.checkpoint (false, true);
        t->eq.clear();
        project.sendMix();
    }
}

void AppState::changeTrackGain (const juce::Uuid& id, float deltaDb)
{
    auto* t = project.findTrack (id);
    if (t == nullptr)
        return;
    project.checkpoint (false, true);
    t->volumeDb = juce::jlimit (-60.0f, 12.0f, t->volumeDb + deltaDb);
    project.sendMix();
}

namespace
{
// Renders each part (track null: the master) and hands its audio to `use`, behind a progress window. Error text, empty when done.
struct RenderPart
{
    juce::Uuid track;
    juce::String name;
    double start, end;
};

juce::String renderParts (AppState& app, const juce::String& title, const std::vector<RenderPart>& parts,
                          const std::function<void (size_t, const juce::AudioBuffer<float>&, double)>& use)
{
    class Job : public juce::ThreadWithProgressWindow
    {
    public:
        Job (const juce::String& title, AppState& a, const std::vector<RenderPart>& p,
             const std::function<void (size_t, const juce::AudioBuffer<float>&, double)>& u)
            : ThreadWithProgressWindow (title, true, true), app (a), parts (p), use (u) {}

        void run() override
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("redwing-mixdoctor-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
            folder.createDirectory();
            for (size_t i = 0; i < parts.size(); ++i)
            {
                setStatusMessage (TRANS ("Rendering ") + parts[i].name);
                Engine::RenderFormat format;
                format.bits = 32;
                format.tapTrack = parts[i].track;
                const auto file = folder.getChildFile (juce::String ((int) i) + ".wav");
                const auto result = app.engine->renderToFile (file, parts[i].start, parts[i].end, 0.0, [&] (float p)
                {
                    setProgress (((float) i + p) / (float) parts.size());
                    return ! threadShouldExit();
                }, format);
                if (! result.ok)
                {
                    error = result.error.isNotEmpty() ? result.error : TRANS ("Analysis cancelled");
                    break;
                }
                std::unique_ptr<juce::AudioFormatReader> reader (app.media.formatManager().createReaderFor (file));
                if (reader == nullptr)
                {
                    error = TRANS ("Cannot read the rendered audio");
                    break;
                }
                juce::AudioBuffer<float> audio ((int) reader->numChannels, (int) reader->lengthInSamples);
                reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
                use (i, audio, reader->sampleRate);
            }
            folder.deleteRecursively();
        }

        AppState& app;
        const std::vector<RenderPart>& parts;
        const std::function<void (size_t, const juce::AudioBuffer<float>&, double)>& use;
        juce::String error;
    };

    Job job (title, app, parts, use);
    job.runThread();
    return job.error;
}
}

juce::String AppState::analyzeMix (MixReport& report, bool masterOnly)
{
    double start = 0.0, end = project.length();
    if (hasTimeSelection())
    {
        start = selStart;
        end = selEnd;
    }
    if (end - start < 0.5)
        return TRANS ("Nothing to analyse: the project is empty");

    engine->stop();
    renderStretchesNow();
    engine->syncPluginStates();

    struct Part
    {
        juce::Uuid track;   // null: the master
        juce::String name;
        float faderDb = 0.0f;
    };
    std::vector<Part> parts { { juce::Uuid::null(), TRANS ("Master"), 0.0f } };
    for (auto& t : project.tracks)
        if (! masterOnly && ! t->clips.empty() && ! t->mute)
            parts.push_back ({ t->id, t->name, t->volumeDb });

    std::vector<RenderPart> renders;
    for (auto& p : parts)
        renders.push_back ({ p.track, p.name, start, end });
    std::vector<SignalMetrics> metrics;
    const auto error = renderParts (*this, TRANS ("Analysing the mix..."), renders,
                                    [&] (size_t, const juce::AudioBuffer<float>& audio, double rate) { metrics.push_back (analyzeSignal (audio, rate)); });
    if (error.isNotEmpty())
        return error;

    report = {};
    report.startSec = start;
    report.master = metrics[0];
    for (size_t i = 1; i < parts.size(); ++i)
    {
        report.trackIds.push_back (parts[i].track);
        report.signals.push_back ({ parts[i].name, parts[i].faderDb, metrics[i] });
    }
    report.findings = diagnoseMix (report.signals, report.master);
    return {};
}

juce::String AppState::findTroubleSpots (double from, double to, SpotReport& report)
{
    report = {};
    const double length = project.length();
    from = juce::jlimit (0.0, length, from);
    to = juce::jlimit (0.0, length, to);
    if (to - from < 0.2)
        return TRANS ("Nothing to analyse: the piece is too short");

    engine->stop();
    renderStretchesNow();
    engine->syncPluginStates();

    // the master over the whole song (for what is usual), the tracks only over the piece
    std::vector<RenderPart> renders { { juce::Uuid::null(), TRANS ("Master"), 0.0, length } };
    std::vector<float> gains { 1.0f };
    for (auto& t : project.tracks)
        if (! t->clips.empty() && ! t->mute)
        {
            renders.push_back ({ t->id, t->name, from, to });
            gains.push_back (juce::Decibels::decibelsToGain (t->volumeDb, -60.0f));
        }

    std::vector<troubleSpot::Peak> found;
    std::vector<troubleSpot::Spectrum> spectra;
    std::vector<SpotReport::Audio> pieces;
    const auto error = renderParts (*this, TRANS ("Looking for the trouble spots..."), renders,
                                    [&] (size_t i, const juce::AudioBuffer<float>& audio, double rate)
    {
        if (i == 0)
        {
            found = troubleSpot::find (audio, rate, from, to);
            const int start = juce::jlimit (0, audio.getNumSamples(), (int) (from * rate));
            const int num = juce::jlimit (0, audio.getNumSamples() - start, (int) ((to - from) * rate));
            auto piece = std::make_shared<juce::AudioBuffer<float>> (audio.getNumChannels(), num);
            for (int c = 0; c < audio.getNumChannels(); ++c)
                piece->copyFrom (c, 0, audio, c, start, num);
            report.mix = std::move (piece);
            report.sampleRate = rate;
            return;
        }
        auto s = troubleSpot::spectrum (audio, rate, 0, audio.getNumSamples());
        for (auto& power : s)
            power *= (double) gains[i] * gains[i];
        spectra.push_back (std::move (s));
        auto piece = std::make_shared<juce::AudioBuffer<float>> (audio);
        piece->applyGain (gains[i]);
        pieces.push_back (std::move (piece));
    });
    if (error.isNotEmpty())
        return error;

    for (auto& peak : found)
    {
        SpotReport::Spot spot { troubleSpot::centre (peak.band), peak.excessDb, {} };
        const auto part = troubleSpot::shares (spectra, peak.band);
        for (size_t i = 0; i < part.size(); ++i)
        {
            auto* track = project.findTrack (renders[i + 1].track);
            spot.tracks.push_back ({ renders[i + 1].track, renders[i + 1].name, part[i], pieces[i], track != nullptr ? track->colour : juce::Colours::grey });
        }
        std::stable_sort (spot.tracks.begin(), spot.tracks.end(), [] (auto& a, auto& b) { return a.share > b.share; });
        report.spots.push_back (std::move (spot));
    }
    return {};
}

void AppState::trimMedia()
{
    std::set<juce::String> used;
    for (auto& t : project.tracks)
    {
        if (t->frozen)
            used.insert (t->frozenFile.getFullPathName());
        for (auto& c : t->clips)
        {
            used.insert (c.file.getFullPathName());
            for (auto& take : c.takes)
                used.insert (take.file.getFullPathName());
            if (c.processed())
                used.insert (project.stretchFile (c).getFullPathName());
        }
    }
    media.trim (used);
}

juce::File AppState::templatesFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Redwing").getChildFile ("Templates");
}

juce::String AppState::saveTrackTemplate (const std::vector<juce::Uuid>& ids, const juce::String& name)
{
    if (name.trim().isEmpty())
        return TRANS ("Give the template a name");
    engine->syncPluginStates();   // the plugin settings as they are now
    auto has = [&] (const juce::Uuid& id) { return ! id.isNull() && std::find (ids.begin(), ids.end(), id) != ids.end() && project.findTrack (id) != nullptr; };
    Project one;   // a project of these tracks, so that they are written exactly as in a session
    for (auto& t : project.tracks)
        if (has (t->id))
        {
            Track copy = *t;
            copy.clips.clear();
            copy.envelopes.clear();
            copy.armed = false;
            copy.frozen = false;
            // the routing between the chosen tracks stays; what points outside them, and device outputs, are dropped
            copy.parent = has (t->parent) ? t->parent : juce::Uuid::null();
            if (t->out.kind != Output::Kind::track || ! has (t->out.track))
                copy.out = {};
            std::erase_if (copy.sends, [&] (auto& s) { return s.to == Send::To::hardware || (s.to == Send::To::track && ! has (s.dest)); });
            if (! has (t->fedBy))
            {
                copy.fedBy = juce::Uuid::null();
                copy.fedBus = 0;
            }
            one.tracks.push_back (std::make_unique<Track> (copy));
        }
    if (one.tracks.empty())
        return TRANS ("Choose a track first");
    const auto folder = templatesFolder();
    folder.createDirectory();
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name.trim()) + ".aptrack");
    return file.replaceWithText (juce::JSON::toString (one.toVar())) ? juce::String() : TRANS ("Cannot write ") + file.getFileName();
}

juce::File AppState::chainsFolder()
{
    return templatesFolder().getSiblingFile ("Chains");
}

juce::String AppState::saveChain (const juce::Uuid& trackId, const juce::String& name)
{
    if (name.trim().isEmpty())
        return TRANS ("Give the chain a name");
    engine->syncPluginStates();   // the plugin settings as they are now
    auto* source = project.findChain (trackId);
    if (source == nullptr || source->empty())
        return TRANS ("There are no plugins to save");
    Project one;   // a project of one track with these plugins, so that they are written exactly as in a session
    one.tracks.push_back (std::make_unique<Track>());
    one.tracks.back()->plugins = *source;
    const auto folder = chainsFolder();
    folder.createDirectory();
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name.trim()) + ".apchain");
    return file.replaceWithText (juce::JSON::toString (one.toVar())) ? juce::String() : TRANS ("Cannot write ") + file.getFileName();
}

juce::String AppState::loadChain (const juce::Uuid& trackId, const juce::File& file)
{
    Project one;
    if (! one.fromVar (juce::JSON::parse (file.loadFileAsString())) || one.tracks.empty() || one.tracks[0]->plugins.empty())
        return TRANS ("Cannot read the chain ") + file.getFileName();
    auto* target = project.findChain (trackId);
    if (target == nullptr || project.chainLocked (trackId))
        return TRANS ("Unfreeze the track first");
    engine->syncPluginStates();
    project.checkpoint (true, false, true);
    for (auto slot : one.tracks[0]->plugins)
    {
        if (! engine->canHost (trackId, slot.desc))
            continue;
        slot.id = juce::Uuid();
        target->push_back (std::move (slot));
    }
    project.sendStructure();
    return {};
}

juce::Uuid AppState::createBranch (const juce::String& name)
{
    engine->syncPluginStates();
    return project.createBranch (name);
}

bool AppState::switchBranch (const juce::Uuid& id)
{
    if (id == project.currentBranch)
        return false;
    engine->syncPluginStates();
    engine->duckMaster (true);
    juce::Thread::sleep (40);   // a few blocks, so the master is silent before the tracks change
    const bool done = project.switchBranch (id);
    if (done)
    {
        clearSelection();
        selectedTrack = juce::Uuid::null();
        selectedTracks.clear();
        engine->applyPluginStates();
    }
    engine->duckMaster (false);
    return done;
}

bool AppState::mergeBranch (const juce::Uuid& branch, const juce::Uuid& track, int parts)
{
    engine->syncPluginStates();
    const bool done = project.mergeFromBranch (branch, track, parts);
    if (done)
        engine->applyPluginStates();
    return done;
}

void AppState::addTrackFromTemplate (const juce::File& file)
{
    Project one;
    if (! one.fromVar (juce::JSON::parse (file.loadFileAsString())) || one.tracks.empty())
    {
        if (notify)
            notify (TRANS ("Cannot read the template ") + file.getFileName());
        return;
    }
    project.checkpoint (true);
    std::map<juce::String, juce::Uuid> renamed;   // new ids for the tracks and their plugin slots, and the routing follows
    for (auto& t : one.tracks)
        renamed[t->id.toString()] = juce::Uuid();
    auto fresh = [&] (const juce::Uuid& id) { auto it = renamed.find (id.toString()); return it != renamed.end() ? it->second : juce::Uuid::null(); };
    selectedTracks.clear();
    for (auto& made : one.tracks)
    {
        auto t = std::make_unique<Track> (*made);
        t->id = fresh (made->id);
        for (auto& slot : t->plugins)
            slot.id = juce::Uuid();
        t->parent = fresh (made->parent);
        t->fedBy = fresh (made->fedBy);
        if (t->fedBy.isNull())
            t->fedBus = 0;
        if (made->out.kind == Output::Kind::track)
        {
            t->out.track = fresh (made->out.track);
            if (t->out.track.isNull())
                t->out = {};
        }
        for (auto& s : t->sends)
        {
            s.id = juce::Uuid();
            s.dest = fresh (s.dest);
        }
        std::erase_if (t->sends, [] (auto& s) { return s.to == Send::To::track && s.dest.isNull(); });
        if (one.tracks.size() == 1)
            t->colour = Project::trackColour ((int) project.tracks.size());
        selectedTracks.push_back (t->id);
        selectedTrack = t->id;
        project.tracks.push_back (std::move (t));
    }
    project.sendStructure();
    project.sendClips();
    project.sendMix();
}

namespace
{
struct FactorySlot { const char* plugin; std::vector<std::pair<const char*, float>> values; };
struct FactoryTemplate { const char* name; std::vector<FactorySlot> chain; };

// Our plugins with what differs from their defaults ("Power" is set on all of them)
const std::vector<FactoryTemplate>& factory()
{
    static const std::vector<FactoryTemplate> list
    {
        { "Voiceover", {
            { "High Pass", { { "Freq", 80 }, { "Slope", 3 } } },
            { "Denoiser", { { "Amount", 85 } } },
            { "Noise Gate", { { "Threshold", -52 }, { "Release", 150 } } },
            { "De-Esser", {} },
            { "Parametric EQ", { { "Low Mid Gain", -2 }, { "Low Mid Freq", 320 }, { "High Mid Gain", 2 }, { "High Mid Freq", 3200 },
                                 { "High Gain", 1.5f }, { "High Freq", 10000 } } },
            { "Leveler", { { "Amount", 60 } } },
            { "Compressor", { { "Attack", 10 } } },
            { "Limiter", {} } } },
        { "Podcast", {
            { "High Pass", { { "Freq", 90 }, { "Slope", 3 } } },
            { "Denoiser", { { "Amount", 80 } } },
            { "Noise Gate", { { "Threshold", -50 }, { "Release", 150 } } },
            { "De-Esser", { { "Range", 7 } } },
            { "Parametric EQ", { { "Low Gain", 2 }, { "Low Freq", 120 }, { "Low Mid Gain", -2 }, { "Low Mid Freq", 320 },
                                 { "High Mid Gain", 3 }, { "High Mid Freq", 3200 }, { "High Gain", 1 }, { "High Freq", 10000 } } },
            { "Leveler", {} },
            { "Compressor", { { "Sustain", 6 }, { "Attack", 6 } } },
            { "Saturator", { { "Drive", 15 }, { "Mix", 40 } } },
            { "Limiter", { { "Ceiling", -1.5f } } } } },
        { "Vocal", {
            { "High Pass", { { "Freq", 90 }, { "Slope", 3 } } },
            { "Denoiser", { { "Amount", 30 } } },
            { "De-Esser", { { "Frequency", 7000 }, { "Range", 8 } } },
            { "Parametric EQ", { { "Low Mid Gain", -2 }, { "Low Mid Freq", 320 }, { "High Mid Gain", 2 }, { "High Mid Freq", 3200 },
                                 { "High Gain", 3 }, { "High Freq", 10000 } } },
            { "Compressor", { { "Attack", 15 } } },
            { "Saturator", { { "Mix", 40 } } },
            { "Reverb", { { "Decay", 3.5f }, { "Mix", 1.2f } } },
            { "Delay", { { "Time", 250 }, { "Feedback", 20 }, { "Mix", 8 } } },
            { "Limiter", {} } } },
    };
    return list;
}
}

juce::StringArray AppState::factoryTemplates()
{
    juce::StringArray names;
    for (auto& t : factory())
        names.add (t.name);
    return names;
}

void AppState::addFactoryTemplate (const juce::String& name)
{
    const auto i = factoryTemplates().indexOf (name);
    if (i < 0)
        return;
    auto t = std::make_unique<Track>();
    t->name = name;
    t->colour = Project::trackColour ((int) project.tracks.size());
    juce::StringArray missing;
    for (auto& wanted : factory()[(size_t) i].chain)
    {
        PluginSlot slot;
        for (auto& d : knownPlugins.getTypes())
            if (d.manufacturerName == "DarkRooms" && d.name == wanted.plugin)
                slot.desc = d;
        if (slot.desc.name.isEmpty())
        {
            missing.add (wanted.plugin);
            continue;
        }
        slot.initial.emplace_back ("Power", 1.0f);
        for (auto& [param, value] : wanted.values)
            slot.initial.emplace_back (param, value);
        t->plugins.push_back (std::move (slot));
    }
    if (! missing.isEmpty())   // half a chain would not be what was asked for
    {
        if (notify)
            notify (TRANS ("Plugins not found, scan for plugins in Options: ") + missing.joinIntoString (", "));
        return;
    }
    project.checkpoint (true);
    selectedTracks = { t->id };
    selectedTrack = t->id;
    project.tracks.push_back (std::move (t));
    project.sendStructure();
    project.sendMix();
}

void AppState::smartTempo()
{
    Clip* clip = nullptr;
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
        {
            clip = c;
            break;
        }
    if (clip == nullptr)
    {
        if (notify)
            notify (TRANS ("Select an audio clip first"));
        return;
    }
    auto m = media.get (clip->file);
    if (! m->ready)
    {
        if (notify)
            notify (TRANS ("The audio is still loading"));
        return;
    }

    const auto found = detectTempo (m->data, m->rate, clip->offset, clip->sourceAt (clip->length));
    if (! found.ok)
    {
        if (notify)
            notify (TRANS ("Smart Tempo: no steady beat found in this clip"));
        return;
    }
    std::vector<double> beats;   // on the timeline
    for (double b : found.beats)
        if (const double t = clip->start + clip->posAt (b); t >= clip->start - 0.001 && t <= clip->end())
            beats.push_back (t);
    if (beats.size() < 4)
        return;

    auto* w = new juce::AlertWindow (TRANS ("Smart Tempo"), TRANS ("The tempo of \"") + clip->name + TRANS ("\" is ") + juce::String (found.bpm, 2) + TRANS (" BPM (the beat is ")
                                     + juce::String (juce::roundToInt (found.confidence * 100.0)) + TRANS ("% clear). The first beat found becomes the first beat of a bar."),
                                     juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("scale", { TRANS ("The beat as found"), TRANS ("Twice as fast (double)"), TRANS ("Half as fast") }, TRANS ("If it picked half or double the tempo you feel:"));
    w->getComboBoxComponent ("scale")->setSelectedItemIndex (0);
    w->addButton (TRANS ("Set the project tempo"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Follow the performance (tempo map)"), 2);
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, weak = std::weak_ptr<bool> (alive), found = found.bpm, found_beats = beats] (int r)
    {
        auto a = weak.lock();
        if (a == nullptr || ! *a || r == 0)
            return;
        double bpm = found;
        auto beats = found_beats;
        const int scale = w->getComboBoxComponent ("scale")->getSelectedItemIndex();
        if (scale == 1)   // a beat between every two beats
        {
            std::vector<double> twice;
            for (size_t i = 0; i < beats.size(); ++i)
            {
                twice.push_back (beats[i]);
                if (i + 1 < beats.size())
                    twice.push_back ((beats[i] + beats[i + 1]) * 0.5);
            }
            beats = twice;
            bpm *= 2.0;
        }
        else if (scale == 2)   // every other beat
        {
            std::vector<double> half;
            for (size_t i = 0; i < beats.size(); i += 2)
                half.push_back (beats[i]);
            beats = half;
            bpm *= 0.5;
        }
        if (beats.size() < 4)
            return;
        project.checkpoint();
        std::erase_if (project.tempoMarkers, [&] (const TempoMarker& t) { return t.time >= beats.front() - 0.001; });   // the new tempo replaces what came after
        auto marker = [&] (double time, double tempo) { project.tempoMarkers.push_back ({ time, tempo, project.timeSigNum, project.timeSigDen, false, project.startGroups }); };
        if (r == 1)
        {
            project.bpm = std::round (bpm * 100.0) / 100.0;
            if (beats.front() > 0.02)
                marker (beats.front(), project.bpm);   // a marker starts a bar: the first beat is a downbeat
        }
        else
        {
            // one tempo per bar from where its beats are, smoothed over three bars; a marker only when it changed
            const size_t perBar = (size_t) project.timeSigNum;
            std::vector<double> tempi;
            for (size_t i = 0; (i + 1) * perBar < beats.size(); ++i)
                tempi.push_back (240.0 / ((double) project.timeSigDen * (beats[(i + 1) * perBar] - beats[i * perBar]) / (double) perBar));
            double last = 0.0;
            for (size_t i = 0; i < tempi.size(); ++i)
            {
                const double smooth = (tempi[i > 0 ? i - 1 : i] + tempi[i] + tempi[i + 1 < tempi.size() ? i + 1 : i]) / 3.0;
                const double rounded = std::round (smooth * 100.0) / 100.0;
                if (i == 0)
                    project.bpm = rounded;
                if (i == 0 ? beats.front() > 0.02 : std::abs (rounded - last) >= 0.3)
                {
                    marker (beats[i * perBar], rounded);
                    last = rounded;
                }
                else if (i == 0)
                    last = rounded;
            }
        }
        std::sort (project.tempoMarkers.begin(), project.tempoMarkers.end(), [] (auto& x, auto& y) { return x.time < y.time; });
        project.sendSettings();
        if (notify)
            notify (r == 1 ? TRANS ("Project tempo set") : TRANS ("Tempo map made from the clip"));
    }), true);
}

void AppState::splitAtTransients (double threshold)
{
    struct Cut { juce::Uuid id; std::vector<double> times; };
    std::vector<Cut> cuts;
    const bool partial = hasTimeSelection();   // only the selected part of the clips
    bool anyAudio = false, loading = false;
    for (auto& group : byGroup (selectedClips))   // grouped clips are cut at the same places, wherever one of them has a hit
    {
        std::vector<double> found;
        for (auto& id : group)
            if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
            {
                anyAudio = true;
                auto m = media.get (c->file);
                if (! m->ready)
                {
                    loading = true;
                    continue;
                }
                const double from = partial ? juce::jmax (0.0, selStart - c->start) : 0.0, to = partial ? juce::jmin (c->length, selEnd - c->start) : c->length;
                if (to - from < 0.1)
                    continue;
                for (auto& o : detectOnsets (m->data, m->rate, c->sourceAt (from), c->sourceAt (to)))   // the clip as it plays now: its markers count
                    if (const double pos = c->posAt (o.time) - 0.003;   // a hair before the attack, so that the click of the sound stays whole
                        o.strength >= (float) threshold && pos > from + 0.02 && pos < to - 0.02)
                        found.push_back (c->start + pos);
            }
        std::sort (found.begin(), found.end());
        std::vector<double> times;
        for (double t : found)
            if (times.empty() || t - times.back() >= 0.05)   // the first of the microphones that hear a hit
                times.push_back (t);
        if (! times.empty())
            for (auto& id : group)
                cuts.push_back ({ id, times });
    }
    if (! anyAudio || loading)
    {
        if (notify)
            notify (loading ? TRANS ("The audio is still loading") : TRANS ("Select an audio clip first"));
        return;
    }
    if (cuts.empty())
    {
        if (notify)
            notify (TRANS ("No clear beginnings of sounds found"));
        return;
    }

    project.checkpoint();
    int pieces = 0;
    std::vector<juce::Uuid> made;
    for (auto& cut : cuts)
        for (auto it = cut.times.rbegin(); it != cut.times.rend(); ++it)   // from the end: the clip we cut keeps its id
        {
            juce::Uuid right;
            if (splitOne (cut.id, *it, right))
            {
                made.push_back (right);
                ++pieces;
            }
        }
    selectedClips.insert (selectedClips.end(), made.begin(), made.end());
    project.sendClips();
    selectionChanged.sendChangeMessage();
    if (notify)
        notify (TRANS ("Split at transients: ") + juce::String (pieces) + TRANS (" cuts (Ctrl+Z undoes it)"));
}

void AppState::autoStretchSelected()
{
    struct Plan { juce::Uuid id; std::vector<StretchMarker> markers; double from, to; };
    std::vector<Plan> plans;
    const bool partial = hasTimeSelection();   // only the selected part of the clips
    bool anyAudio = false, loading = false;
    for (auto& group : byGroup (selectedClips))   // grouped clips get the same markers, from the hits of all of them
    {
        std::vector<std::pair<juce::Uuid, Clip>> views;   // the clips as they play now; a whole clip starts from the sound as it was recorded
        std::vector<Onset> hits;                          // on the first clip's own time
        double from = 0.0, to = 0.0;
        for (auto& id : group)
            if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio)
            {
                anyAudio = true;
                auto m = media.get (c->file);
                if (! m->ready)
                {
                    loading = true;
                    continue;
                }
                Clip view = *c;
                if (! partial)
                    view.stretch.clear();
                if (views.empty())
                {
                    from = partial ? juce::jmax (0.0, selStart - c->start) : 0.0;
                    to = partial ? juce::jmin (c->length, selEnd - c->start) : c->length;
                }
                if (to - from < 0.1)
                    break;
                views.push_back ({ id, view });
                for (auto o : detectOnsets (m->data, m->rate, view.sourceAt (from), view.sourceAt (to)))
                {
                    if (views.size() > 1)
                        o.time = views[0].second.sourceAt (view.posAt (o.time));
                    hits.push_back (o);
                }
            }
        if (views.empty())
            continue;
        if (views.size() > 1)
        {
            std::sort (hits.begin(), hits.end(), [] (auto& a, auto& b) { return a.time < b.time; });
            std::vector<Onset> merged;
            for (auto& o : hits)
                if (merged.empty() || o.time - merged.back().time >= 0.05)
                    merged.push_back (o);
                else
                    merged.back().strength = juce::jmax (merged.back().strength, o.strength);
            hits = std::move (merged);
        }
        const auto markers = autoStretchMarkers (project, views[0].second, hits, from, to);
        for (auto& [id, view] : views)
        {
            auto own = markers;
            for (auto& m : own)
                m.src = view.sourceAt (views[0].second.posAt (m.src));
            plans.push_back ({ id, std::move (own), from, to });
        }
    }
    if (! anyAudio || loading)
    {
        if (notify)
            notify (loading ? TRANS ("The audio is still loading") : TRANS ("Select an audio clip first"));
        return;
    }

    project.checkpoint();
    int markers = 0;
    for (auto& p : plans)
        if (auto* c = project.findClip (p.id); c != nullptr && ! p.markers.empty())
        {
            if (partial)
            {
                const StretchMarker pinFrom { c->sourceAt (p.from), p.from }, pinTo { c->sourceAt (p.to), p.to };
                std::erase_if (c->stretch, [&p] (auto& m) { return m.pos > p.from - 1.0e-9 && m.pos < p.to + 1.0e-9; });
                if (p.from > 0.02)
                    c->stretch.push_back (pinFrom);   // the edges of the selection stay where they are
                if (p.to < c->length - 0.02)
                    c->stretch.push_back (pinTo);
                c->stretch.insert (c->stretch.end(), p.markers.begin(), p.markers.end());
                std::sort (c->stretch.begin(), c->stretch.end(), [] (auto& a, auto& b) { return a.pos < b.pos; });
            }
            else
                c->stretch = p.markers;
            markers += (int) p.markers.size();
        }
    project.sendClips();
    if (notify)
        notify (markers > 0 ? TRANS ("Auto stretch: ") + juce::String (markers) + TRANS (" markers (Ctrl+Z undoes it)") : TRANS ("No clear beats found to put on the grid"));
}

void AppState::renderAsNewTake (const juce::Uuid& id, int index)
{
    auto* c = project.findClip (id);
    if (c == nullptr || c->type != Clip::Type::audio || index < -1 || index >= (int) c->takes.size())
        return;
    // index -1: the take that plays now; otherwise the take in that lane
    const Take src = index < 0 ? Take { c->file, c->offset, c->stretch, c->pitch, c->edits } : c->takes[(size_t) index];
    auto m = media.get (src.file);
    if (! m->ready)
    {
        if (notify)
            notify (TRANS ("The audio of this take has not loaded yet"));
        return;
    }

    Clip probe = *c;   // the length and the take's own source, stretch and pitch
    probe.file = src.file;
    probe.offset = src.offset;
    probe.stretch = src.stretch;
    probe.pitch = src.pitch;
    probe.edits = src.edits;
    juce::AudioBuffer<float> buffer;
    if (probe.processed())
        buffer = stretchRender (m->data, m->rate, probe);
    else
    {
        const auto from = (int) juce::jlimit (0.0, (double) m->data.getNumSamples(), src.offset * m->rate);
        const auto n = (int) juce::jlimit (0.0, (double) m->data.getNumSamples() - from, c->length * m->rate);
        buffer.setSize (m->data.getNumChannels(), juce::jmax (1, n));
        buffer.clear();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.copyFrom (ch, 0, m->data, ch, from, n);
    }

    project.mediaFolder().createDirectory();
    const auto file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (c->name) + TRANS (" rendered"), ".wav");
    {
        auto writer = makeAudioWriter (file, m->rate, buffer.getNumChannels());
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
        {
            if (notify)
                notify (TRANS ("Could not write the rendered take"));
            return;
        }
    }

    project.checkpoint();
    const Take rendered { file, 0.0, {}, 0.0 };
    if (index < 0)
    {
        c->takes.insert (c->takes.begin(), src);   // the new take plays, the old one goes to the lanes
        c->file = rendered.file;
        c->offset = 0.0;
        c->stretch.clear();
        c->pitch = 0.0;
        c->edits.clear();   // they are in the rendered file now; left here they would be applied a second time
    }
    else
        c->takes.push_back (rendered);
    project.sendClips();
    if (notify)
        notify (TRANS ("Rendered as a new take"));
}

void AppState::useTake (const juce::Uuid& id, int index)
{
    auto* clip = project.findClip (id);
    if (clip == nullptr || index < 0 || index >= (int) clip->takes.size())
        return;
    project.checkpoint();
    for (auto& member : groupClips (id))
        if (auto* c = project.findClip (member); c != nullptr && index < (int) c->takes.size())
        {
            Take active { c->file, c->offset, c->stretch, c->pitch, c->edits };
            auto& other = c->takes[(size_t) index];
            c->file = other.file;
            c->offset = other.offset;
            c->stretch = other.stretch;
            c->pitch = other.pitch;
            c->edits = other.edits;
            other = active;
        }
    project.sendClips();
}

void AppState::useTakeForRange (juce::Uuid id, int index, double from, double to)   // a copy: the cuts below move the clips
{
    auto* c = project.findClip (id);
    if (c == nullptr || index < 0 || index >= (int) c->takes.size() || to - from < 0.01)
        return;
    const auto save = selectedClips;
    selectedClips = { id };
    if (to < c->end() - 0.01)
        splitAt (to);            // the pieces: the clip, what follows the range ...
    if (from > c->start + 0.01)
        splitAt (from);          // ... and the range itself, which is the last piece made
    selectedClips = save;
    Track* owner = nullptr;
    if (project.findClip (id, &owner) == nullptr || owner == nullptr)
        return;
    for (auto& piece : owner->clips)   // the piece that covers the range
        if (piece.type == Clip::Type::audio && (int) piece.takes.size() > index && piece.start <= from + 0.011 && piece.end() >= to - 0.011)
        {
            useTake (piece.id, index);
            return;
        }
}

void AppState::swapTakes (const juce::Uuid& id, int a, int b)
{
    auto* c = project.findClip (id);
    if (c == nullptr || a == b || juce::jmin (a, b) < 0 || juce::jmax (a, b) >= (int) c->takes.size())
        return;
    project.checkpoint();
    std::swap (c->takes[(size_t) a], c->takes[(size_t) b]);
    project.sendClips();
}

void AppState::moveTake (const juce::Uuid& id, int index, const juce::Uuid& trackId, double at)
{
    auto* c = project.findClip (id);
    auto* target = project.findTrack (trackId);
    if (c == nullptr || target == nullptr || target->frozen || index < 0 || index >= (int) c->takes.size())
        return;
    project.checkpoint();
    auto moved = *c;
    const auto take = c->takes[(size_t) index];
    moved.renew();
    moved.start = juce::jmax (0.0, at);
    moved.file = take.file;
    moved.offset = take.offset;
    moved.stretch = take.stretch;
    moved.pitch = take.pitch;
    moved.edits = take.edits;
    moved.takes.clear();
    c->takes.erase (c->takes.begin() + index);
    target->clips.push_back (std::move (moved));
    project.sendClips();
}

void AppState::combineAsTakes()
{
    std::vector<Clip*> picked;
    Track* owner = nullptr;
    for (auto& id : selectedClips)
    {
        Track* o = nullptr;
        if (auto* c = project.findClip (id, &o); c != nullptr && c->type == Clip::Type::audio && c->stretch.empty())
        {
            if (owner != nullptr && o != owner)
                continue;
            owner = o;
            picked.push_back (c);
        }
    }
    if (picked.size() < 2)
    {
        if (notify)
            notify (TRANS ("Select two or more audio clips of one track (without stretch markers)"));
        return;
    }
    std::sort (picked.begin(), picked.end(), [] (auto* a, auto* b) { return a->start < b->start; });
    project.checkpoint();
    const auto baseId = picked.front()->id;
    std::vector<Take> takes;
    std::vector<juce::Uuid> remove;
    for (size_t i = 1; i < picked.size(); ++i)   // each other clip lines up with the first: the same moment of the project plays the same moment of it
    {
        takes.push_back ({ picked[i]->file, juce::jmax (0.0, picked[i]->offset + (picked.front()->start - picked[i]->start)), {}, picked[i]->pitch });
        remove.push_back (picked[i]->id);
    }
    owner->clips.erase (std::remove_if (owner->clips.begin(), owner->clips.end(), [&] (auto& c) { return std::find (remove.begin(), remove.end(), c.id) != remove.end(); }), owner->clips.end());
    if (auto* base = project.findClip (baseId))
        base->takes.insert (base->takes.end(), takes.begin(), takes.end());
    owner->takeLanes = true;
    selectedClips = { baseId };
    project.sendClips();
    project.sendAutomation();   // lays the lanes out
    selectionChanged.sendChangeMessage();
}

void AppState::nextTakeSelected()
{
    project.checkpoint();
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio && ! c->takes.empty())
        {
            c->takes.push_back ({ c->file, c->offset, c->stretch, c->pitch, c->edits });
            c->file = c->takes.front().file;
            c->offset = c->takes.front().offset;
            c->stretch = c->takes.front().stretch;
            c->pitch = c->takes.front().pitch;
            c->edits = c->takes.front().edits;
            c->takes.erase (c->takes.begin());
        }
    project.sendClips();
}

void AppState::previousTakeSelected()
{
    project.checkpoint();
    for (auto& id : selectedClips)
        if (auto* c = project.findClip (id); c != nullptr && c->type == Clip::Type::audio && ! c->takes.empty())
        {
            const Take last = c->takes.back();
            c->takes.pop_back();
            c->takes.insert (c->takes.begin(), { c->file, c->offset, c->stretch, c->pitch, c->edits });
            c->file = last.file;
            c->offset = last.offset;
            c->stretch = last.stretch;
            c->pitch = last.pitch;
            c->edits = last.edits;
        }
    project.sendClips();
}

// ---------------------------------------------------------------- sessions

void AppState::saveNow()
{
    dirty = false;
    if (project.tracks.empty())
        return;
    engine->syncPluginStates();
    project.save();
    rememberSession();
    props.saveIfNeeded();
}

juce::StringArray AppState::recentSessions()
{
    juce::StringArray list;
    list.addLines (props.getUserSettings()->getValue ("recentSessions"));
    for (int i = list.size(); --i >= 0;)
        if (! juce::File (list[i]).existsAsFile())
            list.remove (i);
    return list;
}

void AppState::rememberSession()
{
    auto* settings = props.getUserSettings();
    const auto path = project.projectFile().getFullPathName();
    settings->setValue ("lastSession", path);
    if (project.isUntitled() || project.parentSession() != juce::File())
        return;
    auto list = recentSessions();
    list.removeString (path);
    list.insert (0, path);
    list.removeRange (10, list.size());
    settings->setValue ("recentSessions", list.joinIntoString ("\n"));
}

void AppState::newSession()
{
    saveNow();
    engine->stop();
    engine->setPosition (0.0);
    selectedClips.clear();
    razor = {};
    selStart = selEnd = 0.0;
    if (closePluginWindows)
        closePluginWindows (juce::Uuid::null());
    project.reset (Project::newSessionFolder());
    trimMedia();
    project.sendStructure();
    project.sendClips();
    project.sendMix();
    project.sendSettings();
    selectionChanged.sendChangeMessage();
    props.getUserSettings()->removeValue ("lastSession");
}

juce::String AppState::saveAs (const juce::File& folder)
{
    if (engine->isRecording() || mlPool.getNumJobs() > 0)
        return TRANS ("Wait until the recording or processing is finished");
    if (project.parentSession() != juce::File())
        return TRANS ("This is a subproject: go back to the song first");
    engine->stop();
    engine->syncPluginStates();
    const auto old = project.folder;
    const bool wasUntitled = project.isUntitled();
    stretchPool.removeAllJobs (true, 20000);   // they write into the old folder
    stretchBusy.clear();
    if (! project.saveAs (folder))
    {
        scheduleStretch (0);
        return TRANS ("Cannot save there: choose a new name");
    }
    for (auto& entry : clipboard)
        if (entry.second.file.isAChildOf (old))
            entry.second.file = project.folder.getChildFile (entry.second.file.getRelativePathFrom (old));
    if (wasUntitled && project.folder != old)
        old.deleteRecursively();
    dirty = false;
    project.sendStructure();
    project.sendClips();
    trimMedia();
    rememberSession();
    props.saveIfNeeded();
    return {};
}

void AppState::discardUntitled()
{
    if (! project.isUntitled())
        return;
    const auto old = project.folder;
    stretchPool.removeAllJobs (true, 20000);
    stretchBusy.clear();
    std::erase_if (clipboard, [&] (const auto& entry) { return entry.second.file.isAChildOf (old); });
    project.reset (Project::newSessionFolder());   // empty, so newSession does not save it again
    newSession();
    old.deleteRecursively();
}

juce::String AppState::savePackage (const juce::File& dest)
{
    if (project.parentSession() != juce::File())
        return TRANS ("This is a subproject: go back to the song first");
    saveNow();
    return project.savePackage (dest);
}

bool AppState::openSession (const juce::File& file)
{
    if (file.hasFileExtension ("redwingz"))
    {
        const auto unpacked = Project::unpackPackage (file);
        if (! unpacked.existsAsFile())
        {
            if (notify)
                notify (TRANS ("Cannot open ") + file.getFileName());
            return false;
        }
        return openSession (unpacked);
    }
    saveNow();
    engine->stop();
    engine->setPosition (0.0);
    selectedClips.clear();
    razor = {};
    selStart = selEnd = 0.0;
    if (closePluginWindows)
        closePluginWindows (juce::Uuid::null());
    if (! project.load (file))
    {
        if (notify)
            notify (TRANS ("Cannot open ") + file.getFileName());
        return false;
    }
    trimMedia();   // the audio of the session that was open before goes
    project.sendStructure();
    project.sendClips();
    project.sendMix();
    project.sendSettings();
    selectionChanged.sendChangeMessage();
    rememberSession();
    dirty = false;
    reportOldSubprojects();
    return true;
}

void AppState::renderMix (const juce::File& out, const RenderSettings& settings, std::function<void (bool, float, const juce::String&)> done)
{
    engine->stop();
    renderStretchesNow();
    const bool mp3 = out.hasFileExtension ("mp3");
    if (mp3 && findFfmpeg() == juce::File())
    {
        if (done)
            done (false, 0.0f, encodeMp3 ({}, {}));   // the ffmpeg install hint
        return;
    }

    const double start = juce::jmax (0.0, settings.start), end = settings.end > start ? settings.end : project.length();
    const Engine::RenderFormat format { settings.sampleRate, mp3 ? 24 : settings.bits };   // an mp3 is made from a 24 bit file
    float peak = 0.0f;
    juce::String error;

    auto renderOne = [&] (const juce::File& target)
    {
        const auto wav = mp3 ? juce::File::createTempFile ("wav") : target;
        RenderJob job (*engine, wav, start, end, format);
        job.runThread();
        peak = juce::jmax (peak, job.result.peak);
        if (! job.result.ok)
            error = job.result.error.isNotEmpty() ? job.result.error : TRANS ("Render cancelled");
        else if (mp3)
        {
            error = encodeMp3 (wav, target);
            wav.deleteFile();
        }
        return job.result.ok && error.isEmpty();
    };

    bool ok = true;
    if (! settings.stems)
        ok = renderOne (out);
    else
    {
        // every track alone (with the buses and sends it feeds), each into "<name> - <track>"
        std::vector<std::pair<juce::Uuid, bool>> solos;
        for (auto& t : project.tracks)
            solos.push_back ({ t->id, t->solo });
        std::vector<juce::Uuid> todo;
        for (auto& t : project.tracks)
            if (! t->clips.empty() && ! project.isFolder (t->id))
                todo.push_back (t->id);
        for (auto& id : todo)
        {
            for (auto& t : project.tracks)
                t->solo = t->id == id;
            project.sendMix();
            const auto file = out.getSiblingFile (out.getFileNameWithoutExtension() + " - " + juce::File::createLegalFileName (project.findTrack (id)->name) + out.getFileExtension());
            if (! renderOne (file))
            {
                ok = false;
                break;
            }
        }
        for (auto& [id, solo] : solos)
            if (auto* t = project.findTrack (id))
                t->solo = solo;
        project.sendMix();
        if (todo.empty())
        {
            ok = false;
            error = TRANS ("No tracks with clips to render");
        }
    }
    if (done)
        done (ok, peak, error);
}

juce::String AppState::scanPlugins()
{
    ScanJob job (*this, props.getUserSettings()->getFile().getSiblingFile ("PluginScanCrash.txt"));
    job.runThread();
    engine->retryPlugins();
    auto text = TRANS ("Found ") + juce::String (job.found) + TRANS (" new plugin(s), ") + juce::String (knownPlugins.getNumTypes()) + TRANS (" in total");
    if (! job.failed.isEmpty())
        text << TRANS (". Could not load: ") << job.failed.joinIntoString (", ");
    return text;
}

void AppState::savePluginFolders()
{
    props.getUserSettings()->setValue ("pluginFolders", pluginFolders.joinIntoString ("\n"));
    props.saveIfNeeded();
}

void AppState::saveSessionsRoot()
{
    props.getUserSettings()->setValue ("sessionsRoot", Project::sessionsRoot().getFullPathName());
    props.saveIfNeeded();
}
}
