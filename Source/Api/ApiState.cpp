#include "Api.h"
#include "Ui/Theme.h"
#include "Ui/PitchEditor.h"
#include "Ui/TroubleSpotWindow.h"

namespace daw
{
using apijson::Obj;

namespace
{
juce::var masterSendsJson (const Project& pr)
{
    juce::Array<juce::var> list;
    for (auto& s : pr.masterSends)
        list.add (apijson::sendJson (s));
    return list;
}

juce::var markerJson (const Marker& m, int index)
{
    return juce::var (Obj().set ("id", m.id.toString()).set ("index", index).set ("name", m.name).set ("time", m.time)
                          .set ("end", m.isRegion() ? juce::var (m.end) : juce::var()).set ("isRegion", m.isRegion()));
}

juce::var tempoMarkerJson (const TempoMarker& m, int index)
{
    return juce::var (Obj().set ("index", index).set ("time", m.time).set ("bpm", m.bpm).set ("num", m.num).set ("den", m.den).set ("glide", m.glide).set ("groups", m.groups));
}

bool validDen (int den) { return den == 1 || den == 2 || den == 4 || den == 8 || den == 16 || den == 32; }

// The time of a bar and beat (both counted from 1, the beat may have a fraction) and the other way round, following the tempo map
double barsToSeconds (const Project& p, double bar, double beat)
{
    const double b0 = bar - 1.0;
    const auto segments = p.tempoSegments();
    const TempoSegment* seg = &segments.front();
    for (auto& s : segments)
        if (s.joined ? (double) (s.firstBar * s.num + s.firstBeat) <= b0 * s.num + beat - 1.0 + 1.0e-9 : (double) s.firstBar <= b0)
            seg = &s;
    return seg->start + ((b0 - (double) seg->firstBar) * seg->num + (beat - 1.0) - seg->firstBeat) * seg->secondsPerBeat();
}

juce::var secondsToBars (const Project& p, double seconds)
{
    const auto seg = p.tempoAt (seconds);
    const double beats = juce::jmax (0.0, seconds - seg.barOrigin()) / seg.secondsPerBeat();
    const double bars = std::floor (beats / seg.num);
    return juce::var (Obj().set ("bar", (int) (seg.firstBar + (juce::int64) bars) + 1).set ("beat", beats - bars * seg.num + 1.0));
}

Marker& findMarker (Project& p, const juce::var& v)
{
    if (v.isInt() || v.isInt64() || v.isDouble())
    {
        const int i = (int) v;
        if (i < 0 || i >= (int) p.markers.size())
            throw ApiError ("No marker with index " + juce::String (i));
        return p.markers[(size_t) i];
    }
    const auto s = v.toString().trim();
    for (auto& m : p.markers)
        if (m.id.toString() == s.toLowerCase())
            return m;
    Marker* found = nullptr;
    for (auto& m : p.markers)
        if (m.name.equalsIgnoreCase (s))
        {
            if (found != nullptr)
                throw ApiError ("More than one marker is named \"" + s + "\"; use its id");
            found = &m;
        }
    if (found == nullptr)
        throw ApiError ("No marker \"" + s + "\"");
    return *found;
}

void sortMarkers (Project& p)
{
    std::sort (p.markers.begin(), p.markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
}
}

void registerStateMethods (Api& api)
{
    auto* self = &api;

    auto transportJson = [self]
    {
        auto& e = *self->app.engine;
        auto& p = self->app.project;
        return juce::var (Obj().set ("position", e.getPositionSeconds()).set ("playing", e.isPlaying()).set ("recording", e.isRecording())
                              .set ("sampleRate", e.getSampleRate()).set ("bars", secondsToBars (p, e.getPositionSeconds()))
                              .set ("loop", juce::var (Obj().set ("on", p.loopOn).set ("start", p.loopStart).set ("end", p.loopEnd)))
                              .set ("punch", juce::var (Obj().set ("on", p.punchOn).set ("start", p.punchStart).set ("end", p.punchEnd)))
                              .set ("length", p.length()));
    };
    auto selectionJson = [self]
    {
        auto& a = self->app;
        juce::Array<juce::var> clips;
        for (auto& id : a.selectedClips)
            clips.add (id.toString());
        return juce::var (Obj().set ("clips", clips).set ("track", a.selectedTrack.isNull() ? juce::var() : juce::var (a.selectedTrack.toString()))
                              .set ("timeStart", a.selStart).set ("timeEnd", a.selEnd));
    };

    // ---------------------------------------------------------------- the project

    api.add ("project.get", "The whole project: settings, tempo map, markers, tracks (with plugins, sends, envelopes, clips), transport and selection. params: clips (default true), notes (include the notes of MIDI clips, default false)",
             [self, transportJson, selectionJson] (const juce::var& p)
    {
        auto& a = self->app;
        auto& pr = a.project;
        const bool clips = Api::flag (p, "clips", true), notes = Api::flag (p, "notes", false);
        Obj o;
        o.set ("name", pr.name).set ("folder", pr.folder.getFullPathName()).set ("bpm", pr.bpm)
            .set ("timeSignature", juce::var (Obj().set ("num", pr.timeSigNum).set ("den", pr.timeSigDen)))
            .set ("masterDb", (double) pr.masterDb).set ("masterOut", pr.masterOut).set ("masterSends", masterSendsJson (pr))
            .set ("loop", juce::var (Obj().set ("on", pr.loopOn).set ("start", pr.loopStart).set ("end", pr.loopEnd)))
            .set ("punch", juce::var (Obj().set ("on", pr.punchOn).set ("start", pr.punchStart).set ("end", pr.punchEnd)))
            .set ("snap", pr.snap).set ("grid", pr.gridDiv).set ("polySignature", juce::var (Obj().set ("num", pr.polyNum).set ("den", pr.polyDen))).set ("metronome", pr.metronome).set ("monitor", pr.monitor).set ("ripple", pr.rippleMode)
            .set ("countInBars", pr.countInBars)
            .set ("click", juce::var (Obj().set ("sound", pr.clickSound).set ("db", (double) pr.clickDb).set ("accent", pr.clickAccent).set ("out", pr.clickOut).set ("groups", pr.clickGroups).set ("secondSignature", pr.clickPoly).set ("secondGroups", pr.clickPolyGroups).set ("startGroups", pr.startGroups)))
            .set ("length", pr.length());
        juce::Array<juce::var> eq;
        for (auto& b : pr.masterEq)
            eq.add (juce::var (Obj().set ("freq", (double) b.freq).set ("gainDb", (double) b.gainDb).set ("q", (double) b.q)));
        o.set ("masterEq", eq);
        juce::Array<juce::var> master;
        for (auto& s : pr.masterTrack.plugins)
            master.add (apijson::slotJson (s, a.engine.get()));
        o.set ("masterPlugins", master);
        juce::Array<juce::var> tempo, markers, tracks;
        for (size_t i = 0; i < pr.tempoMarkers.size(); ++i)
            tempo.add (tempoMarkerJson (pr.tempoMarkers[i], (int) i));
        for (size_t i = 0; i < pr.markers.size(); ++i)
            markers.add (markerJson (pr.markers[i], (int) i));
        for (size_t i = 0; i < pr.tracks.size(); ++i)
            tracks.add (apijson::trackJson (pr, *pr.tracks[i], (int) i, a.engine.get(), clips, notes));
        o.set ("tempoMarkers", tempo).set ("markers", markers).set ("tracks", tracks)
            .set ("transport", transportJson()).set ("selection", selectionJson());
        return juce::var (o);
    });

    api.add ("project.set", "Project settings (any of): name, bpm, timeSigNum, timeSigDen, masterDb, masterOut, loop (bool), loopStart, loopEnd, punch (bool: record only from punchStart to punchEnd, the rest plays), punchStart, punchEnd, snap, grid (timeline grid 1/N: 2, 4, 8, 16, 32, 64; 0 follows the zoom), polyNum (a second time signature laid over the first: beats per bar 1..32, 0 off) and polyDen (1, 2, 4, 8, 16, 32), metronome, monitor, ripple (0 off, 1 track, 2 all tracks), countInBars (0..8), clickSound (0 beep, 1 click), clickDb, clickAccent, clickOut (the first output channel, from 0, of the click's own pair; -1 with the master), clickGroups (accents inside the bar, such as \"2+2+3, 3+2\"; the one that fills a bar is used), clickSecondSignature (the metronome plays the beats of the second time signature too), clickSecondGroups (its accents, as clickGroups), startGroups (the accents from time 0 to the first tempo change, before clickGroups)",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const bool arrangement = Api::has (p, "bpm") || Api::has (p, "timeSigNum") || Api::has (p, "timeSigDen")
                                 || Api::has (p, "loop") || Api::has (p, "loopStart") || Api::has (p, "loopEnd");
        if (arrangement)
            pr.checkpoint();
        if (Api::has (p, "name"))
            pr.name = Api::str (p, "name");
        if (Api::has (p, "bpm"))
            pr.bpm = juce::jlimit (20.0, 400.0, Api::num (p, "bpm", pr.bpm));
        if (Api::has (p, "timeSigNum"))
            pr.timeSigNum = juce::jlimit (1, 32, Api::integer (p, "timeSigNum", pr.timeSigNum));
        if (Api::has (p, "timeSigDen"))
        {
            const int den = Api::integer (p, "timeSigDen", pr.timeSigDen);
            if (! validDen (den))
                throw ApiError ("timeSigDen must be 1, 2, 4, 8, 16 or 32");
            pr.timeSigDen = den;
        }
        if (Api::has (p, "loop"))
            pr.loopOn = Api::flag (p, "loop", pr.loopOn);
        if (Api::has (p, "loopStart"))
            pr.loopStart = juce::jmax (0.0, Api::num (p, "loopStart", pr.loopStart));
        if (Api::has (p, "loopEnd"))
            pr.loopEnd = juce::jmax (0.0, Api::num (p, "loopEnd", pr.loopEnd));
        if (pr.loopEnd <= pr.loopStart && pr.loopOn)
            throw ApiError ("The loop must end after it starts");
        if (Api::has (p, "punch"))
            pr.punchOn = Api::flag (p, "punch", pr.punchOn);
        if (Api::has (p, "punchStart"))
            pr.punchStart = juce::jmax (0.0, Api::num (p, "punchStart", pr.punchStart));
        if (Api::has (p, "punchEnd"))
            pr.punchEnd = juce::jmax (0.0, Api::num (p, "punchEnd", pr.punchEnd));
        if (pr.punchOn && pr.punchEnd <= pr.punchStart)
            throw ApiError ("The punch must end after it starts");
        if (Api::has (p, "snap"))
            pr.snap = Api::flag (p, "snap", pr.snap);
        if (Api::has (p, "grid"))
        {
            const int div = Api::integer (p, "grid", pr.gridDiv);
            if (! Project::isGridDiv (div))
                throw ApiError ("grid must be 0, 2, 4, 8, 16, 32 or 64");
            pr.gridDiv = div;
        }
        if (Api::has (p, "polyNum"))
            pr.polyNum = juce::jlimit (0, 32, Api::integer (p, "polyNum", pr.polyNum));
        if (Api::has (p, "polyDen"))
        {
            const int den = Api::integer (p, "polyDen", pr.polyDen);
            if (! validDen (den))
                throw ApiError ("polyDen must be 1, 2, 4, 8, 16 or 32");
            pr.polyDen = den;
        }
        if (Api::has (p, "metronome"))
            pr.metronome = Api::flag (p, "metronome", pr.metronome);
        if (Api::has (p, "monitor"))
            pr.monitor = Api::flag (p, "monitor", pr.monitor);
        if (Api::has (p, "ripple"))
            pr.rippleMode = juce::jlimit (0, 2, Api::integer (p, "ripple", pr.rippleMode));
        if (Api::has (p, "countInBars"))
            pr.countInBars = juce::jlimit (0, 8, Api::integer (p, "countInBars", pr.countInBars));
        if (Api::has (p, "clickSound"))
            pr.clickSound = juce::jlimit (0, 1, Api::integer (p, "clickSound", pr.clickSound));
        if (Api::has (p, "clickDb"))
            pr.clickDb = (float) juce::jlimit (-40.0, 0.0, Api::num (p, "clickDb", pr.clickDb));
        if (Api::has (p, "clickAccent"))
            pr.clickAccent = Api::flag (p, "clickAccent", pr.clickAccent);
        if (Api::has (p, "clickOut"))
            pr.clickOut = juce::jlimit (-1, 62, Api::integer (p, "clickOut", pr.clickOut));
        if (Api::has (p, "clickGroups"))
            pr.clickGroups = Api::str (p, "clickGroups");
        if (Api::has (p, "clickSecondSignature"))
            pr.clickPoly = Api::flag (p, "clickSecondSignature", pr.clickPoly);
        if (Api::has (p, "clickSecondGroups"))
            pr.clickPolyGroups = Api::str (p, "clickSecondGroups");
        if (Api::has (p, "startGroups"))
            pr.startGroups = Api::str (p, "startGroups");
        const bool mix = Api::has (p, "masterDb") || Api::has (p, "masterOut");
        if (Api::has (p, "masterDb"))
            pr.masterDb = (float) juce::jlimit (-60.0, 12.0, Api::num (p, "masterDb", pr.masterDb));
        if (Api::has (p, "masterOut"))
            pr.masterOut = juce::jlimit (0, 62, Api::integer (p, "masterOut", pr.masterOut));
        pr.sendSettings();
        if (mix)
        {
            pr.sendMix();
            pr.sendStructure();
        }
        return Api::ok();
    });

