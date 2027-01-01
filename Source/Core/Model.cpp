#include "Model.h"
#if ! JUCE_WINDOWS
 #include <sys/stat.h>
 #include <unistd.h>
 #include <cstdlib>
#endif

#include <numeric>

namespace daw
{
namespace
{
// Where a send goes, besides the track in "dest": only what differs from a plain post-fader stereo send to a track is written
void writeSendRoute (juce::DynamicObject& o, const Send& s)
{
    if (s.to != Send::To::track)
        o.setProperty ("to", s.to == Send::To::master ? "master" : "hardware");
    if (s.toChannel != 0)
        o.setProperty ("toChannel", s.toChannel);
    if (s.srcBus != 0)
        o.setProperty ("srcBus", s.srcBus);
    if (s.mono != 0)
        o.setProperty ("mono", s.mono);
    if (s.pan != 0.0f)
        o.setProperty ("pan", (double) s.pan);
}

void readSendRoute (const juce::var& v, Send& s)
{
    const auto to = v["to"].toString();
    s.to = to == "master" ? Send::To::master : to == "hardware" ? Send::To::hardware : Send::To::track;
    s.toChannel = juce::jlimit (0, 62, (int) v["toChannel"]);
    s.srcBus = juce::jlimit (0, 15, (int) v["srcBus"]);
    s.mono = juce::jlimit (0, 2, (int) v["mono"]);
    s.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) v["pan"]);
}

struct ByName
{
    static int compareElements (const juce::File& a, const juce::File& b) { return a.getFileName().compare (b.getFileName()); }
};

juce::var noteToVar (const Note& n)
{
    juce::Array<juce::var> a;
    a.add (n.start);
    a.add (n.length);
    a.add (n.note);
    a.add (n.velocity);
    if (n.shape != 0 || n.string != 0 || n.fx.any())
        a.add (n.shape);
    if (n.string != 0 || n.fx.any())
    {
        a.add (n.string);
        a.add (n.fret);
    }
    if (n.fx.any())   // flags, harmonic kind, speed, stroke speed, trill fret, then the bend as position and value pairs
    {
        juce::String s;
        s << (int) n.fx.flags << ' ' << (int) n.fx.harmonicKind << ' ' << (int) n.fx.speed << ' ' << (int) n.fx.strokeSpeed << ' ' << (int) n.fx.trillFret;
        for (int i = 0; i < n.fx.bendCount; ++i)
            s << ' ' << (int) n.fx.bendPos[i] << ' ' << (int) n.fx.bendVal[i];
        a.add (s);
    }
    return a;
}

// [start, length, note, velocity] and, when it is not a rectangle, the shape, and, when a tab gave one, the string and fret
bool noteFromVar (const juce::var& v, Note& note)
{
    auto* a = v.getArray();
    if (a == nullptr || (a->size() != 4 && a->size() != 5 && a->size() != 7 && a->size() != 8))
        return false;
    note = { juce::jmax (0.0, (double) (*a)[0]), juce::jmax (0.001, (double) (*a)[1]), juce::jlimit (0, 127, (int) (*a)[2]),
             juce::jlimit (1, 127, (int) (*a)[3]), a->size() >= 5 ? juce::jlimit (0, 2, (int) (*a)[4]) : 0 };
    if (a->size() >= 7)
    {
        note.string = juce::jlimit (0, 12, (int) (*a)[5]);
        note.fret = juce::jlimit (0, 36, (int) (*a)[6]);
    }
    if (a->size() == 8)
    {
        const auto t = juce::StringArray::fromTokens ((*a)[7].toString(), " ", "");
        if (t.size() >= 5)
        {
            note.fx.flags = (uint32_t) t[0].getLargeIntValue() & 0x3FFFFFFu;
            note.fx.harmonicKind = (uint8_t) juce::jlimit (0, 5, t[1].getIntValue());
            note.fx.speed = (uint8_t) juce::jlimit (0, 128, t[2].getIntValue());
            note.fx.strokeSpeed = (uint8_t) juce::jlimit (0, 128, t[3].getIntValue());
            note.fx.trillFret = (int8_t) juce::jlimit (-36, 36, t[4].getIntValue());
            for (int i = 5; i + 1 < t.size() && note.fx.bendCount < 6; i += 2)
            {
                note.fx.bendPos[note.fx.bendCount] = (int8_t) juce::jlimit (0, 12, t[i].getIntValue());
                note.fx.bendVal[note.fx.bendCount] = (int8_t) juce::jlimit (-48, 48, t[i + 1].getIntValue());
                ++note.fx.bendCount;
            }
        }
    }
    return true;
}

juce::var eqToVar (const std::vector<EqBand>& bands)
{
    juce::Array<juce::var> a;
    for (auto& b : bands)
    {
        juce::Array<juce::var> one;
        one.add ((double) b.freq);
        one.add ((double) b.gainDb);
        one.add ((double) b.q);
        a.add (one);
    }
    return a;
}

std::vector<EqBand> eqFromVar (const juce::var& v)
{
    std::vector<EqBand> bands;
    if (auto* a = v.getArray())
        for (auto& one : *a)
            if (auto* f = one.getArray(); f != nullptr && f->size() >= 3 && (int) bands.size() < maxEqBands)
                bands.push_back ({ juce::jlimit (20.0f, 20000.0f, (float) (double) (*f)[0]), juce::jlimit (-24.0f, 12.0f, (float) (double) (*f)[1]),
                                   juce::jlimit (0.2f, 10.0f, (float) (double) (*f)[2]) });
    return bands;
}

// The folder of the song that a subproject in this folder belongs to, or no file
juce::File songFolder (const juce::File& folder)
{
    const auto parent = folder.getParentDirectory();
    const auto song = parent.getParentDirectory();
    return parent.getFileName() == "Subprojects" && song.getChildFile ("session.redwing").existsAsFile() ? song : juce::File();
}

juce::String relPath (const juce::File& f, const juce::File& folder)
{
    if (const auto song = songFolder (folder); song != juce::File() && f.isAChildOf (song))   // a subproject shares the song's media: "../../Media/..."
        return f.getRelativePathFrom (folder);
    return f.isAChildOf (folder) ? f.getRelativePathFrom (folder) : f.getFullPathName();
}

juce::File resolvePath (const juce::String& p, const juce::File& folder)
{
    return juce::File::isAbsolutePath (p) ? juce::File (p) : folder.getChildFile (p);
}

juce::var markersToVar (const std::vector<StretchMarker>& markers)
{
    juce::Array<juce::var> a;
    for (auto& m : markers)
    {
        juce::Array<juce::var> pair;
        pair.add (m.src);
        pair.add (m.pos);
        a.add (pair);
    }
    return a;
}

juce::var editsToVar (const std::vector<NoteEdit>& edits)
{
    juce::Array<juce::var> a;
    for (auto& n : edits)
        a.add (juce::var (juce::Array<juce::var> { n.start, n.end, (double) n.midi, n.semitones, n.gainDb, n.vibrato, n.tremolo, n.drift, n.glide, n.deleted ? 1 : 0 }));
    return a;
}

std::vector<NoteEdit> editsFromVar (const juce::var& v)
{
    std::vector<NoteEdit> edits;
    if (auto* a = v.getArray())
        for (auto& e : *a)
            if (auto* t = e.getArray(); t != nullptr && t->size() == 10 && edits.size() < 4096)
            {
                double v[9];
                bool ok = true;
                for (int k = 0; k < 9; ++k)
                {
                    v[k] = (*t)[k];
                    ok = ok && std::isfinite (v[k]);
                }
                if (ok && v[0] >= 0.0 && v[1] > v[0])
                    edits.push_back ({ v[0], v[1], (float) juce::jlimit (0.0, 127.0, v[2]), juce::jlimit (-24.0, 24.0, v[3]), juce::jlimit (-24.0, 24.0, v[4]),
                                       juce::jlimit (0.0, 2.0, v[5]), juce::jlimit (0.0, 2.0, v[6]), juce::jlimit (0.0, 1.0, v[7]), juce::jlimit (0.0, 0.5, v[8]),
                                       (int) (*t)[9] != 0 });
            }
    std::sort (edits.begin(), edits.end(), [] (auto& x, auto& y) { return x.start < y.start; });
    return edits;
}

std::vector<StretchMarker> markersFromVar (const juce::var& v)
{
    std::vector<StretchMarker> markers;
    if (auto* a = v.getArray())
        for (auto& m : *a)
            if (auto* p = m.getArray(); p != nullptr && p->size() == 2)
            {
                const double src = (*p)[0], pos = (*p)[1];
                if (std::isfinite (src) && std::isfinite (pos) && src >= 0.0 && pos > 0.0 && src < 1.0e6 && pos < 1.0e6 && markers.size() < 4096)
                    markers.push_back ({ src, pos });
            }
    std::sort (markers.begin(), markers.end(), [] (auto& x, auto& y) { return x.pos < y.pos; });
    return markers;
}

double finiteOr (double x, double fallback)
{
    return std::isfinite (x) ? x : fallback;
}

juce::var slotToVar (const PluginSlot& s)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("id", s.id.toString());
    if (auto xml = s.desc.createXml())
        o->setProperty ("desc", xml->toString());
    o->setProperty ("state", s.state.toBase64Encoding());
    o->setProperty ("bypassed", s.bypassed);
    return juce::var (o);
}

bool slotFromVar (const juce::var& v, PluginSlot& s)
{
    s.id = juce::Uuid (v["id"].toString());
    auto xml = juce::parseXML (v["desc"].toString());
    if (xml == nullptr || ! s.desc.loadFromXml (*xml))
        return false;
    s.state.fromBase64Encoding (v["state"].toString());
    s.bypassed = (bool) v["bypassed"];
    return true;
}

juce::var clipToVar (const Clip& c, const juce::File& folder)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("id", c.id.toString());
    o->setProperty ("type", c.type == Clip::Type::audio ? "audio" : "midi");
    o->setProperty ("name", c.name);
    o->setProperty ("start", c.start);
    o->setProperty ("length", c.length);
    o->setProperty ("offset", c.offset);
    if (! c.plugins.empty())
    {
        juce::Array<juce::var> plugins;
        for (auto& p : c.plugins)
            plugins.add (slotToVar (p));
        o->setProperty ("plugins", plugins);
    }
    if (c.loopLength > 0.0)
    {
        o->setProperty ("loopLength", c.loopLength);
        o->setProperty ("loopOrigin", c.loopOrigin);
    }
    o->setProperty ("gain", (double) c.gain);
    o->setProperty ("fadeIn", c.fadeIn);
    o->setProperty ("fadeOut", c.fadeOut);
    o->setProperty ("fadeInShape", c.fadeInShape);
    o->setProperty ("fadeOutShape", c.fadeOutShape);
    o->setProperty ("fadeInLp", c.fadeInLowPass);
    o->setProperty ("fadeOutLp", c.fadeOutLowPass);
    if (! c.stretch.empty())
        o->setProperty ("stretch", markersToVar (c.stretch));
    if (std::abs (c.pitch) > 1.0e-6)
        o->setProperty ("pitch", c.pitch);
    if (! c.edits.empty())
        o->setProperty ("edits", editsToVar (c.edits));
    if (! c.chords.empty())
    {
        juce::Array<juce::var> chords;
        for (auto& m : c.chords)
            chords.add (juce::var (juce::Array<juce::var> { m.file == juce::File() ? juce::String() : relPath (m.file, folder), m.src, m.srcEnd, m.name }));
        o->setProperty ("chords", chords);
    }
    if (c.type == Clip::Type::audio)
    {
        o->setProperty ("file", relPath (c.file, folder));
        if (! c.takes.empty())
        {
            juce::Array<juce::var> takes;
            for (auto& t : c.takes)
            {
                auto* to = new juce::DynamicObject();
                to->setProperty ("file", relPath (t.file, folder));
                to->setProperty ("offset", t.offset);
                if (! t.stretch.empty())
                    to->setProperty ("stretch", markersToVar (t.stretch));
                if (std::abs (t.pitch) > 1.0e-6)
                    to->setProperty ("pitch", t.pitch);
                if (! t.edits.empty())
                    to->setProperty ("edits", editsToVar (t.edits));
                takes.add (juce::var (to));
            }
            o->setProperty ("takes", takes);
        }
    }
    else
    {
        if (c.showChords)
            o->setProperty ("showChords", true);
        juce::Array<juce::var> notes;
        for (auto& n : c.notes)
            notes.add (noteToVar (n));
        o->setProperty ("notes", notes);
        if (! c.cc.empty())
        {
            juce::Array<juce::var> ccs;
            for (auto& e : c.cc)
            {
                juce::Array<juce::var> a;
                a.add (e.time);
                a.add (e.controller);
                a.add (e.value);
                ccs.add (a);
            }
            o->setProperty ("cc", ccs);
        }
    }
    return juce::var (o);
}

