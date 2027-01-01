#include "AppState.h"

namespace daw
{
namespace
{
constexpr double longestTail = 10.0;   // what rings on after the last clip, seconds

// What the last render of a subproject held, in render.json beside the render.wav
struct RenderInfo
{
    juce::String hash;             // of the session as it was rendered
    double start = 0.0, end = 0.0;   // where the sound is in the file, seconds (the file begins at 0, so the bars match the song's)

    static juce::File fileIn (const juce::File& folder) { return folder.getChildFile ("render.json"); }

    static RenderInfo read (const juce::File& folder)
    {
        const auto v = juce::JSON::parse (fileIn (folder));
        return { v["hash"].toString(), (double) v["start"], (double) v["end"] };
    }

    bool write (const juce::File& folder) const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("hash", hash);
        o->setProperty ("start", start);
        o->setProperty ("end", end);
        return fileIn (folder).replaceWithText (juce::JSON::toString (juce::var (o)));
    }
};

// Changes with everything in the session that can be heard, not with the grid, the metronome and the like
juce::String soundHash (const juce::File& session)
{
    auto v = juce::JSON::parse (session);
    if (auto* o = v.getDynamicObject())
        for (auto* key : { "markers", "loopOn", "punchOn", "loopStart", "loopEnd", "snap", "grid", "polyNum", "polyDen", "metronome", "ripple", "showMasterTrack", "clipSpectrum", "countIn",
                           "clickSound", "clickDb", "clickAccent", "clickOut", "clickGroups", "clickPoly", "clickPolyGroups", "monitor", "routingLayout", "branches", "currentBranch" })
            o->removeProperty (key);
    return juce::String::toHexString (juce::JSON::toString (v, true).hashCode64());
}

// The end of the last sound in the file, seconds
double lastSound (juce::AudioFormatManager& formats, const juce::File& file)
{
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return 0.0;
    constexpr int step = 4096;
    for (auto end = reader->lengthInSamples; end > 0; end -= step)
    {
        const auto from = juce::jmax ((juce::int64) 0, end - step);
        juce::Range<float> levels[2];
        reader->readMaxLevels (from, end - from, levels, 2);
        for (auto& l : levels)
            if (juce::jmax (-l.getStart(), l.getEnd()) > 3.0e-5f)   // -90 dB
                return (double) end / reader->sampleRate;
    }
    return 0.0;
}

double firstClip (const Project& p)
{
    double start = p.length();
    for (auto& t : p.tracks)
        for (auto& c : t->clips)
            start = juce::jmin (start, c.start);
    return start;
}

// Waits for the plugins and the audio files, then renders
class SubprojectJob : public juce::ThreadWithProgressWindow
{
public:
    SubprojectJob (Engine& e, const Project& p, MediaPool& media, const juce::File& f, double end, double sampleRate)
        : ThreadWithProgressWindow (TRANS ("Rendering ") + p.name + "...", true, true), engine (e), file (f), endSec (end)
    {
        format.bits = 32;   // not rounded
        format.sampleRate = sampleRate;
        for (auto& t : p.tracks)
        {
            if (t->frozen)
                audio.push_back (media.get (t->frozenFile));
            for (auto& c : t->clips)
                if (c.type == Clip::Type::audio)
                    audio.push_back (media.get (c.processed() ? p.stretchFile (c) : c.file));
        }
    }

    void run() override
    {
        setProgress (-1.0);
        const auto loading = [this]
        {
            return std::any_of (audio.begin(), audio.end(), [] (auto& m) { return ! m->ready && ! m->failed; })
                   || juce::MessageManager::getInstance()->callFunctionOnMessageThread ([] (void* e) -> void* { return static_cast<Engine*> (e)->pluginsLoading() ? e : nullptr; }, &engine) != nullptr;
        };
        while (loading())
        {
            if (threadShouldExit())
                return;
            wait (20);
        }
        engine.renderToFile (file, 0.0, 0.05, 0.0, {}, format);   // the faders of a fresh engine glide to their places first
        result = engine.renderToFile (file, 0.0, endSec, longestTail, [this] (float p)
        {
            setProgress (p);
            return ! threadShouldExit();
        }, format);
        finished = true;
    }

    Engine& engine;
    juce::File file;
    double endSec;
    Engine::RenderFormat format;
    std::vector<std::shared_ptr<Media>> audio;
    Engine::RenderResult result;
    bool finished = false;
};
}