    // ---------------------------------------------------------------- transport

    api.add ("transport.get", "Position, playing, recording, loop", [transportJson] (const juce::var&) { return transportJson(); });

    api.add ("transport.play", "Starts playing. params: from (seconds; where to start, default where it is)", [self, transportJson] (const juce::var& p)
    {
        auto& e = *self->app.engine;
        if (Api::has (p, "from"))
            e.setPosition (juce::jmax (0.0, Api::num (p, "from", 0.0)));
        if (! e.isPlaying())
            e.togglePlay();
        return transportJson();
    });

    api.add ("transport.stop", "Stops playing or recording. params: to (seconds; move the position there afterwards)", [self, transportJson] (const juce::var& p)
    {
        auto& e = *self->app.engine;
        e.stop();
        if (Api::has (p, "to"))
            e.setPosition (juce::jmax (0.0, Api::num (p, "to", 0.0)));
        return transportJson();
    });

    api.add ("transport.seek", "Moves the position. params: seconds, or bar and beat (counted from 1)", [self, transportJson] (const juce::var& p)
    {
        const double t = Api::has (p, "bar") ? barsToSeconds (self->app.project, Api::needNum (p, "bar"), Api::num (p, "beat", 1.0)) : Api::needNum (p, "seconds");
        self->app.engine->setPosition (juce::jmax (0.0, t));
        return transportJson();
    });