Clip clipFromVar (const juce::var& v, const juce::File& folder)
{
    Clip c;
    c.id = juce::Uuid (v["id"].toString());
    c.type = v["type"].toString() == "midi" ? Clip::Type::midi : Clip::Type::audio;
    c.name = v["name"].toString();
    c.start = v["start"];
    c.length = juce::jlimit (0.0, 1.0e6, finiteOr ((double) v["length"], 0.0));   // seconds; a damaged session must not hold absurd values
    c.offset = juce::jlimit (0.0, 1.0e6, finiteOr ((double) v["offset"], 0.0));
    const double loopLength = v["loopLength"], loopOrigin = v["loopOrigin"];
    c.loopLength = std::isfinite (loopLength) && loopLength >= 0.02 ? loopLength : 0.0;   // a session file is not trusted
    c.loopOrigin = c.loopLength > 0.0 && std::isfinite (loopOrigin) ? juce::jlimit (-1.0e6, 1.0e6, loopOrigin) : 0.0;
    c.gain = (float) (double) v["gain"];
    c.fadeIn = v["fadeIn"];
    c.fadeOut = v["fadeOut"];
    c.fadeInShape = juce::jlimit (0, 6, (int) v["fadeInShape"]);
    c.fadeOutShape = juce::jlimit (0, 6, (int) v["fadeOutShape"]);
    c.fadeInLowPass = (bool) v["fadeInLp"];
    c.fadeOutLowPass = (bool) v["fadeOutLp"];
    c.stretch = markersFromVar (v["stretch"]);
    c.showChords = (bool) v["showChords"];
    if (auto* chords = v["chords"].getArray())
        for (auto& m : *chords)
            if (auto* a = m.getArray(); a != nullptr && a->size() == 4 && std::isfinite ((double) (*a)[1]) && std::isfinite ((double) (*a)[2]))
                c.chords.push_back ({ (*a)[0].toString().isEmpty() ? juce::File() : resolvePath ((*a)[0].toString(), folder), (double) (*a)[1], (double) (*a)[2], (*a)[3].toString() });
    c.pitch = std::isfinite ((double) v["pitch"]) ? juce::jlimit (-24.0, 24.0, (double) v["pitch"]) : 0.0;
    c.edits = editsFromVar (v["edits"]);
    if (c.type == Clip::Type::audio)
    {
        c.file = resolvePath (v["file"].toString(), folder);
        if (auto* ps = v["plugins"].getArray())
            for (auto& pv : *ps)
                if (PluginSlot slot; slotFromVar (pv, slot))
                    c.plugins.push_back (std::move (slot));
        if (auto* takes = v["takes"].getArray())
            for (auto& t : *takes)
                c.takes.push_back ({ resolvePath (t["file"].toString(), folder), juce::jlimit (0.0, 1.0e6, finiteOr ((double) t["offset"], 0.0)), markersFromVar (t["stretch"]), juce::jlimit (-24.0, 24.0, (double) t["pitch"]), editsFromVar (t["edits"]) });
    }
    else if (auto* ccs = v["cc"].getArray(); c.cc.empty() && ccs != nullptr && ccs->size() < 200000)
    {
        for (auto& e : *ccs)
            if (auto* a = e.getArray(); a != nullptr && a->size() == 3 && std::isfinite ((double) (*a)[0]))
            {
                const int ctl = juce::jlimit (0, 128, (int) (*a)[1]);
                c.cc.push_back ({ juce::jmax (0.0, (double) (*a)[0]), ctl, juce::jlimit (0, ctl == 128 ? 16383 : 127, (int) (*a)[2]) });
            }
        std::sort (c.cc.begin(), c.cc.end(), [] (auto& x, auto& y) { return x.time < y.time; });
        if (auto* notes = v["notes"].getArray())
            for (auto& n : *notes)
                if (Note note; noteFromVar (n, note))
                    c.notes.push_back (note);
    }
    else if (auto* notes = v["notes"].getArray())
        for (auto& n : *notes)
            if (Note note; noteFromVar (n, note))
                c.notes.push_back (note);
    return c;
}
}

double Modulator::wave (double cycles) const
{
    const double c = cycles + phase;
    const double f = std::floor (c), x = c - f;
    switch (shape)
    {
        case 1: return x < 0.25 ? 4.0 * x : x < 0.75 ? 2.0 - 4.0 * x : 4.0 * x - 4.0;
        case 2: return 2.0 * x - 1.0;
        case 3: return x < 0.5 ? 1.0 : -1.0;
        case 4:
        {
            auto h = (juce::uint64) (juce::int64) f * 0x9E3779B97F4A7C15ull;   // the same value for the same cycle, so a render repeats
            h ^= h >> 29;
            h *= 0xBF58476D1CE4E5B9ull;
            h ^= h >> 32;
            return (double) (h & 0xFFFFFF) / (double) 0x7FFFFF - 1.0;
        }
        default: return std::sin (juce::MathConstants<double>::twoPi * x);
    }
}

double Modulator::valueAt (double cycles) const
{
    const double v = depth * wave (cycles);
    return isParam() ? juce::jlimit (0.0, 1.0, center + v) : v;
}

double Modulator::fromLevel (double level) const
{
    const double v = depth * level * (invert ? -1.0 : 1.0);
    return isParam() ? juce::jlimit (0.0, 1.0, center + v) : v;
}

double Envelope::valueAt (double t) const
{
    if (points.empty())
        return neutral();
    if (t <= points.front().time)
        return points.front().value;
    if (t >= points.back().time)
        return points.back().value;
    size_t i = 0;
    while (i + 1 < points.size() && points[i + 1].time <= t)
        ++i;
    const auto& a = points[i];
    const auto& b = points[i + 1];
    if (a.shape == 1)
        return a.value;
    double f = (t - a.time) / juce::jmax (1.0e-9, b.time - a.time);
    if (a.shape == 2)
        f = 0.5 - 0.5 * std::cos (f * juce::MathConstants<double>::pi);
    return a.value + (b.value - a.value) * f;
}

std::vector<Note> Clip::repeatedNotes() const
{
    std::vector<Note> copies;
    if (type != Type::midi || loopLength < 0.02 || notes.empty())
        return copies;
    for (juce::int64 k = 1; k < 100000 && loopOrigin + (double) k * loopLength < length && copies.size() < 200000; ++k)   // bounded: a session file can say anything
        for (auto n : notes)
            if (n.start >= loopOrigin - 1.0e-9 && n.start < loopOrigin + loopLength - 1.0e-9)
            {
                n.start += (double) k * loopLength;
                if (n.start >= 0.0 && n.start < length)
                    copies.push_back (n);
            }
    return copies;
}

std::vector<CcEvent> Clip::repeatedCc() const
{
    std::vector<CcEvent> copies;
    if (type != Type::midi || loopLength < 0.02 || cc.empty())
        return copies;
    for (juce::int64 k = 1; k < 100000 && loopOrigin + (double) k * loopLength < length && copies.size() < 200000; ++k)
        for (auto e : cc)
            if (e.time >= loopOrigin - 1.0e-9 && e.time < loopOrigin + loopLength - 1.0e-9)
            {
                e.time += (double) k * loopLength;
                if (e.time >= 0.0 && e.time < length)
                    copies.push_back (e);
            }
    return copies;
}

void Clip::bakeLoop()
{
    const auto moreNotes = repeatedNotes();
    const auto moreCc = repeatedCc();
    notes.insert (notes.end(), moreNotes.begin(), moreNotes.end());
    cc.insert (cc.end(), moreCc.begin(), moreCc.end());
    std::sort (cc.begin(), cc.end(), [] (auto& x, auto& y) { return x.time < y.time; });
    loopLength = loopOrigin = 0.0;
}

double Clip::sourceAt (double pos) const
{
    if (pos <= 0.0)
        return offset + pos;
    double p0 = 0.0, s0 = offset;
    for (auto& m : stretch)
    {
        if (m.pos - p0 < 1.0e-9)
            continue;
        if (pos < m.pos)
            return s0 + (pos - p0) * (m.src - s0) / (m.pos - p0);
        p0 = m.pos;
        s0 = m.src;
    }
    return s0 + (pos - p0);
}

double Clip::posAt (double src) const
{
    if (src <= offset)
        return src - offset;
    double p0 = 0.0, s0 = offset;
    for (auto& m : stretch)
    {
        if (m.src - s0 < 1.0e-9)
            continue;
        if (src < m.src)
            return p0 + (src - s0) * (m.pos - p0) / (m.src - s0);
        p0 = m.pos;
        s0 = m.src;
    }
    return p0 + (src - s0);
}

void Clip::trimStart (double d)
{
    const double newOffset = sourceAt (d);
    start += d;
    length -= d;
    std::vector<StretchMarker> kept;
    for (auto m : stretch)
        if (m.pos > d + 1.0e-6)
        {
            m.pos -= d;
            kept.push_back (m);
        }
    stretch = std::move (kept);
    offset = newOffset;
}

juce::File Project::stretchFile (const Clip& c) const
{
    juce::String key = c.file.getFileName() + "|" + juce::String (c.offset, 6) + "|" + juce::String (c.length, 6);
    for (auto& m : c.stretch)
        key << "|" << juce::String (m.src, 6) << ":" << juce::String (m.pos, 6);
    key << "|p" << juce::String (c.pitch, 3);
    for (auto& n : c.edits)
        if (n.active())
            key << "|n" << juce::String (n.start, 4) << ":" << juce::String (n.end, 4) << ":" << juce::String (n.semitones, 3) << ":"
                << juce::String (n.gainDb, 2) << ":" << juce::String (n.vibrato, 2) << ":" << juce::String (n.tremolo, 2) << ":" << juce::String (n.drift, 2)
                << ":" << juce::String (n.glide, 3) << ":" << (n.deleted ? "d" : "k");
    if (subprojectOf (c) != juce::File())   // rendered again into the same file
        key << "|f" << c.file.getLastModificationTime().toMilliseconds();
    return folder.getChildFile ("Cache").getChildFile ("stretch-" + c.id.toString().substring (0, 8) + "-" + juce::String::toHexString (key.hashCode64()) + ".wav");
}

Project::Project()
{
    reset (newSessionFolder());
}

