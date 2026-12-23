#include "Gpif.h"

#include <cmath>
#include <map>

namespace daw::gpif
{
namespace
{
// Guitar Pro 3, 4 and 5 files: a stream of little-endian numbers and strings, read in the order the format has them. What the notes need is
// kept (pitch, string, fret, rhythm, ties); the effects are read to get past them.
struct Reader
{
    const unsigned char* d;
    size_t n, p = 0;
    bool bad = false;

    int u8()
    {
        if (p >= n)
        {
            bad = true;
            return 0;
        }
        return d[p++];
    }
    int i8() { return (int) (signed char) u8(); }
    int i16()
    {
        const int a = u8(), b = u8();
        return (int) (short) (a | (b << 8));
    }
    int i32()
    {
        unsigned v = 0;
        for (int i = 0; i < 4; ++i)
            v |= (unsigned) u8() << (8 * i);
        return (int) v;
    }
    bool boolean() { return u8() != 0; }
    void skip (size_t k)
    {
        if (k > n - p)
        {
            bad = true;
            p = n;
        }
        else
            p += k;
    }
    juce::String text (size_t count, size_t used)   // `count` bytes in the file, the first `used` of them are the text
    {
        if (count > n - p)
        {
            bad = true;
            p = n;
            return {};
        }
        const size_t len = juce::jmin (used, count);
        int letters = 0, cyrillic = 0;   // Russian files are in Windows-1251, the rest in Windows-1252 (Latin-1 is near enough): which is this?
        for (size_t i = 0; i < len; ++i)
        {
            const int c = d[p + i];
            letters += (c >= 0xC0 || (c >= 'A' && c <= 'z'));
            cyrillic += c >= 0xC0;
        }
        const bool russian = cyrillic >= 2 && cyrillic * 2 >= letters;
        juce::String s;
        for (size_t i = 0; i < len; ++i)
        {
            const int c = d[p + i];
            s += juce::String::charToString ((juce::juce_wchar) (russian && c >= 0xC0 ? 0x410 + (c - 0xC0) : russian && c == 0xA8 ? 0x401 : russian && c == 0xB8 ? 0x451 : c));
        }
        p += count;
        return s;
    }
    juce::String byteSizeString (int count)
    {
        const int size = u8();
        return count < 0 ? juce::String() : text ((size_t) count, (size_t) size);
    }
    juce::String intSizeString()
    {
        const int c = i32();
        return c < 0 ? (bad = true, juce::String()) : text ((size_t) c, (size_t) c);
    }
    juce::String intByteSizeString()
    {
        const int c = i32();
        if (c < 1)
            return {};
        return byteSizeString (c - 1);
    }
};

struct Header { int num = 4, den = 4; };

struct Gtp
{
    Reader r;
    int major = 0, minor = 0;
    bool v5() const { return major >= 5; }
    bool after50() const { return major > 5 || (major == 5 && minor > 0); }
    bool exactly50() const { return major == 5 && minor == 0; }

    struct TrackInfo
    {
        juce::String name;
        std::vector<int> tuning;   // as stored: the highest string first
        int offset = 0;
        bool drums = false;
    };
    std::vector<Header> headers;
    std::vector<TrackInfo> tracks;

    void rseInstrument()
    {
        r.i32();
        r.i32();
        r.i32();
        if (exactly50())
        {
            r.i16();
            r.skip (1);
        }
        else
            r.i32();
    }

    void info()
    {
        for (int i = 0; i < (v5() ? 9 : 8); ++i)
            r.intByteSizeString();
        const int notices = r.i32();
        for (int i = 0; i < notices && ! r.bad; ++i)
            r.intByteSizeString();
    }

    void measureHeaders (int count)
    {
        bool first = true;
        for (int i = 0; i < count && ! r.bad; ++i)
        {
            if (v5() && ! first)
                r.skip (1);
            const int flags = r.u8();
            Header h = headers.empty() ? Header() : headers.back();
            if (flags & 1)
                h.num = r.i8();
            if (flags & 2)
                h.den = r.i8();
            if (flags & 8)
                r.i8();   // repeat close
            if (! v5())
            {
                if (flags & 16)
                    r.u8();   // alternative ending
                if (flags & 32)
                {
                    r.intByteSizeString();
                    r.skip (4);
                }
                if (flags & 64)
                    r.skip (2);
            }
            else
            {
                if (flags & 32)
                {
                    r.intByteSizeString();
                    r.skip (4);
                }
                if (flags & 64)
                    r.skip (2);
                if (flags & 16)
                    r.u8();
                if (flags & 3)
                    r.skip (4);
                if (! (flags & 16))
                    r.skip (1);
                r.u8();   // triplet feel
            }
            if (h.num < 1 || h.num > 64 || h.den < 1 || h.den > 64)
                r.bad = true;
            headers.push_back (h);
            first = false;
        }
    }

