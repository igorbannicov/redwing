#include "Api.h"
#include "Core/PitchTrack.h"

#include "Ui/ScorePrint.h"
namespace daw
{
using apijson::Obj;

namespace
{
int noteNumber (const juce::var& v)
{
    if (v.isInt() || v.isInt64() || v.isDouble())
        return juce::jlimit (0, 127, (int) v);
    const auto s = v.toString().trim();   // "C4" is 60, "F#3", "Bb2"
    static const int semitone[] { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
    if (s.isNotEmpty() && juce::CharacterFunctions::isLetter (s[0]) && juce::CharacterFunctions::toUpperCase (s[0]) >= 'A' && juce::CharacterFunctions::toUpperCase (s[0]) <= 'G')
    {
        int n = semitone[juce::CharacterFunctions::toUpperCase (s[0]) - 'A'], i = 1;
        if (s[i] == '#')
            ++n, ++i;
        else if (s[i] == 'b')
            --n, ++i;
        const auto octave = s.substring (i);
        if (octave.isNotEmpty() && (octave.containsOnly ("-0123456789")))
            return juce::jlimit (0, 127, (octave.getIntValue() + 1) * 12 + n);
    }
    if (s.containsOnly ("0123456789") && s.isNotEmpty())
        return juce::jlimit (0, 127, s.getIntValue());
    throw ApiError ("Not a note: " + s + " (use a number 0..127 or a name like C4, F#3, Bb2)");
}

std::vector<Note> parseNotes (const juce::var& v)
{
    auto* list = v.getArray();
    if (list == nullptr)
        throw ApiError ("notes must be a list of {start, length, note, velocity}");
    if (list->size() > 100000)
        throw ApiError ("Too many notes");
    std::vector<Note> notes;
    for (auto& n : *list)
    {
        if (! n.isObject() || ! n.hasProperty ("note"))
            throw ApiError ("Every note needs \"note\" (and usually start, length, velocity)");
        Note note;
        note.start = juce::jmax (0.0, Api::num (n, "start", 0.0));
        note.length = juce::jmax (0.01, Api::num (n, "length", 0.25));
        note.note = noteNumber (n["note"]);
        note.velocity = juce::jlimit (1, 127, Api::integer (n, "velocity", 100));
        note.shape = juce::jlimit (0, 2, Api::integer (n, "shape", 0));
        notes.push_back (note);
    }
    return notes;
}

juce::var notesJson (const std::vector<Note>& notes)
{
    juce::Array<juce::var> list;
    for (size_t i = 0; i < notes.size(); ++i)
        list.add (juce::var (Obj().set ("index", (int) i).set ("start", notes[i].start).set ("length", notes[i].length)
                                 .set ("note", notes[i].note).set ("velocity", notes[i].velocity).set ("shape", notes[i].shape)
                                 .set ("string", notes[i].string).set ("fret", notes[i].fret).set ("fx", (int) notes[i].fx.flags)));
    return juce::var (list);
}

void sortNotes (Clip& c)
{
    std::sort (c.notes.begin(), c.notes.end(), [] (auto& a, auto& b) { return a.start < b.start || (a.start == b.start && a.note < b.note); });
}

// A MIDI clip is as long as its notes need
void fitLength (Clip& c)
{
    double end = 0.0;
    for (auto& n : c.notes)
        end = juce::jmax (end, n.start + n.length);
    for (auto& e : c.cc)
        end = juce::jmax (end, e.time);
    c.length = juce::jmax (c.length, end);
}

Clip& midiClip (Api& api, const juce::var& p)
{
    auto& c = api.clip (p);
    if (c.type != Clip::Type::midi)
        throw ApiError ("That is not a MIDI clip");
    return c;
}

juce::Colour colourFrom (const juce::var& v, juce::Colour fallback)
{
    if (v.isInt() || v.isInt64() || v.isDouble())
        return Project::trackColour ((int) v);
    auto s = v.toString().trim();
    if (s.startsWith ("#"))
        s = s.substring (1);
    if (s.length() == 6 && s.containsOnly ("0123456789abcdefABCDEF"))
        return juce::Colour::fromString ("ff" + s);
    if (s.isEmpty())
        return fallback;
    throw ApiError ("colour must be \"#rrggbb\" or a palette number");
}

juce::var selectedClipsJson (Api& api)
{
    juce::Array<juce::var> list;
    for (auto& id : api.app.selectedClips)
    {
        Track* owner = nullptr;
        if (auto* c = api.app.project.findClip (id, &owner))
            list.add (apijson::clipJson (*c, *owner, false));
    }
    return juce::var (Obj().set ("clips", list));
}

juce::var oneTrack (Api& api, const Track& t)
{
    auto& pr = api.app.project;
    int index = -1;
    for (size_t i = 0; i < pr.tracks.size(); ++i)
        if (pr.tracks[i].get() == &t)
            index = (int) i;
    return apijson::trackJson (pr, t, index, api.app.engine.get(), true, false);
}

Send& findSend (Api& api, Track& t, const juce::var& p)
{
    if (Api::has (p, "send"))
    {
        const auto s = Api::str (p, "send");
        for (auto& send : t.sends)
            if (send.id.toString() == s.toLowerCase())
                return send;
        if (p["send"].isInt() || p["send"].isDouble())
        {
            const int i = (int) p["send"];
            if (i >= 0 && i < (int) t.sends.size())
                return t.sends[(size_t) i];
        }
        throw ApiError ("The track has no send " + s);
    }
    if (Api::has (p, "to"))
    {
        const auto dest = api.trackFrom (p["to"]).id;
        for (auto& send : t.sends)
            if (send.dest == dest)
                return send;
        throw ApiError ("The track has no send to that track");
    }
    throw ApiError ("Give send (id or index) or to (the destination track)");
}

// The envelope target of a call: "volume", "pan", "mute", "plugin:<slot>:<index>", or slot + param (an index or a name)
juce::String envelopeTarget (Api& api, const juce::var& p)
{
    if (Api::has (p, "target"))
    {
        const auto t = Api::str (p, "target").trim();
        if (t == "volume" || t == "pan" || t == "mute" || t.startsWith ("plugin:"))
            return t;
        throw ApiError ("target must be volume, pan, mute or plugin:<slot id>:<parameter index> (or give slot and param)");
    }
    auto& s = api.slot (p);
    auto* plugin = api.instance (s);
    const auto& which = p["param"];
    int index = -1;
    if (which.isInt() || which.isInt64() || which.isDouble())
        index = (int) which;
    else
    {
        const auto name = which.toString();
        auto& params = plugin->getParameters();
        for (int i = 0; i < params.size(); ++i)
            if (params[i]->getName (100).equalsIgnoreCase (name))
                index = i;
        if (index < 0)
            throw ApiError ("The plugin has no parameter named \"" + name + "\" (plugin.params lists them)");
    }
    if (index < 0 || index >= plugin->getParameters().size())
        throw ApiError ("The plugin has no parameter number " + juce::String (index));
    return "plugin:" + s.id.toString() + ":" + juce::String (index);
}

Envelope* findEnvelope (Track& t, const juce::String& target)
{
    for (auto& e : t.envelopes)
        if (e.target == target)
            return &e;
    return nullptr;
}

// The name of a plugin parameter target: "Plugin: Parameter"
juce::String envelopeName (Api& api, Track& t, const juce::String& target)
{
    juce::String name = "Plugin";
    const auto parts = juce::StringArray::fromTokens (target, ":", "");
    if (parts.size() == 3)
        if (auto* slot = [&]() -> PluginSlot* { for (auto& s : t.plugins) if (s.id.toString() == parts[1]) return &s; return nullptr; }())
        {
            name = slot->desc.name;
            if (auto* inst = api.app.engine->getPluginInstance (slot->id); inst != nullptr && parts[2].getIntValue() < inst->getParameters().size())
                name << ": " << inst->getParameters()[parts[2].getIntValue()]->getName (40);
        }
    return name;
}

juce::var modulatorJson (const Modulator& m)
{
    static const char* const shapes[] { "sine", "triangle", "saw", "square", "hold" };
    return juce::var (Obj().set ("id", m.id.toString()).set ("target", m.target).set ("name", m.name).set ("shape", juce::String (shapes[juce::jlimit (0, 4, m.shape)]))
                          .set ("on", m.on).set ("sync", m.sync).set ("rate", m.rate).set ("depth", m.depth).set ("center", m.center).set ("phase", m.phase)
                          .set ("source", m.source).set ("invert", m.invert).set ("attack", m.attack).set ("release", m.release));
}

Envelope& makeEnvelope (Api& api, Track& t, const juce::String& target)
{
    if (auto* e = findEnvelope (t, target))
        return *e;
    if (t.envelopes.size() >= 256)
        throw ApiError ("Too many envelopes on this track");
    Envelope e;
    e.id = juce::Uuid();
    e.target = target;
    if (target == "volume")
        e.name = "Volume";
    else if (target == "pan")
        e.name = "Pan";
    else if (target == "mute")
        e.name = "Mute";
    else
        e.name = envelopeName (api, t, target);
    t.envelopes.push_back (std::move (e));
    return t.envelopes.back();
}

void readPoints (Envelope& e, const juce::var& v)
{
    auto* list = v.getArray();
    if (list == nullptr)
        throw ApiError ("points must be a list of [time, value] or [time, value, shape] (or {time, value, shape})");
    if (list->size() > 100000)
        throw ApiError ("Too many points");
    std::vector<EnvPoint> points;
    for (auto& pv : *list)
    {
        EnvPoint pt;
        if (auto* a = pv.getArray(); a != nullptr && a->size() >= 2)
        {
            pt.time = (double) (*a)[0];
            pt.value = (double) (*a)[1];
            pt.shape = a->size() > 2 ? (int) (*a)[2] : 0;
        }
        else if (pv.isObject() && pv.hasProperty ("time") && pv.hasProperty ("value"))
        {
            pt.time = (double) pv["time"];
            pt.value = (double) pv["value"];
            pt.shape = (int) pv["shape"];
        }
        else
            throw ApiError ("A point is [time, value] or [time, value, shape]");
        if (! std::isfinite (pt.time) || ! std::isfinite (pt.value))
            throw ApiError ("A point has no usable number");
        pt.time = juce::jmax (0.0, pt.time);
        pt.value = juce::jlimit (e.minValue(), e.maxValue(), pt.value);
        pt.shape = juce::jlimit (0, 2, pt.shape);
        points.push_back (pt);
    }
    std::sort (points.begin(), points.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    e.points = std::move (points);
}

juce::var envelopeJson (const Envelope& e)
{
    juce::Array<juce::var> points;
    for (auto& p : e.points)
        points.add (juce::var (juce::Array<juce::var> { p.time, p.value, p.shape }));
    return juce::var (Obj().set ("id", e.id.toString()).set ("target", e.target).set ("name", e.name).set ("min", e.minValue())
                          .set ("max", e.maxValue()).set ("points", points));
}
}

void registerEditMethods (Api& api)
{
    auto* self = &api;

    // ---------------------------------------------------------------- tracks

    api.add ("track.add", "A new track. params (any of): name, type (\"audio\" or \"midi\"), colour (\"#rrggbb\" or a palette number), folder (a folder track to put it in), volumeDb, pan. Returns the track",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        Track* t = nullptr;
        if (Api::has (p, "folder"))
            t = &pr.addTrackInFolder (self->realTrack (p, "folder").id);
        else
            t = &pr.addTrack();
        if (Api::has (p, "name"))
            t->name = Api::str (p, "name");
        if (Api::has (p, "type"))
        {
            const auto type = Api::str (p, "type");
            if (type != "audio" && type != "midi")
                throw ApiError ("type must be audio or midi");
            t->input = type == "midi" ? Track::Input::midi : Track::Input::audio;
        }
        if (Api::has (p, "colour"))
            t->colour = colourFrom (p["colour"], t->colour);
        if (Api::has (p, "volumeDb"))
            t->volumeDb = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "volumeDb", 0.0));
        if (Api::has (p, "pan"))
            t->pan = (float) juce::jlimit (-1.0, 1.0, Api::num (p, "pan", 0.0));
        pr.sendMix();
        return oneTrack (*self, *t);
    });