Track* Project::findTrack (const juce::Uuid& id) const
{
    if (id == masterTrackId())
    {
        masterTrack.id = id;
        masterTrack.name = "Master";
        masterTrack.colour = juce::Colour (0xffff7a2e);
        return &masterTrack;
    }
    for (auto& t : tracks)
        if (t->id == id)
            return t.get();
    return nullptr;
}

Clip* Project::findClip (const juce::Uuid& id, Track** owner) const
{
    for (auto& t : tracks)
        for (auto& c : t->clips)
            if (c.id == id)
            {
                if (owner != nullptr)
                    *owner = t.get();
                return &c;
            }
    return nullptr;
}

juce::Colour Project::trackColour (int index)
{
    static const juce::uint32 palette[] { 0xff3d9bff, 0xff5fcf6a, 0xffff7a2e, 0xffa35cff, 0xff19c6b7, 0xffff5c8a, 0xffffb020 };
    return juce::Colour (palette[(size_t) index % std::size (palette)]);
}

Track& Project::addTrack()
{
    checkpoint();
    auto t = std::make_unique<Track>();
    t->colour = trackColour ((int) tracks.size());
    t->name = "Track " + juce::String ((int) tracks.size() + 1);
    tracks.push_back (std::move (t));
    sendStructure();
    return *tracks.back();
}

void Project::removeTrack (const juce::Uuid& id, bool withContents, bool undoStep)
{
    auto* removed = findTrack (id);
    if (removed == nullptr)
        return;
    std::vector<juce::Uuid> inside;
    if (withContents)
        for (auto& t : tracks)
            if (isInside (*t, id))
                inside.push_back (t->id);
    auto feedsIt = [&] (const Send& s)
    {
        return s.to == Send::To::track && (s.dest == id || std::find (inside.begin(), inside.end(), s.dest) != inside.end());
    };
    if (undoStep)
        checkpoint (true, false, false, std::any_of (masterSends.begin(), masterSends.end(), feedsIt));
    if (trackWillBeRemoved)
    {
        trackWillBeRemoved (id);
        for (auto& x : inside)
            trackWillBeRemoved (x);
    }
    std::erase_if (tracks, [&] (auto& t) { return std::find (inside.begin(), inside.end(), t->id) != inside.end(); });
    for (auto& t : tracks)   // the tracks inside a deleted folder move up one level
        if (t->parent == id)
        {
            t->parent = removed->parent;
            if (t->out.kind == Output::Kind::track && t->out.track == id)
            {
                t->out = {};
                if (! removed->parent.isNull())
                {
                    t->out.kind = Output::Kind::track;
                    t->out.track = removed->parent;
                }
            }
        }
    std::erase_if (tracks, [&] (auto& t) { return t->id == id; });
    std::erase_if (masterSends, feedsIt);
    for (auto& t : tracks)
    {
        auto gone = [&] (const juce::Uuid& x) { return x == id || std::find (inside.begin(), inside.end(), x) != inside.end(); };
        if (t->out.kind == Output::Kind::track && gone (t->out.track))
            t->out = {};
        std::erase_if (t->sends, [&] (auto& s) { return s.to == Send::To::track && gone (s.dest); });
    }
    sendStructure();
}

int Project::depth (const Track& t) const
{
    int d = 0;
    for (auto* p = findTrack (t.parent); p != nullptr && d < 32; p = findTrack (p->parent))
        ++d;
    return d;
}

bool Project::isInside (const Track& t, const juce::Uuid& folder) const
{
    int guard = 0;
    for (auto* p = findTrack (t.parent); p != nullptr && guard < 32; p = findTrack (p->parent), ++guard)
        if (p->id == folder)
            return true;
    return false;
}

bool Project::isFolder (const juce::Uuid& id) const
{
    return std::any_of (tracks.begin(), tracks.end(), [&] (auto& t) { return t->parent == id; });
}

bool Project::hiddenByFolder (const Track& t) const
{
    int guard = 0;
    for (auto* p = findTrack (t.parent); p != nullptr && guard < 32; p = findTrack (p->parent), ++guard)
        if (p->collapsed)
            return true;
    return false;
}

bool Project::halvedByFolder (const Track& t) const
{
    int guard = 0;
    for (auto* p = findTrack (t.parent); p != nullptr && guard < 32; p = findTrack (p->parent), ++guard)
        if (p->halfFolded)
            return true;
    return false;
}

int Project::visibleRow (int index) const
{
    if (index < 0 || index >= (int) tracks.size() || hiddenByFolder (*tracks[(size_t) index]))
        return -1;
    int row = 0;
    for (int i = 0; i < index; ++i)
        if (! hiddenByFolder (*tracks[(size_t) i]))
            ++row;
    return row;
}

int Project::visibleCount() const
{
    int n = 0;
    for (auto& t : tracks)
        if (! hiddenByFolder (*t))
            ++n;
    return n;
}

int Project::trackAtRow (int row) const
{
    for (int i = 0; i < (int) tracks.size(); ++i)
        if (! hiddenByFolder (*tracks[(size_t) i]) && row-- == 0)
            return i;
    return -1;
}

void Project::setFolder (const juce::Uuid& id, const juce::Uuid& folder) { moveTrack (id, folder, juce::Uuid::null(), false); }

void Project::moveBeside (const juce::Uuid& id, const juce::Uuid& target, bool after)
{
    if (auto* other = findTrack (target))
        moveTrack (id, other->parent, target, after);
}

// A null target puts the track at the end of the folder (or after the folder it leaves); otherwise next to the target
void Project::moveTrack (const juce::Uuid& id, const juce::Uuid& folder, const juce::Uuid& target, bool after)
{
    auto* t = findTrack (id);
    if (t == nullptr || id == folder || (! folder.isNull() && (findTrack (folder) == nullptr || isInside (*findTrack (folder), id))))
        return;
    if (! target.isNull() && (target == id || findTrack (target) == nullptr || isInside (*findTrack (target), id)))
        return;
    const auto oldParent = t->parent;

    // take the track and everything inside it out of the list
    size_t first = 0;
    while (tracks[first]->id != id)
        ++first;
    size_t last = first + 1;
    while (last < tracks.size() && isInside (*tracks[last], id))
        ++last;
    std::vector<std::unique_ptr<Track>> block;
    for (size_t i = first; i < last; ++i)
        block.push_back (std::move (tracks[i]));
    tracks.erase (tracks.begin() + (std::ptrdiff_t) first, tracks.begin() + (std::ptrdiff_t) last);

    // and put them back: next to the target, or after the last track of the folder (or of the folder they leave)
    auto indexOf = [this] (const juce::Uuid& x) { size_t i = 0; while (i < tracks.size() && tracks[i]->id != x) ++i; return i; };
    auto endOfBlock = [this] (size_t i, const juce::Uuid& x) { ++i; while (i < tracks.size() && isInside (*tracks[i], x)) ++i; return i; };
    size_t at = tracks.size();
    if (! target.isNull())
    {
        const auto i = indexOf (target);
        at = after ? endOfBlock (i, target) : i;
    }
    else
    {
        const auto& anchor = folder.isNull() ? oldParent : folder;
        if (const auto i = indexOf (anchor); ! anchor.isNull() && i < tracks.size())
            at = endOfBlock (i, anchor);
    }
    tracks.insert (tracks.begin() + (std::ptrdiff_t) at, std::make_move_iterator (block.begin()), std::make_move_iterator (block.end()));

    t = findTrack (id);
    t->parent = folder;
    if (folder != oldParent)
    {
        if (! folder.isNull() && canRoute (id, folder))
        {
            t->out.kind = Output::Kind::track;
            t->out.track = folder;
        }
        else if (folder.isNull() && t->out.kind == Output::Kind::track && t->out.track == oldParent)
            t->out = {};
    }
    sendStructure();
}

bool Project::addSend (const juce::Uuid& from, const juce::Uuid& to)
{
    auto* t = findTrack (from);
    if (t == nullptr || findTrack (to) == nullptr || ! canRoute (from, to)
        || std::any_of (t->sends.begin(), t->sends.end(), [&] (auto& s) { return s.to == Send::To::track && s.dest == to && s.srcBus == 0 && s.toChannel == 0; }))
        return false;
    checkpoint (false, false, false, true);
    Send s;
    s.dest = to;
    t->sends.push_back (s);
    sendStructure();
    return true;
}

bool Project::routeOutput (const juce::Uuid& from, const juce::Uuid& to)
{
    auto* t = findTrack (from);
    if (t == nullptr || (to.isNull() ? ! canRoute (from, masterTrackId()) : findTrack (to) == nullptr || ! canRoute (from, to)))
        return false;
    t->out = {};
    if (! to.isNull())
    {
        t->out.kind = Output::Kind::track;
        t->out.track = to;
    }
    sendStructure();
    return true;
}

Track& Project::addTrackInFolder (const juce::Uuid& folder)
{
    auto& t = addTrack();   // one undo step: addTrack's checkpoint
    const auto id = t.id;
    setFolder (id, folder);
    return *findTrack (id);
}

Track& Project::addOutputTrack (const juce::Uuid& source, int bus, const juce::String& name)
{
    auto& t = addTrack();   // one undo step: addTrack's checkpoint
    const auto id = t.id;
    t.name = name;
    t.fedBy = source;
    t.fedBus = bus;
    if (auto* src = findTrack (source))
    {
        t.colour = src->colour;
        moveBeside (id, source, true);
    }
    sendStructure();
    return *findTrack (id);
}

bool Project::setOutputFeed (const juce::Uuid& trackId, const juce::Uuid& source, int bus)
{
    auto* t = findTrack (trackId);
    if (t == nullptr || (! source.isNull() && (findTrack (source) == nullptr || ! canRoute (source, trackId))))
        return false;
    checkpoint (false, false, false, true);
    if (auto* src = findTrack (source))   // a send would add the whole instrument on top of the one output
        std::erase_if (src->sends, [&] (auto& s) { return s.to == Send::To::track && s.dest == trackId && s.srcBus == 0 && s.toChannel == 0; });
    t->fedBy = source;
    t->fedBus = source.isNull() ? 0 : bus;
    sendStructure();
    return true;
}

Track& Project::addDrumKit()
{
    checkpoint();
    auto folder = std::make_unique<Track>();
    folder->colour = trackColour ((int) tracks.size());
    folder->name = "Drums";
    const auto folderId = folder->id;
    const auto colour = folder->colour;
    tracks.push_back (std::move (folder));

    static const struct { const char* name; float pan; } drums[] {
        { "Kick", 0.0f }, { "Snare", 0.0f }, { "Hi-hat", 0.0f }, { "Tom 1", 0.0f }, { "Tom 2", 0.0f }, { "Floor tom", 0.0f },
        { "Overhead L", -0.8f }, { "Overhead R", 0.8f } };
    for (auto& d : drums)
    {
        auto t = std::make_unique<Track>();
        t->colour = colour;
        t->name = d.name;
        t->pan = d.pan;
        t->parent = folderId;
        t->out.kind = Output::Kind::track;
        t->out.track = folderId;
        tracks.push_back (std::move (t));
    }
    sendStructure();
    return *findTrack (folderId);
}