AppState::SubprojectPlan AppState::planSubproject (const std::vector<juce::Uuid>& ids) const
{
    SubprojectPlan plan;
    const auto fail = [&] (const juce::String& text) { plan.error = text; return plan; };
    if (project.parentSession() != juce::File())
        return fail (TRANS ("A subproject cannot hold another one: go back to the song first"));
    if (project.isUntitled())
        return fail (TRANS ("Save the song first: its subprojects are kept in its folder"));
    if (engine->isRecording() || mlPool.getNumJobs() > 0)
        return fail (TRANS ("Wait until the recording or processing is finished"));

    for (auto& t : project.tracks)
        if (std::any_of (ids.begin(), ids.end(), [&] (auto& id) { return t->id == id || project.isInside (*t, id); }))
            plan.tracks.push_back (t->id);
    const auto moved = [&] (const juce::Uuid& id) { return std::find (plan.tracks.begin(), plan.tracks.end(), id) != plan.tracks.end(); };
    const auto nameOf = [&] (const juce::Uuid& id) { auto* t = project.findTrack (id); return t != nullptr ? t->name : juce::String ("?"); };

    bool clips = false;
    for (auto& id : plan.tracks)
    {
        const auto& t = *project.findTrack (id);
        clips = clips || ! t.clips.empty();
        for (auto& c : t.clips)
            if (project.subprojectOf (c) != juce::File())
                return fail (TRANS ("A subproject cannot hold another one: ") + t.name);
        if (! t.frozen && std::any_of (t.plugins.begin(), t.plugins.end(), [] (auto& s) { return s.desc.pluginFormatName == HardwareInsert::description().pluginFormatName; }))
            return fail (TRANS ("Freeze the track with the hardware insert first: ") + t.name);
    }
    if (! clips)
        return fail (TRANS ("Nothing to move: the tracks have no clips"));

    // everything that joins a moved track with one that stays. The output of the first track becomes the output of the new one
    const juce::String arrow = juce::String::fromUTF8 (" \xe2\x86\x92 ");
    const auto outName = [&] (const Output& o)
    {
        return o.kind == Output::Kind::track ? nameOf (o.track) : o.kind == Output::Kind::hardware ? TRANS ("Output ") + juce::String (o.channel + 1) : TRANS ("Master");
    };
    const auto sendName = [&] (const Send& s)
    {
        return s.to == Send::To::track ? nameOf (s.dest) : s.to == Send::To::hardware ? TRANS ("Output ") + juce::String (s.toChannel + 1) : TRANS ("Master");
    };
    const auto& first = project.findTrack (plan.tracks.front())->out;
    for (auto& t : project.tracks)
    {
        const bool mine = moved (t->id);
        const bool outMoved = t->out.kind == Output::Kind::track && moved (t->out.track);
        if (mine ? ! outMoved && (t->out.kind != first.kind || (first.kind == Output::Kind::track && t->out.track != first.track)
                                  || (first.kind == Output::Kind::hardware && t->out.channel != first.channel)) && t->out.kind != Output::Kind::none
                 : outMoved)
            plan.cut.add (t->name + arrow + outName (t->out));
        for (auto& s : t->sends)
            if (mine ? s.to == Send::To::hardware || (s.to == Send::To::track && ! moved (s.dest)) : s.to == Send::To::track && moved (s.dest))
                plan.cut.add (t->name + arrow + sendName (s));
        if (! t->fedBy.isNull() && mine != moved (t->fedBy))
            plan.cut.add (nameOf (t->fedBy) + arrow + t->name);
        for (auto& m : t->modulators)
            if (m.source.isNotEmpty() && mine != moved (juce::Uuid (m.source)))
                plan.cut.add (nameOf (juce::Uuid (m.source)) + arrow + t->name + " (LFO)");
    }
    for (auto& s : project.masterSends)
        if (s.to == Send::To::track && moved (s.dest))
            plan.cut.add (TRANS ("Master") + arrow + nameOf (s.dest));
    return plan;
}

juce::String AppState::renderSubproject (Engine& e, Project& sub)
{
    const auto file = sub.folder.getChildFile ("render.wav"), fresh = sub.folder.getChildFile ("render-new.wav");
    const double length = sub.length();
    SubprojectJob job (e, sub, media, fresh, length, engine->getSampleRate());
    job.runThread();
    const auto failed = [&] (const juce::String& text)
    {
        media.forget (fresh);
        fresh.deleteFile();
        return text;
    };
    if (! job.finished || ! job.result.ok)
        return failed (job.result.error.isNotEmpty() ? job.result.error : TRANS ("The subproject was not rendered"));
    juce::StringArray lost;   // a plugin that plays in the song but not in the copy
    sub.eachChain ([&] (auto& chain)
    {
        for (auto& s : chain)
            if (e.pluginFailed (s.id) && ! engine->pluginFailed (s.id))
                lost.addIfNotAlreadyThere (s.desc.name);
    });
    if (! lost.isEmpty())
        return failed (TRANS ("Could not load the plugin: ") + lost.joinIntoString (", "));
    RenderInfo info;
    info.start = firstClip (sub);
    info.end = juce::jmax (length, lastSound (media.formatManager(), fresh));
    if (! fresh.moveFileTo (file))
        return failed (TRANS ("Cannot write ") + file.getFullPathName());
    media.forget (file);
    e.syncPluginStates();
    if (! sub.save())
        return TRANS ("Cannot write ") + sub.projectFile().getFullPathName();
    info.hash = soundHash (sub.projectFile());
    return info.write (sub.folder) ? juce::String() : TRANS ("Cannot write ") + RenderInfo::fileIn (sub.folder).getFullPathName();
}