    api.add ("track.addClick", "A new track with the metronome's clicks as an audio clip: tempo changes, accents and the second time signature, if there is one. params: from, to (seconds; default the whole project, or five minutes when it is empty). Returns the track",
             [self] (const juce::var& p)
    {
        const double from = juce::jmax (0.0, Api::num (p, "from", 0.0)), to = Api::num (p, "to", 0.0);
        if (Api::has (p, "to") && to <= from)
            throw ApiError ("to must be after from");
        auto* t = self->app.addClickTrack (from, to);
        if (t == nullptr)
            throw ApiError ("The click could not be written, or the range is longer than ten hours");
        return oneTrack (*self, *t);
    });

    api.add ("track.set", "Changes a track (the master takes volumeDb only). params: track, and any of: name, type, colour, volumeDb (-60..12), pan (-1..1), mute, solo, armed, inputChannel, inputStereo, moreInputs (a list of {channel, stereo}: further inputs summed into the take, up to 7), autoMode (0 trim/read, 1 read, 2 touch, 3 latch, 4 write), editGroup (1..8: clips of the tracks with the same number that begin and end together are edited together; 0 none), takeLanes, collapsed, halfFolded (the tracks inside at half height)",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->track (p);
        if (&t == &pr.masterTrack)
        {
            if (Api::has (p, "volumeDb"))
                pr.masterDb = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "volumeDb", 0.0));
            pr.sendMix();
            return Api::ok();
        }
        if (Api::has (p, "name"))
            t.name = Api::str (p, "name");
        if (Api::has (p, "type"))
        {
            const auto type = Api::str (p, "type");
            if (type != "audio" && type != "midi")
                throw ApiError ("type must be audio or midi");
            t.input = type == "midi" ? Track::Input::midi : Track::Input::audio;
        }
        if (Api::has (p, "colour"))
            t.colour = colourFrom (p["colour"], t.colour);
        if (Api::has (p, "volumeDb"))
            t.volumeDb = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "volumeDb", t.volumeDb));
        if (Api::has (p, "pan"))
            t.pan = (float) juce::jlimit (-1.0, 1.0, Api::num (p, "pan", t.pan));
        if (Api::has (p, "mute"))
            t.mute = Api::flag (p, "mute", t.mute);
        if (Api::has (p, "solo"))
            t.solo = Api::flag (p, "solo", t.solo);
        if (Api::has (p, "armed"))
            t.armed = Api::flag (p, "armed", t.armed);
        if (Api::has (p, "inputChannel"))
            t.inputChannel = juce::jlimit (0, 62, Api::integer (p, "inputChannel", t.inputChannel));
        if (Api::has (p, "inputStereo"))
            t.inputStereo = Api::flag (p, "inputStereo", t.inputStereo);
        if (Api::has (p, "editGroup"))
            t.editGroup = juce::jlimit (0, 8, Api::integer (p, "editGroup", t.editGroup));
        if (Api::has (p, "moreInputs"))
        {
            t.moreInputs.clear();
            if (auto* list = p.getProperty ("moreInputs", {}).getArray())
                for (auto& item : *list)
                    if ((int) t.moreInputs.size() < maxInputTaps - 1)
                        t.moreInputs.push_back ({ juce::jlimit (0, 62, (int) item.getProperty ("channel", 0)), (bool) item.getProperty ("stereo", false) });
        }
        pr.sendMix();
        if (Api::has (p, "collapsed"))
        {
            t.collapsed = Api::flag (p, "collapsed", t.collapsed);
            t.halfFolded = false;
            pr.sendFolders();
        }
        if (Api::has (p, "halfFolded"))
        {
            t.halfFolded = Api::flag (p, "halfFolded", t.halfFolded);
            t.collapsed = t.collapsed && ! t.halfFolded;
            pr.sendFolders();
        }
        if (Api::has (p, "autoMode") || Api::has (p, "takeLanes"))
        {
            if (Api::has (p, "autoMode"))
                t.autoMode = juce::jlimit (0, 4, Api::integer (p, "autoMode", t.autoMode));
            if (Api::has (p, "takeLanes"))
                t.takeLanes = Api::flag (p, "takeLanes", t.takeLanes);
            pr.sendAutomation();
        }
        return Api::ok();
    });

    api.add ("track.remove", "Deletes a track (undo brings it back). params: track, withContents (a folder: also the tracks inside it)", [self] (const juce::var& p)
    {
        self->app.deleteTrack (self->realTrack (p).id, Api::flag (p, "withContents", false));
        return Api::ok();
    });

    api.add ("track.duplicate", "Copies a track with its clips, plugins, envelopes and routing, right after it (a folder takes the tracks inside it); undo removes the copy. params: track (default the selected tracks). Returns the new tracks", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        std::vector<juce::Uuid> ids;
        if (Api::has (p, "track"))
            ids.push_back (self->realTrack (p).id);
        else
            ids = self->app.trackSelection();
        const auto made = self->app.duplicateTracks (ids);
        if (made.empty())
            throw ApiError ("No track given or selected");
        juce::Array<juce::var> out;
        for (auto& id : made)
            if (auto* t = pr.findTrack (id))
                out.add (oneTrack (*self, *t));
        return juce::var (out);
    });

    api.add ("track.move", "Moves a track (with the tracks inside it). params: track, and either beside (another track) with after (bool, default false), or folder (a folder track; \"none\" takes it out)",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const auto id = self->realTrack (p).id;
        if (Api::has (p, "beside"))
        {
            const auto other = self->realTrack (p, "beside").id;
            if (other == id)
                throw ApiError ("A track cannot go beside itself");
            pr.checkpoint();
            pr.moveBeside (id, other, Api::flag (p, "after", false));
        }
        else if (Api::has (p, "folder"))
        {
            const auto f = Api::str (p, "folder");
            const juce::Uuid folder = f.equalsIgnoreCase ("none") ? juce::Uuid::null() : self->realTrack (p, "folder").id;
            pr.checkpoint();
            pr.setFolder (id, folder);
        }
        else
            throw ApiError ("Give beside or folder");
        return Api::ok();
    });

    api.add ("track.output", "Where a track's main output goes. params: track, to (\"master\", \"none\" or a track: a bus or folder), or hardware (a device output channel, from 0). More places: send.add",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        pr.checkpoint (false, false, false, true);
        if (Api::has (p, "hardware"))
        {
            t.out = {};
            t.out.kind = Output::Kind::hardware;
            t.out.channel = juce::jlimit (0, 62, Api::integer (p, "hardware", 0));
            pr.sendStructure();
            return Api::ok();
        }
        const auto to = Api::str (p, "to");
        if (to.equalsIgnoreCase ("none"))
        {
            t.out = {};
            t.out.kind = Output::Kind::none;
            pr.sendStructure();
            return Api::ok();
        }
        const juce::Uuid dest = to.equalsIgnoreCase ("master") ? juce::Uuid::null() : self->realTrack (p, "to").id;
        if (! pr.routeOutput (t.id, dest))
        {
            pr.discardCheckpoint();
            throw ApiError ("That output would make a loop");
        }
        return Api::ok();
    });

    api.add ("send.add", "A copy of a track's sound sent somewhere. params: track (from), and where: to (a track, \"master\"), or hardware (a device output channel, from 0; a stereo pair, or one channel with mono); sidechain (true: into the sidechain input of the track in to); srcBus (0 its own sound, b an extra output of its instrument); mono (0 stereo, 1 left, 2 right); db (default 0), pan, preFader, mute",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& from = self->realTrack (p);
        Send send;
        send.srcBus = juce::jlimit (0, 15, Api::integer (p, "srcBus", 0));
        send.mono = juce::jlimit (0, 2, Api::integer (p, "mono", 0));
        if (Api::has (p, "hardware"))
        {
            send.to = Send::To::hardware;
            send.toChannel = juce::jlimit (0, 62, Api::integer (p, "hardware", 0));
        }
        else if (Api::str (p, "to").equalsIgnoreCase ("master"))
        {
            send.to = Send::To::master;
            if (! pr.canRoute (from.id, Project::masterTrackId()))
                throw ApiError ("That send would make a loop");
        }
        else
        {
            send.dest = self->realTrack (p, "to").id;
            send.toChannel = Api::flag (p, "sidechain", false) ? 2 : 0;
            if (! pr.canRoute (from.id, send.dest))
                throw ApiError ("That send would make a loop");
            if (std::any_of (from.sends.begin(), from.sends.end(), [&] (auto& s)
                             { return s.to == Send::To::track && s.dest == send.dest && s.srcBus == send.srcBus && s.toChannel == send.toChannel; }))
                throw ApiError ("That send already exists");
        }
        send.db = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "db", 0.0));
        send.pan = (float) juce::jlimit (-1.0, 1.0, Api::num (p, "pan", 0.0));
        send.preFader = Api::flag (p, "preFader", false);
        send.mute = Api::flag (p, "mute", false);
        pr.checkpoint (false, false, false, true);
        from.sends.push_back (send);
        pr.sendStructure();
        return juce::var (Obj().set ("id", send.id.toString()));
    });

    api.add ("send.set", "Changes a send. params: track (from), send (its id or index) or to (the destination track), and any of: db, pan, preFader, mute, mono, srcBus",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& send = findSend (*self, self->realTrack (p), p);
        pr.checkpoint (false, false, false, true);
        if (Api::has (p, "db"))
            send.db = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "db", send.db));
        if (Api::has (p, "pan"))
            send.pan = (float) juce::jlimit (-1.0, 1.0, Api::num (p, "pan", send.pan));
        if (Api::has (p, "preFader"))
            send.preFader = Api::flag (p, "preFader", send.preFader);
        if (Api::has (p, "mute"))
            send.mute = Api::flag (p, "mute", send.mute);
        if (Api::has (p, "mono"))
            send.mono = juce::jlimit (0, 2, Api::integer (p, "mono", send.mono));
        if (Api::has (p, "srcBus"))
            send.srcBus = juce::jlimit (0, 15, Api::integer (p, "srcBus", send.srcBus));
        pr.sendStructure();
        pr.sendMix();
        return Api::ok();
    });

    api.add ("masterSend.add", "The master also plays on device outputs or a track. params: hardware (first device output channel, from 0) or to (a track: it is taken off the master first) with sidechain (true: into its sidechain input, its output stays), mono (0 stereo, 1 left, 2 right), db, pan (to a track), mute",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        Send send;
        send.mono = juce::jlimit (0, 2, Api::integer (p, "mono", 0));
        send.db = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "db", 0.0));
        send.mute = Api::flag (p, "mute", false);
        if (Api::has (p, "to"))
        {
            send.dest = self->realTrack (p, "to").id;
            send.toChannel = Api::flag (p, "sidechain", false) ? 2 : 0;
            send.pan = (float) juce::jlimit (-1.0, 1.0, Api::num (p, "pan", 0.0));
            pr.checkpoint (false, false, false, true);
            if (! pr.feedFromMaster (send))
            {
                pr.discardCheckpoint();
                throw ApiError ("The master cannot play on that track: it would make a loop, or it already does");
            }
        }
        else
        {
            send.to = Send::To::hardware;
            send.toChannel = juce::jlimit (0, 62, Api::integer (p, "hardware", 0));
            pr.checkpoint (false, false, false, true);
            pr.masterSends.push_back (send);
        }
        pr.sendStructure();
        return juce::var (Obj().set ("id", send.id.toString()));
    });

    api.add ("masterSend.remove", "Stops a master send. params: send (its id)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const auto id = Api::str (p, "send").toLowerCase();
        pr.checkpoint (false, false, false, true);
        if (std::erase_if (pr.masterSends, [&] (auto& s) { return s.id.toString() == id; }) == 0)
        {
            pr.discardCheckpoint();
            throw ApiError ("The master has no send " + id);
        }
        pr.sendStructure();
        return Api::ok();
    });

    api.add ("send.remove", "Deletes a send. params: track (from), send (id or index) or to", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto id = findSend (*self, t, p).id;
        pr.checkpoint (false, false, false, true);
        std::erase_if (t.sends, [&] (auto& s) { return s.id == id; });
        pr.sendStructure();
        return Api::ok();
    });

    api.add ("track.freeze", "Renders a track with its plugins to audio and plays that instead. params: track", [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        self->app.freezeTrack (t.id);
        if (! t.frozen)
            throw ApiError ("The track was not frozen (is it empty?)");
        return Api::ok();
    });

    api.add ("track.unfreeze", "Plays the track's clips and plugins again. params: track", [self] (const juce::var& p)
    {
        self->app.unfreezeTrack (self->realTrack (p).id);
        return Api::ok();
    });

    api.add ("track.stack", "Puts a track in a new folder (a summing stack). params: track", [self] (const juce::var& p)
    {
        self->app.stackTrack (self->realTrack (p).id);
        return Api::ok();
    });

    api.add ("track.bounce", "Renders a track with its plugins to a new track next to it (the original is muted). params: track", [self] (const juce::var& p)
    {
        const auto before = self->app.project.tracks.size();
        self->app.bounceInPlace (self->realTrack (p).id);
        if (self->app.project.tracks.size() == before)
            throw ApiError ("Nothing was bounced (does the track have clips?)");
        return Api::ok();
    });

    api.add ("track.addOutput", "A new track playing one extra output of another track's instrument. params: track (with the instrument), output (2 = its second output), name. Returns the track",
             [self] (const juce::var& p)
    {
        const auto source = self->realTrack (p).id;
        const auto names = self->app.engine->extraOutputs (source);
        const int bus = Api::integer (p, "output", 0) - 1;
        if (bus < 1 || bus > names.size())
            throw ApiError ("The track's instrument has no such output (it has " + juce::String (names.size() + 1) + ")");
        auto& t = self->app.project.addOutputTrack (source, bus, Api::has (p, "name") ? Api::str (p, "name") : names[bus - 1]);
        return oneTrack (*self, t);
    });

    api.add ("track.setOutputSource", "Makes an existing track play one extra output of another track's instrument. params: track, from (with the instrument), output (2 = its second output, 0 = none). Returns the track",
             [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        const int output = Api::integer (p, "output", 0);
        juce::Uuid source = juce::Uuid::null();
        if (output != 0)
        {
            source = self->realTrack (p, "from").id;
            const auto names = self->app.engine->extraOutputs (source);
            if (output < 2 || output - 1 > names.size())
                throw ApiError ("The track's instrument has no such output (it has " + juce::String (names.size() + 1) + ")");
        }
        if (! self->app.project.setOutputFeed (t.id, source, output - 1))
            throw ApiError ("That would make a loop");
        return oneTrack (*self, t);
    });

    api.add ("drumkit.add", "A \"Drums\" folder with a track for every drum of a multitrack kit", [self] (const juce::var&)
    {
        auto& folder = self->app.project.addDrumKit();
        return oneTrack (*self, folder);
    });

    api.add ("eq.add", "A bell filter on the track's (or the master's) built-in EQ; one near the same frequency is replaced. params: track (or \"master\"), freq, gainDb, q (default 1), accumulate (master only: add the gain to a band that is near)",
             [self] (const juce::var& p)
    {
        EqBand band { (float) juce::jlimit (20.0, 20000.0, Api::needNum (p, "freq")), (float) juce::jlimit (-24.0, 24.0, Api::needNum (p, "gainDb")),
                      (float) juce::jlimit (0.1, 20.0, Api::num (p, "q", 1.0)) };
        auto& t = self->track (p);
        if (&t == &self->app.project.masterTrack)
            self->app.addMasterEq (band, Api::flag (p, "accumulate", false));
        else
            self->app.addTrackEq (t.id, band);
        return Api::ok();
    });

    api.add ("eq.clear", "Removes the built-in EQ bands of a track or the master. params: track (or \"master\")", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->track (p);
        if (&t == &pr.masterTrack)
        {
            pr.checkpoint (false, true);
            pr.masterEq.clear();
            pr.sendMix();
        }
        else
            self->app.clearTrackEq (t.id);
        return Api::ok();
    });

    // ---------------------------------------------------------------- clips

    api.add ("clip.importAudio", "Puts an audio file on a track. params: file, track, at (seconds, default 0). Returns the clip", [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        auto* c = self->app.importAudio (f, t, Api::num (p, "at", 0.0));
        if (c == nullptr)
            throw ApiError ("Cannot read " + f.getFileName());
        const auto id = c->id;
        self->waitForMedia();
        c = self->app.project.findClip (id);
        return apijson::clipJson (*c, t, false);
    });

    api.add ("clip.importMidi", "A MIDI file as a new MIDI track. params: file, at (seconds, default 0). Returns the track", [self] (const juce::var& p)
    {
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        auto* t = self->app.importMidiFile (f, Api::num (p, "at", 0.0));
        if (t == nullptr)
            throw ApiError ("Cannot read " + f.getFileName() + " (no notes?)");
        return oneTrack (*self, *t);
    });

    api.add ("clip.importMusicXml", "A MusicXML file (.musicxml, .xml, .mxl) as a MIDI track for each part. params: file, at (seconds, default 0). Returns the tracks", [self] (const juce::var& p)
    {
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        std::vector<Track*> tracks;
        if (auto error = self->app.importMusicXml (f, Api::num (p, "at", 0.0), &tracks); error.isNotEmpty())
            throw ApiError (error);
        juce::Array<juce::var> list;
        for (auto* t : tracks)
            list.add (oneTrack (*self, *t));
        return juce::var (list);
    });

    api.add ("clip.exportMusicXml", "Writes MIDI clips as the score of a MusicXML file. params: file, clips (ids; default the selected ones)", [self] (const juce::var& p)
    {
        std::vector<juce::Uuid> ids;
        if (auto* a = p.getProperty ("clips", {}).getArray())
            for (auto& v : *a)
                ids.push_back (juce::Uuid (v.toString()));
        else
            ids = self->app.selectedClips;
        if (auto error = self->app.exportMusicXml (self->file (p), ids); error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("clip.importGuitarPro", "A Guitar Pro 7/8 file (.gp) as a MIDI track for each track, with the strings and frets and the tuning. params: file, at (seconds, default 0). Returns the tracks", [self] (const juce::var& p)
    {
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        std::vector<Track*> tracks;
        if (auto error = self->app.importGuitarPro (f, Api::num (p, "at", 0.0), &tracks); error.isNotEmpty())
            throw ApiError (error);
        juce::Array<juce::var> list;
        for (auto* t : tracks)
            list.add (oneTrack (*self, *t));
        return juce::var (list);
    });

    api.add ("clip.exportGuitarPro", "Writes MIDI clips as the tabs of a Guitar Pro 7/8 file (.gp). params: file, clips (ids; default the selected ones)", [self] (const juce::var& p)
    {
        std::vector<juce::Uuid> ids;
        if (auto* a = p.getProperty ("clips", {}).getArray())
            for (auto& v : *a)
                ids.push_back (juce::Uuid (v.toString()));
        else
            ids = self->app.selectedClips;
        if (auto error = self->app.exportTab (self->file (p), ids); error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("clip.scorePdf", "Writes the score (or, with tab: true, the guitar tab) of a MIDI clip as PDF pages for printing. params: clip, file, tab", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        if (auto error = writeScorePdf (self->app, c.id, self->file (p), Api::flag (p, "tab", false)); error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("midi.addClip", "A new MIDI clip with notes. params: track, start (seconds), length (default: as long as the notes need, at least a bar), name, notes: [{start, length, note, velocity}] (start and length in seconds from the clip's start; note is 0..127 or a name like C4). Returns the clip",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        Clip c;
        c.type = Clip::Type::midi;
        c.name = Api::str (p, "name", "MIDI");
        c.start = juce::jmax (0.0, Api::num (p, "start", 0.0));
        if (Api::has (p, "notes"))
            c.notes = parseNotes (p["notes"]);
        sortNotes (c);
        c.length = Api::has (p, "length") ? juce::jmax (0.01, Api::num (p, "length", 1.0)) : pr.secondsPerBar();
        const double wanted = c.length;
        fitLength (c);
        if (Api::has (p, "length") && c.length > wanted + 1.0e-9)
            throw ApiError ("Some notes end after the clip's length");
        pr.checkpoint();
        t.clips.push_back (std::move (c));
        pr.sendClips();
        return apijson::clipJson (t.clips.back(), t, true);
    });

    api.add ("clip.set", "Changes a clip. params: clip, and any of: name, start, length, offset (audio: where in the file it begins), gainDb, gain (linear), fadeIn, fadeOut (seconds), fadeInShape, fadeOutShape, fadeInLowPass, fadeOutLowPass, pitch (audio, semitones), track (move it to another track). Returns the clip",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& c = self->clip (p);
        const auto id = c.id;
        pr.checkpoint();
        if (Api::has (p, "name"))
            c.name = Api::str (p, "name");
        if (Api::has (p, "start"))
            c.start = juce::jmax (0.0, Api::num (p, "start", c.start));
        if (Api::has (p, "length"))
            c.length = juce::jmax (0.01, Api::num (p, "length", c.length));
        if (Api::has (p, "offset"))
        {
            if (c.type != Clip::Type::audio)
                throw ApiError ("offset is for audio clips");
            c.offset = juce::jmax (0.0, Api::num (p, "offset", c.offset));
        }
        if (Api::has (p, "gainDb"))
            c.gain = juce::Decibels::decibelsToGain ((float) juce::jlimit (-60.0, 24.0, Api::num (p, "gainDb", 0.0)), -60.0f);
        if (Api::has (p, "gain"))
            c.gain = (float) juce::jlimit (0.0, 16.0, Api::num (p, "gain", c.gain));
        if (Api::has (p, "fadeIn"))
            c.fadeIn = juce::jlimit (0.0, c.length, Api::num (p, "fadeIn", c.fadeIn));
        if (Api::has (p, "fadeOut"))
            c.fadeOut = juce::jlimit (0.0, c.length, Api::num (p, "fadeOut", c.fadeOut));
        if (Api::has (p, "fadeInShape"))
            c.fadeInShape = juce::jlimit (0, 5, Api::integer (p, "fadeInShape", c.fadeInShape));
        if (Api::has (p, "fadeOutShape"))
            c.fadeOutShape = juce::jlimit (0, 5, Api::integer (p, "fadeOutShape", c.fadeOutShape));
        if (Api::has (p, "fadeInLowPass"))
            c.fadeInLowPass = Api::flag (p, "fadeInLowPass", c.fadeInLowPass);
        if (Api::has (p, "fadeOutLowPass"))
            c.fadeOutLowPass = Api::flag (p, "fadeOutLowPass", c.fadeOutLowPass);
        if (Api::has (p, "pitch"))
        {
            if (c.type != Clip::Type::audio)
                throw ApiError ("pitch is for audio clips");
            c.pitch = juce::jlimit (-24.0, 24.0, Api::num (p, "pitch", c.pitch));
        }
        if (Api::has (p, "track"))
            pr.moveClipToTrack (id, self->realTrack (p).id);
        pr.sendClips();
        Track* owner = nullptr;
        auto* now = pr.findClip (id, &owner);
        return apijson::clipJson (*now, *owner, false);
    });

    api.add ("clip.trim", "Cuts the start and/or the end of a clip without moving its sound. params: clip, start and/or end (timeline seconds)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& c = self->clip (p);
        double start = Api::num (p, "start", c.start), end = Api::num (p, "end", c.end());
        start = juce::jmax (0.0, start);
        if (end - start < 0.01)
            throw ApiError ("The clip would be shorter than 10 ms");
        pr.checkpoint();
        if (start > c.start)
        {
            const double d = start - c.start;
            if (c.type == Clip::Type::audio)
                c.trimStart (d);
            else
            {
                std::vector<Note> kept;
                for (auto n : c.notes)
                {
                    if (n.start + n.length <= d)
                        continue;
                    if (n.start < d)
                    {
                        n.length -= d - n.start;
                        n.start = d;
                    }
                    n.start -= d;
                    kept.push_back (n);
                }
                c.notes = std::move(kept);
                std::vector<CcEvent> cc;
                for (auto e : c.cc)
                    if (e.time >= d)
                    {
                        e.time -= d;
                        cc.push_back (e);
                    }
                c.cc = std::move (cc);
                c.offset += d;   // for the chords
                c.length -= d;
            }
            c.start = start;
        }
        else if (start < c.start && c.type == Clip::Type::audio)
        {
            const double d = c.start - start;   // reveal more of the start
            c.trimStart (-d);
            c.start = start;
        }
        c.length = end - c.start;
        pr.sendClips();
        Track* owner = nullptr;
        pr.findClip (c.id, &owner);
        return apijson::clipJson (c, *owner, false);
    });

    api.add ("clip.split", "Cuts clips at a time. params: time (seconds), and which clips: clips (ids), or track (all its clips), or neither (every clip). Returns the new clips", [self] (const juce::var& p)
    {
        auto& a = self->app;
        const double time = Api::needNum (p, "time");
        if (Api::has (p, "track"))
        {
            a.selectedClips.clear();
            for (auto& c : self->realTrack (p).clips)
                a.selectedClips.push_back (c.id);
        }
        else if (Api::has (p, "clips") || Api::has (p, "clip"))
            self->useClips (p);
        else
            a.selectedClips.clear();   // splitAt: nothing selected means every clip
        const auto before = a.selectedClips;
        a.splitAt (time);
        if (a.selectedClips.size() == before.size())
        {
            a.project.discardCheckpoint();   // splitAt made one before it found nothing to cut
            throw ApiError ("Nothing to split at " + juce::String (time, 3) + " s (no clip covers it)");
        }
        juce::Array<juce::var> created;
        for (size_t i = before.size(); i < a.selectedClips.size(); ++i)
        {
            Track* owner = nullptr;
            if (auto* c = a.project.findClip (a.selectedClips[i], &owner))
                created.add (apijson::clipJson (*c, *owner, false));
        }
        return juce::var (Obj().set ("clips", created));
    });

    api.add ("clip.delete", "Deletes clips (ripple editing applies). params: clips (ids)", [self] (const juce::var& p)
    {
        if (! Api::has (p, "clips") && ! Api::has (p, "clip"))
            throw ApiError ("Say which clips: clips (a list of ids)");
        if (self->useClips (p).empty())
            throw ApiError ("No clips");
        self->app.deleteSelected();
        return Api::ok();
    });

    api.add ("clip.duplicate", "Copies clips right after themselves. params: clips (ids; default the selection). Returns the new selection", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->app.duplicateSelected();
        return selectedClipsJson (*self);
    });

    api.add ("clip.copy", "Copies clips to the clipboard. params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->app.copySelected();
        return Api::ok();
    });

    api.add ("clip.cut", "Cuts clips to the clipboard. params: clips (ids)", [self] (const juce::var& p)
    {
        if (! Api::has (p, "clips") && ! Api::has (p, "clip"))
            throw ApiError ("Say which clips: clips (a list of ids)");
        if (self->useClips (p).empty())
            throw ApiError ("No clips");
        self->app.cutSelected();
        return Api::ok();
    });

    api.add ("clip.paste", "Pastes the clipboard. params: at (seconds), track (a single clip goes to this track instead of its own). Returns the new clips", [self] (const juce::var& p)
    {
        auto& a = self->app;
        if (Api::has (p, "track"))
            a.selectedTrack = self->realTrack (p).id;
        a.paste (Api::needNum (p, "at"));
        return selectedClipsJson (*self);
    });

    // ---------------------------------------------------------------- razor area

    auto razorJson = [self]
    {
        auto& r = self->app.razor;
        juce::Array<juce::var> tracks;
        for (auto& id : r.tracks)
            tracks.add (id.toString());
        return juce::var (Obj().set ("start", r.start).set ("end", r.end).set ("tracks", tracks));
    };
    auto needRazor = [self]
    {
        if (! self->app.hasRazor())
            throw ApiError ("There is no area: call razor.set first");
    };

    api.add ("razor.get", "The razor area: start, end (seconds) and tracks (ids; empty when there is none)", [razorJson] (const juce::var&) { return razorJson(); });

    api.add ("razor.set", "Marks an area on tracks, for the other razor methods. params: start, end (seconds), tracks (a list). Tracks of the same edit groups join in, frozen tracks are left out. Returns the area", [self, razorJson] (const juce::var& p)
    {
        const double start = Api::needNum (p, "start"), end = Api::needNum (p, "end");
        auto* list = p["tracks"].getArray();
        if (list == nullptr || list->isEmpty())
            throw ApiError ("Say which tracks: tracks (a list)");
        if (start < 0.0 || end - start <= 0.001)
            throw ApiError ("end must be after start, and start not below 0");
        std::vector<juce::Uuid> ids;
        for (auto& v : *list)
        {
            auto& t = self->trackFrom (v);
            if (t.id == Project::masterTrackId())
                throw ApiError ("The master has no clips");
            ids.push_back (t.id);
        }
        self->app.setRazor (start, end, ids);
        if (! self->app.hasRazor())
        {
            self->app.clearRazor();
            throw ApiError ("These tracks are frozen");
        }
        return razorJson();
    });

    api.add ("razor.clear", "Takes the area away; the clips stay as they are", [self] (const juce::var&)
    {
        self->app.clearRazor();
        return Api::ok();
    });

    api.add ("razor.move", "Moves what is in the area, the area with it, and replaces what lies there. params: by (seconds, default 0), rows (visible tracks down, negative is up, default 0), copy (true leaves the original). Returns the area", [self, razorJson, needRazor] (const juce::var& p)
    {
        needRazor();
        const auto targets = self->app.razorTargets ((int) Api::num (p, "rows", 0.0));
        if (targets.empty())
            throw ApiError ("No room there: a track is missing, hidden or frozen");
        if (! self->app.razorMove (Api::num (p, "by", 0.0), targets, Api::flag (p, "copy", false)))
            throw ApiError ("There is nothing in the area");
        return razorJson();
    });

    api.add ("razor.delete", "Deletes what is in the area (ripple editing applies)", [self, needRazor] (const juce::var&)
    {
        needRazor();
        self->app.razorDelete();
        return Api::ok();
    });

    api.add ("razor.copy", "Copies what is in the area to the clipboard; clip.paste puts it back with its gaps and replaces what lies there", [self, needRazor] (const juce::var&)
    {
        needRazor();
        self->app.razorCopy();
        return Api::ok();
    });

    api.add ("razor.cut", "Cuts what is in the area to the clipboard (ripple editing applies)", [self, needRazor] (const juce::var&)
    {
        needRazor();
        self->app.razorCut();
        return Api::ok();
    });

    api.add ("razor.split", "Cuts the clips at both edges of the area", [self, needRazor] (const juce::var&)
    {
        needRazor();
        if (! self->app.razorSplit())
            throw ApiError ("No clip crosses an edge of the area");
        return Api::ok();
    });

    api.add ("clip.glue", "Renders the clips into one (MIDI clips are merged). params: clips (default the selection). Returns the selection", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->app.glueSelected();
        return selectedClipsJson (*self);
    });

    api.add ("clip.heal", "Joins neighbouring pieces of one recording again. params: clips (default the selection)", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->app.healSelected();
        return selectedClipsJson (*self);
    });

    api.add ("clip.normalize", "Raises the clips' gain so the loudest peak is at 0 dB. params: clips (default the selection)", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.normalizeSelected();
        return selectedClipsJson (*self);
    });

    api.add ("clip.stems", "Separates audio clips into stems (vocals, drums, bass, ...) on new tracks in a folder. Runs in the background; watch api.log. params: clips, sixStems (default false)",
             [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.separateStemsSelected (Api::flag (p, "sixStems", false));
        return juce::var (Obj().set ("started", true));
    });

    api.add ("track.detectChords", "Writes the chords over the clips of a track (audio runs in the background; they appear in the clips' chords). params: track, remove (true takes them away)",
             [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        if (Api::flag (p, "remove", false))
            self->app.removeChords (t.id);
        else
        {
            self->waitForMedia();
            self->app.detectChords (t.id);
        }
        return juce::var (Obj().set ("started", true));
    });

    api.add ("clip.setChord", "Edits a chord by hand. params: clip, at (timeline seconds: where the chord starts), name (empty removes it)", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.setChord (c.id, Api::needNum (p, "at") - c.start, Api::str (p, "name"));
        return Api::ok();
    });

    // The notes of the pitch editor of an audio clip: the stored ones, or (the first time) the ones found in the sound, which are stored
    auto pitchEdits = [self] (Clip& c, std::vector<PitchFrame>* framesOut = nullptr)
    {
        if (c.type != Clip::Type::audio)
            throw ApiError ("That is not an audio clip");
        self->waitForMedia();
        auto m = self->app.media.get (c.file);
        if (! m->ready)
            throw ApiError ("The audio of the clip is not loaded");
        auto frames = trackPitch (m->data, m->rate, c.offset, c.sourceAt (c.length));
        if (c.edits.empty())
            c.edits = editsOf (splitNotes (frames));
        if (framesOut != nullptr)
            *framesOut = std::move (frames);
    };

    api.add ("clip.pitchNotes", "The notes of a single voice or instrument in an audio clip (one note at a time), for the pitch editor. Each: note (index), start and end (seconds in the file), midi (fractional note, 69 = A440), shift (semitones), gainDb, vibrato, tremolo (1 = as it is, 0 = flat, 2 = twice), drift (0..1), glide (seconds), deleted. params: clip",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        const bool had = ! c.edits.empty();
        pitchEdits (c);
        juce::Array<juce::var> list;
        int index = 0;
        for (auto& n : c.edits)
            list.add (juce::var (Obj().set ("note", index++).set ("start", n.start).set ("end", n.end).set ("midi", (double) n.midi).set ("shift", n.semitones)
                                      .set ("gainDb", n.gainDb).set ("vibrato", n.vibrato).set ("tremolo", n.tremolo).set ("drift", n.drift)
                                      .set ("glide", n.glide).set ("deleted", n.deleted)));
        if (! had)   // only looked at: nothing was changed
            c.edits.clear();
        return juce::var (list);
    });

    api.add ("clip.editNote", "Edits one note of an audio clip (the pitch editor; the length stays). params: clip, note (index from clip.pitchNotes), and any of semitones (pitch move), gainDb, vibrato and tremolo (0..2, 1 = as it is), drift (0..1, slow pitch drift taken out), glide (0..0.5 s, slide into the pitch from the note before), deleted (silence)",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.project.checkpoint();
        pitchEdits (c);
        const auto i = (size_t) Api::integer (p, "note", -1);
        if (i >= c.edits.size())
            throw ApiError ("No such note");
        auto& n = c.edits[i];
        n.semitones = juce::jlimit (-24.0, 24.0, Api::num (p, "semitones", n.semitones));
        n.gainDb = juce::jlimit (-24.0, 24.0, Api::num (p, "gainDb", n.gainDb));
        n.vibrato = juce::jlimit (0.0, 2.0, Api::num (p, "vibrato", n.vibrato));
        n.tremolo = juce::jlimit (0.0, 2.0, Api::num (p, "tremolo", n.tremolo));
        n.drift = juce::jlimit (0.0, 1.0, Api::num (p, "drift", n.drift));
        n.glide = juce::jlimit (0.0, 0.5, Api::num (p, "glide", n.glide));
        n.deleted = Api::flag (p, "deleted", n.deleted);
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("clip.noteBounds", "Moves the start and/or end of a note of an audio clip (seconds in the file; the neighbour that touches it follows; at least 30 ms are kept). params: clip, note (index), start and/or end",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.project.checkpoint();
        std::vector<PitchFrame> frames;
        pitchEdits (c, &frames);
        const auto i = (size_t) Api::integer (p, "note", -1);
        if (i >= c.edits.size())
            throw ApiError ("No such note");
        if (! setNoteBounds (c.edits, i, Api::num (p, "start", c.edits[i].start), Api::num (p, "end", c.edits[i].end), frames))
            throw ApiError ("Nothing changed: there is no room there");
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("clip.moveNote", "Moves a note of an audio clip in time with stretch markers on its ends: the sound around it stretches to make room. params: clip, note (index), start and end (seconds from the start of the clip)",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.project.checkpoint();
        pitchEdits (c);
        const auto i = (size_t) Api::integer (p, "note", -1);
        if (i >= c.edits.size())
            throw ApiError ("No such note");
        if (! timeNote (c, i, Api::needNum (p, "start"), Api::needNum (p, "end")))
            throw ApiError ("There is no room there");
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("clip.splitNote", "Cuts a note of an audio clip in two (the pitch editor). params: clip, note (index), time (seconds in the file, inside the note)",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.project.checkpoint();
        std::vector<PitchFrame> frames;
        pitchEdits (c, &frames);
        if (! splitEdit (c.edits, (size_t) Api::integer (p, "note", -1), Api::needNum (p, "time"), frames))
            throw ApiError ("Cannot cut there: each part must be at least 30 ms");
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("clip.joinNotes", "Makes the notes first..last of an audio clip one note (the pitch editor). params: clip, first, last (indexes)",
             [self, pitchEdits] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->app.project.checkpoint();
        std::vector<PitchFrame> frames;
        pitchEdits (c, &frames);
        const auto first = (size_t) Api::integer (p, "first", -1), last = (size_t) Api::integer (p, "last", -1);
        if (first >= last || last >= c.edits.size())
            throw ApiError ("first must be before last, both existing notes");
        joinEdits (c.edits, first, last, frames);
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("clip.audioToMidi", "The notes of audio clips on a new MIDI track. Runs in the background; watch api.log. params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.audioToMidiSelected();
        return juce::var (Obj().set ("started", true));
    });

    api.add ("clip.properties", "Rate and pitch of clips. params: clips, rate (a factor of the current speed: 2 is twice as fast, the clip gets shorter), pitch (semitones, absolute; omitted keeps each clip's own)",
             [self] (const juce::var& p)
    {
        const auto ids = self->useClips (p);
        if (ids.empty())
            throw ApiError ("No clips given or selected");
        const double rate = Api::num (p, "rate", 1.0);
        if (Api::has (p, "pitch"))
            self->app.setItemProperties (rate, Api::num (p, "pitch", 0.0));
        else if (std::abs (rate - 1.0) > 1.0e-9)
            for (auto& id : ids)
            {
                self->app.selectedClips = { id };
                self->app.setItemProperties (rate, self->app.project.findClip (id)->pitch);
            }
        return selectedClipsJson (*self);
    });

    api.add ("clip.stretchMarker", "A stretch marker on audio clips at a time (the sound does not move yet). params: clips, time (timeline seconds)",
             [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->app.addStretchMarker (Api::needNum (p, "time"));
        return Api::ok();
    });

    api.add ("clip.autoStretch", "Stretch markers that put the beats of audio clips on the grid. params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.autoStretchSelected();
        return Api::ok();
    });

    api.add ("midi.control.list", "The MIDI controller bindings: each {channel (0 any), kind (\"cc\" or \"note\"), number, target}. Targets: \"cmd:<menu command number>\", \"vol:<track id or master>\", \"pan:<track id>\", \"mute:<track id>\", \"solo:<track id>\", \"plugin:<slot id>:<parameter index>\"", [self] (const juce::var&)
    {
        juce::Array<juce::var> out;
        for (auto& b : self->app.midiControl.bindings())
            out.add (juce::var (Obj().set ("channel", b.channel).set ("kind", b.note ? "note" : "cc").set ("number", b.number).set ("target", b.target)));
        return juce::var (out);
    });

    api.add ("midi.control.bind", "Ties a MIDI note or controller to a target (see midi.control.list). params: target (or track, slot and param: an index or a name), cc or note (the number), channel (1..16, default any)", [self] (const juce::var& p)
    {
        const auto target = Api::has (p, "param") ? envelopeTarget (*self, p) : Api::str (p, "target");
        if (! (target.startsWith ("plugin:") || target.startsWith ("cmd:") || target.startsWith ("vol:") || target.startsWith ("pan:") || target.startsWith ("mute:") || target.startsWith ("solo:")))
            throw ApiError ("Unknown target");
        const bool note = Api::has (p, "note");
        if (! note && ! Api::has (p, "cc"))
            throw ApiError ("Give cc or note");
        self->app.midiControl.bind ({ (int) Api::num (p, "channel", 0), note, (int) Api::num (p, note ? "note" : "cc", 0), target });
        return Api::ok();
    });

    api.add ("midi.control.unbind", "Removes the MIDI control of a target. params: target", [self] (const juce::var& p)
    {
        self->app.midiControl.unbind (Api::str (p, "target"));
        return Api::ok();
    });

    api.add ("midi.control.send", "Feeds a MIDI message to the controls as if it came from a controller. params: cc (number) with value 0..127, or note; channel (1..16, default 1)", [self] (const juce::var& p)
    {
        const int channel = juce::jlimit (1, 16, (int) Api::num (p, "channel", 1));
        if (Api::has (p, "note"))
            self->app.midiControl.handle (juce::MidiMessage::noteOn (channel, (int) Api::num (p, "note", 0), (juce::uint8) 100));
        else
            self->app.midiControl.handle (juce::MidiMessage::controllerEvent (channel, (int) Api::num (p, "cc", 0), (int) Api::num (p, "value", 0)));
        return Api::ok();
    });

    api.add ("clip.splitTransients", "Cuts audio clips where sounds begin (drum hits, plucks). params: clips (default the selection), threshold (0..1: how strong a beginning must be, relative to the strongest one; default 0.25). The time selection, if any, limits the cuts.",
             [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.splitAtTransients (juce::jlimit (0.0, 1.0, Api::num (p, "threshold", 0.25)));
        return Api::ok();
    });

    api.add ("clip.detectTempo", "Finds the tempo of an audio clip (apply it with project.set bpm). params: clip. Returns bpm, confidence and the first beats (timeline seconds)",
             [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        if (c.type != Clip::Type::audio)
            throw ApiError ("That is not an audio clip");
        self->waitForMedia();
        auto m = self->app.media.get (c.file);
        if (! m->ready)
            throw ApiError ("The audio of the clip is not loaded");
        const auto found = detectTempo (m->data, m->rate, c.offset, c.sourceAt (c.length));
        juce::Array<juce::var> beats;
        for (double b : found.beats)
            if (const double t = c.start + c.posAt (b); t >= c.start - 0.001 && t <= c.end() && beats.size() < 64)
                beats.add (t);
        return juce::var (Obj().set ("ok", found.ok).set ("bpm", found.bpm).set ("confidence", found.confidence).set ("beats", beats));
    });

    api.add ("clip.reverseAsTake", "A reversed copy of the audio becomes a new take of each audio clip. params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        self->waitForMedia();
        self->app.reverseSelectedAsTake();
        return Api::ok();
    });

    api.add ("clip.takes", "The other takes of an audio clip. params: clip", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        juce::Array<juce::var> list;
        for (size_t i = 0; i < c.takes.size(); ++i)
            list.add (juce::var (Obj().set ("index", (int) i).set ("file", c.takes[i].file.getFullPathName()).set ("offset", c.takes[i].offset)
                                     .set ("pitch", c.takes[i].pitch).set ("stretchMarkers", (int) c.takes[i].stretch.size())));
        return juce::var (list);
    });

    api.add ("clip.useTake", "The clip plays another take (the one it played takes its place). params: clip, take (index from clip.takes), and from and to (timeline seconds) to take only that part (comping)",
             [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        const int take = Api::integer (p, "take", -1);
        if (take < 0 || take >= (int) c.takes.size())
            throw ApiError ("The clip has no take " + juce::String (take));
        if (Api::has (p, "from") && Api::has (p, "to"))
            self->app.useTakeForRange (c.id, take, Api::needNum (p, "from"), Api::needNum (p, "to"));
        else
            self->app.useTake (c.id, take);
        return Api::ok();
    });

    api.add ("clip.nextTake", "Switches audio clips to their next take (\"previous\": true for the one before). params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).empty())
            throw ApiError ("No clips given or selected");
        if (Api::flag (p, "previous", false))
            self->app.previousTakeSelected();
        else
            self->app.nextTakeSelected();
        return Api::ok();
    });

    api.add ("clip.moveTake", "A take lane is moved. params: clip, take (index from clip.takes), and either swapWith (another take index) or track (it becomes a clip there) with at (seconds, default the clip's start)",
             [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        const auto id = c.id;
        const int take = Api::integer (p, "take", -1);
        if (take < 0 || take >= (int) c.takes.size())
            throw ApiError ("No such take");
        if (Api::has (p, "swapWith"))
            self->app.swapTakes (id, take, Api::integer (p, "swapWith", -1));
        else
            self->app.moveTake (id, take, self->realTrack (p).id, Api::num (p, "at", c.start));
        return Api::ok();
    });

    api.add ("clip.combineTakes", "The clips of a track become the takes of the first one. params: clips", [self] (const juce::var& p)
    {
        if (self->useClips (p).size() < 2)
            throw ApiError ("Give at least two clips");
        self->app.combineAsTakes();
        return selectedClipsJson (*self);
    });

    api.add ("clip.renderTake", "Renders a take with its stretch and pitch to a new take. params: clip, take (index, -1 = the one that plays, default)", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        self->waitForMedia();
        self->app.renderAsNewTake (c.id, Api::integer (p, "take", -1));
        return Api::ok();
    });

    // ---------------------------------------------------------------- MIDI

    api.add ("midi.notes.get", "The notes of a MIDI clip (from a tab file also string, fret and fx: the effect flags, see NoteFx in Core/Model.h). params: clip", [self] (const juce::var& p)
    {
        return notesJson (midiClip (*self, p).notes);
    });

    api.add ("midi.notes.set", "Replaces all the notes of a MIDI clip. params: clip, notes: [{start, length, note, velocity, shape (optional: 0 rectangle, 1 triangle, 2 diamond; how the piano roll draws it)}]", [self] (const juce::var& p)
    {
        auto& c = midiClip (*self, p);
        auto notes = parseNotes (p["notes"]);
        self->app.project.checkpoint();
        c.notes = std::move (notes);
        sortNotes (c);
        fitLength (c);
        self->app.project.sendClips();
        return juce::var (Obj().set ("noteCount", (int) c.notes.size()).set ("length", c.length));
    });

    api.add ("midi.notes.add", "Adds notes to a MIDI clip (the clip grows if they end after it). params: clip, notes", [self] (const juce::var& p)
    {
        auto& c = midiClip (*self, p);
        auto notes = parseNotes (p["notes"]);
        self->app.project.checkpoint();
        c.notes.insert (c.notes.end(), notes.begin(), notes.end());
        sortNotes (c);
        fitLength (c);
        self->app.project.sendClips();
        return juce::var (Obj().set ("noteCount", (int) c.notes.size()).set ("length", c.length));
    });

    api.add ("midi.notes.remove", "Removes notes. params: clip, and either indices (from midi.notes.get) or a filter: from, to (clip seconds, notes that start in the range) and/or note (a pitch)",
             [self] (const juce::var& p)
    {
        auto& c = midiClip (*self, p);
        std::vector<bool> drop (c.notes.size(), false);
        if (auto* list = p["indices"].getArray())
        {
            for (auto& v : *list)
            {
                const int i = (int) v;
                if (i < 0 || i >= (int) c.notes.size())
                    throw ApiError ("No note with index " + juce::String (i));
                drop[(size_t) i] = true;
            }
        }
        else if (Api::has (p, "from") || Api::has (p, "to") || Api::has (p, "note"))
        {
            const double from = Api::num (p, "from", 0.0), to = Api::num (p, "to", 1.0e12);
            const int pitch = Api::has (p, "note") ? noteNumber (p["note"]) : -1;
            for (size_t i = 0; i < c.notes.size(); ++i)
                drop[i] = c.notes[i].start >= from && c.notes[i].start < to && (pitch < 0 || c.notes[i].note == pitch);
        }
        else
            throw ApiError ("Give indices, or from / to / note to say which notes");
        self->app.project.checkpoint();
        std::vector<Note> kept;
        for (size_t i = 0; i < c.notes.size(); ++i)
            if (! drop[i])
                kept.push_back (c.notes[i]);
        const int removed = (int) (c.notes.size() - kept.size());
        c.notes = std::move (kept);
        self->app.project.sendClips();
        return juce::var (Obj().set ("removed", removed).set ("noteCount", (int) c.notes.size()));
    });

    api.add ("midi.transpose", "Moves all the notes of a MIDI clip up or down. params: clip, semitones", [self] (const juce::var& p)
    {
        auto& c = midiClip (*self, p);
        const int d = Api::integer (p, "semitones", 0);
        self->app.project.checkpoint();
        for (auto& n : c.notes)
            n.note = juce::jlimit (0, 127, n.note + d);
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("midi.quantize", "Moves note starts toward the grid. params: clip, grid (in beats: 1 = a beat, 0.5 = half a beat, 0.25...), strength (0..1, default 1), swing (50..75, the percent of a pair of grid steps at which the second one sits: 50 straight, 67 triplet feel; default 50), lengths (also round the lengths, default false)",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& c = midiClip (*self, p);
        const double grid = Api::needNum (p, "grid"), strength = juce::jlimit (0.0, 1.0, Api::num (p, "strength", 1.0));
        if (grid <= 0.0)
            throw ApiError ("grid must be above 0");
        const bool lengths = Api::flag (p, "lengths", false);
        pr.checkpoint();
        pr.quantizeNotes (c, grid, strength, Api::num (p, "swing", 50.0) / 100.0, lengths);
        sortNotes (c);
        fitLength (c);
        pr.sendClips();
        return Api::ok();
    });

    api.add ("midi.cc.get", "The controller and pitch-bend events of a MIDI clip (controller 128 is the pitch bend, value 0..16383). params: clip", [self] (const juce::var& p)
    {
        juce::Array<juce::var> list;
        for (auto& e : midiClip (*self, p).cc)
            list.add (juce::var (Obj().set ("time", e.time).set ("controller", e.controller).set ("value", e.value)));
        return juce::var (list);
    });

    api.add ("midi.cc.set", "Replaces the controller events of a MIDI clip. params: clip, events: [{time, controller, value}] (controller 0..127 with value 0..127, or 128 for the pitch bend with value 0..16383)",
             [self] (const juce::var& p)
    {
        auto& c = midiClip (*self, p);
        auto* list = p["events"].getArray();
        if (list == nullptr)
            throw ApiError ("events must be a list of {time, controller, value}");
        std::vector<CcEvent> events;
        for (auto& e : *list)
        {
            CcEvent cc;
            cc.time = juce::jmax (0.0, Api::needNum (e, "time"));
            cc.controller = juce::jlimit (0, 128, Api::integer (e, "controller", 1));
            cc.value = juce::jlimit (0, cc.controller == CcEvent::pitchBend ? 16383 : 127, Api::integer (e, "value", 0));
            events.push_back (cc);
        }
        std::sort (events.begin(), events.end(), [] (auto& a, auto& b) { return a.time < b.time; });
        self->app.project.checkpoint();
        c.cc = std::move (events);
        fitLength (c);
        self->app.project.sendClips();
        return Api::ok();
    });

    api.add ("midi.send", "Plays a note (or sends a controller) live into a track's instrument. params: track, type (\"noteOn\", \"noteOff\", \"cc\", \"pitchBend\", \"allNotesOff\"), note, velocity, controller, value, channel (1..16, default 1)",
             [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        const auto type = Api::str (p, "type", "noteOn");
        const int channel = juce::jlimit (1, 16, Api::integer (p, "channel", 1));
        juce::MidiMessage m;
        if (type == "noteOn")
            m = juce::MidiMessage::noteOn (channel, noteNumber (p["note"]), (juce::uint8) juce::jlimit (1, 127, Api::integer (p, "velocity", 100)));
        else if (type == "noteOff")
            m = juce::MidiMessage::noteOff (channel, noteNumber (p["note"]));
        else if (type == "cc")
            m = juce::MidiMessage::controllerEvent (channel, juce::jlimit (0, 127, Api::integer (p, "controller", 1)), juce::jlimit (0, 127, Api::integer (p, "value", 0)));
        else if (type == "pitchBend")
            m = juce::MidiMessage::pitchWheel (channel, juce::jlimit (0, 16383, Api::integer (p, "value", 8192)));
        else if (type == "allNotesOff")
            m = juce::MidiMessage::allNotesOff (channel);
        else
            throw ApiError ("type must be noteOn, noteOff, cc, pitchBend or allNotesOff");
        self->app.engine->sendLiveMidi (t.id, m);
        return Api::ok();
    });

    // ---------------------------------------------------------------- automation

    api.add ("automation.get", "The envelopes of a track. params: track, target (optional: volume, pan, mute, plugin:<slot>:<index>)", [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        juce::Array<juce::var> list;
        for (auto& e : t.envelopes)
            if (! Api::has (p, "target") || e.target == Api::str (p, "target"))
                list.add (envelopeJson (e));
        return juce::var (list);
    });

    api.add ("automation.set", "Writes an envelope (made if it does not exist; the points replace the old ones). params: track, target (\"volume\" in dB -60..12, \"pan\" -1..1, \"mute\" 0/1) or slot + param (a plugin parameter, 0..1; param is its index or name), points: [[time, value, shape], ...] (shape 0 straight, 1 square, 2 smooth). Set the track's autoMode to 1 (read) to let it drive the fader",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto target = envelopeTarget (*self, p);
        pr.checkpoint();
        auto& e = makeEnvelope (*self, t, target);
        readPoints (e, p["points"]);
        pr.sendAutomation();
        return envelopeJson (e);
    });

    api.add ("automation.addPoint", "One more point on an envelope (made if needed). params: track, target or slot + param, time, value, shape (optional)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto target = envelopeTarget (*self, p);
        pr.checkpoint();
        auto& e = makeEnvelope (*self, t, target);
        EnvPoint pt;
        pt.time = juce::jmax (0.0, Api::needNum (p, "time"));
        pt.value = juce::jlimit (e.minValue(), e.maxValue(), Api::needNum (p, "value"));
        pt.shape = juce::jlimit (0, 2, Api::integer (p, "shape", 0));
        e.points.insert (std::upper_bound (e.points.begin(), e.points.end(), pt, [] (auto& a, auto& b) { return a.time < b.time; }), pt);
        pr.sendAutomation();
        return envelopeJson (e);
    });

    api.add ("automation.remove", "Deletes an envelope. params: track, target or slot + param", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto target = envelopeTarget (*self, p);
        if (findEnvelope (t, target) == nullptr)
            throw ApiError ("The track has no such envelope");
        pr.checkpoint();
        std::erase_if (t.envelopes, [&] (auto& e) { return e.target == target; });
        pr.sendAutomation();
        return Api::ok();
    });

    // ---------------------------------------------------------------- LFOs

    api.add ("modulator.get", "The LFOs of a track. params: track, target (optional: volume, pan, plugin:<slot>:<index>)", [self] (const juce::var& p)
    {
        auto& t = self->realTrack (p);
        juce::Array<juce::var> list;
        for (auto& m : t.modulators)
            if (! Api::has (p, "target") || m.target == Api::str (p, "target"))
                list.add (modulatorJson (m));
        return juce::var (list);
    });

    api.add ("modulator.set", "Makes or changes the LFO of the volume, the pan or one plugin parameter of a track; it runs while the project plays. params: track, target (\"volume\", \"pan\") or slot + param (index or name), shape (sine, triangle, saw, square, hold), rate (Hz; with sync: beats per cycle), sync (bool), depth (volume: dB 0..24, pan and parameters: 0..1), center (parameters: 0..1, the value it moves around), phase (0..1), on (bool). Instead of the wave another track\'s loudness can move it (louder: further from the centre, up to depth): source (a track id, name or index; \"none\" goes back to the wave), invert (bool: louder moves it the other way, for ducking), attack and release (ms, how fast the level is followed). Only what is given changes",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto target = envelopeTarget (*self, p);
        if (target == "mute")
            throw ApiError ("The mute cannot have an LFO");
        int shape = -1;
        if (Api::has (p, "shape"))
        {
            static const juce::StringArray names { "sine", "triangle", "saw", "square", "hold" };
            shape = names.indexOf (Api::str (p, "shape"));
            if (shape < 0)
                throw ApiError ("shape is sine, triangle, saw, square or hold");
        }
        juce::String source;
        const bool haveSource = Api::has (p, "source");
        if (haveSource)
        {
            const auto named = p["source"].toString().trim();
            if (named.isNotEmpty() && ! named.equalsIgnoreCase ("none"))
            {
                auto& other = self->realTrack (p, "source");
                if (&other == &t)
                    throw ApiError ("A track cannot follow itself");
                source = other.id.toString();
            }
        }
        for (auto key : { "rate", "depth", "center", "phase", "attack", "release" })
            if (Api::has (p, key) && ! std::isfinite (Api::needNum (p, key)))
                throw ApiError (juce::String (key) + " is not a usable number");
        auto it = std::find_if (t.modulators.begin(), t.modulators.end(), [&] (auto& m) { return m.target == target; });
        if (it == t.modulators.end() && t.modulators.size() >= 64)
            throw ApiError ("Too many LFOs on this track");
        pr.checkpoint();
        if (it == t.modulators.end())
        {
            Modulator m;
            m.id = juce::Uuid();
            m.target = target;
            m.name = target == "volume" ? "Volume" : target == "pan" ? "Pan" : envelopeName (*self, t, target);
            m.depth = target == "volume" ? 3.0 : 0.25;
            t.modulators.push_back (std::move (m));
            it = t.modulators.end() - 1;
        }
        auto& m = *it;
        if (shape >= 0)
            m.shape = shape;
        if (haveSource)
            m.source = source;
        m.invert = Api::flag (p, "invert", m.invert);
        m.sync = Api::flag (p, "sync", m.sync);
        m.on = Api::flag (p, "on", m.on);
        auto number = [&] (const char* key, double& field, double lo, double hi)
        {
            if (! Api::has (p, key))
                return;
            field = juce::jlimit (lo, hi, Api::needNum (p, key));
        };
        number ("rate", m.rate, m.minRate(), m.maxRate());
        m.rate = juce::jlimit (m.minRate(), m.maxRate(), m.rate);   // the range follows sync
        number ("depth", m.depth, 0.0, m.maxDepth());
        number ("center", m.center, 0.0, 1.0);
        number ("phase", m.phase, 0.0, 1.0);
        number ("attack", m.attack, 1.0, 2000.0);
        number ("release", m.release, 1.0, 5000.0);
        pr.sendAutomation();
        return modulatorJson (m);
    });

    api.add ("modulator.remove", "Deletes an LFO. params: track, target or slot + param", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& t = self->realTrack (p);
        const auto target = envelopeTarget (*self, p);
        if (std::none_of (t.modulators.begin(), t.modulators.end(), [&] (auto& m) { return m.target == target; }))
            throw ApiError ("The track has no LFO there");
        pr.checkpoint();
        std::erase_if (t.modulators, [&] (auto& m) { return m.target == target; });
        pr.sendAutomation();
        return Api::ok();
    });

    // ---------------------------------------------------------------- undo

    api.add ("edit.undo", "Undoes the last edit. Returns done: false when there is nothing to undo", [self] (const juce::var&)
    {
        return juce::var (Obj().set ("done", self->app.project.undo()));
    });

    api.add ("edit.redo", "Redoes what was undone. Returns done: false when there is nothing to redo", [self] (const juce::var&)
    {
        return juce::var (Obj().set ("done", self->app.project.redo()));
    });
}
}