    api.add ("transport.record", "Starts recording on the armed tracks (arm them with track.set armed:true)", [self, transportJson] (const juce::var&)
    {
        if (! self->app.engine->startRecording())
            throw ApiError ("Arm a track first (track.set with armed: true)");
        return transportJson();
    });

    api.add ("time.convert", "Seconds to bars and back, along the tempo map. params: seconds, or bar and beat (from 1)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const double t = Api::has (p, "bar") ? barsToSeconds (pr, Api::needNum (p, "bar"), Api::num (p, "beat", 1.0)) : Api::needNum (p, "seconds");
        return juce::var (Obj().set ("seconds", t).set ("bars", secondsToBars (pr, t)));
    });

    // ---------------------------------------------------------------- tempo map and markers

    api.add ("tempo.add", "A tempo / time signature change. params: time (seconds, above 0), bpm, num and den (default the project's), groups (accents inside the bar from here on, such as \"3+2+2\"; default the project's clickGroups)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const int den = Api::integer (p, "den", pr.timeSigDen);
        if (! validDen (den))
            throw ApiError ("den must be 1, 2, 4, 8, 16 or 32");
        const int num = juce::jlimit (1, 32, Api::integer (p, "num", pr.timeSigNum));
        const auto groups = Api::str (p, "groups");
        if (groups.isNotEmpty() && ! Project::beatGroups (groups, num))
            throw ApiError ("groups must add up to num");
        pr.checkpoint();
        pr.tempoMarkers.push_back ({ juce::jmax (0.001, Api::needNum (p, "time")), juce::jlimit (20.0, 400.0, Api::needNum (p, "bpm")),
                                     num, den, false, groups });
        std::sort (pr.tempoMarkers.begin(), pr.tempoMarkers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
        pr.sendSettings();
        return Api::ok();
    });

