#include "Chords.h"
#include <array>

namespace daw
{
namespace
{
juce::String nameOf (const std::array<double, 12>& weight, int bass)
{
    static const char* const roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    struct Shape { const char* suffix; std::vector<int> tones; };
    static const std::vector<Shape> shapes { { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "5", { 0, 7 } }, { "7", { 0, 4, 7, 10 } },
                                             { "maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } }, { "sus4", { 0, 5, 7 } },
                                             { "sus2", { 0, 2, 7 } }, { "dim", { 0, 3, 6 } } };
    double total = 0.0, loudest = 0.0;
    for (auto w : weight)
    {
        total += w;
        loudest = juce::jmax (loudest, w);
    }
    auto sounds = [&] (int pc) { return weight[(size_t) (pc % 12)] > 0.15 * loudest; };
    int classes = 0;
    for (int pc = 0; pc < 12; ++pc)
        classes += loudest > 0.0 && sounds (pc) ? 1 : 0;
    if (classes < 2)   // a single note is no chord
        return {};

    double best = 0.5;
    juce::String name;
    for (int root = 0; root < 12; ++root)
        for (auto& shape : shapes)
        {
            double inside = 0.0;
            int missing = 0;
            bool bassInside = false;
            for (int tone : shape.tones)
            {
                const int pc = (root + tone) % 12;
                inside += weight[(size_t) pc];
                missing += sounds (pc) ? 0 : 1;
                bassInside = bassInside || pc == bass;
            }
            const double score = inside / total - 0.25 * missing - 0.01 * (double) shape.tones.size() + (bass == root ? 0.1 : 0.0);
            if (score > best)
            {
                best = score;
                name = juce::String (roots[root]) + shape.suffix;
                if (bass != root && bassInside)
                    name << "/" << roots[bass];
            }
        }
    return name;
}
}

std::vector<Chord> chordsFromNotes (const std::vector<DetectedNote>& notes, const std::vector<double>& beats)
{
    std::vector<Chord> chords;
    for (size_t i = 0; i + 1 < beats.size(); ++i)
    {
        const double a = beats[i], b = beats[i + 1];
        std::array<double, 12> weight {};
        int lowest = 128;
        for (auto& n : notes)
        {
            const double overlap = juce::jmin (b, n.start + n.length) - juce::jmax (a, n.start);
            if (overlap <= 0.0)
                continue;
            weight[(size_t) (n.note % 12)] += overlap * n.velocity / 127.0;
            if (overlap >= 0.25 * (b - a))
                lowest = juce::jmin (lowest, n.note);
        }
        const auto name = nameOf (weight, lowest < 128 ? lowest % 12 : -1);
        if (name.isEmpty())
            continue;
        if (! chords.empty() && chords.back().name == name)
            chords.back().end = b;
        else
            chords.push_back ({ a, b, name });
    }
    return chords;
}

std::vector<double> beatsBetween (const Project& project, double from, double to)
{
    std::vector<double> beats;
    for (auto& seg : project.tempoSegments())
    {
        if (seg.end <= from || seg.start >= to)
            continue;
        const double spb = seg.secondsPerBeat();
        for (auto i = (juce::int64) std::floor (juce::jmax (0.0, from - seg.start) / spb);; ++i)
        {
            const double time = seg.start + (double) i * spb;
            if (time >= seg.end - 1.0e-9)
                break;
            beats.push_back (time);
            if (time >= to)
                return beats;
        }
    }
    beats.push_back (to);
    return beats;
}

std::vector<Chord> clipChords (const Project& project, const Clip& c)
{
    std::vector<Chord> out;
    if (c.type == Clip::Type::midi && c.showChords)
    {
        std::vector<DetectedNote> notes;
        for (auto& n : c.notes)
            notes.push_back ({ c.start + n.start, n.length, n.note, n.velocity });
        for (auto& ch : chordsFromNotes (notes, beatsBetween (project, c.start, c.end())))
            if (ch.end > c.start + 0.01 && ch.start < c.end() - 0.01)
                out.push_back ({ juce::jmax (0.0, ch.start - c.start), juce::jmin (c.length, ch.end - c.start), ch.name });
        return out;
    }
    const auto file = c.type == Clip::Type::midi ? juce::File() : c.file;
    for (auto& m : c.chords)
    {
        if (m.file != file)
            continue;
        const double start = c.posAt (m.src), end = c.posAt (m.srcEnd);
        if (end > 0.05 && start < c.length - 0.05)
            out.push_back ({ juce::jmax (0.0, start), juce::jmin (c.length, end), m.name });
    }
    return out;
}

void setChord (const Project& project, Clip& c, double pos, const juce::String& name)
{
    const auto file = c.type == Clip::Type::midi ? juce::File() : c.file;
    if (c.type == Clip::Type::midi && c.showChords)   // from now on they are stored, in the clip's seconds plus its offset
    {
        const auto live = clipChords (project, c);
        c.chords.clear();
        for (auto& ch : live)
            c.chords.push_back ({ file, c.offset + ch.start, c.offset + ch.end, ch.name });
        c.showChords = false;
    }
    pos = juce::jlimit (0.0, c.length, pos);
    for (auto it = c.chords.begin(); it != c.chords.end(); ++it)
        if (it->file == file && c.posAt (it->srcEnd) > 0.05 && std::abs (juce::jmax (0.0, c.posAt (it->src)) - pos) < 0.01)
        {
            if (name.isEmpty())
                c.chords.erase (it);
            else
                it->name = name;
            return;
        }
    if (name.isEmpty())
        return;
    const double src = c.sourceAt (pos);
    double end = c.sourceAt (c.length);
    for (auto& m : c.chords)
    {
        if (m.file != file)
            continue;
        if (m.src < src && src < m.srcEnd)
        {
            end = juce::jmin (end, m.srcEnd);
            m.srcEnd = src;
        }
        else if (m.src > src)
            end = juce::jmin (end, m.src);
    }
    c.chords.push_back ({ file, src, end, name });
    std::stable_sort (c.chords.begin(), c.chords.end(), [] (auto& a, auto& b) { return a.src < b.src; });
}
}
