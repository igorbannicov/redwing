#include "MusicXml.h"

#include <cmath>
#include <map>
#include <set>

namespace daw::musicxml
{
namespace
{
juce::String esc (const juce::String& s)
{
    return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;");
}

const char* typeName (int type)
{
    static const char* names[] { "whole", "half", "quarter", "eighth", "16th", "32nd" };
    return names[juce::jlimit (0, 5, type)];
}

constexpr int naturalPc[7] { 0, 2, 4, 5, 7, 9, 11 };

int floorDiv (int a, int b) { return a / b - (a % b != 0 && ((a < 0) != (b < 0)) ? 1 : 0); }

const char* accidentalName (int a)
{
    switch (a)
    {
        case 1: return "sharp";
        case 2: return "double-sharp";
        case -1: return "flat";
        case -2: return "flat-flat";
        case 9: return "natural";
        default: return nullptr;
    }
}

// The beams of one staff's events in a bar: for each event, the beam elements it carries
std::vector<juce::String> beamsOf (const std::vector<notation::Event>& events)
{
    std::vector<juce::String> out (events.size());
    for (size_t a = 0; a < events.size();)
    {
        size_t b = a + 1;
        if (events[a].beam != 0)
            while (b < events.size() && events[b].beam == events[a].beam)
                ++b;
        if (events[a].beam == 0 || b - a < 2)
        {
            a = b;
            continue;
        }
        for (int level = 1; level <= 3; ++level)
            for (size_t i = a; i < b;)
            {
                if (events[i].type < level + 2)
                {
                    ++i;
                    continue;
                }
                size_t j = i + 1;
                while (j < b && events[j].type >= level + 2)
                    ++j;
                for (size_t k = i; k < j; ++k)
                {
                    const char* what = j - i == 1 ? (i == a ? "forward hook" : "backward hook") : k == i ? "begin" : k + 1 == j ? "end" : "continue";
                    out[k] << "<beam number=\"" << level << "\">" << what << "</beam>";
                }
                i = j;
            }
        a = b;
    }
    return out;
}
}

juce::String write (const juce::String& title, const std::vector<PartScore>& parts)
{
    juce::String x;
    x << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" \"http://www.musicxml.org/dtds/partwise.dtd\">\n"
         "<score-partwise version=\"4.0\">\n"
         "<work><work-title>" << esc (title) << "</work-title></work>\n"
         "<identification><encoding><software>Redwing</software></encoding></identification>\n"
         "<part-list>\n";
    for (size_t p = 0; p < parts.size(); ++p)
        x << "<score-part id=\"P" << (int) (p + 1) << "\"><part-name>" << esc (parts[p].name) << "</part-name></score-part>\n";
    x << "</part-list>\n";

    for (size_t p = 0; p < parts.size(); ++p)
    {
        const auto& score = parts[p].score;
        x << "<part id=\"P" << (int) (p + 1) << "\">\n";
        std::set<int> tiedIn[2];   // the notes tied into the coming event, per staff
        double lastBpm = -1.0;
        for (size_t bi = 0; bi < score.bars.size(); ++bi)
        {
            const auto& bar = score.bars[bi];
            const int barTicks = bar.num * notation::wholeTick / bar.den;
            x << "<measure number=\"" << bar.number << "\">\n";
            if (bi == 0 || bar.showSignature)
            {
                x << "<attributes>";
                if (bi == 0)
                    x << "<divisions>48</divisions><key><fifths>" << score.fifths << "</fifths></key>";
                x << "<time><beats>" << bar.num << "</beats><beat-type>" << bar.den << "</beat-type></time>";
                if (bi == 0)
                    x << "<staves>2</staves><clef number=\"1\"><sign>G</sign><line>2</line></clef><clef number=\"2\"><sign>F</sign><line>4</line></clef>";
                x << "</attributes>\n";
            }
            if (bar.end > bar.start)
            {
                const double bpm = 60.0 * ((double) bar.num * 4.0 / (double) bar.den) / (bar.end - bar.start);
                if (std::abs (bpm - lastBpm) > 0.5)
                {
                    x << "<direction placement=\"above\"><direction-type><metronome><beat-unit>quarter</beat-unit><per-minute>" << juce::String (bpm, 1)
                      << "</per-minute></metronome></direction-type><sound tempo=\"" << juce::String (bpm, 2) << "\"/></direction>\n";
                    lastBpm = bpm;
                }
            }
            for (int staff = 0; staff < 2; ++staff)
            {
                const auto& events = bar.staff[staff];
                const auto beams = beamsOf (events);
                const int voice = staff == 0 ? 1 : 5;
                for (size_t k = 0; k < events.size(); ++k)
                {
                    const auto& e = events[k];
                    juce::String common;   // what follows the duration, up to the staff
                    common << "<voice>" << voice << "</voice>";
                    if (! e.wholeBar)
                    {
                        common << "<type>" << typeName (e.type) << "</type>";
                        for (int d = 0; d < e.dots; ++d)
                            common << "<dot/>";
                    }
                    juce::String modification, tupletMark;
                    if (e.tuplet != 0)
                    {
                        modification << "<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>";
                        const bool first = k == 0 || events[k - 1].tuplet != e.tuplet, last = k + 1 == events.size() || events[k + 1].tuplet != e.tuplet;
                        if (first)
                            tupletMark << "<tuplet type=\"start\" bracket=\"yes\"/>";
                        if (last)
                            tupletMark << "<tuplet type=\"stop\"/>";
                    }
                    if (e.rest)
                    {
                        x << "<note>" << (e.wholeBar ? "<rest measure=\"yes\"/>" : "<rest/>") << "<duration>" << (e.wholeBar ? barTicks : e.length) << "</duration>"
                          << common << modification << "<staff>" << staff + 1 << "</staff>";
                        if (tupletMark.isNotEmpty())
                            x << "<notations>" << tupletMark << "</notations>";
                        x << "</note>\n";
                        tiedIn[staff].clear();
                        continue;
                    }
                    std::set<int> tiedOut;
                    for (size_t h = 0; h < e.heads.size(); ++h)
                    {
                        const auto& head = e.heads[h];
                        const int letter = ((head.step % 7) + 7) % 7, octave = floorDiv (head.step, 7);
                        const int alter = head.midi - (12 * (octave + 1) + naturalPc[letter]);
                        const bool stop = tiedIn[staff].count (head.midi) > 0;
                        x << "<note>" << (h > 0 ? "<chord/>" : "") << "<pitch><step>" << "CDEFGAB"[letter] << "</step>";
                        if (alter != 0)
                            x << "<alter>" << alter << "</alter>";
                        x << "<octave>" << octave << "</octave></pitch><duration>" << e.length << "</duration>";
                        if (stop)
                            x << "<tie type=\"stop\"/>";
                        if (head.tie)
                            x << "<tie type=\"start\"/>";
                        x << common;
                        if (const char* acc = accidentalName (head.accidental))
                            x << "<accidental>" << acc << "</accidental>";
                        x << modification << "<staff>" << staff + 1 << "</staff>" << beams[k];
                        juce::String notations;
                        if (stop)
                            notations << "<tied type=\"stop\"/>";
                        if (head.tie)
                            notations << "<tied type=\"start\"/>";
                        if (h == 0)
                            notations << tupletMark;
                        if (notations.isNotEmpty())
                            x << "<notations>" << notations << "</notations>";
                        x << "</note>\n";
                        if (head.tie)
                            tiedOut.insert (head.midi);
                    }
                    tiedIn[staff] = tiedOut;
                }
                if (staff == 0)
                    x << "<backup><duration>" << barTicks << "</duration></backup>\n";
            }
            x << "</measure>\n";
        }
        x << "</part>\n";
    }
    x << "</score-partwise>\n";
    return x;
}

namespace
{
double textOf (const juce::XmlElement& parent, const char* tag, double fallback = 0.0)
{
    if (auto* c = parent.getChildByName (tag))
        return c->getAllSubText().trim().getDoubleValue();
    return fallback;
}
}

juce::String zipEntryText (juce::ZipFile& zip, const juce::String& name)
{
    const int i = zip.getIndexOfFileName (name);
    if (i < 0)
        return {};
    std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
    if (in == nullptr)
        return {};
    constexpr juce::int64 limit = 64 * 1024 * 1024;
    juce::MemoryOutputStream out;
    if (out.writeFromInputStream (*in, limit + 1) > limit)
        return {};
    return out.toString();
}

juce::String read (const juce::File& file, Imported& out)
{
    std::unique_ptr<juce::XmlElement> root;
    if (file.hasFileExtension ("mxl"))
    {
        juce::ZipFile zip (file);
        auto entryText = [&zip] (const juce::String& name) { return zipEntryText (zip, name); };
        juce::String path;
        if (auto container = juce::XmlDocument::parse (entryText ("META-INF/container.xml")))
            if (auto* files = container->getChildByName ("rootfiles"))
                if (auto* rf = files->getChildByName ("rootfile"))
                    path = rf->getStringAttribute ("full-path");
        if (path.isNotEmpty())
            root = juce::XmlDocument::parse (entryText (path));
    }
    else
        root = juce::XmlDocument::parse (file);

    if (root == nullptr)
        return TRANS ("Not a MusicXML file: ") + file.getFileName();
    if (root->hasTagName ("score-timewise"))
        return TRANS ("Only MusicXML that is written part by part (score-partwise) can be read");
    if (! root->hasTagName ("score-partwise"))
        return TRANS ("Not a MusicXML file: ") + file.getFileName();

    if (auto* work = root->getChildByName ("work"))
        out.title = work->getChildElementAllSubText ("work-title", {}).trim();
    if (out.title.isEmpty())
        out.title = root->getChildElementAllSubText ("movement-title", {}).trim();

    std::map<juce::String, juce::String> names;
    if (auto* list = root->getChildByName ("part-list"))
        for (auto* sp : list->getChildWithTagNameIterator ("score-part"))
            names[sp->getStringAttribute ("id")] = sp->getChildElementAllSubText ("part-name", {}).trim();

    constexpr double maxQuarters = 40000.0;   // about 3 hours at 220 bpm: more is a broken file
    constexpr int pcOf[7] { 0, 2, 4, 5, 7, 9, 11 };
    for (auto* part : root->getChildWithTagNameIterator ("part"))
    {
        ImportedPart ip;
        ip.name = names[part->getStringAttribute ("id")];
        double divisions = 1.0, pos = 0.0;
        std::map<int, size_t> pending;   // a note tied on to the next: its place in ip.notes
        auto tempo = [&out] (const juce::XmlElement& e)
        {
            if (out.bpm == 0.0 && e.hasAttribute ("tempo"))
                out.bpm = e.getDoubleAttribute ("tempo");
        };
        for (auto* measure : part->getChildWithTagNameIterator ("measure"))
        {
            double maxPos = pos, lastStart = pos;
            for (auto* e : measure->getChildIterator())
            {
                if (e->hasTagName ("attributes"))
                {
                    if (auto* d = e->getChildByName ("divisions"); d != nullptr && d->getAllSubText().getDoubleValue() > 0.0)
                        divisions = d->getAllSubText().getDoubleValue();
                    if (auto* t = e->getChildByName ("time"); t != nullptr && out.num == 0)
                    {
                        out.num = t->getChildElementAllSubText ("beats", "0").getIntValue();
                        out.den = t->getChildElementAllSubText ("beat-type", "0").getIntValue();
                    }
                }
                else if (e->hasTagName ("sound"))
                    tempo (*e);
                else if (e->hasTagName ("direction"))
                {
                    if (auto* s = e->getChildByName ("sound"))
                        tempo (*s);
                }
                else if (e->hasTagName ("backup") || e->hasTagName ("forward"))
                {
                    const double d = textOf (*e, "duration") / divisions;
                    if (! std::isfinite (d))
                        continue;
                    pos += e->hasTagName ("backup") ? -d : d;
                    pos = juce::jmin (pos, maxQuarters);
                    pos = juce::jmax (0.0, pos);
                    maxPos = juce::jmax (maxPos, pos);
                }
                else if (e->hasTagName ("note"))
                {
                    if (e->getChildByName ("grace") != nullptr)
                        continue;
                    const double d = textOf (*e, "duration") / divisions;
                    if (! std::isfinite (d) || pos + d > maxQuarters)
                        continue;
                    const bool chord = e->getChildByName ("chord") != nullptr;
                    const double start = chord ? lastStart : pos;
                    if (! chord)
                    {
                        lastStart = pos;
                        pos += d;
                        maxPos = juce::jmax (maxPos, pos);
                    }
                    auto* pitch = e->getChildByName ("pitch");
                    if (pitch == nullptr || d <= 0.0)
                        continue;
                    const int letter = juce::String ("CDEFGAB").indexOfChar (pitch->getChildElementAllSubText ("step", "C").trim()[0]);
                    if (letter < 0)
                        continue;
                    const int midi = juce::jlimit (0, 127, 12 * (pitch->getChildElementAllSubText ("octave", "4").getIntValue() + 1) + pcOf[letter]
                                                               + (int) std::lround (textOf (*pitch, "alter")));
                    bool stop = false, begin = false;
                    for (auto* t : e->getChildWithTagNameIterator ("tie"))
                    {
                        stop = stop || t->getStringAttribute ("type") == "stop";
                        begin = begin || t->getStringAttribute ("type") == "start";
                    }
                    if (auto it = pending.find (midi); stop && it != pending.end() && std::abs (ip.notes[it->second].start + ip.notes[it->second].length - start) < 1.0e-4)
                    {
                        ip.notes[it->second].length += d;
                        if (! begin)
                            pending.erase (it);
                        continue;
                    }
                    ip.notes.push_back ({ start, d, midi });
                    if (begin)
                        pending[midi] = ip.notes.size() - 1;
                }
            }
            pos = maxPos;
        }
        if (! ip.notes.empty())
            out.parts.push_back (std::move (ip));
    }
    if (out.parts.empty())
        return TRANS ("No notes in ") + file.getFileName();
    return {};
}
}