    void trackList (int count, const std::vector<int>& channelIndexIsPercussion)
    {
        for (int i = 0; i < count && ! r.bad; ++i)
        {
            TrackInfo t;
            if (v5() && (i == 0 || exactly50()))
                r.skip (1);
            const int flags = r.u8();
            t.drums = (flags & 1) != 0;
            t.name = r.byteSizeString (40).trim();
            const int strings = r.i32();
            int tunings[7];
            for (int s = 0; s < 7; ++s)
                tunings[s] = r.i32();
            if (strings < 0 || strings > 7)
            {
                r.bad = true;
                return;
            }
            t.tuning.assign (tunings, tunings + strings);
            r.i32();   // port
            const int channel = r.i32() - 1;
            r.i32();   // effects channel
            if (channel >= 0 && channel < (int) channelIndexIsPercussion.size() && channelIndexIsPercussion[(size_t) channel])
                t.drums = true;
            r.i32();   // frets
            t.offset = r.i32();
            r.skip (4);   // colour
            if (v5())
            {
                r.i16();
                r.skip (3);
                r.skip (12);
                r.skip (12);   // the three clef numbers and 12 bytes
                rseInstrument();
                if (after50())
                {
                    r.skip (4);
                    r.intByteSizeString();
                    r.intByteSizeString();
                }
            }
            tracks.push_back (t);
        }
        if (v5())
            r.skip (exactly50() ? 2 : 1);
    }

    void bend()
    {
        r.i8();
        r.i32();
        const int points = r.i32();
        for (int i = 0; i < points && ! r.bad; ++i)
        {
            r.i32();
            r.i32();
            r.boolean();
        }
    }

    void chord (int stringCount)
    {
        juce::ignoreUnused (stringCount);
        if (v5())
        {
            r.skip (17);
            r.byteSizeString (21);
            r.skip (4);
            r.i32();
            for (int i = 0; i < 7; ++i)
                r.i32();
            r.skip (32);
            return;
        }
        if (! r.boolean())   // the old format
        {
            r.intByteSizeString();
            if (r.i32() != 0)
                for (int i = 0; i < 6; ++i)
                    r.i32();
            return;
        }
        r.boolean();
        r.skip (3);
        if (major == 3)
        {
            for (int i = 0; i < 5; ++i)
                r.i32();
            r.boolean();
            r.byteSizeString (22);
            for (int i = 0; i < 3; ++i)
                r.i32();
            r.i32();
            for (int i = 0; i < 6; ++i)
                r.i32();
            r.i32();
            for (int i = 0; i < 6; ++i)
                r.i32();
            for (int i = 0; i < 7; ++i)
                r.boolean();
            r.skip (1);
        }
        else
        {
            r.u8();
            r.u8();
            r.u8();
            r.i32();
            r.i32();
            r.boolean();
            r.byteSizeString (22);
            r.u8();
            r.u8();
            r.u8();
            r.i32();
            for (int i = 0; i < 7; ++i)
                r.i32();
            r.u8();
            r.skip (15);
            for (int i = 0; i < 7; ++i)
                r.boolean();
            r.skip (1);
            r.skip (7);
            r.boolean();
        }
    }

    void beatEffects()
    {
        if (major == 3)
        {
            const int f1 = r.u8();
            if (f1 & 32)
            {
                r.u8();
                r.i32();
            }
            if (f1 & 64)
                r.skip (2);
            return;
        }
        const int f1 = r.i8(), f2 = r.i8();
        if (f1 & 32)
            r.i8();
        if (f2 & 4)
            bend();
        if (f1 & 64)
            r.skip (2);
        if (f2 & 2)
            r.i8();
    }

    void mixTableChange()
    {
        int volume, balance, chorus, reverb, phaser, tremolo, tempo;
        if (v5())
        {
            r.i8();
            rseInstrument();
            if (exactly50())
                r.skip (1);
            volume = r.i8();
            balance = r.i8();
            chorus = r.i8();
            reverb = r.i8();
            phaser = r.i8();
            tremolo = r.i8();
            r.intByteSizeString();
            tempo = r.i32();
        }
        else
        {
            r.i8();
            volume = r.i8();
            balance = r.i8();
            chorus = r.i8();
            reverb = r.i8();
            phaser = r.i8();
            tremolo = r.i8();
            tempo = r.i32();
        }
        for (int v : { volume, balance, chorus, reverb, phaser, tremolo })
            if (v >= 0)
                r.i8();
        if (tempo >= 0)
        {
            r.i8();
            if (after50())
                r.boolean();
        }
        if (major >= 4)
            r.i8();   // which of them apply to all tracks
        if (v5())
        {
            r.i8();   // wah
            if (after50())
            {
                r.intByteSizeString();
                r.intByteSizeString();
            }
        }
    }

