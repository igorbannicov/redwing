#include "Gpif.h"

#include <cmath>
#include <cstring>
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
        std::set<int> tiedIn, hopoIn;   // the notes that the last beat ties on, the strings that it hammers on from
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
                        hopoIn.clear();
                        continue;
                    }
                    juce::String notes;
                    std::set<int> tiedOut, hopoOut;
                    NoteFx beatFx;
                    for (auto* h : heads)
                    {
                        const bool destination = tiedIn.count (h->midi) > 0;
                        const auto& fx = h->fx;
                        beatFx.flags |= fx.flags & (NoteFx::strokeUp | NoteFx::strokeDown);
                        juce::String x, props;
                        x << "<Note id=\"" << (int) noteXml.size() << "\">";
                        if (fx.has (NoteFx::heavyAccent))
                            x << "<Accent>4</Accent>";
                        else if (fx.has (NoteFx::accent))
                            x << "<Accent>1</Accent>";
                        if (fx.has (NoteFx::ghost))
                            x << "<AntiAccent>Normal</AntiAccent>";
                        if (fx.has (NoteFx::letRing))
                            x << "<LetRing/>";
                        if (fx.has (NoteFx::vibrato | NoteFx::wideVibrato))
                            x << "<Vibrato>" << (fx.has (NoteFx::wideVibrato) ? "Wide" : "Slight") << "</Vibrato>";
                        if (h->tie || destination)
                            x << "<Tie origin=\"" << (h->tie ? "true" : "false") << "\" destination=\"" << (destination ? "true" : "false") << "\"/>";
                        if (fx.has (NoteFx::trill))
                            x << "<Trill>" << h->midi + fx.trillFret - h->fret << "</Trill>";
                        x << "<Properties><Property name=\"String\"><String>" << h->string - 1 << "</String></Property><Property name=\"Fret\"><Fret>" << h->fret
                          << "</Fret></Property>";
                        auto enable = [&x] (const char* name) { x << "<Property name=\"" << name << "\"><Enable/></Property>"; };
                        if (fx.has (NoteFx::hopo))
                        {
                            enable ("HopoOrigin");
                            hopoOut.insert (h->string);
                        }
                        if (hopoIn.count (h->string) > 0)
                            enable ("HopoDestination");
                        if (const int k = (fx.has (NoteFx::slideShift) ? 1 : 0) | (fx.has (NoteFx::slideLegato) ? 2 : 0) | (fx.has (NoteFx::slideOutDown) ? 4 : 0)
                                          | (fx.has (NoteFx::slideOutUp) ? 8 : 0) | (fx.has (NoteFx::slideInBelow) ? 16 : 0) | (fx.has (NoteFx::slideInAbove) ? 32 : 0); k != 0)
                            x << "<Property name=\"Slide\"><Flags>" << k << "</Flags></Property>";
                        if (fx.has (NoteFx::palmMute))
                            enable ("PalmMuted");
                        if (fx.has (NoteFx::dead))
                            enable ("Muted");
                        if (fx.has (NoteFx::tapped))
                            enable ("Tapped");
                        if (fx.has (NoteFx::slap))
                            enable ("Slapped");
                        if (fx.has (NoteFx::pop))
                            enable ("Popped");
                        if (fx.has (NoteFx::harmonic))
                        {
                            static const char* kinds[] = { "Natural", "Natural", "Artificial", "Tap", "Pinch", "Semi" };
                            x << "<Property name=\"HarmonicType\"><HType>" << kinds[juce::jlimit (0, 5, (int) fx.harmonicKind)] << "</HType></Property>"
                              << "<Property name=\"HarmonicFret\"><HFret>" << (fx.harmonicKind == NoteFx::natural ? h->fret : h->fret + 12) << "</HFret></Property>";
                        }
                        if (fx.bendCount >= 2)
                        {
                            enable ("Bended");
                            int mid = -1000;
                            for (int p = 1; p < fx.bendCount - 1; ++p)
                                mid = juce::jmax (mid, (int) fx.bendVal[p]);
                            auto offset = [&fx] (int p) { return (int) std::lround (fx.bendPos[p] * 100.0 / 12.0); };
                            x << "<Property name=\"BendOriginValue\"><Float>" << fx.bendVal[0] * 25 << "</Float></Property>";
                            if (mid > -1000)
                            {
                                int firstMid = 1, lastMid = fx.bendCount - 2;
                                x << "<Property name=\"BendMiddleValue\"><Float>" << mid * 25 << "</Float></Property>"
                                  << "<Property name=\"BendMiddleOffset1\"><Float>" << offset (firstMid) << "</Float></Property>"
                                  << "<Property name=\"BendMiddleOffset2\"><Float>" << offset (lastMid) << "</Float></Property>";
                            }
                            x << "<Property name=\"BendDestinationValue\"><Float>" << fx.bendVal[fx.bendCount - 1] * 25 << "</Float></Property>"
                              << "<Property name=\"BendDestinationOffset\"><Float>" << offset (fx.bendCount - 1) << "</Float></Property>";
                        }
                        x << "</Properties></Note>";
                        noteXml.push_back (x);
                        notes << (int) noteXml.size() - 1 << " ";
                        if (h->tie)
                            tiedOut.insert (h->midi);
                    }
                    tiedIn = tiedOut;
                    hopoIn = hopoOut;
                    juce::String x;
                    x << "<Beat id=\"" << (int) beatXml.size() << "\"><Rhythm ref=\"" << rhythmId (e.type, e.dots, e.tuplet != 0) << "\"/><Notes>" << notes.trim() << "</Notes>";
                    if (beatFx.has (NoteFx::strokeUp | NoteFx::strokeDown) && heads.size() >= 2)
                        x << "<Properties><Property name=\"Brush\"><Direction>" << (beatFx.has (NoteFx::strokeUp) ? "Up" : "Down") << "</Direction></Property></Properties>";
                    x << "</Beat>";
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
        // General MIDI sounds that our kits do not have; their numbers belong to other sounds of the kits (snare rest, splash, choked crash)
        case 39: return 38;                     // hand clap: a snare
        case 58: return 49;                     // vibraslap: a crash
        case 75: return 37;                     // claves: a side stick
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