bool Project::canRoute (const juce::Uuid& from, const juce::Uuid& to, bool ignoreMainOutput) const
{
    if (from == to)
        return false;
    std::vector<juce::Uuid> todo { to }, seen;   // does `to` already lead back to `from`?
    while (! todo.empty())
    {
        const auto id = todo.back();
        todo.pop_back();
        if (id == from)
            return false;
        if (std::find (seen.begin(), seen.end(), id) != seen.end())
            continue;
        seen.push_back (id);
        if (id == masterTrackId())
        {
            for (auto& s : masterSends)
                if (s.to == Send::To::track)
                    todo.push_back (s.dest);
            continue;
        }
        if (auto* t = findTrack (id))
        {
            if (t->out.kind == Output::Kind::track)
                todo.push_back (t->out.track);
            else if (t->out.kind == Output::Kind::master && ! (ignoreMainOutput && id == to))
                todo.push_back (masterTrackId());
            for (auto& s : t->sends)
                if (s.to == Send::To::track)
                    todo.push_back (s.dest);
                else if (s.to == Send::To::master)
                    todo.push_back (masterTrackId());
        }
        for (auto& fed : tracks)
            if (fed->fedBy == id)
                todo.push_back (fed->id);
    }
    return true;
}

bool Project::canFeedFromMaster (const juce::Uuid& dest, bool sidechain) const
{
    // a sidechain key leaves the track's sound where it is, so its output stays
    return dest != masterTrackId() && findTrack (dest) != nullptr && canRoute (masterTrackId(), dest, ! sidechain);
}

bool Project::feedFromMaster (const Send& send)
{
    if (! canFeedFromMaster (send.dest, send.toChannel == 2)
        || std::any_of (masterSends.begin(), masterSends.end(), [&] (auto& s)
                        { return s.to == Send::To::track && s.dest == send.dest && s.toChannel == send.toChannel && s.mono == send.mono; }))
        return false;
    if (auto* t = findTrack (send.dest); send.toChannel != 2 && t->out.kind == Output::Kind::master)
        t->out.kind = Output::Kind::none;
    masterSends.push_back (send);
    return true;
}

void Project::moveClipToTrack (const juce::Uuid& clipId, const juce::Uuid& trackId)
{
    Track* from = nullptr;
    auto* c = findClip (clipId, &from);
    auto* to = findTrack (trackId);
    if (c == nullptr || to == nullptr || from == to)
        return;
    auto copy = *c;
    std::erase_if (from->clips, [&] (auto& x) { return x.id == clipId; });
    to->clips.push_back (std::move (copy));
}

juce::File Project::parentSession() const
{
    const auto song = songFolder (folder);
    return song != juce::File() ? song.getChildFile ("session.redwing") : juce::File();
}

juce::File Project::subprojectOf (const Clip& c) const
{
    const auto dir = c.file.getParentDirectory();
    return c.type == Clip::Type::audio && c.file.getFileName() == "render.wav" && dir.getParentDirectory() == subprojectsFolder() ? dir.getChildFile ("session.redwing") : juce::File();
}

juce::String Project::savePackage (const juce::File& dest) const
{
    juce::ZipFile::Builder zip;
    zip.addFile (projectFile(), 6, "session.redwing");
    for (auto& f : mediaFolder().findChildFiles (juce::File::findFiles, true))
        zip.addFile (f, 1, "Media/" + f.getRelativePathFrom (mediaFolder()).replaceCharacter ('\\', '/'));
    for (auto& f : folder.getChildFile ("Cache").findChildFiles (juce::File::findFiles, false, "stretch-*.wav"))   // the stretched sounds
        zip.addFile (f, 1, "Cache/" + f.getFileName());
    for (auto& f : subprojectsFolder().findChildFiles (juce::File::findFiles, true))
        if (f.getParentDirectory().getFileName() != "Backups")
            zip.addFile (f, 1, f.getRelativePathFrom (folder).replaceCharacter ('\\', '/'));
    dest.deleteFile();
    juce::FileOutputStream out (dest);
    if (out.failedToOpen())
        return TRANS ("Cannot write ") + dest.getFileName();
    return zip.writeToStream (out, nullptr) ? juce::String() : TRANS ("Could not write the package");
}

juce::File Project::unpackPackage (const juce::File& package)
{
    juce::ZipFile zip (package);
    const auto target = sessionsRoot().getNonexistentChildFile (package.getFileNameWithoutExtension(), {});
    if (zip.getNumEntries() == 0 || ! zip.uncompressTo (target).wasOk() || ! target.getChildFile ("session.redwing").existsAsFile())
    {
        target.deleteRecursively();
        return {};
    }
    return target.getChildFile ("session.redwing");
}

namespace
{
// The lengths of the beats while the tempo goes from a to b in n equal steps
std::vector<double> glideBeats (double a, double b, int den, int n)
{
    std::vector<double> beats;
    for (int i = 0; i < n; ++i)
        beats.push_back (240.0 / (double) den / (a + (b - a) * ((double) i + 0.5) / (double) n));
    return beats;
}

double total (const std::vector<double>& beats) { return std::accumulate (beats.begin(), beats.end(), 0.0); }

// A gradual change from the tempo of `from` to `bpm` at `end`: as many whole bars as fit best, the beats scaled to fill the time
std::vector<TempoSegment> glideSegments (const TempoSegment& from, double bpm, double end)
{
    const double middle = total (glideBeats (from.bpm, bpm, from.den, from.num));
    int bars = (int) juce::jlimit (1.0, 4096.0 / from.num, std::round ((end - from.start) / middle));
    auto beats = glideBeats (from.bpm, bpm, from.den, bars * from.num);
    const double scale = (end - from.start) / total (beats);
    std::vector<TempoSegment> segs;
    double at = from.start;
    for (int i = 0; i < (int) beats.size(); ++i)
    {
        TempoSegment s = from;
        s.start = at;
        at = i + 1 == (int) beats.size() ? end : at + beats[(size_t) i] * scale;
        s.end = at;
        s.bpm = 240.0 / (double) from.den / (s.end - s.start);
        s.firstBar = from.firstBar + i / from.num;
        s.firstBeat = i % from.num;
        s.glide = true;
        s.joined = i > 0;
        segs.push_back (s);
    }
    return segs;
}
}

juce::uint32 Project::accentMask (int beats, const juce::String& own) const
{
    if (const auto mask = beatGroups (own, beats))
        return *mask;
    return beatGroups (clickGroups, beats).value_or (0);
}

std::optional<juce::uint32> Project::beatGroups (const juce::String& groups, int beats)
{
    for (auto& group : juce::StringArray::fromTokens (groups, ",; ", {}))
    {
        juce::uint32 mask = 0;
        int at = 0;
        bool ok = true;
        for (auto& part : juce::StringArray::fromTokens (group, "+", {}))
        {
            if (at > 0 && at < 32)
                mask |= 1u << at;
            const int n = part.getIntValue();
            ok = ok && n > 0 && n <= 32;
            at += juce::jlimit (0, 32, n);
        }
        if (ok && at == beats)
            return mask;
    }
    return {};
}

double Project::nearestBarLine (double seconds) const
{
    const auto seg = tempoAt (seconds);
    if (! seg.glide)
        return juce::jmin (seg.end, seg.start + juce::jmax (0.0, std::round ((seconds - seg.start) / seg.secondsPerBar())) * seg.secondsPerBar());
    double best = 0.0;
    for (auto& s : tempoSegments())
        if (s.firstBeat == 0 && std::abs (s.start - seconds) < std::abs (best - seconds))
            best = s.start;
    return best;
}