    void grace()
    {
        if (v5())
            r.skip (5);
        else
            r.skip (4);
    }

    void noteEffects()
    {
        if (major == 3)
        {
            const int f = r.u8();
            if (f & 1)
                bend();
            if (f & 16)
                grace();
            return;
        }
        const int f1 = r.i8(), f2 = r.i8();
        if (f1 & 1)
            bend();
        if (f1 & 16)
            grace();
        if (f2 & 4)
            r.i8();
        if (f2 & 8)
            r.i8();
        if (f2 & 16)
        {
            if (! v5())
                r.i8();
            else
                switch (r.i8())
                {
                    case 2: r.skip (3); break;
                    case 3: r.u8(); break;
                    default: break;
                }
        }
        if (f2 & 32)
            r.skip (2);
    }

    // The notes of one track, in quarter notes from the start of the file
    struct TrackNotes
    {
        std::vector<musicxml::ImportedNote> notes;
        std::map<int, size_t> pending;   // string (from the lowest, 1-based) -> the note a tie goes on from
    };

    double beat (size_t track, double start, TrackNotes& out)
    {
        const auto& info = tracks[track];
        const int flags = r.u8();
        const int status = (flags & 64) ? r.u8() : 1;   // 0 empty, 1 normal, 2 rest
        const int code = r.i8();
        if (code < -2 || code > 4)
        {
            r.bad = true;
            return 0.0;
        }
        double length = 4.0 / (double) (1 << (code + 2));
        if (flags & 1)
            length *= 1.5;
        if (flags & 32)
        {
            const int t = r.i32();
            static const std::map<int, int> times { { 3, 2 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 9, 8 }, { 10, 8 }, { 11, 8 }, { 12, 8 }, { 13, 8 } };
            if (auto it = times.find (t); it != times.end())
                length = length * it->second / t;
        }
        if (flags & 2)
            chord ((int) info.tuning.size());
        if (flags & 4)
            r.intByteSizeString();
        if (flags & 8)
            beatEffects();
        if (flags & 16)
            mixTableChange();

        const int stringFlags = r.u8();
        const int strings = (int) info.tuning.size();
        for (int s = 1; s <= strings && ! r.bad; ++s)
        {
            if (! (stringFlags & (1 << (7 - s))))
                continue;
            const int nf = r.u8();
            int type = 1;
            if (nf & 32)
                type = r.u8();
            if (! v5() && (nf & 1))
                r.skip (2);
            if (nf & 16)
                r.i8();
            int fret = 0;
            if (nf & 32)
                fret = r.i8();
            if (nf & 128)
                r.skip (2);
            if (v5())
            {
                if (nf & 1)
                    r.skip (8);
                r.u8();
            }
            if (nf & 8)
                noteEffects();
            if (r.bad)
                break;
            if (status == 2 || type == 0)
                continue;
            const int string = strings - s + 1;   // from the lowest
            if (info.drums)
            {
                if (type == 2)
                    continue;
                if (const int hit = drumNote (fret); hit >= 0)
                    out.notes.push_back ({ start, juce::jmin (length, 0.25), hit, 0, 0 });
                continue;
            }
            auto pending = out.pending.find (string);
            if (type == 2)   // a tie: the note goes on
            {
                if (pending != out.pending.end() && std::abs (out.notes[pending->second].start + out.notes[pending->second].length - start) < 1.0e-4)
                    out.notes[pending->second].length += length;
                continue;
            }
            fret = juce::jlimit (0, 99, fret);
            out.notes.push_back ({ start, length, juce::jlimit (0, 127, info.tuning[(size_t) s - 1] + fret + info.offset), string, fret });
            out.pending[string] = out.notes.size() - 1;
        }
        if (v5())
        {
            const int f2 = r.i16();
            if (f2 & 2048)
                r.u8();
        }
        return status == 0 ? 0.0 : length;
    }
};
}

juce::String readBinary (const juce::File& file, musicxml::Imported& out)
{
    juce::MemoryBlock block;
    if (! file.loadFileAsData (block) || block.getSize() > 64 * 1024 * 1024)
        return TRANS ("Cannot read ") + file.getFileName();
    Gtp g { { (const unsigned char*) block.getData(), block.getSize() } };
    const auto version = g.r.byteSizeString (30);
    const auto v = version.fromFirstOccurrenceOf ("v", false, false);
    if (! version.startsWith ("FICHIER GUITAR PRO") || v.isEmpty())
        return TRANS ("Not a Guitar Pro file: ") + file.getFileName();
    g.major = v.getIntValue();
    g.minor = v.fromFirstOccurrenceOf (".", false, false).getIntValue();
    if (g.major < 3 || g.major > 5)
        return TRANS ("This Guitar Pro version is not supported (3, 4, 5 and 7/8 are): ") + version;

    auto& r = g.r;
    g.info();
    if (g.major <= 4)
        r.boolean();   // triplet feel
    if (g.major >= 4)
    {
        r.i32();
        for (int i = 0; i < 5; ++i)
        {
            r.i32();
            r.intSizeString();
        }
    }
    if (g.v5())
    {
        if (g.after50())
        {
            r.i32();
            r.i32();
            r.skip (11);
        }
        r.skip (8 + 16 + 4 + 2);   // the page: size, margins, proportion, flags
        for (int i = 0; i < 10; ++i)
            r.intByteSizeString();
        r.intByteSizeString();      // the name of the tempo
    }
    const int tempo = r.i32();
    if (g.after50())
        r.boolean();
    if (g.v5())
    {
        r.i8();
        r.i32();
    }
    else
    {
        r.i32();
        if (g.major == 4)
            r.i8();
    }
    std::vector<int> percussion (64, 0);
    for (int i = 0; i < 64; ++i)
    {
        r.i32();
        r.skip (8);
        percussion[(size_t) i] = i % 16 == 9;
    }
    if (g.v5())
    {
        r.skip (19 * 2);   // the directions
        r.i32();           // the reverb
    }
    const int measures = r.i32(), trackCount = r.i32();
    if (r.bad || measures < 1 || measures > 20000 || trackCount < 1 || trackCount > 64)
        return TRANS ("The file is damaged: ") + file.getFileName();
    g.measureHeaders (measures);
    g.trackList (trackCount, percussion);
    if (r.bad)
        return TRANS ("The file is damaged: ") + file.getFileName();

    std::vector<Gtp::TrackNotes> notes (g.tracks.size());
    double barStart = 0.0;
    constexpr double maxQuarters = 40000.0;
    for (size_t m = 0; m < g.headers.size() && ! r.bad && barStart < maxQuarters; ++m)
    {
        const auto& h = g.headers[m];
        const double barLength = 4.0 * h.num / h.den;
        for (size_t t = 0; t < g.tracks.size() && ! r.bad; ++t)
        {
            for (int voice = 0; voice < (g.v5() ? 2 : 1) && ! r.bad; ++voice)
            {
                const int beats = r.i32();
                if (beats < 0 || beats > 2000)
                {
                    r.bad = true;
                    break;
                }
                double pos = barStart;
                for (int b = 0; b < beats && ! r.bad; ++b)
                    pos += g.beat (t, pos, notes[t]);
            }
            if (g.v5() && ! r.bad)
                r.u8();   // the line break of the measure of this track
        }
        barStart += barLength;
    }
    if (r.bad && out.parts.empty() && barStart <= 0.0)
        return TRANS ("The file is damaged: ") + file.getFileName();

    out.title = {};
    out.bpm = tempo > 0 && tempo < 1000 ? tempo : 0.0;
    out.num = g.headers.front().num;
    out.den = g.headers.front().den;
    for (size_t t = 0; t < g.tracks.size(); ++t)
    {
        if (notes[t].notes.empty())
            continue;
        musicxml::ImportedPart part;
        part.name = g.tracks[t].name;
        part.drums = g.tracks[t].drums;
        part.tuning.assign (g.tracks[t].tuning.rbegin(), g.tracks[t].tuning.rend());
        part.notes = std::move (notes[t].notes);
        out.parts.push_back (std::move (part));
    }
    if (out.parts.empty())
        return TRANS ("No notes in ") + file.getFileName();
    return {};
}

juce::String readAny (const juce::File& file, musicxml::Imported& out)
{
    juce::FileInputStream in (file);
    char head[4] {};
    if (! in.openedOk() || in.read (head, 4) != 4)
        return TRANS ("Cannot read ") + file.getFileName();
    if (head[0] == 'P' && head[1] == 'K')
        return gpif::read (file, out);
    if (head[0] == 'B' && head[1] == 'C' && head[2] == 'F')
        return TRANS ("The older .gpx (Guitar Pro 6) is not read; Guitar Pro 3, 4, 5 and 7/8 are");
    return readBinary (file, out);
}
}