// The way TuxGuitar plays repeats (its MidiRepeatController): the files of Guitar Pro 3 to 5 are written to be read that way
namespace
{
// "Float" or "Int" content of a property
double number (const juce::XmlElement* prop, const char* child, double fallback = 0.0)
{
    if (prop == nullptr)
        return fallback;
    for (auto* e = prop->getFirstChildElement(); e != nullptr; e = e->getNextElement())
        if (e->hasTagName (child) || e->hasTagName ("Float") || e->hasTagName ("Int"))
            return e->getAllSubText().getDoubleValue();
    return fallback;
}

// A bend of Guitar Pro 6 and later: values in hundredths of a tone's quarter (25 is a quarter tone ... 100 a whole tone), offsets in percent of the note
void readBend (const juce::XmlElement* props, const juce::String& prefix, NoteFx& fx, double scale)
{
    auto prop = [&] (const char* name) { return propertyOf (props, (prefix + name).toRawUTF8()); };
    const auto* origin = prop ("OriginValue");
    const auto* dest = prop ("DestinationValue");
    if (origin == nullptr && dest == nullptr && prop ("MiddleValue") == nullptr)
        return;
    struct P { double pos, value; };
    std::vector<P> points;
    points.push_back ({ number (prop ("OriginOffset"), "Float", 0.0), number (origin, "Float") });
    if (const auto* mid = prop ("MiddleValue"))
    {
        const double v = number (mid, "Float");
        points.push_back ({ number (prop ("MiddleOffset1"), "Float", 12.0), v });
        const double second = number (prop ("MiddleOffset2"), "Float", 12.0);
        if (second > points.back().pos + 0.5)
            points.push_back ({ second, v });
    }
    points.push_back ({ number (prop ("DestinationOffset"), "Float", 100.0), number (dest, "Float") });
    fx.bendCount = 0;
    for (auto& p : points)
        if (fx.bendCount < 6)
        {
            fx.bendPos[fx.bendCount] = (int8_t) juce::jlimit (0, 12, (int) std::lround (p.pos * 12.0 / 100.0));
            fx.bendVal[fx.bendCount] = (int8_t) juce::jlimit (-48, 48, (int) std::lround (p.value / 25.0 * scale));
            ++fx.bendCount;
        }
}

NoteFx withBend (NoteFx fx, const NoteFx& from)
{
    fx.bendCount = from.bendCount;
    std::copy (from.bendPos, from.bendPos + 6, fx.bendPos);
    std::copy (from.bendVal, from.bendVal + 6, fx.bendVal);
    return fx;
}

uint8_t strokeSpeedOf (const juce::XmlElement* beat)
{
    juce::ignoreUnused (beat);
    return 16;
}

bool flag (const juce::XmlElement* props, const char* name)
{
    return propertyOf (props, name) != nullptr;
}

// What the beat does to all of its notes: a brush or an arpeggio (a stroke), the whammy bar
NoteFx beatEffects (const juce::XmlElement* beat)
{
    NoteFx fx;
    const auto* props = beat->getChildByName ("Properties");
    const auto direction = beat->getChildElementAllSubText ("Arpeggio", {}).trim();
    juce::String brush = direction;
    if (const auto* b = propertyOf (props, "Brush"))
        brush = b->getChildElementAllSubText ("Direction", {}).trim();
    if (brush.isNotEmpty())
    {
        fx.flags |= brush == "Up" ? NoteFx::strokeUp : NoteFx::strokeDown;
        fx.strokeSpeed = strokeSpeedOf (beat);
    }
    if (flag (props, "WhammyBar"))
        readBend (props, "WhammyBar", fx, 1.0);
    return fx;
}

NoteFx noteEffects (const juce::XmlElement* note, const juce::XmlElement* props)
{
    NoteFx fx;
    if (const auto* hopo = propertyOf (props, "HopoOrigin"); hopo != nullptr)
        fx.flags |= NoteFx::hopo;
    if (const auto* s = propertyOf (props, "Slide"))
    {
        const int k = (int) number (s, "Flags");
        if (k & 1) fx.flags |= NoteFx::slideShift;
        if (k & 2) fx.flags |= NoteFx::slideLegato;
        if (k & 4) fx.flags |= NoteFx::slideOutDown;
        if (k & 8) fx.flags |= NoteFx::slideOutUp;
        if (k & 16) fx.flags |= NoteFx::slideInBelow;
        if (k & 32) fx.flags |= NoteFx::slideInAbove;
    }
    if (flag (props, "PalmMuted"))
        fx.flags |= NoteFx::palmMute;
    if (flag (props, "Muted"))
        fx.flags |= NoteFx::dead;
    if (flag (props, "Tapped") || flag (props, "LeftHandTapped"))
        fx.flags |= NoteFx::tapped;
    if (flag (props, "Slapped"))
        fx.flags |= NoteFx::slap;
    if (flag (props, "Popped"))
        fx.flags |= NoteFx::pop;
    if (note->getChildByName ("LetRing") != nullptr)
        fx.flags |= NoteFx::letRing;
    if (const auto v = note->getChildElementAllSubText ("Vibrato", {}).trim(); v.isNotEmpty())
        fx.flags |= v == "Wide" ? NoteFx::wideVibrato : NoteFx::vibrato;
    if (const auto a = note->getChildElementAllSubText ("AntiAccent", {}).trim(); a == "Normal")
        fx.flags |= NoteFx::ghost;
    if (const auto a = note->getChildElementAllSubText ("Accent", {}).trim(); a.isNotEmpty())
        fx.flags |= (a.getIntValue() & 4) ? NoteFx::heavyAccent : NoteFx::accent;
    if (const auto* h = propertyOf (props, "HarmonicType"))
    {
        const auto kind = h->getChildElementAllSubText ("HType", {}).trim();
        fx.flags |= NoteFx::harmonic;
        fx.harmonicKind = kind == "Natural" ? NoteFx::natural : kind == "Tap" ? NoteFx::tappedH : kind == "Pinch" ? NoteFx::pinch
                          : kind == "Semi" ? NoteFx::semi : NoteFx::artificial;
    }
    if (const auto t = note->getChildElementAllSubText ("Trill", {}).trim(); t.isNotEmpty())
    {
        fx.flags |= NoteFx::trill;
        fx.speed = 16;
        fx.trillFret = 0;   // set by the caller from the pitch
    }
    if (flag (props, "Bended"))
        readBend (props, "Bend", fx, 1.0);
    return fx;
}
}