bool Project::glideTempo (double t0, double t1, double newBpm, int follow)
{
    const auto seg = tempoAt (t0 + 1.0e-6);
    const double spb = seg.secondsPerBeat();
    const int bars = (int) std::llround ((t1 - t0) / seg.secondsPerBar());
    if (seg.glide || bars < 1 || bars * seg.num > 4096 || t1 > seg.end + 1.0e-6 || std::abs (newBpm - seg.bpm) < 1.0e-6)
        return false;
    const auto beats = glideBeats (seg.bpm, newBpm, seg.den, bars * seg.num);
    std::vector<double> lines { t0 };   // where each beat of the range goes
    for (double b : beats)
        lines.push_back (lines.back() + b);
    const double newEnd = lines.back();
    // What comes after the range up to the next change plays at the new tempo too
    double oldBpm = seg.bpm, tailEnd = 1.0e12;
    for (auto& m : tempoMarkers)
        if (std::abs (m.time - t1) <= 1.0e-6)
            oldBpm = m.bpm;
        else if (m.time > t1 && m.time < tailEnd)
        {
            if (m.glide)
                return false;   // the next gradual change starts from the tempo at t1
            tailEnd = m.time;
        }
    const double tail = oldBpm / newBpm;
    auto map = [&] (double t)
    {
        if (t <= t0)
            return t;
        const double beat = (t - t0) / spb;
        if (beat >= (double) beats.size())
            return newEnd + (juce::jmin (t, tailEnd) - t1) * tail + juce::jmax (0.0, t - tailEnd);
        const auto i = (size_t) beat;
        return lines[i] + (beat - (double) i) * beats[i];
    };

    checkpoint();
    if (follow > 0)
    {
        for (auto& track : tracks)
            for (auto& c : track->clips)
            {
                if (c.end() <= t0)
                    continue;
                const double start = c.start, offset = c.offset, newStart = map (start), oldLength = c.length;
                if (start >= tailEnd - 1.0e-6)
                {
                    c.start = newStart;
                    continue;
                }
                auto place = [&] (double pos) { return map (start + pos) - newStart; };   // clip seconds
                if (c.type == Clip::Type::midi)
                {
                    c.bakeLoop();   // the repeats are no longer equally long
                    for (auto& n : c.notes)
                    {
                        const double end = place (n.start + n.length);
                        n.start = place (n.start);
                        n.length = juce::jmax (0.001, end - n.start);
                    }
                    for (auto& e : c.cc)
                        e.time = place (e.time);
                    for (auto& m : c.chords)
                    {
                        m.src = offset + place (m.src - offset);
                        m.srcEnd = offset + place (m.srcEnd - offset);
                    }
                    c.length = place (oldLength);
                }
                else if (follow == 2)
                {
                    auto stretchTo = [&] (std::vector<StretchMarker>& markers, double from)
                    {
                        Clip probe;
                        probe.offset = from;
                        probe.stretch = markers;
                        std::vector<double> places { oldLength, tailEnd - start };   // the beats of the range and the clip's own markers hold the sound
                        for (size_t i = 0; i <= beats.size(); ++i)
                            places.push_back (t0 + (double) i * spb - start);
                        for (auto& m : markers)
                            places.push_back (m.pos);
                        std::sort (places.begin(), places.end());
                        markers.clear();
                        double last = 0.0;
                        for (double p : places)
                            if (p > last + 0.02 && p <= oldLength + 1.0e-9)
                            {
                                markers.push_back ({ probe.sourceAt (p), place (p) });
                                last = p;
                            }
                    };
                    stretchTo (c.stretch, c.offset);
                    for (auto& take : c.takes)
                        stretchTo (take.stretch, take.offset);
                    c.length = place (oldLength);
                }
                c.start = newStart;
            }
        for (auto& track : tracks)
            for (auto& e : track->envelopes)
                for (auto& p : e.points)
                    p.time = map (p.time);
        for (auto& m : markers)
        {
            if (m.isRegion())
                m.end = map (m.end);
            m.time = map (m.time);
        }
        loopStart = map (loopStart);
        loopEnd = map (loopEnd);
    }

    TempoMarker last { newEnd, newBpm, seg.num, seg.den, true, seg.groups };
    std::erase_if (tempoMarkers, [&] (auto& m)
    {
        if (std::abs (m.time - t1) > 1.0e-6)
            return false;
        last.num = m.num;   // a change that was there keeps its signature
        last.den = m.den;
        last.groups = m.groups;
        return true;
    });
    for (auto& m : tempoMarkers)
        if (m.time > t1)
            m.time = map (m.time);
    if (t0 > 1.0e-6 && std::none_of (tempoMarkers.begin(), tempoMarkers.end(), [&] (auto& m) { return std::abs (m.time - t0) < 1.0e-6; }))
        tempoMarkers.push_back ({ t0, seg.bpm, seg.num, seg.den, false, seg.groups });
    tempoMarkers.push_back (last);
    std::sort (tempoMarkers.begin(), tempoMarkers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    sendAutomation();
    sendClips();
    sendSettings();
    return true;
}

std::vector<TempoSegment> Project::tempoSegments() const
{
    std::vector<TempoSegment> segs;
    TempoSegment first;
    first.start = 0.0;
    first.bpm = bpm;
    first.num = timeSigNum;
    first.den = timeSigDen;
    first.groups = startGroups;
    segs.push_back (first);
    for (auto& m : tempoMarkers)
    {
        const auto prev = segs.back();
        TempoSegment s;
        s.start = m.time;
        s.bpm = m.bpm;
        s.num = m.num;
        s.den = m.den;
        s.groups = m.groups;
        if (m.glide && m.time > prev.start + 0.01)
        {
            const auto beats = glideSegments (prev, m.bpm, m.time);
            segs.pop_back();
            segs.insert (segs.end(), beats.begin(), beats.end());
            s.firstBar = beats.back().firstBar + 1;
        }
        else
        {
            segs.back().end = m.time;
            s.firstBar = prev.firstBar + (juce::int64) std::llround ((m.time - prev.start) / prev.secondsPerBar());
        }
        segs.push_back (s);
    }
    return segs;
}

void Project::quantizeNotes (Clip& c, double gridBeats, double strength, double swing, bool lengths, const std::set<int>* only) const
{
    swing = juce::jlimit (0.5, 0.75, swing);
    strength = juce::jlimit (0.0, 1.0, strength);
    for (size_t i = 0; i < c.notes.size(); ++i)
    {
        if (only != nullptr && ! only->count ((int) i))
            continue;
        auto& n = c.notes[i];
        const double absolute = c.start + n.start;
        const auto seg = tempoAt (absolute);
        const double step = gridBeats * seg.secondsPerBeat();
        const double k0 = std::floor ((absolute - seg.start) / step);
        double best = absolute, bestDistance = 1.0e18;
        for (double k = k0 - 1.0; k <= k0 + 2.0; k += 1.0)   // the nearest grid position, the swung ones included
        {
            const bool second = std::fmod (std::fabs (k), 2.0) > 0.5;
            const double at = seg.start + (k + (second ? (swing * 2.0 - 1.0) : 0.0)) * step;
            if (std::abs (at - absolute) < bestDistance)
            {
                bestDistance = std::abs (at - absolute);
                best = at;
            }
        }
        n.start = juce::jmax (0.0, n.start + (best - absolute) * strength);
        if (lengths)
            n.length = juce::jmax (step, std::round (n.length / step) * step);
    }
}

TempoSegment Project::tempoAt (double seconds) const
{
    const auto segs = tempoSegments();
    for (size_t i = segs.size(); i-- > 0;)
        if (seconds >= segs[i].start)
            return segs[i];
    return segs.front();
}

double Project::length() const
{
    double end = 0.0;
    for (auto& t : tracks)
        for (auto& c : t->clips)
            end = std::max (end, c.end());
    return end;
}

Project::Snapshot Project::capture (bool withPluginStates, bool withMix, bool withChains, bool withRouting) const
{
    if (syncClipPlugins)
        syncClipPlugins();
    Snapshot s;
    s.mix = withMix;
    s.routing = withRouting;
    s.chains = withChains;
    if (withChains)
        s.masterPlugins = masterTrack.plugins;
    if (withMix)
    {
        for (auto& t : tracks)
            s.mixTracks.push_back ({ t->id, t->volumeDb, t->pan, t->eq });
        s.masterDb = masterDb;
        s.masterEq = masterEq;
    }
    if (withRouting)
    {
        for (auto& t : tracks)
            s.routes.push_back ({ t->id, t->out, t->sends, t->fedBy, t->fedBus, t->input, t->inputChannel, t->inputStereo, t->armed, t->inputPatched, t->moreInputs });
        s.masterSends = masterSends;
        s.masterOut = masterOut;
    }
    s.tempoMarkers = tempoMarkers;
    s.markers = markers;
    s.bpm = bpm;
    s.num = timeSigNum;
    s.startGroups = startGroups;
    s.den = timeSigDen;
    s.loopStart = loopStart;
    s.loopEnd = loopEnd;
    for (auto& t : tracks)
    {
        s.tracks.push_back (*t);
        if (! withPluginStates)
            for (auto& slot : s.tracks.back().plugins)
                slot.state.reset();
    }
    return s;
}

void Project::restore (const Snapshot& snap)
{
    // Tracks that still exist keep their live values (volume, plugins...) and only get their clips back; tracks that were
    // removed come back whole; tracks that were added since are dropped.
    std::vector<std::unique_ptr<Track>> next;
    for (auto& st : snap.tracks)
    {
        std::unique_ptr<Track> mine;
        for (auto& t : tracks)
            if (t != nullptr && t->id == st.id)
            {
                mine = std::move (t);
                break;
            }
        if (mine != nullptr)
        {
            mine->clips = st.clips;
            if (snap.chains)
                mine->plugins = st.plugins;
            mine->envelopes = st.envelopes;
            mine->modulators = st.modulators;
            mine->autoMode = st.autoMode;
            mine->editGroup = st.editGroup;
            mine->takeLanes = st.takeLanes;
            mine->frozen = st.frozen;
            mine->frozenFile = st.frozenFile;
            mine->frozenLength = st.frozenLength;
            if (mine->parent != st.parent)   // the list order comes back from the snapshot, so the folders do too
            {
                mine->parent = st.parent;
                mine->out = st.out;
            }
            next.push_back (std::move (mine));
        }
        else
            next.push_back (std::make_unique<Track> (st));
    }

    for (auto& t : tracks)
        if (t != nullptr && trackWillBeRemoved)
            trackWillBeRemoved (t->id);
    tracks = std::move (next);
    if (snap.chains)
        masterTrack.plugins = snap.masterPlugins;
    if (snap.mix)
    {
        for (auto& mv : snap.mixTracks)
            if (auto* t = findTrack (mv.track))
            {
                t->volumeDb = mv.volumeDb;
                t->pan = mv.pan;
                t->eq = mv.eq;
            }
        masterDb = snap.masterDb;
        masterEq = snap.masterEq;
    }
    if (snap.routing)
    {
        for (auto& r : snap.routes)
            if (auto* t = findTrack (r.track))
            {
                t->out = r.out;
                t->sends = r.sends;
                t->fedBy = r.fedBy;
                t->fedBus = r.fedBus;
                t->input = r.input;
                t->inputChannel = r.inputChannel;
                t->inputStereo = r.inputStereo;
                t->armed = r.armed;
                t->inputPatched = r.inputPatched;
                t->moreInputs = r.moreInputs;
            }
        masterSends = snap.masterSends;
        masterOut = snap.masterOut;
    }
    tempoMarkers = snap.tempoMarkers;
    markers = snap.markers;
    bpm = snap.bpm;
    timeSigNum = snap.num;
    startGroups = snap.startGroups;
    timeSigDen = snap.den;
    loopStart = snap.loopStart;
    loopEnd = snap.loopEnd;
    sendStructure();
    sendClips();
    sendMix();
    sendSettings();
    sendAutomation();
}

void Project::ripple (const juce::Uuid& trackId, double from, double delta, const std::vector<juce::Uuid>& except)
{
    if (rippleMode == 0 || std::abs (delta) < 1.0e-9)
        return;
    for (auto& t : tracks)
        if (rippleMode == 2 || t->id == trackId)
            for (auto& c : t->clips)
                if (c.start >= from - 1.0e-6 && std::find (except.begin(), except.end(), c.id) == except.end())
                    c.start = juce::jmax (0.0, c.start + delta);
}

void Project::followTempo (double t0, double t1, double f, bool stretchAudio)
{
    if (std::abs (f - 1.0) < 1.0e-9)
        return;
    const bool open = t1 > 1.0e11;
    auto map = [=] (double t)
    {
        if (t <= t0)
            return t;
        return open || t < t1 ? t0 + (t - t0) * f : t + (t1 - t0) * (f - 1.0);
    };

    for (auto& track : tracks)
        for (auto& c : track->clips)
        {
            if (c.end() <= t0)
                continue;
            const double oldLength = c.length, newStart = map (c.start), newLength = juce::jmax (0.02, map (c.end()) - newStart);
            const double r = newLength / oldLength;
            if (c.type == Clip::Type::midi)
            {
                for (auto& n : c.notes)
                {
                    n.start *= r;
                    n.length *= r;
                }
                for (auto& e : c.cc)
                    e.time *= r;
                for (auto& m : c.chords)
                {
                    m.src = c.offset + (m.src - c.offset) * r;
                    m.srcEnd = c.offset + (m.srcEnd - c.offset) * r;
                }
                c.length = newLength;
            }
            else if (stretchAudio)
            {
                // the whole clip plays over its new length; so do its other takes, each from its own place in its file
                auto stretchTo = [&] (std::vector<StretchMarker>& markers, double offset)
                {
                    Clip probe;
                    probe.offset = offset;
                    probe.stretch = markers;
                    const double endSrc = probe.sourceAt (oldLength);
                    for (auto& m : markers)
                        m.pos *= r;
                    if (markers.empty() || markers.back().pos < newLength - 0.01)
                        markers.push_back ({ endSrc, newLength });
                };
                stretchTo (c.stretch, c.offset);
                for (auto& take : c.takes)
                    stretchTo (take.stretch, take.offset);
                c.length = newLength;
            }
            c.start = newStart;
        }

    if (! open)
        for (auto& m : tempoMarkers)
            if (m.time >= t1)
                m.time += (t1 - t0) * (f - 1.0);
    loopStart = map (loopStart);
    loopEnd = map (loopEnd);
    for (auto& track : tracks)
        for (auto& e : track->envelopes)
            for (auto& p : e.points)
                p.time = map (p.time);
    for (auto& m : markers)
    {
        if (m.isRegion())
            m.end = map (m.end);
        m.time = map (m.time);
    }
    sendAutomation();
}

void Project::setStartTempo (double newBpm)
{
    if (std::abs (newBpm - bpm) < 1.0e-6)
        return;
    checkpoint();
    double factor = bpm / newBpm;
    if (! tempoMarkers.empty() && tempoMarkers.front().glide)   // only the start of a gradual change moves
    {
        const auto segs = tempoSegments();
        const int beats = (int) std::count_if (segs.begin(), segs.end(), [&] (auto& s) { return s.start < tempoMarkers.front().time - 1.0e-9; });
        factor = total (glideBeats (newBpm, tempoMarkers.front().bpm, timeSigDen, beats)) / tempoMarkers.front().time;
    }
    followTempo (0.0, tempoMarkers.empty() ? 1.0e12 : tempoMarkers.front().time, factor, true);
    bpm = newBpm;
    sendClips();
    sendSettings();
}

void Project::checkpoint (bool withPluginStates, bool withMix, bool withChains, bool withRouting)
{
    undoStack.push_back (capture (withPluginStates, withMix, withChains, withRouting));
    while ((int) undoStack.size() > undoDepth)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool Project::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back (capture (undoStack.back().chains, undoStack.back().mix, undoStack.back().chains, undoStack.back().routing));
    auto s = std::move (undoStack.back());
    undoStack.pop_back();
    restore (s);
    return true;
}

bool Project::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back (capture (redoStack.back().chains, redoStack.back().mix, redoStack.back().chains, redoStack.back().routing));
    auto s = std::move (redoStack.back());
    redoStack.pop_back();
    restore (s);
    return true;
}

