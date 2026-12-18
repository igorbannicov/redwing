#include "Api.h"

namespace daw
{
using apijson::Obj;

namespace
{
juce::var findingJson (const Finding& f, int index, const AppState::MixReport& report)
{
    Obj o;
    o.set ("index", index).set ("severity", f.severity == Finding::Severity::warning ? "warning" : "info").set ("text", f.text);
    if (f.track >= 0 && f.track < (int) report.trackIds.size())
        o.set ("track", report.trackIds[(size_t) f.track].toString());
    const char* kind = f.fix == Finding::Fix::gain ? "trackGain" : f.fix == Finding::Fix::masterGain ? "masterGain"
                     : f.fix == Finding::Fix::eqCut ? "trackEq" : f.fix == Finding::Fix::masterEq ? "masterEq"
                     : f.fix == Finding::Fix::markers ? "markers" : nullptr;
    if (kind != nullptr)
    {
        Obj fix;
        fix.set ("kind", kind).set ("text", f.fixText).set ("value", (double) f.fixValue);
        if (f.fix == Finding::Fix::eqCut || f.fix == Finding::Fix::masterEq)
            fix.set ("freq", (double) f.fixFreq).set ("q", (double) f.fixQ);
        if (f.fixTrack >= 0 && f.fixTrack < (int) report.trackIds.size())
            fix.set ("track", report.trackIds[(size_t) f.fixTrack].toString());
        if (f.fix == Finding::Fix::markers)
        {
            juce::Array<juce::var> times;
            for (float t : f.times)
                times.add ((double) t + report.startSec);
            fix.set ("times", times).set ("name", f.markerName);
        }
        o.set ("fix", fix);
    }
    return o;
}

juce::var reportJson (const AppState::MixReport& report)
{
    juce::Array<juce::var> tracks, findings;
    for (size_t i = 0; i < report.signals.size(); ++i)
    {
        auto m = apijson::metricsJson (report.signals[i].metrics);
        m.getDynamicObject()->setProperty ("id", report.trackIds[i].toString());
        m.getDynamicObject()->setProperty ("name", report.signals[i].name);
        m.getDynamicObject()->setProperty ("faderDb", (double) report.signals[i].faderDb);
        tracks.add (m);
    }
    for (size_t i = 0; i < report.findings.size(); ++i)
        findings.add (findingJson (report.findings[i], (int) i, report));
    return juce::var (Obj().set ("startSec", report.startSec).set ("master", apijson::metricsJson (report.master))
                          .set ("tracks", tracks).set ("findings", findings));
}

// Runs analyzeMix over a range of the project (the time selection is put back afterwards)
void analyse (Api& api, const juce::var& p, AppState::MixReport& report, bool masterOnly)
{
    auto& a = api.app;
    const double oldStart = a.selStart, oldEnd = a.selEnd;
    if (Api::has (p, "start") || Api::has (p, "end"))
    {
        a.selStart = juce::jmax (0.0, Api::num (p, "start", 0.0));
        a.selEnd = Api::num (p, "end", a.project.length());
    }
    api.waitForMedia();
    const auto error = a.analyzeMix (report, masterOnly);
    a.selStart = oldStart;
    a.selEnd = oldEnd;
    if (error.isNotEmpty())
        throw ApiError (error);
}
}

void registerMixMethods (Api& api)
{
    auto* self = &api;

    api.add ("mix.analyze", "Renders the project and measures the master and every track (before its fader): loudness, peaks, clipping, balance, stereo, and what looks wrong with the fix for each. Takes a moment. params: start, end (seconds; default the whole project), masterOnly (default false)",
             [self] (const juce::var& p)
    {
        AppState::MixReport report;
        analyse (*self, p, report, Api::flag (p, "masterOnly", false));
        return reportJson (report);
    });

    api.add ("mix.troubleSpot", "Trouble Spot Finds what sticks out in a short piece of the mix (up to 3 frequencies, against the neighbouring ones and the rest of the song) and the part each track has in it. Takes a moment. params: start, end (seconds)",
             [self] (const juce::var& p)
    {
        AppState::SpotReport report;
        self->waitForMedia();
        const auto error = self->app.findTroubleSpots (Api::num (p, "start", 0.0), Api::num (p, "end", self->app.project.length()), report);
        if (error.isNotEmpty())
            throw ApiError (error);
        juce::Array<juce::var> found;
        for (auto& h : report.spots)
        {
            juce::Array<juce::var> tracks;
            for (auto& t : h.tracks)
                tracks.add (juce::var (Obj().set ("id", t.id.toString()).set ("name", t.name).set ("share", (double) t.share)));
            found.add (juce::var (Obj().set ("hz", (double) h.hz).set ("excessDb", (double) h.excessDb).set ("tracks", tracks)));
        }
        return juce::var (Obj().set ("spots", found));
    });

    api.add ("mix.balance", "Sets every track's fader to a sensible balance of one mix (about -14 LUFS), then keeps the master's peaks under -1 dB. One undo step. Returns the new faders",
             [self] (const juce::var& p)
    {
        auto& a = self->app;
        AppState::MixReport report;
        analyse (*self, p, report, false);
        if (report.signals.empty())
            throw ApiError ("No tracks with clips to balance");
        a.balanceMix (report);
        AppState::MixReport again;
        analyse (*self, p, again, false);
        if (! again.master.silent && again.master.peakDb > -1.0f)
            a.changeMasterGain (-(again.master.peakDb + 1.0f), false);
        juce::Array<juce::var> faders;
        for (auto id : report.trackIds)
            if (auto* t = a.project.findTrack (id))
                faders.add (juce::var (Obj().set ("track", t->name).set ("id", t->id.toString()).set ("volumeDb", (double) t->volumeDb)));
        return juce::var (Obj().set ("faders", faders).set ("masterDb", (double) a.project.masterDb));
    });

    api.add ("mix.reference", "Compares the master with a song you like (loudness and where the energy sits). params: file (the reference), start, end (optional), matchEq (true: also add bell filters to the master's EQ until its spectrum is close to the reference's; one undo step). Returns the findings and, with matchEq, the distance before and after",
             [self] (const juce::var& p)
    {
        auto& a = self->app;
        const auto f = self->file (p);
        if (! f.existsAsFile())
            throw ApiError ("No such file: " + f.getFullPathName());
        std::unique_ptr<juce::AudioFormatReader> reader (a.media.formatManager().createReaderFor (f));
        if (reader == nullptr || reader->sampleRate <= 0.0)
            throw ApiError ("Cannot read " + f.getFileName());
        const int length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 480.0));   // 8 minutes are plenty
        if (length <= 0)
            throw ApiError ("The reference is empty");
        juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
        reader->read (&audio, 0, length, 0, true, true);
        const auto reference = analyzeSignal (audio, reader->sampleRate);

        AppState::MixReport report;
        analyse (*self, p, report, true);
        if (report.master.silent)
            throw ApiError ("The mix is silent");
        Obj o;
        juce::Array<juce::var> findings;
        auto found = compareWithReference (report.master, reference);
        for (size_t i = 0; i < found.size(); ++i)
            findings.add (findingJson (found[i], (int) i, report));
        o.set ("reference", apijson::metricsJson (reference)).set ("master", apijson::metricsJson (report.master)).set ("findings", findings);
        if (Api::flag (p, "matchEq", false))
        {
            AppState::MatchResult result;
            const auto error = a.matchMasterEq (reference, report, result);
            if (error.isNotEmpty())
                throw ApiError (error);
            o.set ("match", juce::var (Obj().set ("bands", result.bands).set ("distanceBefore", (double) result.rmsBefore).set ("distanceAfter", (double) result.rmsAfter)));
        }
        return juce::var (o);
    });

    api.add ("mix.addMarkers", "Puts markers on the ruler at the times of a finding (e.g. where the audio clips). params: name, times (seconds), offset (added to each, default 0)",
             [self] (const juce::var& p)
    {
        std::vector<float> times;
        auto* list = p["times"].getArray();
        if (list == nullptr)
            throw ApiError ("times must be a list of seconds");
        for (auto& t : *list)
            times.push_back ((float) (double) t);
        self->app.addMarkers (Api::str (p, "name", "Marker"), times, Api::num (p, "offset", 0.0));
        return Api::ok();
    });
}
}