    api.add ("tempo.remove", "Removes a tempo change. params: index (as project.get lists them), or all: true", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        pr.checkpoint();
        if (Api::flag (p, "all", false))
            pr.tempoMarkers.clear();
        else
        {
            const int i = Api::integer (p, "index", -1);
            if (i < 0 || i >= (int) pr.tempoMarkers.size())
                throw ApiError ("No tempo change with this index");
            pr.tempoMarkers.erase (pr.tempoMarkers.begin() + i);
        }
        pr.sendSettings();
        return Api::ok();
    });

    api.add ("tempo.glide", "A gradual tempo change: from the bar line nearest to `from` to the one nearest to `to` the tempo moves to bpm, a step every beat, and stays there. params: from, to (seconds), bpm, clips (\"stay\", \"move\": keep their bars and beats, or \"stretch\": the audio too; default \"move\")", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const auto clips = Api::str (p, "clips", "move");
        if (clips != "stay" && clips != "move" && clips != "stretch")
            throw ApiError ("clips must be stay, move or stretch");
        if (! pr.glideTempo (pr.nearestBarLine (Api::needNum (p, "from")), pr.nearestBarLine (Api::needNum (p, "to")), juce::jlimit (20.0, 400.0, Api::needNum (p, "bpm")),
                             clips == "stay" ? 0 : clips == "move" ? 1 : 2))
            throw ApiError ("The range must be at least a bar long, with one tempo that differs from bpm");
        return Api::ok();
    });

    api.add ("tempo.follow", "After changing the tempo from `from` to `to` (default the end) by `factor` (old bpm / new bpm), moves what comes after with it, keeping bars and beats. params: from, to, factor, stretchAudio (default false)",
             [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const double factor = Api::needNum (p, "factor");
        if (factor < 0.1 || factor > 10.0)
            throw ApiError ("factor must be between 0.1 and 10");
        pr.checkpoint();
        pr.followTempo (Api::needNum (p, "from"), Api::num (p, "to", 1.0e12), factor, Api::flag (p, "stretchAudio", false));
        pr.sendClips();
        pr.sendSettings();
        return Api::ok();
    });

    api.add ("marker.add", "A marker, or a region when `end` is given. params: time, end (optional), name (optional). Returns the marker", [self] (const juce::var& p)
    {
        auto& a = self->app;
        auto& pr = a.project;
        const double time = juce::jmax (0.0, Api::needNum (p, "time")), end = Api::num (p, "end", 0.0);
        if (end != 0.0 && end <= time)
            throw ApiError ("end must be after time");
        pr.checkpoint();
        Marker m { juce::Uuid(), time, end, Api::str (p, "name", (end > time ? "Region " : "Marker ") + juce::String ((int) pr.markers.size() + 1)) };
        pr.markers.push_back (m);
        sortMarkers (pr);
        pr.sendSettings();
        for (size_t i = 0; i < pr.markers.size(); ++i)
            if (pr.markers[i].id == m.id)
                return markerJson (pr.markers[i], (int) i);
        return Api::ok();
    });

    api.add ("marker.set", "Edits a marker. params: marker (id, index or name), time, end (0 makes it a plain marker), name", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        auto& m = findMarker (pr, p["marker"]);
        pr.checkpoint();
        if (Api::has (p, "time"))
            m.time = juce::jmax (0.0, Api::num (p, "time", m.time));
        if (Api::has (p, "end"))
            m.end = juce::jmax (0.0, Api::num (p, "end", m.end));
        if (Api::has (p, "name"))
            m.name = Api::str (p, "name");
        if (m.end != 0.0 && m.end <= m.time)
            m.end = 0.0;
        sortMarkers (pr);
        pr.sendSettings();
        return Api::ok();
    });

    api.add ("marker.remove", "Deletes a marker. params: marker (id, index or name)", [self] (const juce::var& p)
    {
        auto& pr = self->app.project;
        const auto id = findMarker (pr, p["marker"]).id;
        pr.checkpoint();
        std::erase_if (pr.markers, [&] (auto& m) { return m.id == id; });
        pr.sendSettings();
        return Api::ok();
    });

    api.add ("marker.goTo", "Moves the position to a marker, or to the next / previous marker edge. params: marker (id, index or name), or direction (\"next\" or \"previous\")",
             [self, transportJson] (const juce::var& p)
    {
        auto& a = self->app;
        if (Api::has (p, "marker"))
            a.engine->setPosition (findMarker (a.project, p["marker"]).time);
        else
        {
            const auto d = Api::str (p, "direction");
            if (d != "next" && d != "previous")
                throw ApiError ("Give marker, or direction: \"next\" or \"previous\"");
            a.goToMarker (d == "next");
        }
        return transportJson();
    });

    // ---------------------------------------------------------------- selection

    api.add ("selection.get", "The selected clips, the working track and the time selection", [selectionJson] (const juce::var&) { return selectionJson(); });

    api.add ("selection.set", "params (any of): clips (list of ids), track, timeStart and timeEnd (the time selection; equal values clear it)", [self, selectionJson] (const juce::var& p)
    {
        auto& a = self->app;
        if (Api::has (p, "clips"))
        {
            std::vector<juce::Uuid> ids;
            if (auto* list = p["clips"].getArray())
                for (auto& v : *list)
                    ids.push_back (self->clipFrom (v).id);
            else
                ids.push_back (self->clipFrom (p["clips"]).id);
            a.selectedClips = ids;
        }
        if (Api::has (p, "track"))
            a.selectedTrack = self->track (p).id;
        if (Api::has (p, "timeStart") || Api::has (p, "timeEnd"))
        {
            a.selStart = juce::jmax (0.0, Api::num (p, "timeStart", a.selStart));
            a.selEnd = juce::jmax (0.0, Api::num (p, "timeEnd", a.selEnd));
        }
        a.selectionChanged.sendChangeMessage();
        return selectionJson();
    });

    api.add ("selection.clear", "Selects nothing", [self, selectionJson] (const juce::var&)
    {
        self->app.selectedClips.clear();
        self->app.selStart = self->app.selEnd = 0.0;
        self->app.selectionChanged.sendChangeMessage();
        return selectionJson();
    });

    // ---------------------------------------------------------------- sessions

    api.add ("session.info", "The open session: folder, file, name, length", [self] (const juce::var&)
    {
        auto& pr = self->app.project;
        return juce::var (Obj().set ("name", pr.name).set ("folder", pr.folder.getFullPathName()).set ("file", pr.projectFile().getFullPathName())
                              .set ("saved", pr.projectFile().existsAsFile()).set ("sessionsRoot", Project::sessionsRoot().getFullPathName())
                              .set ("length", pr.length()).set ("song", pr.parentSession().getFullPathName()));
    });

    const auto trackIds = [self] (const juce::var& p)   // params track, or tracks
    {
        std::vector<juce::Uuid> ids;
        if (auto* list = p["tracks"].getArray(); list != nullptr && ! list->isEmpty())
        {
            for (auto& one : *list)
                ids.push_back (self->trackFrom (one).id);
        }
        else
            ids.push_back (self->realTrack (p).id);
        return ids;
    };

    api.add ("subproject.create", "Moves tracks (with the tracks inside them) to a subproject: a session of their own in the song's folder, which plays in the song as one clip. The song must be saved. Returns the connections to other tracks that were cut. params: track, or tracks (a list), name, dryRun (true: only tells what would be cut)",
             [self, trackIds] (const juce::var& p)
    {
        const auto ids = trackIds (p);
        const auto plan = self->app.planSubproject (ids);
        if (plan.error.isNotEmpty())
            throw ApiError (plan.error);
        juce::Array<juce::var> cut;
        for (auto& line : plan.cut)
            cut.add (line);
        Obj o;
        o.set ("cut", cut);
        if (! (bool) p["dryRun"])
        {
            if (const auto error = self->app.makeSubproject (ids, Api::needStr (p, "name")); error.isNotEmpty())
                throw ApiError (error);
            for (auto& t : self->app.project.tracks)
                if (t->id == self->app.selectedTrack)
                    o.set ("track", t->id.toString()).set ("clip", t->clips.front().id.toString());
        }
        return juce::var (o);
    });

    api.add ("subproject.open", "Opens the subproject behind a clip in place of the song (clips tell it in `subproject`). params: clip", [self] (const juce::var& p)
    {
        if (const auto error = self->app.openSubproject (self->clip (p).id); error.isNotEmpty())
            throw ApiError (error);
        return juce::var (Obj().set ("name", self->app.project.name).set ("song", self->app.project.parentSession().getFullPathName()));
    });

    api.add ("subproject.close", "Goes back to the song. A subproject that changed is rendered first and its clips are updated; warning says why not", [self] (const juce::var&)
    {
        if (self->app.project.parentSession() == juce::File())
            throw ApiError ("The open session is not a subproject");
        const auto warning = self->app.closeSubproject();
        if (self->app.project.parentSession() != juce::File())
            throw ApiError (warning);
        return juce::var (Obj().set ("name", self->app.project.name).set ("warning", warning));
    });

    api.add ("session.save", "Saves the session (the plugin states too)", [self] (const juce::var&)
    {
        if (self->app.project.tracks.empty())
            throw ApiError ("An empty session is not saved; add a track first");
        self->app.saveNow();
        return juce::var (Obj().set ("file", self->app.project.projectFile().getFullPathName()));
    });

    api.add ("session.saveAs", "Saves the session into a new folder and goes on there. params: name (under the sessions folder) or folder",
             [self] (const juce::var& p)
    {
        const auto target = Api::has (p, "folder") ? self->file (p, "folder")
                                                   : Project::sessionsRoot().getChildFile (juce::File::createLegalFileName (Api::needStr (p, "name")));
        if (const auto error = self->app.saveAs (target); error.isNotEmpty())
            throw ApiError (error);
        return juce::var (Obj().set ("name", self->app.project.name).set ("folder", self->app.project.folder.getFullPathName()));
    });

    api.add ("session.rename", "Gives the session a human name, moving its folder. params: name", [self] (const juce::var& p)
    {
        if (! self->app.project.rename (Api::needStr (p, "name")))
            throw ApiError ("Couldn't rename the session");
        self->app.saveNow();
        return juce::var (Obj().set ("name", self->app.project.name).set ("folder", self->app.project.folder.getFullPathName()));
    });

    api.add ("session.new", "Saves the open session and starts a new empty one", [self] (const juce::var&)
    {
        self->app.newSession();
        return juce::var (Obj().set ("folder", self->app.project.folder.getFullPathName()));
    });

    api.add ("session.open", "Opens a session. params: file (a session.redwing, a backup, or a .redwingz package)", [self] (const juce::var& p)
    {
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        if (! self->app.openSession (f))
            throw ApiError ("Cannot open " + f.getFileName());
        return juce::var (Obj().set ("name", self->app.project.name).set ("folder", self->app.project.folder.getFullPathName()));
    });

    api.add ("session.package", "Packs the session with its media into one .redwingz file. params: file", [self] (const juce::var& p)
    {
        const auto error = self->app.savePackage (self->file (p));
        if (error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("session.list", "The sessions in the sessions folder, newest first. params: limit (default 30)", [self] (const juce::var& p)
    {
        auto dirs = Project::sessionsRoot().findChildFiles (juce::File::findDirectories, false);
        struct Item { juce::File file; juce::Time time; };
        std::vector<Item> items;
        for (auto& d : dirs)
            if (auto f = d.getChildFile ("session.redwing"); f.existsAsFile())
                items.push_back ({ f, f.getLastModificationTime() });
        std::sort (items.begin(), items.end(), [] (auto& a, auto& b) { return a.time > b.time; });
        juce::Array<juce::var> list;
        for (size_t i = 0; i < items.size() && (int) i < Api::integer (p, "limit", 30); ++i)
            list.add (juce::var (Obj().set ("name", items[i].file.getParentDirectory().getFileName()).set ("file", items[i].file.getFullPathName())
                                      .set ("modified", items[i].time.toISO8601 (true))));
        return juce::var (list);
    });

    api.add ("session.backups", "The automatic backups of the open session, newest first (open one with session.open)", [self] (const juce::var&)
    {
        auto files = self->app.project.folder.getChildFile ("Backups").findChildFiles (juce::File::findFiles, false, "*.redwing");
        std::sort (files.begin(), files.end(), [] (auto& a, auto& b) { return a.getFileName() > b.getFileName(); });
        juce::Array<juce::var> list;
        for (auto& f : files)
            list.add (juce::var (Obj().set ("file", f.getFullPathName()).set ("modified", f.getLastModificationTime().toISO8601 (true))));
        return juce::var (list);
    });

    api.add ("template.list", "The track templates: the factory ones and the saved ones", [] (const juce::var&)
    {
        juce::Array<juce::var> list;
        for (auto& name : AppState::factoryTemplates())
            list.add (juce::var (Obj().set ("name", name).set ("factory", true)));
        for (auto& f : AppState::templatesFolder().findChildFiles (juce::File::findFiles, false, "*.aptrack"))
            list.add (juce::var (Obj().set ("name", f.getFileNameWithoutExtension()).set ("file", f.getFullPathName())));
        return juce::var (list);
    });

    api.add ("template.save", "Saves tracks with their plugins (and their states) and the routing between them as a template. params: track, or tracks (a list), name", [self, trackIds] (const juce::var& p)
    {
        const auto ids = trackIds (p);
        const auto error = self->app.saveTrackTemplate (ids, Api::needStr (p, "name"));
        if (error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("template.add", "A new track from a template. params: name (as template.list gives it) or file", [self] (const juce::var& p)
    {
        auto& a = self->app;
        juce::File f = Api::has (p, "file") ? self->file (p) : AppState::templatesFolder().getChildFile (juce::File::createLegalFileName (Api::needStr (p, "name")) + ".aptrack");
        const auto factory = ! Api::has (p, "file") && AppState::factoryTemplates().contains (Api::needStr (p, "name"));
        if (! factory && ! f.existsAsFile())
            throw ApiError ("No such template");
        const auto before = a.project.tracks.size();
        if (factory)
            a.addFactoryTemplate (Api::needStr (p, "name"));
        else
            a.addTrackFromTemplate (f);
        if (a.project.tracks.size() == before)
            throw ApiError (factory ? "The template's plugins are not found: plugin.scan" : "Cannot read the template");
        return apijson::trackJson (a.project, *a.project.tracks.back(), (int) a.project.tracks.size() - 1, a.engine.get(), false, false);
    });

    api.add ("chain.list", "The saved FX chains", [] (const juce::var&)
    {
        juce::Array<juce::var> list;
        for (auto& f : AppState::chainsFolder().findChildFiles (juce::File::findFiles, false, "*.apchain"))
            list.add (juce::var (Obj().set ("name", f.getFileNameWithoutExtension()).set ("file", f.getFullPathName())));
        return juce::var (list);
    });

    api.add ("chain.save", "Saves the plugins of a track (or the master) with their states as an FX chain. params: track (or \"master\"), name", [self] (const juce::var& p)
    {
        const auto error = self->app.saveChain (self->track (p).id, Api::needStr (p, "name"));
        if (error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    api.add ("chain.load", "Adds the plugins of an FX chain at the end of a track's chain (or the master's). params: track (or \"master\"), name (as chain.list gives it) or file", [self] (const juce::var& p)
    {
        auto& t = self->track (p);
        const auto f = Api::has (p, "file") ? self->file (p) : AppState::chainsFolder().getChildFile (juce::File::createLegalFileName (Api::needStr (p, "name")) + ".apchain");
        if (! f.existsAsFile())
            throw ApiError ("No such chain");
        const auto error = self->app.loadChain (t.id, f);
        if (error.isNotEmpty())
            throw ApiError (error);
        return Api::ok();
    });

    // ---------------------------------------------------------------- branches

    auto branchOf = [self] (const juce::var& p, const char* key = "branch") -> const Project::Branch&
    {
        const auto want = Api::needStr (p, key);
        for (auto& b : self->app.project.branches)
            if (b.name == want || b.id.toString() == want)
                return b;
        throw ApiError ("No such branch: branch.list");
    };
    auto branchJson = [self] (const Project::Branch& b)
    {
        return juce::var (Obj().set ("id", b.id.toString()).set ("name", b.name).set ("current", b.id == self->app.project.currentBranch));
    };

    api.add ("branch.list", "The branches of the project (empty until the first branch.create); the current one is marked", [self, branchJson] (const juce::var&)
    {
        juce::Array<juce::var> list;
        for (auto& b : self->app.project.branches)
            list.add (branchJson (b));
        return juce::var (list);
    });

    api.add ("branch.create", "Copies the arrangement (tracks with clips, plugins and mix, markers, tempo) into a new branch and goes to it. The first call also makes \"Main\" of what was there. params: name (optional)",
             [self, branchJson] (const juce::var& p)
    {
        const auto id = self->app.createBranch (Api::has (p, "name") ? Api::needStr (p, "name") : juce::String());
        for (auto& b : self->app.project.branches)
            if (b.id == id)
                return branchJson (b);
        throw ApiError ("Could not make the branch");
    });

    api.add ("branch.switch", "Goes to another branch; the master ducks for a moment, the undo history is cleared. params: branch (name or id)", [self, branchOf] (const juce::var& p)
    {
        self->app.switchBranch (branchOf (p).id);
        return Api::ok();
    });

    api.add ("branch.rename", "params: branch (name or id), name", [self, branchOf] (const juce::var& p)
    {
        if (! self->app.project.renameBranch (branchOf (p).id, Api::needStr (p, "name")))
            throw ApiError ("The name is empty");
        return Api::ok();
    });

    api.add ("branch.delete", "Deletes a branch other than the current one. params: branch (name or id)", [self, branchOf] (const juce::var& p)
    {
        if (! self->app.project.deleteBranch (branchOf (p).id))
            throw ApiError ("The current branch cannot be deleted");
        return Api::ok();
    });

    api.add ("branch.merge", "Takes a track's parts from another branch into this one (a track deleted here comes back). params: branch (name or id), track (name or id as in that branch), parts (a list of \"clips\", \"chain\", \"mix\"; default all). One undo step",
             [self, branchOf] (const juce::var& p)
    {
        const auto& from = branchOf (p);
        const auto want = Api::needStr (p, "track");
        juce::Uuid track;
        if (auto* ts = from.data["tracks"].getArray())
            for (auto& tv : *ts)
                if (tv["name"].toString() == want || tv["id"].toString() == want)
                    track = juce::Uuid (tv["id"].toString());
        if (track.isNull())
            throw ApiError ("That branch has no such track");
        int parts = 0;
        if (auto* list = p["parts"].getArray())
            for (auto& v : *list)
                parts |= v.toString() == "clips" ? Project::mergeClips : v.toString() == "chain" ? Project::mergeChain : v.toString() == "mix" ? Project::mergeMix : 0;
        else
            parts = Project::mergeClips | Project::mergeChain | Project::mergeMix;
        if (parts == 0)
            throw ApiError ("parts must name clips, chain or mix");
        if (! self->app.mergeBranch (from.id, track, parts))
            throw ApiError ("Cannot merge from the current branch");
        return Api::ok();
    });

    // ---------------------------------------------------------------- render and files

    api.add ("render", "Renders the project to a .wav, .flac or .mp3. params: file (full path), start, end (seconds; 0 = to the end), region (a marker, instead of start and end), sampleRate (0 = the device's), bits (16, 24, 32; a .flac gets at most 24), stems (one file per track)",
             [self] (const juce::var& p)
    {
        auto& a = self->app;
        AppState::RenderSettings s;
        const auto out = self->file (p);
        if (! out.hasFileExtension ("wav;flac;mp3"))
            throw ApiError ("file must end in .wav, .flac or .mp3");
        out.getParentDirectory().createDirectory();
        if (Api::has (p, "region"))
        {
            const auto& m = findMarker (a.project, p["region"]);
            if (! m.isRegion())
                throw ApiError ("That marker is not a region");
            s.start = m.time;
            s.end = m.end;
        }
        else
        {
            s.start = Api::num (p, "start", 0.0);
            s.end = Api::num (p, "end", 0.0);
        }
        s.sampleRate = Api::num (p, "sampleRate", 0.0);
        s.bits = Api::integer (p, "bits", 24);
        if (s.bits != 16 && s.bits != 24 && s.bits != 32)
            throw ApiError ("bits must be 16, 24 or 32");
        s.stems = Api::flag (p, "stems", false);
        if (a.project.length() <= 0.0)
            throw ApiError ("The project is empty");
        self->waitForMedia();
        bool ok = false;
        float peak = 0.0f;
        juce::String error;
        a.renderMix (out, s, [&] (bool done, float pk, const juce::String& e) { ok = done; peak = pk; error = e; });
        if (! ok)
            throw ApiError (error.isEmpty() ? "The render failed" : error);
        juce::Array<juce::var> files;
        if (s.stems)
        {
            for (auto& f : out.getParentDirectory().findChildFiles (juce::File::findFiles, false, out.getFileNameWithoutExtension() + " - *" + out.getFileExtension()))
                files.add (f.getFullPathName());
        }
        else
            files.add (out.getFullPathName());
        return juce::var (Obj().set ("files", files).set ("peakDb", (double) juce::Decibels::gainToDecibels (peak, -120.0f)));
    });

    api.add ("file.analyze", "Measures an audio file: peak, loudness (LUFS), crest, stereo correlation, clipping, energy per band. params: file, start and end (seconds, optional)",
             [self] (const juce::var& p)
    {
        auto& media = self->app.media;
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        std::unique_ptr<juce::AudioFormatReader> reader (media.formatManager().createReaderFor (f));
        if (reader == nullptr || reader->sampleRate <= 0.0)
            throw ApiError ("Cannot read " + f.getFileName());
        const auto first = (juce::int64) (juce::jmax (0.0, Api::num (p, "start", 0.0)) * reader->sampleRate);
        const auto last = Api::has (p, "end") ? (juce::int64) (Api::num (p, "end", 0.0) * reader->sampleRate) : reader->lengthInSamples;
        const int length = (int) juce::jmin (juce::jmax ((juce::int64) 0, juce::jmin (last, reader->lengthInSamples) - first), (juce::int64) (reader->sampleRate * 600.0));
        if (length <= 0)
            throw ApiError ("Nothing to measure in that range");
        juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
        reader->read (&audio, 0, length, first, true, true);
        auto json = apijson::metricsJson (analyzeSignal (audio, reader->sampleRate));
        json.getDynamicObject()->setProperty ("seconds", (double) length / reader->sampleRate);
        json.getDynamicObject()->setProperty ("sampleRate", reader->sampleRate);
        return json;
    });

    api.add ("meters.get", "The loudest meter reading of each track and the master since the last reset (the meters follow what plays). params: reset (default true)",
             [self] (const juce::var& p)
    {
        auto& a = self->app;
        juce::Array<juce::var> tracks;
        for (auto& t : a.project.tracks)
        {
            const float v = self->peakHold.count (t->id.toString()) ? self->peakHold[t->id.toString()] : 0.0f;
            tracks.add (juce::var (Obj().set ("id", t->id.toString()).set ("name", t->name).set ("peakDb", (double) juce::Decibels::gainToDecibels (v, -120.0f))));
        }
        const auto master = (double) juce::Decibels::gainToDecibels (self->masterHold, -120.0f);
        if (Api::flag (p, "reset", true))
        {
            self->peakHold.clear();
            self->masterHold = 0.0f;
        }
        return juce::var (Obj().set ("master", master).set ("tracks", tracks));
    });

    // ---------------------------------------------------------------- the audio device

    api.add ("audio.get", "The audio device in use: name, type, sample rate, buffer size, channels, xruns (dropouts since it was opened), and the error from opening it", [self] (const juce::var&)
    {
        auto& dm = self->app.engine->deviceManager;
        Obj o;
        o.set ("error", self->app.deviceError);
        if (auto* d = dm.getCurrentAudioDevice())
        {
            o.set ("type", d->getTypeName()).set ("name", d->getName()).set ("sampleRate", d->getCurrentSampleRate())
                .set ("bufferSize", d->getCurrentBufferSizeSamples()).set ("inputLatencySamples", d->getInputLatencyInSamples())
                .set ("outputLatencySamples", d->getOutputLatencyInSamples())
                .set ("xruns", dm.getXRunCount());
            juce::Array<juce::var> in, out;
            for (auto& n : d->getInputChannelNames())
                in.add (n);
            for (auto& n : d->getOutputChannelNames())
                out.add (n);
            o.set ("inputs", in).set ("outputs", out);
        }
        else
            o.set ("name", juce::var());
        return juce::var (o);
    });

    api.add ("audio.devices", "The audio device types and their devices", [self] (const juce::var&)
    {
        auto& dm = self->app.engine->deviceManager;
        juce::Array<juce::var> types;
        for (auto* t : dm.getAvailableDeviceTypes())
        {
            t->scanForDevices();
            juce::Array<juce::var> in, out;
            for (auto& n : t->getDeviceNames (true))
                in.add (n);
            for (auto& n : t->getDeviceNames (false))
                out.add (n);
            types.add (juce::var (Obj().set ("type", t->getTypeName()).set ("inputs", in).set ("outputs", out)));
        }
        return juce::var (types);
    });

    api.add ("audio.set", "Changes the audio device. params (any of): type, output, input (device names), sampleRate, bufferSize",
             [self] (const juce::var& p)
    {
        auto& dm = self->app.engine->deviceManager;
        if (Api::has (p, "type"))
            dm.setCurrentAudioDeviceType (Api::str (p, "type"), true);
        auto setup = dm.getAudioDeviceSetup();
        if (Api::has (p, "output"))
            setup.outputDeviceName = Api::str (p, "output");
        if (Api::has (p, "input"))
            setup.inputDeviceName = Api::str (p, "input");
        if (Api::has (p, "sampleRate"))
            setup.sampleRate = Api::num (p, "sampleRate", setup.sampleRate);
        if (Api::has (p, "bufferSize"))
            setup.bufferSize = Api::integer (p, "bufferSize", setup.bufferSize);
        const auto error = dm.setAudioDeviceSetup (setup, true);
        if (error.isNotEmpty())
            throw ApiError (error);
        if (auto device = dm.createStateXml())
        {
            self->app.props.getUserSettings()->setValue ("audioDevice", device.get());
            self->app.props.saveIfNeeded();
        }
        return Api::ok();
    });

    // ---------------------------------------------------------------- the window

    api.add ("ui.troubleSpot", "Opens the Trouble Spot window on a piece of the project. params: from, to (seconds)", [self] (const juce::var& p)
    {
        TroubleSpotWindow::show (self->app, Api::needNum (p, "from"), Api::needNum (p, "to"));
        return Api::ok();
    });

    api.add ("ui.pitchEditor", "Opens the pitch editor for an audio clip and waits until it has found the notes. params: clip", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        if (c.type != Clip::Type::audio)
            throw ApiError ("That is not an audio clip");
        self->waitForMedia();
        PitchEditor::show (self->app, c.id);
        for (int i = 0; i < 100 && ! PitchEditor::ready(); ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        return Api::ok();
    });

    api.add ("ui.screenshot", "A picture of the main window. params: file (full path, default a temp file), window (\"troubleSpot\" or \"pitchEditor\" for that window instead). Returns the path", [self] (const juce::var& p)
    {
        if (! self->hooks.screenshot)
            throw ApiError ("No window");
        const auto window = Api::str (p, "window");
        auto image = window == "troubleSpot" ? TroubleSpotWindow::snapshot() : window == "pitchEditor" ? PitchEditor::snapshot() : self->hooks.screenshot();
        if (! image.isValid())
            throw ApiError ("Cannot take a picture of the window");
        const auto f = Api::has (p, "file") ? self->file (p) : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("redwing-shot-" + juce::String (juce::Time::currentTimeMillis()) + ".png");
        f.deleteFile();
        juce::FileOutputStream out (f);
        if (! out.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, out))
            throw ApiError ("Cannot write " + f.getFullPathName());
        return juce::var (Obj().set ("file", f.getFullPathName()).set ("width", image.getWidth()).set ("height", image.getHeight()));
    });

    api.add ("ui.dock", "Shows a view in the bottom panel. params: dock (\"mixer\", \"roll\", \"routing\", \"keyboard\", \"hidden\"); without it, tells what the panel shows",
             [self] (const juce::var& p)
    {
        if (Api::has (p, "dock"))
        {
            const auto d = Api::str (p, "dock");
            if (d != "mixer" && d != "roll" && d != "routing" && d != "keyboard" && d != "hidden")
                throw ApiError ("dock must be mixer, roll, routing, keyboard or hidden");
            if (self->hooks.setDock)
                self->hooks.setDock (d);
        }
        return juce::var (Obj().set ("dock", self->hooks.dock ? self->hooks.dock() : juce::String()));
    });

    api.add ("ui.openPianoRoll", "Opens a MIDI clip in the piano roll. params: clip", [self] (const juce::var& p)
    {
        auto& c = self->clip (p);
        if (c.type != Clip::Type::midi)
            throw ApiError ("That is not a MIDI clip");
        if (self->app.openPianoRoll)
            self->app.openPianoRoll (c.id);
        return Api::ok();
    });

    api.add ("ui.score", "The piano roll shows its notes as a score (on: true) or as a roll (on: false)", [self] (const juce::var& p)
    {
        if (self->app.showNotation)
            self->app.showNotation (Api::flag (p, "on", true) ? 1 : 0);
        return Api::ok();
    });

    api.add ("ui.tab", "The piano roll shows its notes as a guitar tab (on: true) or as a roll (on: false)", [self] (const juce::var& p)
    {
        if (self->app.showNotation)
            self->app.showNotation (Api::flag (p, "on", true) ? 2 : 0);
        return Api::ok();
    });

    api.add ("ui.zoom", "Zooms the timeline. params: action (\"in\", \"out\", \"fit\")", [self] (const juce::var& p)
    {
        const auto action = Api::str (p, "action");
        const int command = action == "in" ? miZoomIn : action == "out" ? miZoomOut : action == "fit" ? miZoomFit : 0;
        if (command == 0)
            throw ApiError ("action must be in, out or fit");
        if (self->hooks.menuCommand)
            self->hooks.menuCommand (command);
        return Api::ok();
    });

    api.add ("ui.follow", "Toggles \"the timeline follows the playhead\"", [self] (const juce::var&)
    {
        if (self->hooks.menuCommand)
            self->hooks.menuCommand (miFollow);
        return Api::ok();
    });

    api.add ("ui.masterTrack", "Shows or hides the master channel under the timeline ruler. params: show (bool); without it, tells whether it shows", [self] (const juce::var& p)
    {
        const bool show = Api::flag (p, "show", self->app.project.showMasterTrack);
        if (show != self->app.project.showMasterTrack && self->hooks.menuCommand)
            self->hooks.menuCommand (miMasterTrack);
        return juce::var (Obj().set ("show", self->app.project.showMasterTrack));
    });

    api.add ("ui.spectrogram", "Audio clips show their spectrogram instead of the waveform. params: show (bool); without it, tells whether they do", [self] (const juce::var& p)
    {
        const bool show = Api::flag (p, "show", self->app.project.clipSpectrum);
        if (show != self->app.project.clipSpectrum && self->hooks.menuCommand)
            self->hooks.menuCommand (miSpectrogram);
        return juce::var (Obj().set ("show", self->app.project.clipSpectrum));
    });

    api.add ("ui.theme", "The dark or the light look. params: dark (bool), or mode (\"light\", \"dark\", \"system\": follow the desktop, \"vatra\": the grey skin with dark knobs, \"lumen\": the pale skin with black knobs and pastel caps, \"linen\": warm paper with white cards, \"ember\": near-black with thin orange lines, \"porcelain\": white and calm with thin dark lines, or \"classicLight\" or \"classicDark\": the old Light and Dark looks)", [self] (const juce::var& p)
    {
        if (Api::has (p, "mode"))
        {
            const auto mode = Api::str (p, "mode");
            if (self->hooks.menuCommand)
                self->hooks.menuCommand (mode == "classicLight" ? miThemeClassicLight : mode == "classicDark" ? miThemeClassicDark : mode == "porcelain" ? miThemePorcelain : mode == "ember" ? miThemeEmber : mode == "linen" ? miThemeLinen : mode == "lumen" ? miThemeLumen : mode == "vatra" ? miThemeVatra : mode == "system" ? miThemeSystem : mode == "dark" ? miThemeDark : miThemeLight);
        }
        else
        {
            const bool dark = Api::flag (p, "dark", theme::dark);
            if (dark != theme::dark && self->hooks.menuCommand)
                self->hooks.menuCommand (miDarkTheme);
        }
        return juce::var (Obj().set ("dark", theme::dark).set ("mode", theme::classic() ? (theme::dark ? "classicDark" : "classicLight") : theme::porcelain() ? "porcelain" : theme::ember() ? "ember" : theme::linen() ? "linen" : theme::lumen() ? "lumen" : theme::vatra() ? "vatra" : theme::mode == theme::Mode::system ? "system" : theme::mode == theme::Mode::dark ? "dark" : "light"));
    });

    api.add ("app.quit", "Saves and closes Redwing (the API goes away with it)", [] (const juce::var&)
    {
        juce::Timer::callAfterDelay (400, [] { juce::JUCEApplication::quit(); });   // no question about an unsaved session: it stays in /tmp
        return Api::ok();
    });
}
}