juce::File& Project::sessionsRoot()
{
    static juce::File root = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Redwing");
    return root;
}

juce::File Project::unsavedRoot()
{
#if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Redwing unsaved");
#else
    // /tmp (JUCE's temp folder is on the disk) is shared: the folder must be a real one, ours and closed to others
    static const juce::File root = []
    {
        const auto path = "/tmp/redwing-" + juce::String ((int) getuid());   // NOSONAR: the folder is checked to be ours and closed to others
        mkdir (path.toRawUTF8(), 0700);
        struct stat info;
        if (lstat (path.toRawUTF8(), &info) == 0 && S_ISDIR (info.st_mode) && info.st_uid == getuid() && chmod (path.toRawUTF8(), 0700) == 0)
            return juce::File (path);
        char fresh[] = "/tmp/redwing-XXXXXX";   // someone else took the name   // NOSONAR: mkdtemp makes a private folder
        if (mkdtemp (fresh) != nullptr)
            return juce::File (fresh);
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".cache/Redwing/unsaved");
    }();
    return root;
#endif
}

juce::File Project::newSessionFolder()
{
    return unsavedRoot().getChildFile (juce::Time::getCurrentTime().formatted ("Session %Y-%m-%d %H-%M-%S"));
}

void Project::reset (const juce::File& newFolder)
{
    tracks.clear();
    branches.clear();
    currentBranch = juce::Uuid::null();
    undoStack.clear();
    redoStack.clear();
    folder = newFolder;
    name = newFolder.getFileName();
    bpm = 120.0;
    timeSigNum = timeSigDen = 4;
    startGroups.clear();
    tempoMarkers.clear();
    markers.clear();
    masterDb = 0.0f;
    masterEq.clear();
    masterTrack.plugins.clear();
    masterOut = 0;
    masterSends.clear();
    routingLayout.clear();
    loopOn = false;
    punchOn = false;
    punchStart = punchEnd = 0.0;
    loopStart = 0.0;
    loopEnd = 0.0;   // no region of its own: Repeat loops the whole project
    snap = true;
    gridDiv = 0;
    polyNum = 0;
    polyDen = 4;
    metronome = false;
    rippleMode = 0;
    showMasterTrack = false;
    clipSpectrum = false;
    countInBars = 0;
    clickSound = 0;
    clickDb = -9.0f;
    clickAccent = true;
    clickOut = -1;
    clickGroups.clear();
    clickPolyGroups.clear();
    clickPoly = false;
    monitor = true;
}

bool Project::rename (const juce::String& newName)
{
    const auto trimmed = newName.trim();
    if (trimmed.isEmpty() || parentSession() != juce::File())   // the song finds a subproject by its folder
        return false;
    if (trimmed == folder.getFileName())   // no change
    {
        name = trimmed;
        return true;
    }
    const auto legal = juce::File::createLegalFileName (trimmed);
    const auto parent = folder.exists() && ! isUntitled() ? folder.getParentDirectory() : sessionsRoot();
    const auto target = parent.getNonexistentChildFile (legal, {});
    if (isUntitled())
    {
        const auto old = folder;
        if (! saveAs (target))
            return false;
        old.deleteRecursively();
    }
    else
    {
        if (folder.isDirectory() && ! folder.moveFileTo (target))
            return false;
        relocate (target);
    }
    name = trimmed;
    return true;
}

bool Project::saveAs (const juce::File& target)
{
    if (target == folder)
        return save();
    if (target.isAChildOf (folder) || target.isAChildOf (unsavedRoot()) || target.existsAsFile()
        || target.getNumberOfChildFiles (juce::File::findFilesAndDirectories) > 0)
        return false;
    if (! target.createDirectory().wasOk())
        return false;
    if (folder.isDirectory() && ! folder.copyDirectoryTo (target))
    {
        target.deleteRecursively();
        return false;
    }
    relocate (target);
    name = target.getFileName();
    return save();
}

void Project::relocate (const juce::File& newFolder)
{
    const auto old = folder;
    folder = newFolder;
    auto follow = [&] (juce::File& f)
    {
        if (f.isAChildOf (old))
            f = folder.getChildFile (f.getRelativePathFrom (old));
    };
    auto followTrack = [&] (Track& t)
    {
        follow (t.frozenFile);
        for (auto& c : t.clips)
        {
            follow (c.file);
            for (auto& take : c.takes)
                follow (take.file);
        }
    };
    for (auto& t : tracks)
        followTrack (*t);
    for (auto* stack : { &undoStack, &redoStack })
        for (auto& snapshot : *stack)
            for (auto& t : snapshot.tracks)
                followTrack (t);
}

juce::var Project::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("bpm", bpm);
    o->setProperty ("timeSigNum", timeSigNum);
    o->setProperty ("startGroups", startGroups);
    o->setProperty ("timeSigDen", timeSigDen);
    if (! markers.empty())
    {
        juce::Array<juce::var> ms;
        for (auto& m : markers)
        {
            auto* mo = new juce::DynamicObject();
            mo->setProperty ("id", m.id.toString());
            mo->setProperty ("time", m.time);
            mo->setProperty ("end", m.end);
            mo->setProperty ("name", m.name);
            ms.add (juce::var (mo));
        }
        o->setProperty ("markers", ms);
    }
    if (! tempoMarkers.empty())
    {
        juce::Array<juce::var> marks;
        for (auto& m : tempoMarkers)
        {
            auto* mo = new juce::DynamicObject();
            mo->setProperty ("time", m.time);
            mo->setProperty ("bpm", m.bpm);
            mo->setProperty ("num", m.num);
            mo->setProperty ("den", m.den);
            if (m.glide)
                mo->setProperty ("glide", true);
            if (m.groups.isNotEmpty())
                mo->setProperty ("groups", m.groups);
            marks.add (juce::var (mo));
        }
        o->setProperty ("tempoMarkers", marks);
    }
    o->setProperty ("masterDb", (double) masterDb);
    o->setProperty ("masterEq", eqToVar (masterEq));
    {
        juce::Array<juce::var> master;
        for (auto& p : masterTrack.plugins)
            master.add (slotToVar (p));
        o->setProperty ("masterPlugins", master);
    }
    o->setProperty ("masterOut", masterOut);
    if (! masterSends.empty())
    {
        juce::Array<juce::var> ms;
        for (auto& s : masterSends)
        {
            auto* so = new juce::DynamicObject();
            so->setProperty ("id", s.id.toString());
            so->setProperty ("db", (double) s.db);
            so->setProperty ("mute", s.mute);
            if (s.to == Send::To::track)
                so->setProperty ("dest", s.dest.toString());
            writeSendRoute (*so, s);
            ms.add (juce::var (so));
        }
        o->setProperty ("masterSends", ms);
    }
    if (! routingLayout.empty())
    {
        auto* lo = new juce::DynamicObject();
        for (auto& [key, pt] : routingLayout)
        {
            juce::Array<juce::var> xy;
            xy.add (pt.x);
            xy.add (pt.y);
            lo->setProperty (key, xy);
        }
        o->setProperty ("routingLayout", juce::var (lo));
    }
    o->setProperty ("loopOn", loopOn);
    o->setProperty ("punchOn", punchOn);
    o->setProperty ("loopStart", loopStart);
    o->setProperty ("loopEnd", loopEnd);
    o->setProperty ("snap", snap);
    o->setProperty ("grid", gridDiv);
    o->setProperty ("polyNum", polyNum);
    o->setProperty ("polyDen", polyDen);
    o->setProperty ("metronome", metronome);
    o->setProperty ("ripple", rippleMode);
    o->setProperty ("showMasterTrack", showMasterTrack);
    o->setProperty ("clipSpectrum", clipSpectrum);
    o->setProperty ("countIn", countInBars);
    o->setProperty ("clickSound", clickSound);
    o->setProperty ("clickDb", (double) clickDb);
    o->setProperty ("clickAccent", clickAccent);
    o->setProperty ("clickOut", clickOut);
    o->setProperty ("clickGroups", clickGroups);
    o->setProperty ("clickPoly", clickPoly);
    o->setProperty ("clickPolyGroups", clickPolyGroups);
    o->setProperty ("monitor", monitor);

    juce::Array<juce::var> ts;
    for (auto& t : tracks)
    {
        auto* to = new juce::DynamicObject();
        to->setProperty ("id", t->id.toString());
        to->setProperty ("input", t->input == Track::Input::audio ? "audio" : "midi");
        to->setProperty ("name", t->name);
        to->setProperty ("colour", t->colour.toString());
        to->setProperty ("volumeDb", (double) t->volumeDb);
        to->setProperty ("pan", (double) t->pan);
        to->setProperty ("eq", eqToVar (t->eq));
        to->setProperty ("mute", t->mute);
        to->setProperty ("solo", t->solo);
        to->setProperty ("inputChannel", t->inputChannel);
        to->setProperty ("inputStereo", t->inputStereo);
        if (! t->tuning.empty())
        {
            juce::StringArray strings;
            for (int p : t->tuning)
                strings.add (juce::String (p));
            to->setProperty ("tuning", strings.joinIntoString (" "));
        }
        if (t->inputPatched)
            to->setProperty ("inputPatched", true);
        if (! t->moreInputs.empty())
        {
            juce::StringArray taps;   // "<channel>m" mono, "<channel>s" stereo pair
            for (auto& in : t->moreInputs)
                taps.add (juce::String (in.channel) + (in.stereo ? "s" : "m"));
            to->setProperty ("moreInputs", taps.joinIntoString (" "));
        }
        to->setProperty ("parent", t->parent.toString());
        to->setProperty ("collapsed", t->collapsed);
        if (t->halfFolded)
            to->setProperty ("halfFolded", true);
        if (t->takeLanes)
            to->setProperty ("takeLanes", true);
        if (t->height > 0)
            to->setProperty ("height", t->height);
        if (t->frozen)
        {
            to->setProperty ("frozen", relPath (t->frozenFile, folder));
            to->setProperty ("frozenLength", t->frozenLength);
        }
        if (t->autoMode != 0)
            to->setProperty ("autoMode", t->autoMode);
        if (t->editGroup > 0)
            to->setProperty ("editGroup", t->editGroup);
        to->setProperty ("outKind", t->out.kind == Output::Kind::master ? "master" : t->out.kind == Output::Kind::track ? "track" : t->out.kind == Output::Kind::none ? "none" : "hardware");
        to->setProperty ("outTrack", t->out.track.toString());
        to->setProperty ("outChannel", t->out.channel);
        juce::Array<juce::var> sends;
        for (auto& s : t->sends)
        {
            auto* so = new juce::DynamicObject();
            so->setProperty ("id", s.id.toString());
            so->setProperty ("dest", s.dest.toString());
            so->setProperty ("db", (double) s.db);
            so->setProperty ("pre", s.preFader);
            so->setProperty ("mute", s.mute);
            writeSendRoute (*so, s);
            sends.add (juce::var (so));
        }
        to->setProperty ("sends", sends);
        if (! t->fedBy.isNull())
        {
            to->setProperty ("fedBy", t->fedBy.toString());
            to->setProperty ("fedBus", t->fedBus);
        }
        juce::Array<juce::var> clips, plugins;
        for (auto& c : t->clips)
            clips.add (clipToVar (c, folder));
        for (auto& p : t->plugins)
            plugins.add (slotToVar (p));
        to->setProperty ("clips", clips);
        to->setProperty ("plugins", plugins);
        if (! t->envelopes.empty())
        {
            juce::Array<juce::var> envs;
            for (auto& e : t->envelopes)
            {
                auto* eo = new juce::DynamicObject();
                eo->setProperty ("id", e.id.toString());
                eo->setProperty ("target", e.target);
                eo->setProperty ("name", e.name);
                eo->setProperty ("shown", e.shown);
                if (e.height > 0)
                    eo->setProperty ("height", e.height);
                juce::Array<juce::var> pts;
                for (auto& p : e.points)
                {
                    juce::Array<juce::var> pv;
                    pv.add (p.time);
                    pv.add (p.value);
                    pv.add (p.shape);
                    pts.add (pv);
                }
                eo->setProperty ("points", pts);
                envs.add (juce::var (eo));
            }
            to->setProperty ("envelopes", envs);
        }
        if (! t->modulators.empty())
        {
            juce::Array<juce::var> mods;
            for (auto& m : t->modulators)
            {
                auto* mo = new juce::DynamicObject();
                mo->setProperty ("id", m.id.toString());
                mo->setProperty ("target", m.target);
                mo->setProperty ("name", m.name);
                mo->setProperty ("shape", m.shape);
                mo->setProperty ("on", m.on);
                mo->setProperty ("sync", m.sync);
                mo->setProperty ("rate", m.rate);
                mo->setProperty ("depth", m.depth);
                mo->setProperty ("center", m.center);
                mo->setProperty ("phase", m.phase);
                if (m.source.isNotEmpty())
                {
                    mo->setProperty ("source", m.source);
                    mo->setProperty ("invert", m.invert);
                    mo->setProperty ("attack", m.attack);
                    mo->setProperty ("release", m.release);
                }
                mods.add (juce::var (mo));
            }
            to->setProperty ("modulators", mods);
        }
        ts.add (juce::var (to));
    }
    o->setProperty ("tracks", ts);
    if (! branches.empty())
    {
        juce::Array<juce::var> bs;
        for (auto& b : branches)
        {
            auto* bo = new juce::DynamicObject();
            bo->setProperty ("id", b.id.toString());
            bo->setProperty ("name", b.name);
            if (b.id != currentBranch)
                bo->setProperty ("data", b.data);
            bs.add (juce::var (bo));
        }
        o->setProperty ("branches", bs);
        o->setProperty ("currentBranch", currentBranch.toString());
    }
    return juce::var (o);
}