juce::String AppState::makeSubproject (const std::vector<juce::Uuid>& ids, const juce::String& name)
{
    const auto plan = planSubproject (ids);
    if (plan.error.isNotEmpty())
        return plan.error;
    const auto legal = juce::File::createLegalFileName (name.trim());
    if (legal.isEmpty())
        return TRANS ("Give the subproject a name");
    const auto moved = [&] (const juce::Uuid& id) { return std::find (plan.tracks.begin(), plan.tracks.end(), id) != plan.tracks.end(); };
    engine->stop();
    renderStretchesNow();
    saveNow();

    const auto folder = project.subprojectsFolder().getNonexistentChildFile (legal, {});
    if (! folder.createDirectory().wasOk())
        return TRANS ("Cannot write ") + folder.getFullPathName();
    RenderInfo info;
    {
        Project sub;   // the song without the other tracks and the master's own sound
        sub.folder = project.folder;
        if (! sub.fromVar (project.toVar()))
            return TRANS ("Cannot write ") + folder.getFullPathName();
        sub.folder = folder;
        sub.name = folder.getFileName();
        sub.branches.clear();
        sub.currentBranch = juce::Uuid::null();
        sub.masterDb = 0.0f;
        sub.masterEq.clear();
        sub.masterTrack.plugins.clear();
        sub.masterOut = 0;
        sub.masterSends.clear();
        sub.routingLayout.clear();
        std::erase_if (sub.tracks, [&] (auto& t) { return ! moved (t->id); });
        for (auto& t : sub.tracks)
        {
            if (! moved (t->parent))
                t->parent = juce::Uuid::null();
            if (t->out.kind == Output::Kind::hardware || (t->out.kind == Output::Kind::track && ! moved (t->out.track)))
                t->out = {};
            std::erase_if (t->sends, [&] (auto& s) { return s.to == Send::To::hardware || (s.to == Send::To::track && ! moved (s.dest)); });
            if (! moved (t->fedBy))
            {
                t->fedBy = juce::Uuid::null();
                t->fedBus = 0;
            }
            std::erase_if (t->modulators, [&] (auto& m) { return m.source.isNotEmpty() && ! moved (juce::Uuid (m.source)); });
            t->solo = false;
            for (auto& c : t->clips)
                if (c.processed())
                {
                    const auto copy = sub.stretchFile (c);
                    copy.getParentDirectory().createDirectory();
                    project.stretchFile (c).copyFileTo (copy);
                }
        }
        Engine offline (sub, formats, media, &knownPlugins);
        sub.sendStructure();
        sub.sendClips();
        sub.sendMix();
        sub.sendSettings();
        sub.sendAutomation();
        if (const auto error = renderSubproject (offline, sub); error.isNotEmpty())
        {
            folder.deleteRecursively();   // made above
            return error;
        }
        info = RenderInfo::read (folder);
    }

    engine->syncPluginStates();
    project.checkpoint (true, false, false, true);
    const auto at = std::find_if (project.tracks.begin(), project.tracks.end(), [&] (auto& t) { return t->id == plan.tracks.front(); });
    auto t = std::make_unique<Track>();
    const auto newId = t->id;
    t->name = folder.getFileName();
    t->colour = (*at)->colour;
    t->parent = (*at)->parent;
    t->out = (*at)->out;
    if (t->out.kind == Output::Kind::none || (t->out.kind == Output::Kind::track && moved (t->out.track)))
        t->out = {};
    Clip c;
    c.type = Clip::Type::audio;
    c.file = folder.getChildFile ("render.wav");
    c.name = t->name;
    c.start = c.offset = info.start;
    c.length = info.end - info.start;
    c.fadeIn = c.fadeOut = 0.0;   // as it sounded
    t->clips.push_back (std::move (c));
    project.tracks.insert (at, std::move (t));
    for (auto& id : plan.tracks)
        if (auto* old = project.findTrack (id); old != nullptr && ! moved (old->parent))
            project.removeTrack (id, true, false);
    for (auto& other : project.tracks)
    {
        if (moved (other->fedBy))
        {
            other->fedBy = juce::Uuid::null();
            other->fedBus = 0;
        }
        std::erase_if (other->modulators, [&] (auto& m) { return m.source.isNotEmpty() && moved (juce::Uuid (m.source)); });
    }
    selectedClips.clear();
    razor = {};
    project.sendStructure();
    project.sendClips();
    project.sendMix();
    project.sendAutomation();
    selectTrack (newId);
    if (notify)
        notify (TRANS ("Moved to a subproject: double-click its clip to open it"));
    return {};
}

