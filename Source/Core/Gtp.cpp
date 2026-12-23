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

struct Header { int num = 4, den = 4; gpif::RepeatBar repeat; };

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
            h.repeat = {};
            int closeValue = 0, alternative = 0;
            h.repeat.opens = (flags & 4) != 0;
            if (flags & 1)
                h.num = r.i8();
            if (flags & 2)
                h.den = r.i8();
            if (flags & 8)
                closeValue = r.i8();
            if (! v5())
            {
                if (flags & 16)
                    alternative = r.u8();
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
                    alternative = r.u8();
                if (flags & 3)
                    r.skip (4);
                if (! (flags & 16))
                    r.skip (1);
                r.u8();   // triplet feel
            }
            if (h.num < 1 || h.num > 64 || h.den < 1 || h.den > 64)
                r.bad = true;
            h.repeat.closes = closeValue > 0 ? closeValue - (v5() ? 1 : 0) : 0;
            if (alternative > 0 && v5())   // Guitar Pro 5 writes the endings as bits
                h.repeat.endings = (unsigned) alternative & 0xFF;
            else if (alternative > 0)   // before: how many endings there are, counted from the first one no bar of this repeat has taken
            {
                unsigned taken = 0;
                for (size_t k = headers.size(); k-- > 0;)
                {
                    taken |= headers[k].repeat.endings;
                    if (headers[k].repeat.opens)
                        break;
                }
                for (int e = 0; e < 8; ++e)
                    if (alternative > e && ! (taken & (1u << e)))
                        h.repeat.endings |= 1u << e;
            }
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

    // A bend: type, value, then the points: the position (60 to the whole note), the value (25 to a quarter tone) and whether it vibrates
    void bend (NoteFx& fx)
    {
        r.i8();
        r.i32();
        const int points = r.i32();
        fx.bendCount = 0;
        for (int i = 0; i < points && ! r.bad; ++i)
        {
            const int pos = r.i32(), value = r.i32();
            r.boolean();
            if (fx.bendCount < 6)
            {
                fx.bendPos[fx.bendCount] = (int8_t) juce::jlimit (0, 12, (int) std::lround (pos * 12.0 / 60.0));
                fx.bendVal[fx.bendCount] = (int8_t) juce::jlimit (-48, 48, (int) std::lround (value / 25.0));
                ++fx.bendCount;
            }
        }
    }

    void tremoloBar (NoteFx& fx, int value)   // Guitar Pro 3: a dip, down and back
    {
        fx.bendCount = 3;
        fx.bendPos[0] = 0;
        fx.bendVal[0] = 0;
        fx.bendPos[1] = 6;
        fx.bendVal[1] = (int8_t) juce::jlimit (-48, 48, (int) std::lround (-value / 25.0));
        fx.bendPos[2] = 12;
        fx.bendVal[2] = 0;
    }

    static int strokeSpeed (int v)   // the note value that the gap between strings of a stroke is, as a denominator
    {
        static const int d[] = { 0, 128, 64, 32, 16, 8, 4 };
        return v >= 1 && v <= 6 ? d[v] : 0;
    }

    void stroke (NoteFx& fx)
    {
        const int down = r.i8(), up = r.i8();
        // Guitar Pro 5 has the two the other way round
        const bool swap = v5();
        if (up > 0)
        {
            fx.flags |= swap ? NoteFx::strokeDown : NoteFx::strokeUp;
            fx.strokeSpeed = (uint8_t) strokeSpeed (up);
        }
        else if (down > 0)
        {
            fx.flags |= swap ? NoteFx::strokeUp : NoteFx::strokeDown;
            fx.strokeSpeed = (uint8_t) strokeSpeed (down);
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

    // The effects of the whole beat; they go to each of its notes
    void beatEffects (NoteFx& fx)
    {
        auto slap = [&fx] (int kind)
        {
            fx.flags |= kind == 1 ? NoteFx::tapped : kind == 2 ? NoteFx::slap : kind == 3 ? NoteFx::pop : 0u;
        };
        if (major == 3)
        {
            const int f1 = r.u8();
            if (f1 & 1)
                fx.flags |= NoteFx::vibrato;
            if (f1 & 2)
                fx.flags |= NoteFx::vibrato;
            if (f1 & 16)
                fx.flags |= NoteFx::fadeIn;
            if (f1 & 4)
            {
                fx.flags |= NoteFx::harmonic;
                fx.harmonicKind = NoteFx::natural;
            }
            if (f1 & 8)
            {
                fx.flags |= NoteFx::harmonic;
                fx.harmonicKind = NoteFx::artificial;
            }
            if (f1 & 32)
            {
                const int kind = r.u8();
                const int value = r.i32();
                if (kind == 0)
                    tremoloBar (fx, value);
                else
                    slap (kind);
            }
            if (f1 & 64)
                stroke (fx);
            return;
        }
        const int f1 = r.i8(), f2 = r.i8();
        if (f1 & 2)
            fx.flags |= NoteFx::vibrato;
        if (f1 & 16)
            fx.flags |= NoteFx::fadeIn;
        if (f1 & 32)
            slap (r.i8());
        if (f2 & 4)
            bend (fx);
        if (f1 & 64)
            stroke (fx);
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

    struct Grace
    {
        bool has = false, dead = false, onBeat = false;
        int fret = 0, denominator = 16;
    };

    void grace (Grace& g)
    {
        g.has = true;
        if (v5())
        {
            g.fret = r.u8();
            r.u8();   // velocity
            r.u8();   // transition
            const int d = r.u8();
            g.denominator = d >= 0 && d < 8 ? 1 << (7 - d) : 16;
            const int fl = r.u8();
            g.dead = (fl & 1) != 0;
            g.onBeat = (fl & 2) != 0;
        }
        else
        {
            g.fret = r.i8();
            r.u8();
            const int d = r.u8();
            g.denominator = d >= 0 && d < 8 ? 1 << (7 - d) : 16;
            r.i8();
            g.dead = g.fret == -1;
            g.fret = juce::jmax (0, g.fret);
        }
    }

    void noteEffects (NoteFx& fx, Grace& g)
    {
        if (major == 3)
        {
            const int f = r.u8();
            if (f & 2)
                fx.flags |= NoteFx::hopo;
            if (f & 8)
                fx.flags |= NoteFx::letRing;
            if (f & 4)
                fx.flags |= NoteFx::slideShift;
            if (f & 1)
                bend (fx);
            if (f & 16)
                grace (g);
            return;
        }
        const int f1 = r.i8(), f2 = r.i8();
        if (f1 & 2)
            fx.flags |= NoteFx::hopo;
        if (f1 & 8)
            fx.flags |= NoteFx::letRing;
        if (f2 & 1)
            fx.flags |= NoteFx::staccato;
        if (f2 & 2)
            fx.flags |= NoteFx::palmMute;
        if (f2 & 64)
            fx.flags |= NoteFx::vibrato;
        if (f1 & 1)
            bend (fx);
        if (f1 & 16)
            grace (g);
        if (f2 & 4)
        {
            const int v = r.i8();
            fx.flags |= NoteFx::tremoloPicking;
            fx.speed = (uint8_t) (v == 1 ? 8 : v == 2 ? 16 : 32);
        }
        if (f2 & 8)
        {
            if (! v5())
            {
                switch (r.i8())
                {
                    case 1: fx.flags |= NoteFx::slideShift; break;
                    case 2: fx.flags |= NoteFx::slideLegato; break;
                    case 3: fx.flags |= NoteFx::slideOutDown; break;
                    case 4: fx.flags |= NoteFx::slideOutUp; break;
                    case -1: fx.flags |= NoteFx::slideInBelow; break;
                    case -2: fx.flags |= NoteFx::slideInAbove; break;
                    default: break;
                }
            }
            else
            {
                const int k = r.u8();
                if (k & 1) fx.flags |= NoteFx::slideShift;
                if (k & 2) fx.flags |= NoteFx::slideLegato;
                if (k & 4) fx.flags |= NoteFx::slideOutDown;
                if (k & 8) fx.flags |= NoteFx::slideOutUp;
                if (k & 16) fx.flags |= NoteFx::slideInBelow;
                if (k & 32) fx.flags |= NoteFx::slideInAbove;
            }
        }
        if (f2 & 16)
        {
            const int kind = r.i8();
            fx.flags |= NoteFx::harmonic;
            if (kind == 1)
                fx.harmonicKind = NoteFx::natural;
            else if (kind == 3)
                fx.harmonicKind = NoteFx::tappedH;
            else if (kind == 4)
                fx.harmonicKind = NoteFx::pinch;
            else if (kind == 5)
                fx.harmonicKind = NoteFx::semi;
            else
                fx.harmonicKind = NoteFx::artificial;
            if (v5())
            {
                if (kind == 2)
                    r.skip (3);
                else if (kind == 3)
                    r.u8();
            }
        }
        if (f2 & 32)
        {
            fx.flags |= NoteFx::trill;
            fx.trillFret = (int8_t) r.i8();
            const int p = r.i8();
            fx.speed = (uint8_t) (p == 1 ? 16 : p == 2 ? 32 : 64);
        }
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
        NoteFx beatFx;
        if (flags & 8)
            beatEffects (beatFx);
        if (flags & 16)
            mixTableChange();

        const int stringFlags = r.u8();
        const int strings = (int) info.tuning.size();
        for (int s = 1; s <= strings && ! r.bad; ++s)
        {
            if (! (stringFlags & (1 << (7 - s))))
                continue;
            const int nf = r.u8();
            NoteFx fx;
            Grace g;
            if (nf & 4)
                fx.flags |= NoteFx::ghost;
            if (nf & 64)
                fx.flags |= NoteFx::accent;
            if (v5() && (nf & 2))
                fx.flags |= NoteFx::heavyAccent;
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
                noteEffects (fx, g);
            if (type == 3)
                fx.flags |= NoteFx::dead;
            fx.flags |= beatFx.flags;
            if (fx.bendCount == 0 && beatFx.bendCount > 0)
            {
                fx.bendCount = beatFx.bendCount;
                std::copy (beatFx.bendPos, beatFx.bendPos + 6, fx.bendPos);
                std::copy (beatFx.bendVal, beatFx.bendVal + 6, fx.bendVal);
            }
            if (fx.strokeSpeed == 0)
                fx.strokeSpeed = beatFx.strokeSpeed;
            if (beatFx.harmonicKind != 0 && fx.harmonicKind == 0)
                fx.harmonicKind = beatFx.harmonicKind;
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
                {
                    out.notes[pending->second].length += length;
                    out.notes[pending->second].fx.flags |= fx.flags & (NoteFx::vibrato | NoteFx::wideVibrato | NoteFx::letRing);
                }
                continue;
            }
            fret = juce::jlimit (0, 99, fret);
            const int pitch = juce::jlimit (0, 127, info.tuning[(size_t) s - 1] + fret + info.offset);
            musicxml::ImportedNote note { start, length, pitch, string, fret };
            note.fx = fx;
            if (g.has)   // a grace note: a short one just before the beat (or taking its time from the note, on the beat)
            {
                const double gl = juce::jmin (4.0 / (double) g.denominator, length * 0.5);
                NoteFx gfx;
                gfx.flags = NoteFx::grace | (g.dead ? NoteFx::dead : 0u);
                const int gpitch = juce::jlimit (0, 127, info.tuning[(size_t) s - 1] + g.fret + info.offset);
                if (g.onBeat)
                {
                    out.notes.push_back ({ start, gl, gpitch, string, g.fret, gfx });
                    note.start += gl;
                    note.length -= gl;
                }
                else
                    out.notes.push_back ({ juce::jmax (0.0, start - gl), gl, gpitch, string, g.fret, gfx });
            }
            out.notes.push_back (note);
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
    if (file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (block))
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
    std::vector<double> starts;   // where each bar of the file begins, repeats not unrolled
    for (size_t m = 0; m < g.headers.size() && ! r.bad && barStart < maxQuarters; ++m)
    {
        const auto& h = g.headers[m];
        const double barLength = 4.0 * h.num / h.den;
        starts.push_back (barStart);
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

    // the repeats: the notes of a bar are copied to each time it is played
    {
        std::vector<gpif::RepeatBar> repeats;
        for (size_t m = 0; m < starts.size(); ++m)
            repeats.push_back (g.headers[m].repeat);
        const auto order = gpif::playOrder (repeats);
        bool plain = order.size() == starts.size();
        for (size_t k = 0; plain && k < order.size(); ++k)
            plain = order[k] == k;
        if (! plain)
        {
            std::vector<double> lengths (starts.size());
            for (size_t m = 0; m < starts.size(); ++m)
                lengths[m] = 4.0 * g.headers[m].num / g.headers[m].den;
            size_t total = 0;
            for (auto& tn : notes)
            {
                std::vector<std::vector<size_t>> inBar (starts.size());
                for (size_t k = 0; k < tn.notes.size(); ++k)
                {
                    const auto it = std::upper_bound (starts.begin(), starts.end(), tn.notes[k].start + 1.0e-6);
                    if (it != starts.begin())
                        inBar[(size_t) (it - starts.begin()) - 1].push_back (k);
                }
                std::vector<musicxml::ImportedNote> unrolled;
                double at = 0.0;
                for (size_t bar : order)
                {
                    total += inBar[bar].size();   // counted before the notes are copied
                    if (total > 1000000 || at > maxQuarters)
                        return TRANS ("The file is too big: ") + file.getFileName();
                    for (size_t k : inBar[bar])
                    {
                        auto n = tn.notes[k];
                        n.start += at - starts[bar];
                        unrolled.push_back (n);
                    }
                    at += lengths[bar];
                }
                tn.notes = std::move (unrolled);
            }
        }
    }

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
    if ((head[0] == 'P' && head[1] == 'K') || (head[0] == 'B' && head[1] == 'C' && head[2] == 'F'))
        return gpif::read (file, out);
    return readBinary (file, out);
}
}