bool Project::fromVar (const juce::var& v)
{
    if (! v.isObject())
        return false;
    bpm = juce::jlimit (20.0, 400.0, (double) v["bpm"]);
    timeSigNum = v.hasProperty ("timeSigNum") ? juce::jlimit (1, 32, (int) v["timeSigNum"]) : 4;
    { const int den = (int) v["timeSigDen"]; timeSigDen = (den == 1 || den == 2 || den == 4 || den == 8 || den == 16 || den == 32) ? den : 4; }
    markers.clear();
    if (auto* ms = v["markers"].getArray())
        for (auto& mv : *ms)
            if (std::isfinite ((double) mv["time"]) && std::isfinite ((double) mv["end"]) && markers.size() < 4096)
                markers.push_back ({ juce::Uuid (mv["id"].toString()), juce::jmax (0.0, (double) mv["time"]), juce::jmax (0.0, (double) mv["end"]), mv["name"].toString() });
    std::sort (markers.begin(), markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    startGroups = v["startGroups"].toString();
    tempoMarkers.clear();
    if (auto* marks = v["tempoMarkers"].getArray())
        for (auto& m : *marks)
        {
            const int den = (int) m["den"];
            tempoMarkers.push_back ({ juce::jmax (0.001, (double) m["time"]), juce::jlimit (20.0, 400.0, (double) m["bpm"]),
                                      juce::jlimit (1, 32, (int) m["num"]),
                                      (den == 1 || den == 2 || den == 4 || den == 8 || den == 16 || den == 32) ? den : 4 });
            tempoMarkers.back().glide = (bool) m["glide"];
            tempoMarkers.back().groups = m["groups"].toString();
        }
    std::sort (tempoMarkers.begin(), tempoMarkers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    masterDb = (float) (double) v["masterDb"];
    masterEq = eqFromVar (v["masterEq"]);
    masterTrack.plugins.clear();
    if (auto* ps = v["masterPlugins"].getArray())
        for (auto& pv : *ps)
        {
            PluginSlot s;
            if (slotFromVar (pv, s))
                masterTrack.plugins.push_back (std::move (s));
        }
    masterOut = juce::jlimit (0, 62, (int) v["masterOut"]);
    masterSends.clear();
    if (auto* ms = v["masterSends"].getArray())
        for (auto& sv : *ms)
        {
            Send s;
            s.id = juce::Uuid (sv["id"].toString());
            s.db = (float) (double) sv["db"];
            s.mute = (bool) sv["mute"];
            readSendRoute (sv, s);
            if (s.to == Send::To::track)
                s.dest = juce::Uuid (sv["dest"].toString());
            else
                s.to = Send::To::hardware;
            masterSends.push_back (s);
        }
    routingLayout.clear();
    if (auto* lo = v["routingLayout"].getDynamicObject())
        for (auto& nv : lo->getProperties())
            if (auto* xy = nv.value.getArray(); xy != nullptr && xy->size() == 2)
                routingLayout[nv.name.toString()] = { juce::jlimit (0, 100000, (int) (*xy)[0]), juce::jlimit (0, 100000, (int) (*xy)[1]) };
    loopOn = (bool) v["loopOn"];
    punchOn = (bool) v["punchOn"];
    punchStart = punchEnd = 0.0;   // follows the time selection, like Repeat
    loopStart = loopEnd = 0.0;   // Repeat follows the time selection; an old session's saved region is dropped
    snap = (bool) v["snap"];
    gridDiv = isGridDiv ((int) v["grid"]) ? (int) v["grid"] : 0;
    polyNum = juce::jlimit (0, 32, (int) v["polyNum"]);
    polyDen = v.hasProperty ("polyDen") && (int) v["polyDen"] >= 1 && (int) v["polyDen"] <= 32 && ((int) v["polyDen"] & ((int) v["polyDen"] - 1)) == 0 ? (int) v["polyDen"] : 4;
    metronome = (bool) v["metronome"];
    rippleMode = juce::jlimit (0, 2, (int) v["ripple"]);
    showMasterTrack = (bool) v["showMasterTrack"];
    clipSpectrum = (bool) v["clipSpectrum"];
    countInBars = juce::jlimit (0, 8, (int) v["countIn"]);
    clickSound = juce::jlimit (0, 1, (int) v["clickSound"]);
    clickDb = v.hasProperty ("clickDb") ? juce::jlimit (-40.0f, 0.0f, (float) (double) v["clickDb"]) : -9.0f;
    clickAccent = ! v.hasProperty ("clickAccent") || (bool) v["clickAccent"];
    clickOut = v.hasProperty ("clickOut") ? juce::jlimit (-1, 62, (int) v["clickOut"]) : -1;
    clickGroups = v["clickGroups"].toString();
    clickPoly = (bool) v["clickPoly"];
    clickPolyGroups = v["clickPolyGroups"].toString();
    monitor = (bool) v["monitor"];

    branches.clear();
    currentBranch = juce::Uuid::null();
    if (auto* bs = v["branches"].getArray())
        for (auto& bv : *bs)
            if (branches.size() < 64 && bv["id"].toString().isNotEmpty())
                branches.push_back ({ juce::Uuid (bv["id"].toString()), bv["name"].toString(), bv["data"] });
    if (! branches.empty())
    {
        currentBranch = juce::Uuid (v["currentBranch"].toString());
        const bool known = std::any_of (branches.begin(), branches.end(), [&] (auto& b) { return b.id == currentBranch; });
        if (! known)
            currentBranch = branches.front().id;
    }

    tracks.clear();
    if (auto* ts = v["tracks"].getArray())
        for (auto& tv : *ts)
        {
            auto t = std::make_unique<Track>();
            t->id = juce::Uuid (tv["id"].toString());
            t->input = (tv["input"].toString() == "midi" || tv["kind"].toString() == "midi") ? Track::Input::midi : Track::Input::audio;
            t->name = tv["name"].toString();
            t->colour = juce::Colour::fromString (tv["colour"].toString());
            t->volumeDb = (float) (double) tv["volumeDb"];
            t->pan = (float) (double) tv["pan"];
            t->eq = eqFromVar (tv["eq"]);
            t->mute = (bool) tv["mute"];
            t->solo = (bool) tv["solo"];
            for (auto& p : juce::StringArray::fromTokens (tv["tuning"].toString(), " ", ""))
                if (p.isNotEmpty() && t->tuning.size() < 12)
                    t->tuning.push_back (juce::jlimit (0, 127, p.getIntValue()));
            t->inputChannel = juce::jlimit (0, 62, (int) tv["inputChannel"]);
            t->inputStereo = (bool) tv["inputStereo"];
            t->inputPatched = (bool) tv["inputPatched"];
            for (auto& tap : juce::StringArray::fromTokens (tv["moreInputs"].toString(), " ", ""))
                if (tap.isNotEmpty() && (int) t->moreInputs.size() < maxInputTaps - 1)
                    t->moreInputs.push_back ({ juce::jlimit (0, 62, tap.getIntValue()), tap.endsWithChar ('s') });
            t->parent = juce::Uuid (tv["parent"].toString());
            t->collapsed = (bool) tv["collapsed"];
            t->halfFolded = (bool) tv["halfFolded"] && ! t->collapsed;
            t->autoMode = juce::jlimit (0, 4, (int) tv["autoMode"]);
            t->editGroup = juce::jlimit (0, 8, (int) tv["editGroup"]);
            t->takeLanes = (bool) tv["takeLanes"];
            t->height = juce::jlimit (0, 400, (int) tv["height"]);
            if (tv["frozen"].toString().isNotEmpty())
            {
                t->frozenFile = resolvePath (tv["frozen"].toString(), folder);
                t->frozenLength = juce::jmax (0.0, (double) tv["frozenLength"]);
                t->frozen = t->frozenFile.existsAsFile() && t->frozenLength > 0.0;
            }
            {
                const auto kind = tv["outKind"].toString();
                t->out.kind = kind == "track" ? Output::Kind::track : kind == "hardware" ? Output::Kind::hardware : kind == "none" ? Output::Kind::none : Output::Kind::master;
                t->out.track = juce::Uuid (tv["outTrack"].toString());
                t->out.channel = juce::jlimit (0, 62, (int) tv["outChannel"]);
            }
            if (tv.hasProperty ("fedBy"))
            {
                t->fedBy = juce::Uuid (tv["fedBy"].toString());
                t->fedBus = juce::jmax (1, (int) tv["fedBus"]);
            }
            if (auto* ss = tv["sends"].getArray())
                for (auto& sv : *ss)
                {
                    Send s;
                    s.id = juce::Uuid (sv["id"].toString());
                    s.dest = juce::Uuid (sv["dest"].toString());
                    s.db = (float) (double) sv["db"];
                    s.preFader = (bool) sv["pre"];
                    s.mute = (bool) sv["mute"];
                    readSendRoute (sv, s);
                    t->sends.push_back (s);
                }
            if (auto* cs = tv["clips"].getArray())
                for (auto& cv : *cs)
                    t->clips.push_back (clipFromVar (cv, folder));
            if (auto* ps = tv["plugins"].getArray())
                for (auto& pv : *ps)
                {
                    PluginSlot s;
                    if (slotFromVar (pv, s))
                        t->plugins.push_back (std::move (s));
                }
            if (auto* es = tv["envelopes"].getArray())
                for (auto& ev : *es)
                {
                    Envelope e;
                    e.id = juce::Uuid (ev["id"].toString());
                    e.target = ev["target"].toString();
                    e.name = ev["name"].toString();
                    e.shown = ! ev.hasProperty ("shown") || (bool) ev["shown"];
                    e.height = (int) ev["height"] > 0 ? juce::jlimit (24, 600, (int) ev["height"]) : 0;
                    if (auto* pts = ev["points"].getArray())
                        for (auto& pv : *pts)
                            if (auto* a = pv.getArray(); a != nullptr && a->size() == 3 && std::isfinite ((double) (*a)[0]) && std::isfinite ((double) (*a)[1]))
                                e.points.push_back ({ juce::jmax (0.0, (double) (*a)[0]), juce::jlimit (e.minValue(), e.maxValue(), (double) (*a)[1]),
                                                      juce::jlimit (0, 2, (int) (*a)[2]) });
                    std::sort (e.points.begin(), e.points.end(), [] (auto& x, auto& y) { return x.time < y.time; });
                    if (e.target.isNotEmpty() && t->envelopes.size() < 256)
                        t->envelopes.push_back (std::move (e));
                }
            if (auto* ms = tv["modulators"].getArray())
                for (auto& mv : *ms)
                {
                    Modulator m;
                    m.id = juce::Uuid (mv["id"].toString());
                    m.target = mv["target"].toString();
                    m.name = mv["name"].toString();
                    m.shape = juce::jlimit (0, 4, (int) mv["shape"]);
                    m.on = ! mv.hasProperty ("on") || (bool) mv["on"];
                    m.sync = (bool) mv["sync"];
                    auto num = [&] (const char* key, double lo, double hi, double fallback)
                    {
                        const double v = mv[key];
                        return std::isfinite (v) ? juce::jlimit (lo, hi, v) : fallback;
                    };
                    m.rate = num ("rate", m.minRate(), m.maxRate(), 1.0);
                    m.depth = num ("depth", 0.0, m.maxDepth(), 0.0);
                    m.center = num ("center", 0.0, 1.0, 0.5);
                    m.phase = num ("phase", 0.0, 1.0, 0.0);
                    m.source = mv["source"].toString();
                    m.invert = (bool) mv["invert"];
                    m.attack = num ("attack", 1.0, 2000.0, 10.0);
                    m.release = num ("release", 1.0, 5000.0, 150.0);
                    if (m.target.isNotEmpty() && t->modulators.size() < 64)
                        t->modulators.push_back (std::move (m));
                }
            tracks.push_back (std::move (t));
        }

    // A file can hold anything: drop folders that do not exist or loop, and put the tracks inside a folder right after it
    for (auto& t : tracks)
    {
        int guard = 0;
        auto* up = findTrack (t->parent);
        for (; up != nullptr && up != t.get() && guard < 64; up = findTrack (up->parent))
            ++guard;
        if (up != nullptr || (! t->parent.isNull() && findTrack (t->parent) == nullptr))
            t->parent = juce::Uuid::null();
    }
    std::vector<std::unique_ptr<Track>> ordered;
    std::function<void (const juce::Uuid&)> addWithChildren = [&] (const juce::Uuid& parent)
    {
        for (auto& t : tracks)
            if (t != nullptr && t->parent == parent)
            {
                const auto id = t->id;
                ordered.push_back (std::move (t));
                addWithChildren (id);
            }
    };
    addWithChildren (juce::Uuid::null());
    tracks = std::move (ordered);
    return true;
}

juce::var Project::arrangementVar() const
{
    auto v = toVar();
    v.getDynamicObject()->removeProperty ("branches");
    v.getDynamicObject()->removeProperty ("currentBranch");
    return v;
}

void Project::applyArrangement (const juce::var& data)
{
    Project one;
    one.folder = folder;
    if (! one.fromVar (data))
        return;
    for (auto& t : tracks)
        if (t != nullptr && trackWillBeRemoved)
            trackWillBeRemoved (t->id);
    tracks = std::move (one.tracks);
    markers = std::move (one.markers);
    tempoMarkers = std::move (one.tempoMarkers);
    bpm = one.bpm;
    timeSigNum = one.timeSigNum;
    startGroups = one.startGroups;
    timeSigDen = one.timeSigDen;
    sendStructure();
    sendClips();
    sendMix();
    sendSettings();
    sendAutomation();
}

juce::Uuid Project::createBranch (const juce::String& newName)
{
    const auto data = arrangementVar();
    if (branches.empty())
    {
        currentBranch = juce::Uuid();
        branches.push_back ({ currentBranch, TRANS ("Main"), data });
    }
    for (auto& b : branches)
        if (b.id == currentBranch)
            b.data = data;
    Branch made { juce::Uuid(), newName.trim().isNotEmpty() ? newName.trim() : TRANS ("Branch") + " " + juce::String ((int) branches.size()), data };
    currentBranch = made.id;
    branches.push_back (made);
    return made.id;
}

bool Project::switchBranch (const juce::Uuid& id)
{
    if (id == currentBranch)
        return false;
    auto target = std::find_if (branches.begin(), branches.end(), [&] (auto& b) { return b.id == id; });
    if (target == branches.end())
        return false;
    for (auto& b : branches)
        if (b.id == currentBranch)
            b.data = arrangementVar();
    undoStack.clear();
    redoStack.clear();
    applyArrangement (target->data);
    currentBranch = id;
    return true;
}

bool Project::renameBranch (const juce::Uuid& id, const juce::String& newName)
{
    for (auto& b : branches)
        if (b.id == id && newName.trim().isNotEmpty())
        {
            b.name = newName.trim();
            return true;
        }
    return false;
}

bool Project::deleteBranch (const juce::Uuid& id)
{
    if (id == currentBranch)
        return false;
    auto it = std::find_if (branches.begin(), branches.end(), [&] (auto& b) { return b.id == id; });
    if (it == branches.end())
        return false;
    branches.erase (it);
    if (branches.size() == 1)
    {
        branches.clear();
        currentBranch = juce::Uuid::null();
    }
    return true;
}

bool Project::mergeFromBranch (const juce::Uuid& branch, const juce::Uuid& trackId, int parts)
{
    auto it = std::find_if (branches.begin(), branches.end(), [&] (auto& b) { return b.id == branch; });
    if (branch == currentBranch || it == branches.end())
        return false;
    Project one;
    one.folder = folder;
    if (! one.fromVar (it->data))
        return false;
    const Track* from = nullptr;
    for (auto& t : one.tracks)
        if (t->id == trackId)
            from = t.get();
    if (from == nullptr)
        return false;

    checkpoint (true, true, true);
    if (auto* mine = findTrack (trackId))
    {
        if (parts & mergeClips)
        {
            mine->clips = from->clips;
            mine->envelopes = from->envelopes;
            mine->modulators = from->modulators;
            mine->autoMode = from->autoMode;
            mine->takeLanes = from->takeLanes;
            mine->frozen = from->frozen;
            mine->frozenFile = from->frozenFile;
            mine->frozenLength = from->frozenLength;
        }
        if (parts & mergeChain)
        {
            if (trackWillBeRemoved)
                trackWillBeRemoved (trackId);   // closes the plugin windows: the plugins they show are about to be replaced
            mine->plugins = from->plugins;
        }
        if (parts & mergeMix)
        {
            mine->volumeDb = from->volumeDb;
            mine->pan = from->pan;
            mine->eq = from->eq;
            mine->mute = from->mute;
            mine->solo = from->solo;
        }
    }
    else
    {
        // The track was deleted here: it comes back whole, and what pointed at tracks that are gone points at the master
        auto back = std::make_unique<Track> (*from);
        if (findTrack (back->parent) == nullptr)
            back->parent = juce::Uuid::null();
        if (back->out.kind == Output::Kind::track && findTrack (back->out.track) == nullptr)
            back->out = {};
        back->sends.erase (std::remove_if (back->sends.begin(), back->sends.end(), [&] (auto& s) { return findTrack (s.dest) == nullptr; }), back->sends.end());
        if (findTrack (back->fedBy) == nullptr)
        {
            back->fedBy = juce::Uuid::null();
            back->fedBus = 0;
        }
        tracks.push_back (std::move (back));
    }
    sendStructure();
    sendClips();
    sendMix();
    sendAutomation();
    return true;
}

std::vector<PluginSlot>* Project::findChain (const juce::Uuid& owner) const
{
    if (auto* t = findTrack (owner))
        return &t->plugins;
    auto* c = findClip (owner);
    return c != nullptr && c->type == Clip::Type::audio ? &c->plugins : nullptr;
}

juce::String Project::chainName (const juce::Uuid& owner) const
{
    if (auto* t = findTrack (owner))
        return t->name;
    auto* c = findClip (owner);
    return c != nullptr ? c->name : juce::String();
}

bool Project::chainLocked (const juce::Uuid& owner) const
{
    Track* t = findTrack (owner);
    if (t == nullptr)
        findClip (owner, &t);
    return t != nullptr && t->frozen;
}

void Project::eachChain (const std::function<void (std::vector<PluginSlot>&)>& use) const
{
    use (const_cast<Track&> (masterTrack).plugins);
    for (auto& t : tracks)
    {
        use (t->plugins);
        for (auto& c : t->clips)
            if (! c.plugins.empty())
                use (c.plugins);
    }
}

std::set<juce::String> Project::branchSlotIds() const
{
    std::set<juce::String> ids;
    for (auto& b : branches)
        if (b.id != currentBranch)
            if (auto* ts = b.data["tracks"].getArray())
                for (auto& tv : *ts)
                {
                    const auto add = [&ids] (const juce::var& chain)
                    {
                        if (auto* ps = chain.getArray())
                            for (auto& pv : *ps)
                                ids.insert (pv["id"].toString());
                    };
                    add (tv["plugins"]);
                    if (auto* clips = tv["clips"].getArray())
                        for (auto& cv : *clips)
                            add (cv["plugins"]);
                }
    return ids;
}

double Project::backupIntervalSeconds = 60.0;
int Project::backupsKept = 40;
int Project::undoDepth = 100;

bool Project::save() const
{
    folder.createDirectory();

    // Autosave overwrites the session within seconds, so keep dated copies of the previous version as a safety net
    if (projectFile().existsAsFile())
    {
        auto dir = folder.getChildFile ("Backups");
        auto backups = dir.findChildFiles (juce::File::findFiles, false, "*.redwing");
        ByName byName;
        backups.sort (byName);   // names start with the date: oldest first
        if (backups.isEmpty() || (juce::Time::getCurrentTime() - backups.getLast().getLastModificationTime()).inSeconds() >= backupIntervalSeconds)
        {
            dir.createDirectory();
            projectFile().copyFileTo (dir.getChildFile (juce::Time::getCurrentTime().formatted ("session %Y-%m-%d %H-%M-%S.redwing")));
            backups = dir.findChildFiles (juce::File::findFiles, false, "*.redwing");
            backups.sort (byName);
            while (backups.size() > backupsKept)
            {
                backups.getFirst().deleteFile();
                backups.remove (0);
            }
        }
    }
    return projectFile().replaceWithText (juce::JSON::toString (toVar(), false), false, false, "\n");
}

bool Project::load (const juce::File& file)
{
    auto v = juce::JSON::parse (file);
    if (! v.isObject())
        return false;
    auto dir = file.getParentDirectory();
    if (dir.getFileName() == "Backups")   // opening a backup restores it into the session folder it belongs to
        dir = dir.getParentDirectory();
    reset (dir);
    return fromVar (v);
}
}