juce::String AppState::openSubproject (const juce::Uuid& clipId)
{
    const auto* c = project.findClip (clipId);
    if (c == nullptr || project.subprojectOf (*c) == juce::File())
        return TRANS ("This clip is not a subproject");
    const auto session = project.subprojectOf (*c);
    if (! session.existsAsFile())
        return TRANS ("The subproject is gone: ") + session.getFullPathName();
    if (engine->isRecording() || mlPool.getNumJobs() > 0)
        return TRANS ("Wait until the recording or processing is finished");
    engine->stop();
    const auto song = project.projectFile();
    const double position = engine->getPositionSeconds(), inside = juce::jmax (0.0, position - c->start + c->offset);
    if (! openSession (session))
        return TRANS ("Cannot open ") + session.getFullPathName();
    songPosition = { song, position };
    engine->setPosition (inside);
    return {};
}

juce::String AppState::closeSubproject()
{
    const auto song = project.parentSession();
    if (song == juce::File())
        return TRANS ("This is not a subproject");
    if (engine->isRecording() || mlPool.getNumJobs() > 0)
        return TRANS ("Wait until the recording or processing is finished");
    engine->stop();
    renderStretchesNow();
    saveNow();
    const auto session = project.projectFile(), folder = project.folder;
    const auto before = RenderInfo::read (folder);
    juce::String error;
    bool rendered = false;
    if (project.length() <= 0.0)
        error = TRANS ("The subproject is empty: the song keeps its last sound");
    else if (! folder.getChildFile ("render.wav").existsAsFile() || soundHash (session) != before.hash)
    {
        error = renderSubproject (*engine, project);
        rendered = error.isEmpty();
        if (! rendered)
            error = TRANS ("The song keeps the subproject's last sound: ") + error;
    }
    if (rendered)   // it is saved as it was rendered; an empty project is not saved again by openSession
        project.reset (Project::newSessionFolder());
    if (! openSession (song))
    {
        openSession (session);
        return TRANS ("Cannot open ") + song.getFullPathName();
    }
    if (songPosition.first == song)
        engine->setPosition (songPosition.second);
    if (! rendered)
        return error;

    // a clip that showed the whole sound shows the whole new one; an edge that was trimmed stays
    const auto now = RenderInfo::read (folder);
    const auto render = folder.getChildFile ("render.wav");
    bool thawed = false;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
        {
            if (c.type != Clip::Type::audio || c.file != render)
                continue;
            thawed = thawed || t->frozen;
            t->frozen = false;   // its file has the old sound
            if (c.processed() || c.audioLoops())
                continue;
            double from = std::abs (c.offset - before.start) < 0.001 ? now.start : c.offset;
            const double to = std::abs (c.offset + c.length - before.end) < 0.001 ? now.end : c.offset + c.length;
            from = juce::jmax (from, c.offset - c.start);   // not before the start of the song
            if (to - from < 0.01)
                continue;
            c.start += from - c.offset;
            c.offset = from;
            c.length = to - from;
        }
    project.sendStructure();
    project.sendClips();
    if (notify)
        notify (thawed ? TRANS ("The subproject is up to date in the song; its frozen track was unfrozen") : TRANS ("The subproject is up to date in the song"));
    return {};
}

void AppState::reportOldSubprojects() const
{
    std::set<juce::File> sessions;
    for (auto& t : project.tracks)
        for (auto& c : t->clips)
            if (const auto session = project.subprojectOf (c); session.existsAsFile())
                sessions.insert (session);
    juce::StringArray old;
    for (auto& s : sessions)
        if (soundHash (s) != RenderInfo::read (s.getParentDirectory()).hash)
            old.add (s.getParentDirectory().getFileName());
    if (notify && ! old.isEmpty())
        notify (TRANS ("Changed but not rendered yet, open it and go back: ") + old.joinIntoString (", "));
}
}
