#include "Api.h"
#include "ApiServer.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <bcrypt.h>
 #pragma comment (lib, "bcrypt.lib")
#else
 #include <fcntl.h>
 #include <unistd.h>
#endif

namespace daw
{
using apijson::Obj;

// Keeps the loudest meter reading since the last "meters.get" with reset
class Api::Timer : public juce::Timer
{
public:
    explicit Timer (Api& a) : api (a) { startTimerHz (20); }
    void timerCallback() override
    {
        for (auto& [id, p] : api.app.peaks)
            api.peakHold[id] = juce::jmax (api.peakHold[id], p.first, p.second);
        api.masterHold = juce::jmax (api.masterHold, api.app.masterPeaks.first, api.app.masterPeaks.second);
    }

private:
    Api& api;
};

namespace
{
juce::String makeToken()
{
    unsigned char bytes[24] {};
    bool ok = false;
#if JUCE_WINDOWS
    ok = BCryptGenRandom (nullptr, bytes, (ULONG) sizeof (bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
#else
    if (juce::FileInputStream random { juce::File ("/dev/urandom") }; random.openedOk())
        ok = random.read (bytes, (int) sizeof (bytes)) == (int) sizeof (bytes);
#endif
    if (! ok)
        juce::Random::getSystemRandom().fillBitsRandomly (bytes, sizeof (bytes));
    return juce::String::toHexString (bytes, (int) sizeof (bytes), 0);
}
}

Api::Api (AppState& a, Hooks h) : app (a), hooks (std::move (h))
{
    previousNotify = app.notify;
    app.notify = [this] (const juce::String& m)
    {
        log.push_back ({ ++logSeq, m });
        while (log.size() > 200)
            log.pop_front();
        if (previousNotify)
            previousNotify (m);
    };
    meterTimer = std::make_unique<Timer> (*this);
    registerAll();
}

Api::~Api()
{
    *alive = false;
    stopServer();
    meterTimer.reset();
    app.notify = previousNotify;
}

juce::File Api::infoFile() const
{
    return app.props.getUserSettings()->getFile().getParentDirectory().getChildFile ("api.json");
}

bool Api::startServer (int port, juce::String& error)
{
    if (server != nullptr)
        return true;
    secret = makeToken();
    auto s = std::make_unique<ApiServer> ([this] (const juce::String& body) { return handleJson (body); }, std::weak_ptr<bool> (alive));
    if (! s->start (port, secret, error))
        return false;
    server = std::move (s);
    Obj info;
#if JUCE_WINDOWS
    const int pid = (int) ::GetCurrentProcessId();
#else
    const int pid = (int) ::getpid();
#endif
    info.set ("port", server->port()).set ("token", secret).set ("pid", pid)
        .set ("version", juce::String (JUCE_APPLICATION_VERSION_STRING));
#if JUCE_WINDOWS
    infoFile().replaceWithText (juce::JSON::toString (info, false));
#else
    // the token is for this user only: the file is born 0600, never readable by others for a moment
    const auto text = juce::JSON::toString (info, false).toStdString();
    const auto path = infoFile().getFullPathName();
    infoFile().getParentDirectory().createDirectory();
    ::unlink (path.toRawUTF8());
    const int fd = ::open (path.toRawUTF8(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    const bool written = fd >= 0 && ::write (fd, text.data(), text.size()) == (ssize_t) text.size();
    if (fd >= 0)
        ::close (fd);
    if (! written)
    {
        server.reset();
        error = "Could not write " + path;
        return false;
    }
#endif
    return true;
}

void Api::stopServer()
{
    if (server == nullptr)
        return;
    server.reset();
    infoFile().deleteFile();
}

int Api::serverPort() const { return server != nullptr ? server->port() : 0; }

void Api::add (const juce::String& name, const juce::String& doc, Handler h)
{
    methods[name] = { doc, std::move (h) };
}

juce::var Api::call (const juce::String& method, const juce::var& params)
{
    auto it = methods.find (method);
    if (it == methods.end())
        throw ApiError ("Unknown method \"" + method + "\". api.methods lists them.");
    return it->second.second (params);
}

juce::String Api::handleJson (const juce::String& body)
{
    auto fail = [] (const juce::String& message)
    {
        Obj o;
        o.set ("ok", false).set ("error", message);
        return juce::JSON::toString (juce::var (o), true);
    };
    const auto request = juce::JSON::parse (body);
    if (! request.isObject())
        return fail ("The body must be a JSON object: {\"method\": \"...\", \"params\": {...}}");
    const int before = logSeq;
    try
    {
        auto result = call (request["method"].toString(), request["params"]);
        Obj o;
        o.set ("ok", true).set ("result", result);
        juce::Array<juce::var> messages;
        for (auto& line : log)
            if (line.seq > before)
                messages.add (line.text);
        if (! messages.isEmpty())
            o.set ("messages", messages);
        return juce::JSON::toString (juce::var (o), true);
    }
    catch (const ApiError& e)
    {
        return fail (juce::String::fromUTF8 (e.what()));
    }
    catch (const std::exception& e)
    {
        return fail (juce::String ("Failed: ") + juce::String::fromUTF8 (e.what()));
    }
}

// ---------------------------------------------------------------- reading the parameters

bool Api::has (const juce::var& p, const char* key)
{
    return p.isObject() && p.hasProperty (key) && ! p[key].isVoid();
}

juce::String Api::str (const juce::var& p, const char* key, const juce::String& fallback)
{
    return has (p, key) ? p[key].toString() : fallback;
}

double Api::num (const juce::var& p, const char* key, double fallback)
{
    if (! has (p, key))
        return fallback;
    const auto& v = p[key];
    if (! (v.isInt() || v.isInt64() || v.isDouble() || v.isString()))
        throw ApiError (juce::String ("\"") + key + "\" must be a number");
    const double d = (double) v;
    if (! std::isfinite (d))
        throw ApiError (juce::String ("\"") + key + "\" must be a finite number");
    return d;
}

int Api::integer (const juce::var& p, const char* key, int fallback) { return (int) std::lround (num (p, key, (double) fallback)); }

bool Api::flag (const juce::var& p, const char* key, bool fallback)
{
    if (! has (p, key))
        return fallback;
    const auto& v = p[key];
    if (v.isString())
        return v.toString().equalsIgnoreCase ("true") || v.toString() == "1";
    return (bool) v;
}

double Api::needNum (const juce::var& p, const char* key)
{
    if (! has (p, key))
        throw ApiError (juce::String ("Missing \"") + key + "\"");
    return num (p, key, 0.0);
}

juce::String Api::needStr (const juce::var& p, const char* key)
{
    if (! has (p, key) || p[key].toString().isEmpty())
        throw ApiError (juce::String ("Missing \"") + key + "\"");
    return p[key].toString();
}

Track& Api::trackFrom (const juce::var& v) const
{
    auto& project = app.project;
    if (v.isInt() || v.isInt64() || v.isDouble())
    {
        const int i = (int) v;
        if (i < 0 || i >= (int) project.tracks.size())
            throw ApiError ("No track with index " + juce::String (i) + " (there are " + juce::String ((int) project.tracks.size()) + ")");
        return *project.tracks[(size_t) i];
    }
    const auto s = v.toString().trim();
    if (s.isEmpty())
        throw ApiError ("Missing the track");
    if (s.equalsIgnoreCase ("master"))
        return *project.findTrack (Project::masterTrackId());
    if (s.length() == 32)
        if (const juce::Uuid id (s); ! id.isNull())
            if (auto* t = project.findTrack (id))
                return *t;
    Track* found = nullptr;
    for (auto& t : project.tracks)
        if (t->name.equalsIgnoreCase (s))
        {
            if (found != nullptr)
                throw ApiError ("More than one track is named \"" + s + "\"; use its id");
            found = t.get();
        }
    if (found == nullptr)
    {
        juce::StringArray names;
        for (auto& t : project.tracks)
            names.add (t->name);
        throw ApiError ("No track named \"" + s + "\". Tracks: " + names.joinIntoString (", "));
    }
    return *found;
}

Track& Api::track (const juce::var& p, const char* key) const
{
    if (! has (p, key))
        throw ApiError (juce::String ("Missing \"") + key + "\" (a track id, name, \"master\" or index)");
    return trackFrom (p[key]);
}

Track& Api::realTrack (const juce::var& p, const char* key) const
{
    auto& t = track (p, key);
    if (&t == &app.project.masterTrack)
        throw ApiError ("This does not work on the master");
    return t;
}

Clip& Api::clipFrom (const juce::var& v) const
{
    const auto s = v.toString().trim().toLowerCase();
    if (s.length() < 6)
        throw ApiError ("A clip is named by its id (at least 6 characters)");
    Clip* found = nullptr;
    for (auto& t : app.project.tracks)
        for (auto& c : t->clips)
            if (c.id.toString().startsWith (s))
            {
                if (found != nullptr)
                    throw ApiError ("More than one clip starts with " + s + "; use more characters");
                found = &c;
            }
    if (found == nullptr)
        throw ApiError ("No clip with id " + s);
    return *found;
}

Clip& Api::clip (const juce::var& p, const char* key) const
{
    if (! has (p, key))
        throw ApiError (juce::String ("Missing \"") + key + "\" (a clip id)");
    return clipFrom (p[key]);
}

std::vector<juce::Uuid> Api::useClips (const juce::var& p)
{
    std::vector<juce::Uuid> ids;
    if (has (p, "clips"))
    {
        if (auto* a = p["clips"].getArray())
            for (auto& v : *a)
                ids.push_back (clipFrom (v).id);
        else
            ids.push_back (clipFrom (p["clips"]).id);
    }
    else if (has (p, "clip"))
        ids.push_back (clip (p).id);
    else
        for (auto& id : app.selectedClips)
            if (app.project.findClip (id) != nullptr)
                ids.push_back (id);
    app.selectedClips = ids;
    app.selectionChanged.sendChangeMessage();
    return ids;
}

PluginSlot& Api::slot (const juce::var& p, juce::Uuid* owner, const char* key) const
{
    if (has (p, key))
    {
        const juce::Uuid id (p[key].toString().trim());
        PluginSlot* found = nullptr;
        const auto look = [&] (const juce::Uuid& chainOwner)
        {
            for (auto& s : *app.project.findChain (chainOwner))
                if (found == nullptr && s.id == id)
                {
                    found = &s;
                    if (owner != nullptr)
                        *owner = chainOwner;
                }
        };
        if (! id.isNull())
        {
            look (Project::masterTrackId());
            for (auto& t : app.project.tracks)
            {
                look (t->id);
                for (auto& c : t->clips)
                    if (c.type == Clip::Type::audio)
                        look (c.id);
            }
        }
        if (found != nullptr)
            return *found;
        throw ApiError ("No plugin slot with id " + p[key].toString());
    }
    if ((has (p, "track") || has (p, "clip")) && has (p, "plugin"))   // by the track or clip and the plugin's place or name in its chain
    {
        const auto id = chainOwner (p);
        auto& chain = *app.project.findChain (id);
        const auto& which = p["plugin"];
        if (owner != nullptr)
            *owner = id;
        if (which.isInt() || which.isInt64() || which.isDouble())
        {
            const int i = (int) which;
            if (i >= 0 && i < (int) chain.size())
                return chain[(size_t) i];
            throw ApiError ("The chain has no plugin number " + juce::String (i));
        }
        for (auto& s : chain)
            if (s.desc.name.equalsIgnoreCase (which.toString()))
                return s;
        throw ApiError ("The chain has no plugin named \"" + which.toString() + "\"");
    }
    throw ApiError (juce::String ("Missing \"") + key + "\" (a plugin slot id), or \"track\" or \"clip\" and \"plugin\" (its name or index)");
}

juce::Uuid Api::chainOwner (const juce::var& p) const
{
    if (! has (p, "clip"))
        return track (p).id;
    auto& c = clip (p);
    if (c.type != Clip::Type::audio)
        throw ApiError ("Only audio clips have plugins of their own");
    return c.id;
}

juce::AudioPluginInstance* Api::instance (const PluginSlot& s) const
{
    if (auto* i = app.engine->getPluginInstance (s.id))
        return i;
    if (app.engine->pluginFailed (s.id))
        throw ApiError ("The plugin " + s.desc.name + " could not be loaded");
    throw ApiError ("The plugin " + s.desc.name + " is still loading; try again in a moment");
}

juce::File Api::file (const juce::var& p, const char* key) const
{
    const auto path = needStr (p, key);
    if (! juce::File::isAbsolutePath (path))
        throw ApiError (juce::String ("\"") + key + "\" must be a full path");
    return juce::File (path);
}

void Api::waitForMedia()
{
    std::set<juce::String> done;
    std::vector<std::shared_ptr<Media>> wanted;
    auto want = [&] (const juce::File& f)
    {
        if (f != juce::File() && done.insert (f.getFullPathName()).second)
            wanted.push_back (app.media.get (f));
    };
    for (auto& t : app.project.tracks)
    {
        want (t->frozenFile);
        for (auto& c : t->clips)
        {
            if (c.type != Clip::Type::audio)
                continue;
            want (c.file);
            for (auto& tk : c.takes)
                want (tk.file);
        }
    }
    const auto deadline = juce::Time::getMillisecondCounter() + 60000;
    for (auto& m : wanted)
        while (! m->ready && ! m->failed && juce::Time::getMillisecondCounter() < deadline)
            juce::Thread::sleep (10);
}

juce::var Api::ok (juce::var)
{
    Obj o;
    o.set ("done", true);
    return o;
}

// ---------------------------------------------------------------- the JSON of the project

namespace apijson
{
juce::String colourText (juce::Colour c) { return "#" + c.toDisplayString (false).toLowerCase(); }

juce::var clipJson (const Clip& c, const Track& t, bool notes)
{
    Obj o;
    o.set ("id", c.id.toString()).set ("track", t.id.toString()).set ("type", c.type == Clip::Type::audio ? "audio" : "midi")
        .set ("name", c.name).set ("start", c.start).set ("length", c.length).set ("end", c.end())
        .set ("gain", (double) c.gain).set ("gainDb", (double) juce::Decibels::gainToDecibels (c.gain, -120.0f))
        .set ("fadeIn", c.fadeIn).set ("fadeOut", c.fadeOut).set ("fadeInShape", c.fadeInShape).set ("fadeOutShape", c.fadeOutShape)
        .set ("fadeInLowPass", c.fadeInLowPass).set ("fadeOutLowPass", c.fadeOutLowPass);
    if (c.showChords || ! c.chords.empty())
    {
        juce::Array<juce::var> chords;   // stored ones, in seconds of the file (MIDI: of the clip plus its offset)
        for (auto& m : c.chords)
            if (m.file == (c.type == Clip::Type::midi ? juce::File() : c.file))
                chords.add (juce::var (Obj().set ("src", m.src).set ("srcEnd", m.srcEnd).set ("name", m.name)));
        o.set ("chords", chords).set ("showChords", c.showChords);
    }
    if (c.type == Clip::Type::audio)
    {
        o.set ("file", c.file.getFullPathName()).set ("offset", c.offset).set ("pitch", c.pitch)
            .set ("takes", (int) c.takes.size()).set ("stretchMarkers", (int) c.stretch.size());
        juce::Array<juce::var> plugins;
        for (auto& s : c.plugins)
            plugins.add (juce::var (Obj().set ("id", s.id.toString()).set ("name", s.desc.name)));
        o.set ("plugins", plugins);
    }
    else
    {
        o.set ("noteCount", (int) c.notes.size()).set ("ccCount", (int) c.cc.size());
        if (notes)
        {
            juce::Array<juce::var> list;
            for (auto& n : c.notes)
                list.add (juce::var (Obj().set ("start", n.start).set ("length", n.length).set ("note", n.note).set ("velocity", n.velocity)));
            o.set ("notes", list);
        }
    }
    return o;
}

juce::var slotJson (const PluginSlot& s, Engine* engine)
{
    Obj o;
    o.set ("id", s.id.toString()).set ("name", s.desc.name).set ("manufacturer", s.desc.manufacturerName)
        .set ("format", s.desc.pluginFormatName).set ("isInstrument", s.desc.isInstrument).set ("bypassed", s.bypassed)
        .set ("uid", s.desc.createIdentifierString());
    if (engine != nullptr)
    {
        auto* instance = engine->getPluginInstance (s.id);
        o.set ("loaded", instance != nullptr).set ("failed", engine->pluginFailed (s.id));
        if (instance != nullptr)
            o.set ("parameters", instance->getParameters().size());
    }
    return o;
}

juce::var sendJson (const Send& s)
{
    return Obj().set ("id", s.id.toString()).set ("to", s.dest.toString()).set ("db", (double) s.db)
               .set ("preFader", s.preFader).set ("mute", s.mute)
               .set ("kind", s.to == Send::To::master ? "master" : s.to == Send::To::hardware ? "hardware" : "track")
               .set ("toChannel", s.toChannel).set ("srcBus", s.srcBus).set ("mono", s.mono).set ("pan", (double) s.pan);
}

juce::var moreInputsJson (const Track& t)
{
    juce::Array<juce::var> list;
    for (auto& in : t.moreInputs)
        list.add (juce::var (Obj().set ("channel", in.channel).set ("stereo", in.stereo)));
    return juce::var (list);
}

juce::var trackJson (const Project& project, const Track& t, int index, Engine* engine, bool clips, bool notes)
{
    Obj o;
    o.set ("id", t.id.toString()).set ("index", index).set ("name", t.name).set ("type", t.input == Track::Input::audio ? "audio" : "midi")
        .set ("colour", colourText (t.colour)).set ("volumeDb", (double) t.volumeDb).set ("pan", (double) t.pan)
        .set ("mute", t.mute).set ("solo", t.solo).set ("armed", t.armed).set ("autoMode", t.autoMode).set ("editGroup", t.editGroup)
        .set ("inputChannel", t.inputChannel).set ("inputStereo", t.inputStereo).set ("moreInputs", moreInputsJson (t))
        .set ("parent", t.parent.isNull() ? juce::var() : juce::var (t.parent.toString()))
        .set ("isFolder", project.isFolder (t.id)).set ("collapsed", t.collapsed).set ("halfFolded", t.halfFolded).set ("frozen", t.frozen).set ("takeLanes", t.takeLanes);
    o.set ("output", juce::var (Obj().set ("kind", t.out.kind == Output::Kind::master ? "master" : t.out.kind == Output::Kind::track ? "track" : t.out.kind == Output::Kind::none ? "none" : "hardware")
                                     .set ("track", t.out.kind == Output::Kind::track ? juce::var (t.out.track.toString()) : juce::var())
                                     .set ("channel", t.out.channel)));
    juce::Array<juce::var> sends;
    for (auto& s : t.sends)
        sends.add (juce::var (apijson::sendJson (s)));
    o.set ("sends", sends);
    juce::Array<juce::var> eq;
    for (auto& b : t.eq)
        eq.add (juce::var (Obj().set ("freq", (double) b.freq).set ("gainDb", (double) b.gainDb).set ("q", (double) b.q)));
    o.set ("eq", eq);
    juce::Array<juce::var> plugins;
    for (auto& s : t.plugins)
        plugins.add (slotJson (s, engine));
    o.set ("plugins", plugins);
    juce::Array<juce::var> envelopes;
    for (auto& e : t.envelopes)
    {
        juce::Array<juce::var> points;
        for (auto& p : e.points)
            points.add (juce::var (juce::Array<juce::var> { p.time, p.value, p.shape }));
        envelopes.add (juce::var (Obj().set ("id", e.id.toString()).set ("target", e.target).set ("name", e.name).set ("points", points)));
    }
    o.set ("envelopes", envelopes);
    o.set ("clipCount", (int) t.clips.size());
    if (clips)
    {
        juce::Array<juce::var> list;
        for (auto& c : t.clips)
        {
            list.add (clipJson (c, t, notes));
            if (const auto sub = project.subprojectOf (c); sub != juce::File())
                list.getLast().getDynamicObject()->setProperty ("subproject", sub.getParentDirectory().getFileName());
        }
        o.set ("clips", list);
    }
    return o;
}

juce::var metricsJson (const SignalMetrics& m)
{
    Obj o;
    o.set ("silent", m.silent).set ("peakDb", (double) juce::jmax (-120.0f, m.peakDb)).set ("lufs", (double) juce::jmax (-120.0f, m.lufs))
        .set ("crestDb", (double) m.crestDb).set ("correlation", (double) m.correlation).set ("dc", (double) m.dc)
        .set ("clippedRuns", m.clippedRuns).set ("stereo", m.stereo);
    juce::Array<juce::var> clip;
    for (size_t i = 0; i < m.clipTimes.size() && i < 20; ++i)
        clip.add ((double) m.clipTimes[i]);
    o.set ("clipTimes", clip);
    juce::Array<juce::var> bands;
    for (int i = 0; i < SignalMetrics::numBands; ++i)
        bands.add (juce::var (Obj().set ("band", bandName (i)).set ("share", (double) m.share[i])));
    o.set ("bands", bands);
    return o;
}
}

// ---------------------------------------------------------------- the methods of the API itself

void Api::registerAll()
{
    add ("api.version", "The app and API version", [this] (const juce::var&)
    {
        return juce::var (Obj().set ("app", "Redwing").set ("version", juce::String (JUCE_APPLICATION_VERSION_STRING)).set ("api", 1));
    });
    add ("api.methods", "Every method with its description. params: filter (text the name must contain)", [this] (const juce::var& p)
    {
        const auto filter = str (p, "filter").toLowerCase();
        juce::Array<juce::var> list;
        for (auto& [name, entry] : methods)
            if (filter.isEmpty() || name.toLowerCase().contains (filter))
                list.add (juce::var (Obj().set ("method", name).set ("doc", entry.first)));
        return juce::var (list);
    });
    add ("api.log", "The app's own messages (\"Saved\", \"Cannot read ...\", results of background jobs). params: since (a sequence number)", [this] (const juce::var& p)
    {
        const int since = integer (p, "since", 0);
        juce::Array<juce::var> list;
        for (auto& line : log)
            if (line.seq > since)
                list.add (juce::var (Obj().set ("seq", line.seq).set ("text", line.text)));
        return juce::var (Obj().set ("last", logSeq).set ("messages", list));
    });

    registerStateMethods (*this);
    registerEditMethods (*this);
    registerPluginMethods (*this);
    registerMixMethods (*this);
}
}
