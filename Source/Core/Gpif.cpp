#include "Gpif.h"

#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace daw::gpif
{
namespace
{
juce::String esc (const juce::String& s)
{
    return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;");
}

const char* valueName (int type)
{
    static const char* names[] { "Whole", "Half", "Quarter", "Eighth", "16th", "32nd" };
    return names[juce::jlimit (0, 5, type)];
}

struct Value { int ticks, type, dots; };
constexpr Value values[] { { 192, 0, 0 }, { 144, 1, 1 }, { 96, 1, 0 }, { 72, 2, 1 }, { 48, 2, 0 }, { 36, 3, 1 }, { 24, 3, 0 }, { 18, 4, 1 }, { 12, 4, 0 }, { 6, 5, 0 } };

struct Rhythm { int type, dots; bool triplet; bool operator< (const Rhythm& o) const { return std::tie (type, dots, triplet) < std::tie (o.type, o.dots, o.triplet); } };
}

juce::String write (const juce::File& dest, const juce::String& title, const std::vector<TabPart>& parts)
{
    if (parts.empty())
        return TRANS ("Select a MIDI clip with notes first");

    // the bars of the file: those of all the parts, by their number
    int first = 1 << 30, last = -(1 << 30);
    for (auto& p : parts)
        for (auto& b : p.score.bars)
        {
            first = std::min (first, b.number);
            last = std::max (last, b.number);
        }
    if (first > last)
        return TRANS ("Select a MIDI clip with notes first");
    const int barCount = last - first + 1;
    auto barOf = [&] (const TabPart& p, int number) -> const notation::Bar*
    {
        for (auto& b : p.score.bars)
            if (b.number == number)
                return &b;
        return nullptr;
    };
    struct Meta { int num = 4, den = 4; double bpm = 0.0; };
    std::vector<Meta> metas ((size_t) barCount);
    for (int n = first; n <= last; ++n)
    {
        auto& m = metas[(size_t) (n - first)];
        bool have = false;
        for (auto& p : parts)
            if (auto* b = barOf (p, n); b != nullptr && ! have)
            {
                m.num = b->num;
                m.den = b->den;
                if (b->end > b->start)
                    m.bpm = 60.0 * ((double) b->num * 4.0 / (double) b->den) / (b->end - b->start);
                have = true;
            }
        if (! have && n > first)
        {
            m.num = metas[(size_t) (n - first - 1)].num;
            m.den = metas[(size_t) (n - first - 1)].den;
        }
    }

    std::vector<juce::String> rhythmXml, beatXml, noteXml, voiceXml, barXml;
    std::map<Rhythm, int> rhythmIds;
    auto rhythmId = [&] (int type, int dots, bool triplet)
    {
        const Rhythm r { type, dots, triplet };
        if (auto it = rhythmIds.find (r); it != rhythmIds.end())
            return it->second;
        juce::String x;
        x << "<Rhythm id=\"" << (int) rhythmXml.size() << "\"><NoteValue>" << valueName (type) << "</NoteValue>";
        if (triplet)
            x << "<PrimaryTuplet num=\"3\" den=\"2\"/>";
        if (dots > 0)
            x << "<AugmentationDot count=\"" << dots << "\"/>";
        x << "</Rhythm>";
        rhythmXml.push_back (x);
        return rhythmIds[r] = (int) rhythmXml.size() - 1;
    };
    auto restBeat = [&] (int type, int dots, bool triplet)
    {
        juce::String x;
        x << "<Beat id=\"" << (int) beatXml.size() << "\"><Rhythm ref=\"" << rhythmId (type, dots, triplet) << "\"/></Beat>";
        beatXml.push_back (x);
        return (int) beatXml.size() - 1;
    };

    juce::String tracksXml, masterBars;
    std::vector<juce::String> barIdsOfMaster ((size_t) barCount);
    for (size_t pi = 0; pi < parts.size(); ++pi)
    {
        const auto& part = parts[pi];
        std::set<int> tiedIn;
        for (int n = first; n <= last; ++n)
        {
            const auto* bar = barOf (part, n);
            const auto& meta = metas[(size_t) (n - first)];
            const int barTicks = meta.num * notation::wholeTick / meta.den;
            juce::String beats;
            auto addRests = [&] (int ticks)
            {
                for (auto& v : values)
                    while (ticks >= v.ticks)
                    {
                        beats << restBeat (v.type, v.dots, false) << " ";
                        ticks -= v.ticks;
                    }
            };
            if (bar == nullptr)
                addRests (barTicks);
            else
                for (auto& e : bar->staff[0])
                {
                    if (e.wholeBar)
                    {
                        addRests (barTicks);
                        continue;
                    }
                    std::vector<const notation::Head*> heads;
                    if (! e.rest)
                        for (auto& h : e.heads)
                            if (h.string > 0 && h.string <= (int) part.tuning.size())
                                heads.push_back (&h);
                    if (heads.empty())
                    {
                        beats << restBeat (e.type, e.dots, e.tuplet != 0) << " ";
                        tiedIn.clear();
                        continue;
                    }
                    juce::String notes;
                    std::set<int> tiedOut;
                    for (auto* h : heads)
                    {
                        const bool destination = tiedIn.count (h->midi) > 0;
                        juce::String x;
                        x << "<Note id=\"" << (int) noteXml.size() << "\">";
                        if (h->tie || destination)
                            x << "<Tie origin=\"" << (h->tie ? "true" : "false") << "\" destination=\"" << (destination ? "true" : "false") << "\"/>";
                        x << "<Properties><Property name=\"String\"><String>" << h->string - 1 << "</String></Property><Property name=\"Fret\"><Fret>" << h->fret
                          << "</Fret></Property></Properties></Note>";
                        noteXml.push_back (x);
                        notes << (int) noteXml.size() - 1 << " ";
                        if (h->tie)
                            tiedOut.insert (h->midi);
                    }
                    tiedIn = tiedOut;
                    juce::String x;
                    x << "<Beat id=\"" << (int) beatXml.size() << "\"><Rhythm ref=\"" << rhythmId (e.type, e.dots, e.tuplet != 0) << "\"/><Notes>" << notes.trim() << "</Notes></Beat>";
                    beatXml.push_back (x);
                    beats << (int) beatXml.size() - 1 << " ";
                }
            voiceXml.push_back ("<Voice id=\"" + juce::String ((int) voiceXml.size()) + "\"><Beats>" + beats.trim() + "</Beats></Voice>");
            const bool low = ! part.tuning.empty() && part.tuning.back() < 50;
            barXml.push_back ("<Bar id=\"" + juce::String ((int) barXml.size()) + "\"><Clef>" + (low ? "F4" : "G2") + "</Clef><Voices>" + juce::String ((int) voiceXml.size() - 1)
                              + " -1 -1 -1</Voices></Bar>");
            barIdsOfMaster[(size_t) (n - first)] << (int) barXml.size() - 1 << " ";
        }

        juce::String pitches;
        for (int p : part.tuning)
            pitches << p << " ";
        tracksXml << "<Track id=\"" << (int) pi << "\"><Name>" << esc (part.name) << "</Name><ShortName>" << esc (part.name.substring (0, 4)) << "</ShortName>"
                  << "<Staves><Staff><Properties><Property name=\"Tuning\"><Pitches>" << pitches.trim() << "</Pitches></Property>"
                  << "<Property name=\"CapoFret\"><Fret>0</Fret></Property></Properties></Staff></Staves></Track>";
    }

    const auto key = parts.front().score.fifths;
    for (int n = first; n <= last; ++n)
    {
        const auto& m = metas[(size_t) (n - first)];
        masterBars << "<MasterBar><Key><AccidentalCount>" << key << "</AccidentalCount><Mode>Major</Mode></Key><Time>" << m.num << "/" << m.den << "</Time><Bars>"
                   << barIdsOfMaster[(size_t) (n - first)].trim() << "</Bars></MasterBar>";
    }
    juce::String tempo, trackIds;
    double lastBpm = -1.0;
    for (int n = first; n <= last; ++n)
        if (const double bpm = metas[(size_t) (n - first)].bpm; bpm > 0.0 && std::abs (bpm - lastBpm) > 0.5)
        {
            tempo << "<Automation><Type>Tempo</Type><Linear>false</Linear><Bar>" << n - first << "</Bar><Position>0</Position><Visible>true</Visible><Value>"
                  << juce::String (bpm, 1) << " 2</Value></Automation>";
            lastBpm = bpm;
        }
    for (size_t i = 0; i < parts.size(); ++i)
        trackIds << (int) i << " ";

    auto list = [] (const char* tag, const std::vector<juce::String>& items)
    {
        juce::String x;
        x << "<" << tag << ">";
        for (auto& i : items)
            x << i;
        x << "</" << tag << ">";
        return x;
    };
    juce::String doc;
    doc << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<GPIF><GPVersion>7.0.0.0</GPVersion><GPRevision>1</GPRevision>"
        << "<Score><Title>" << esc (title) << "</Title><SubTitle></SubTitle><Artist></Artist><Album></Album><Words></Words><Music></Music><WordsAndMusic></WordsAndMusic>"
        << "<Copyright></Copyright><Tabber></Tabber><Instructions></Instructions><Notices></Notices></Score>"
        << "<MasterTrack><Tracks>" << trackIds.trim() << "</Tracks><Automations>" << tempo << "</Automations></MasterTrack>"
        << "<Tracks>" << tracksXml << "</Tracks><MasterBars>" << masterBars << "</MasterBars>" << list ("Bars", barXml) << list ("Voices", voiceXml)
        << list ("Beats", beatXml) << list ("Notes", noteXml) << list ("Rhythms", rhythmXml) << "</GPIF>\n";

    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("redwing-gp", "");
    temp.createDirectory();
    const auto scoreFile = temp.getChildFile ("score.gpif"), versionFile = temp.getChildFile ("VERSION");
    scoreFile.replaceWithText (doc, false, false, "\n");
    versionFile.replaceWithText ("7.0.0", false, false, "\n");
    juce::ZipFile::Builder zip;
    zip.addFile (versionFile, 9, "VERSION");
    zip.addFile (scoreFile, 9, "Content/score.gpif");
    dest.deleteFile();
    bool ok = false;
    {
        juce::FileOutputStream out (dest);
        ok = out.openedOk() && zip.writeToStream (out, nullptr);
    }
    temp.deleteRecursively();
    return ok ? juce::String() : TRANS ("Cannot write ") + dest.getFileName();
}

// Guitar Pro numbers some drum sounds its own way (rim shot 91, half-open hi-hat 92, ride edge 93 ...). Ours is General MIDI plus the extras of
// the kits (see plugins/Drums/Source/DrumMaps.h). -1: nothing to play
int drumNote (int gp)
{
    switch (gp)
    {
        case 91: return 40;                     // snare rim shot
        case 92: return 80;                     // hi-hat half open
        case 93: case 126: case 29: return 51;  // ride edge, middle, choke
        case 127: return 53;                    // ride bell
        case 30: return 49;                     // reverse cymbal
        case 31: case 33: return 37;            // sticks, metronome click: a side stick
        case 34: return 38;
        case 94: case 95: case 96: return 49;   // crash (high, medium) variants
        case 97: return 56;                     // crash high, choked
        case 98: return 75;                     // crash medium, choked
        default: return gp >= 35 && gp <= 81 ? gp : -1;   // the rest of General MIDI is the same; percussion above 81 is not in our kits
    }
}

namespace
{

// id -> element
std::map<int, const juce::XmlElement*> byId (const juce::XmlElement* parent, const char* child)
{
    std::map<int, const juce::XmlElement*> m;
    if (parent != nullptr)
        for (auto* e : parent->getChildWithTagNameIterator (child))
            m[e->getIntAttribute ("id")] = e;
    return m;
}

juce::Array<int> ints (const juce::String& s)
{
    juce::Array<int> a;
    for (auto& t : juce::StringArray::fromTokens (s, " \t\r\n", ""))
        if (t.isNotEmpty())
            a.add (t.getIntValue());
    return a;
}

const juce::XmlElement* propertyOf (const juce::XmlElement* props, const char* name)
{
    if (props != nullptr)
        for (auto* p : props->getChildWithTagNameIterator ("Property"))
            if (p->getStringAttribute ("name") == name)
                return p;
    return nullptr;
}
}

juce::String read (const juce::File& file, musicxml::Imported& out)
{
    std::unique_ptr<juce::XmlElement> root;
    {
        juce::ZipFile zip (file);
        root = juce::XmlDocument::parse (musicxml::zipEntryText (zip, "Content/score.gpif"));
    }
    if (root == nullptr || ! root->hasTagName ("GPIF"))
        return TRANS ("Not a Guitar Pro 7 or 8 file (.gp): ") + file.getFileName();

    if (auto* score = root->getChildByName ("Score"))
        out.title = score->getChildElementAllSubText ("Title", {}).trim();
    const auto bars = byId (root->getChildByName ("Bars"), "Bar"), voices = byId (root->getChildByName ("Voices"), "Voice"),
               beats = byId (root->getChildByName ("Beats"), "Beat"), notes = byId (root->getChildByName ("Notes"), "Note"),
               rhythms = byId (root->getChildByName ("Rhythms"), "Rhythm");

    if (auto* master = root->getChildByName ("MasterTrack"))
        if (auto* autos = master->getChildByName ("Automations"))
            for (auto* a : autos->getChildWithTagNameIterator ("Automation"))
                if (a->getChildElementAllSubText ("Type", {}) == "Tempo" && out.bpm == 0.0)
                    out.bpm = a->getChildElementAllSubText ("Value", {}).getDoubleValue();

    std::vector<const juce::XmlElement*> masterBars;
    if (auto* mb = root->getChildByName ("MasterBars"))
        for (auto* b : mb->getChildWithTagNameIterator ("MasterBar"))
            masterBars.push_back (b);
    if (masterBars.empty())
        return TRANS ("No notes in ") + file.getFileName();
    if (out.num == 0)
    {
        const auto t = juce::StringArray::fromTokens (masterBars.front()->getChildElementAllSubText ("Time", "4/4"), "/", "");
        if (t.size() == 2)
        {
            out.num = t[0].getIntValue();
            out.den = t[1].getIntValue();
        }
    }

    constexpr double maxQuarters = 40000.0;
    int trackIndex = 0;
    if (auto* tracks = root->getChildByName ("Tracks"))
        for (auto* track : tracks->getChildWithTagNameIterator ("Track"))
        {
            musicxml::ImportedPart part;
            part.name = track->getChildElementAllSubText ("Name", {}).trim();
            if (auto* set = track->getChildByName ("InstrumentSet"))
                part.drums = set->getChildElementAllSubText ("Type", {}).trim() == "drumKit";
            int capo = 0;
            const juce::XmlElement* staff = nullptr;
            if (auto* staves = track->getChildByName ("Staves"))
                staff = staves->getFirstChildElement();
            for (const juce::XmlElement* props : { (const juce::XmlElement*) track->getChildByName ("Properties"), staff != nullptr ? (const juce::XmlElement*) staff->getChildByName ("Properties") : nullptr })
            {
                if (auto* t = propertyOf (props, "Tuning"); t != nullptr && part.tuning.empty())
                    for (int p : ints (t->getChildElementAllSubText ("Pitches", {})))
                        if (part.tuning.size() < 12)
                            part.tuning.push_back (juce::jlimit (0, 127, p));
                if (auto* c = propertyOf (props, "CapoFret"))
                    capo = juce::jlimit (0, 36, c->getChildElementAllSubText ("Fret", "0").getIntValue());
            }
            if (part.tuning.empty())
                part.tuning = tab::presets().front().pitches;

            double barStart = 0.0;
            std::map<int, size_t> pending;   // a note tied on: string -> its place in part.notes
            for (auto* mb : masterBars)
            {
                const auto t = juce::StringArray::fromTokens (mb->getChildElementAllSubText ("Time", "4/4"), "/", "");
                const double barLength = t.size() == 2 && t[1].getIntValue() > 0 ? 4.0 * t[0].getIntValue() / t[1].getIntValue() : 4.0;
                const auto barIds = ints (mb->getChildElementAllSubText ("Bars", {}));
                if (trackIndex < barIds.size() && barIds[trackIndex] >= 0)
                    if (auto bar = bars.find (barIds[trackIndex]); bar != bars.end())
                        for (int voiceId : ints (bar->second->getChildElementAllSubText ("Voices", {})))
                        {
                            auto voice = voices.find (voiceId);
                            if (voiceId < 0 || voice == voices.end())
                                continue;
                            double pos = barStart;
                            for (int beatId : ints (voice->second->getChildElementAllSubText ("Beats", {})))
                            {
                                auto beat = beats.find (beatId);
                                if (beat == beats.end())
                                    continue;
                                auto* rh = beat->second->getChildByName ("Rhythm");
                                auto rhythm = rhythms.find (rh != nullptr ? rh->getIntAttribute ("ref") : -1);
                                if (rhythm == rhythms.end() || beat->second->getChildByName ("GraceNotes") != nullptr)
                                    continue;
                                static const std::map<juce::String, double> base { { "Whole", 4.0 }, { "Half", 2.0 }, { "Quarter", 1.0 }, { "Eighth", 0.5 },
                                                                                   { "16th", 0.25 }, { "32nd", 0.125 }, { "64th", 0.0625 }, { "128th", 0.03125 } };
                                auto b = base.find (rhythm->second->getChildElementAllSubText ("NoteValue", "Quarter").trim());
                                double d = b != base.end() ? b->second : 1.0;
                                if (auto* dot = rhythm->second->getChildByName ("AugmentationDot"))
                                {
                                    double add = d, total = d;
                                    for (int i = 0; i < juce::jlimit (0, 3, dot->getIntAttribute ("count", 1)); ++i)
                                        total += (add *= 0.5);
                                    d = total;
                                }
                                if (auto* tup = rhythm->second->getChildByName ("PrimaryTuplet"); tup != nullptr && tup->getIntAttribute ("num") > 0)
                                    d *= (double) tup->getIntAttribute ("den", 1) / (double) tup->getIntAttribute ("num");
                                if (pos + d > maxQuarters)
                                    break;
                                for (int noteId : ints (beat->second->getChildElementAllSubText ("Notes", {})))
                                {
                                    auto note = notes.find (noteId);
                                    if (note == notes.end())
                                        continue;
                                    auto* props = note->second->getChildByName ("Properties");
                                    if (part.drums)   // the number of the sound, not a string and a fret
                                    {
                                        auto* m = propertyOf (props, "Midi");
                                        const int hit = m != nullptr ? drumNote (m->getChildElementAllSubText ("Number", "-1").getIntValue()) : -1;
                                        if (hit >= 0)
                                            part.notes.push_back ({ pos, juce::jmin (d, 0.25), hit, 0, 0 });
                                        continue;
                                    }
                                    auto* s = propertyOf (props, "String");
                                    auto* f = propertyOf (props, "Fret");
                                    if (s == nullptr || f == nullptr)
                                        continue;   // a drum note, or one without a place on the neck
                                    const int string = s->getChildElementAllSubText ("String", "0").getIntValue() + 1, fret = f->getChildElementAllSubText ("Fret", "0").getIntValue();
                                    if (string < 1 || string > (int) part.tuning.size() || fret < 0 || fret > 36)
                                        continue;
                                    const int midi = juce::jlimit (0, 127, part.tuning[(size_t) string - 1] + fret + capo);
                                    auto* tie = note->second->getChildByName ("Tie");
                                    const bool destination = tie != nullptr && tie->getStringAttribute ("destination") == "true", origin = tie != nullptr && tie->getStringAttribute ("origin") == "true";
                                    if (auto it = pending.find (string); destination && it != pending.end() && std::abs (part.notes[it->second].start + part.notes[it->second].length - pos) < 1.0e-4)
                                    {
                                        part.notes[it->second].length += d;
                                        if (! origin)
                                            pending.erase (it);
                                        continue;
                                    }
                                    part.notes.push_back ({ pos, d, midi, string, fret });
                                    if (origin)
                                        pending[string] = part.notes.size() - 1;
                                }
                                pos += d;
                            }
                        }
                barStart += barLength;
                if (barStart > maxQuarters)
                    break;
            }
            ++trackIndex;
            if (! part.notes.empty())
                out.parts.push_back (std::move (part));
        }
    if (out.parts.empty())
        return TRANS ("No notes in ") + file.getFileName();
    return {};
}
}