std::vector<size_t> playOrder (const std::vector<RepeatBar>& bars)
{
    std::vector<size_t> order;
    size_t start = 0, last = 0;
    int number = 0;       // the time round
    unsigned ending = 0;  // the endings of the bar that began them; they hold until a repeat closes
    bool open = true;     // a repeat that closes with nothing opened it goes back to the start
    for (size_t i = 0; i < bars.size() && order.size() < 20000; ++i)
    {
        const auto& b = bars[i];
        bool play = true;
        if (b.opens)
        {
            start = i;
            open = true;
            if (i > last || order.empty())
            {
                number = 0;
                ending = 0;
            }
        }
        else
        {
            if (ending == 0)
                ending = b.endings;
            if (open && ending > 0 && ! (ending & (1u << number)))
            {
                play = false;
                if (b.closes > 0)
                    ending = 0;
            }
        }
        if (play)
        {
            order.push_back (i);
            last = juce::jmax (last, i);
            if (open && b.closes > 0)
            {
                if (number < b.closes || ending > 0)
                {
                    i = start - 1;   // the loop adds one (from 0, the wrap-around lands on 0)
                    ++number;
                }
                else
                {
                    number = 0;
                    open = false;
                }
                ending = 0;
            }
        }
    }
    return order;
}

namespace
{
// The compressed file system of a .gpx (Guitar Pro 6): "BCFZ", the size, then a stream of bits that either copies a run from what is
// already written or holds a few plain bytes; the result is "BCFS", a file system of 4096-byte blocks.
struct Bits
{
    const unsigned char* d;
    size_t n, p = 0;   // p in bits
    bool end() const { return p >= n * 8; }
    int bit()
    {
        if (end())
            return 0;
        const int v = (d[p >> 3] >> (7 - (p & 7))) & 1;
        ++p;
        return v;
    }
    int bits (int count)   // the first bit is the highest
    {
        int v = 0;
        for (int i = 0; i < count; ++i)
            v = (v << 1) | bit();
        return v;
    }
    int bitsReversed (int count)   // the first bit is the lowest
    {
        int v = 0;
        for (int i = 0; i < count; ++i)
            v |= bit() << i;
        return v;
    }
};

int le32 (const std::vector<unsigned char>& v, size_t at)
{
    if (at + 4 > v.size())
        return 0;
    return (int) ((unsigned) v[at] | (unsigned) v[at + 1] << 8 | (unsigned) v[at + 2] << 16 | (unsigned) v[at + 3] << 24);
}

// The score.gpif of a .gpx, empty if there is none
juce::String gpxScore (const juce::MemoryBlock& file)
{
    constexpr size_t limit = 64 * 1024 * 1024;
    const auto* d = (const unsigned char*) file.getData();
    if (file.getSize() < 8)
        return {};
    std::vector<unsigned char> fs;
    if (std::memcmp (d, "BCFZ", 4) == 0)
    {
        const size_t expected = (size_t) (unsigned) ((unsigned) d[4] | (unsigned) d[5] << 8 | (unsigned) d[6] << 16 | (unsigned) d[7] << 24);
        if (expected > limit)
            return {};
        Bits in { d + 8, file.getSize() - 8 };
        while (! in.end() && fs.size() < expected)
        {
            if (in.bit() == 1)
            {
                const int word = in.bits (4);
                const int offset = in.bitsReversed (word), size = in.bitsReversed (word);
                if (offset <= 0 || (size_t) offset > fs.size())
                    return {};
                const size_t from = fs.size() - (size_t) offset;
                for (int i = 0; i < size && fs.size() < limit; ++i)
                    fs.push_back (fs[from + (size_t) i]);
            }
            else
            {
                const int size = in.bitsReversed (2);
                for (int i = 0; i < size; ++i)
                    fs.push_back ((unsigned char) in.bits (8));
            }
        }
    }
    else if (std::memcmp (d, "BCFS", 4) == 0)
        fs.assign (d, d + file.getSize());
    else
        return {};
    if (fs.size() < 4 || std::memcmp (fs.data(), "BCFS", 4) != 0)
        return {};

    constexpr size_t block = 0x1000, magic = 4;   // the blocks are counted from after "BCFS"
    for (size_t at = magic + block; at + 4 <= fs.size(); at += block)
    {
        if (le32 (fs, at) != 2)   // a file entry
            continue;
        juce::String name;
        for (size_t i = 0; i < 127 && at + 4 + i < fs.size() && fs[at + 4 + i] != 0; ++i)
            name += juce::String::charToString ((juce::juce_wchar) fs[at + 4 + i]);
        if (name != "score.gpif")
            continue;
        const int size = le32 (fs, at + 0x8C);
        if (size < 0 || (size_t) size > limit)
            return {};
        std::vector<char> text;
        for (size_t k = 0; at + 0x94 + 4 * k + 4 <= fs.size(); ++k)
        {
            const int index = le32 (fs, at + 0x94 + 4 * k);
            if (index <= 0 || magic + (size_t) index * block >= fs.size())
                break;
            const size_t from = magic + (size_t) index * block;
            const size_t take = juce::jmin (block, fs.size() - from, (size_t) size - text.size());
            text.insert (text.end(), fs.begin() + (long) from, fs.begin() + (long) (from + take));
            if (text.size() >= (size_t) size)
                break;
        }
        return juce::String::fromUTF8 (text.data(), (int) text.size());
    }
    return {};
}
}

juce::String read (const juce::File& file, musicxml::Imported& out)
{
    std::unique_ptr<juce::XmlElement> root;
    char magic[4] {};
    if (juce::FileInputStream in (file); in.openedOk())
        in.read (magic, 4);
    if (std::memcmp (magic, "BCF", 3) == 0)
    {
        juce::MemoryBlock block;
        if (file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (block))
            return TRANS ("Cannot read ") + file.getFileName();
        root = juce::XmlDocument::parse (gpxScore (block));
    }
    else
    {
        juce::ZipFile zip (file);
        root = juce::XmlDocument::parse (musicxml::zipEntryText (zip, "Content/score.gpif"));
    }
    if (root == nullptr || ! root->hasTagName ("GPIF"))
        return TRANS ("Not a Guitar Pro file: ") + file.getFileName();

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

    std::vector<RepeatBar> repeats;
    for (auto* mb : masterBars)
    {
        RepeatBar r;
        if (auto* rep = mb->getChildByName ("Repeat"))
        {
            r.opens = rep->getStringAttribute ("start") == "true";
            if (rep->getStringAttribute ("end") == "true")
                r.closes = juce::jlimit (1, 98, rep->getIntAttribute ("count", 2) - 1);
        }
        for (int e : ints (mb->getChildElementAllSubText ("AlternateEndings", {})))
            if (e >= 1 && e <= 31)
                r.endings |= 1u << (e - 1);
        repeats.push_back (r);
    }
    const auto order = playOrder (repeats);

    constexpr double maxQuarters = 40000.0;
    constexpr size_t maxNotes = 1000000;
    size_t totalNotes = 0;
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
            for (const size_t mbIndex : order)
            {
                auto* mb = masterBars[mbIndex];
                const auto t = juce::StringArray::fromTokens (mb->getChildElementAllSubText ("Time", "4/4"), "/", "");
                const bool sane = t.size() == 2 && t[0].getIntValue() >= 1 && t[0].getIntValue() <= 64 && t[1].getIntValue() >= 1 && t[1].getIntValue() <= 64;
                const double barLength = sane ? 4.0 * t[0].getIntValue() / t[1].getIntValue() : 4.0;
                const auto barIds = ints (mb->getChildElementAllSubText ("Bars", {}));
                if (trackIndex < barIds.size() && barIds[trackIndex] >= 0)
                    if (auto bar = bars.find (barIds[trackIndex]); bar != bars.end())
                    {
                        int voiceCount = 0;
                        for (int voiceId : ints (bar->second->getChildElementAllSubText ("Voices", {})))
                        {
                            if (++voiceCount > 4)   // the format has 4 voices to a bar
                                break;
                            auto voice = voices.find (voiceId);
                            if (voiceId < 0 || voice == voices.end())
                                continue;
                            double pos = barStart, graceOnBeat = 0.0;
                            for (int beatId : ints (voice->second->getChildElementAllSubText ("Beats", {})))
                            {
                                auto beat = beats.find (beatId);
                                if (beat == beats.end())
                                    continue;
                                auto* rh = beat->second->getChildByName ("Rhythm");
                                auto rhythm = rhythms.find (rh != nullptr ? rh->getIntAttribute ("ref") : -1);
                                if (rhythm == rhythms.end())
                                    continue;
                                const auto graceKind = beat->second->getChildElementAllSubText ("GraceNotes", {}).trim();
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
                                if (auto* tup = rhythm->second->getChildByName ("PrimaryTuplet"); tup != nullptr && tup->getIntAttribute ("num") >= 1 && tup->getIntAttribute ("num") <= 64 && tup->getIntAttribute ("den", 1) >= 1 && tup->getIntAttribute ("den", 1) <= 64)
                                    d *= (double) tup->getIntAttribute ("den", 1) / (double) tup->getIntAttribute ("num");
                                if (pos + d > maxQuarters)
                                    break;
                                const NoteFx beatFx = beatEffects (beat->second);
                                const double graceLength = juce::jmin (d, 0.125);
                                if (totalNotes + part.notes.size() > maxNotes)
                                    return TRANS ("The file is too big: ") + file.getFileName();
                                for (int noteId : ints (beat->second->getChildElementAllSubText ("Notes", {})))
                                {
                                    auto note = notes.find (noteId);
                                    if (note == notes.end())
                                        continue;
                                    if (totalNotes + part.notes.size() > maxNotes)
                                        return TRANS ("The file is too big: ") + file.getFileName();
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
                                    int harmonicFret = 0;
                                    if (auto* hf = propertyOf (props, "HarmonicFret"))
                                        harmonicFret = (int) std::lround (hf->getChildElementAllSubText ("HFret", "0").getDoubleValue());
                                    auto* tie = note->second->getChildByName ("Tie");
                                    const bool destination = tie != nullptr && tie->getStringAttribute ("destination") == "true", origin = tie != nullptr && tie->getStringAttribute ("origin") == "true";
                                    if (auto it = pending.find (string); destination && it != pending.end() && std::abs (part.notes[it->second].start + part.notes[it->second].length - pos) < 1.0e-4)
                                    {
                                        part.notes[it->second].length += d;
                                        if (! origin)
                                            pending.erase (it);
                                        continue;
                                    }
                                    if (destination)   // a tie from a note that is not there (a grace note, say): nothing to go on from
                                        continue;
                                    NoteFx fx = noteEffects (note->second, props);
                                    if (fx.has (NoteFx::trill))   // the other note of the trill is given as a pitch
                                        fx.trillFret = (int8_t) juce::jlimit (-36, 36, note->second->getChildElementAllSubText ("Trill", "0").getIntValue() - (midi - fret));
                                    fx.flags |= beatFx.flags;
                                    if (fx.bendCount == 0 && beatFx.bendCount > 0)
                                        fx = withBend (fx, beatFx);
                                    if (fx.strokeSpeed == 0)
                                        fx.strokeSpeed = beatFx.strokeSpeed;
                                    if (fx.has (NoteFx::harmonic) && fx.harmonicKind == NoteFx::tappedH)
                                        fx.trillFret = (int8_t) juce::jlimit (0, 36, harmonicFret);
                                    if (graceKind.isNotEmpty())   // a grace note: short, just before the beat, or on it and taking the time from the next one
                                    {
                                        fx.flags |= NoteFx::grace;
                                        part.notes.push_back ({ graceKind == "OnBeat" ? pos : juce::jmax (0.0, pos - graceLength), graceLength, midi, string, fret, fx });
                                        graceOnBeat = graceKind == "OnBeat" ? graceLength : graceOnBeat;
                                        continue;
                                    }
                                    const double shift = graceOnBeat;
                                    part.notes.push_back ({ pos + shift, juce::jmax (0.03, d - shift), midi, string, fret, fx });
                                    if (origin)
                                        pending[string] = part.notes.size() - 1;
                                }
                                if (graceKind.isEmpty())
                                {
                                    graceOnBeat = 0.0;
                                    pos += d;
                                }
                            }
                        }
                    }
                barStart += barLength;
                if (barStart > maxQuarters)
                    break;
            }
            ++trackIndex;
            totalNotes += part.notes.size();
            if (! part.notes.empty())
                out.parts.push_back (std::move (part));
        }
    if (out.parts.empty())
        return TRANS ("No notes in ") + file.getFileName();
    return {};
}
}
