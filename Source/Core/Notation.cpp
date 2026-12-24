#include "Notation.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace daw::notation
{
namespace
{
constexpr int beatSub = 48;   // the quantizing looks at a quarter note at a time

struct RawNote
{
    double start, end;   // ticks, from the start of the segment
    int midi;
    int string = 0, fret = 0;   // as in Note
    NoteFx fx;
};

struct QNote
{
    int start, end;
    int midi;
    int string = 0, fret = 0;
    NoteFx fx;
};

struct Piece
{
    int start = 0, length = 0;   // ticks from the segment start
    bool rest = false, wholeBar = false;
    int tuplet = 0;
    std::vector<int> ids;        // the notes (indices in the staff's list) that sound
};

int floorDiv (int a, int b) { return (int) std::floor ((double) a / (double) b); }

// The line of fifths: F is -1, C 0, G 1 ... B 5; a sharp adds 7
int fifthOf (int midi, int fifths)
{
    const int pc = ((midi % 12) + 12) % 12;
    int f = (pc * 7) % 12;   // 0..11: the sharps side
    int best = f, bestDistance = 1000;
    for (int candidate : { f - 24, f - 12, f, f + 12 })
    {
        const int distance = std::abs (candidate - (fifths + 2));   // the notes of a key sit between its flat side -1 and sharp side +5
        if (distance < bestDistance || (distance == bestDistance && fifths > 0))   // a tie goes to the sharp in a sharp key
        {
            bestDistance = distance;
            best = candidate;
        }
    }
    return best;
}

int letterOf (int fifth)   // 0 C, 1 D ... 6 B
{
    static const int fromFifth[7] { 3, 0, 4, 1, 5, 2, 6 };   // F C G D A E B
    return fromFifth[((fifth + 1) % 7 + 7) % 7];
}

int alterOf (int fifth) { return (int) std::floor ((double) (fifth + 1) / 7.0); }

int naturalPc (int letter)
{
    static const int pcs[7] { 0, 2, 4, 5, 7, 9, 11 };
    return pcs[letter];
}

// What a letter is altered by in a key signature
int keyAlter (int letter, int fifths)
{
    static const int sharpOrder[7] { 3, 0, 4, 1, 5, 2, 6 };   // F C G D A E B
    static const int flatOrder[7] { 6, 2, 5, 1, 4, 0, 3 };    // B E A D G C F
    if (fifths > 0)
        for (int i = 0; i < fifths && i < 7; ++i)
            if (sharpOrder[i] == letter)
                return 1;
    if (fifths < 0)
        for (int i = 0; i < -fifths && i < 7; ++i)
            if (flatOrder[i] == letter)
                return -1;
    return 0;
}


// The groups a bar falls into, as the ticks where each ends (the last is the end of the bar). Empty: plain beats, nothing special.
// Eighth-note meters count in twos and threes (7/8 is 2+2+3); 5/4 is 3+2 and 7/4 is 2+2+3 quarters.
std::vector<int> groupEnds (int num, int den)
{
    std::vector<int> sizes;   // in ticks
    if (den == 8)
    {
        std::vector<int> eighths;
        if (num % 3 == 0)
            eighths.assign ((size_t) num / 3, 3);
        else if (num % 3 == 1 && num >= 4)
        {
            eighths = { 2, 2 };
            eighths.insert (eighths.end(), (size_t) (num - 4) / 3, 3);
        }
        else if (num % 3 == 2)
        {
            eighths.assign ((size_t) num / 3, 3);
            eighths.push_back (2);
        }
        else
            eighths = { num };
        for (int e : eighths)
            sizes.push_back (e * 24);
    }
    else if (den == 4 && num == 5)
        sizes = { 144, 96 };
    else if (den == 4 && num == 7)
        sizes = { 96, 96, 144 };
    else
        return {};
    std::vector<int> ends;
    int at = 0;
    for (int z : sizes)
        ends.push_back (at += z);
    return ends;
}

int groupStartOf (const std::vector<int>& ends, int p)   // where the group holding tick p begins
{
    int start = 0;
    for (int e : ends)
    {
        if (p < e)
            return start;
        start = e;
    }
    return start;
}

bool isBoundary (const std::vector<int>& ends, int p) { return p == 0 || std::find (ends.begin(), ends.end(), p) != ends.end(); }

// May a note value of v ticks begin at p ticks into its bar?
bool allowed (int p, int v, bool rest, int num, int den)
{
    const int barTicks = num * wholeTick / den;
    const auto ends = groupEnds (num, den);
    if (ends.empty())
    {
        if (num == 4 && p != 0 && p < barTicks / 2 && p + v > barTicks / 2)   // in four, only a note that begins the bar may run over its middle
            return false;
        if (v == 144 && p != 0)   // a dotted half begins the bar
            return false;
    }
    else
    {
        const int gs = groupStartOf (ends, p);
        const bool starts = p == gs, ends_ = isBoundary (ends, p + v);
        int ge = barTicks;
        for (int e : ends)
            if (e > p)
            {
                ge = e;
                break;
            }
        if (p + v > ge && ! (starts && ends_))   // a value stays in its group, or fills whole groups from the start of one
            return false;
    }
    int base;
    if (rest)
    {
        if (v == 144 || v == 72)   // dotted rests only where they fill whole groups
            return ! ends.empty() && p == groupStartOf (ends, p) && isBoundary (ends, p + v);
        if (v == 36 || v == 18)
            return false;
        base = v;
    }
    else
        switch (v)
        {
            case 192: base = 192; break;
            case 144: base = 48; break;
            case 96: base = 48; break;
            case 72: base = 24; break;
            case 48: base = 24; break;
            case 36: base = 12; break;
            case 24: base = 12; break;
            case 18: base = 6; break;
            case 12: base = 6; break;
            default: base = 6; break;
        }
    if (p % base != 0)
        return false;
    if (rest && v == 192)
        return false;   // a whole-bar rest is made separately
    return true;
}

void valueFor (int ticks, int& type, int& dots)
{
    switch (ticks)
    {
        case 192: type = 0; dots = 0; break;
        case 144: type = 1; dots = 1; break;
        case 96: type = 1; dots = 0; break;
        case 72: type = 2; dots = 1; break;
        case 48: type = 2; dots = 0; break;
        case 36: type = 3; dots = 1; break;
        case 24: type = 3; dots = 0; break;
        case 18: type = 4; dots = 1; break;
        case 6: type = 5; dots = 0; break;
        default: type = 4; dots = 0; break;
    }
}
}

void spell (int midi, int fifths, int& step, int& alter)
{
    const int f = fifthOf (midi, fifths);
    const int letter = letterOf (f);
    alter = alterOf (f);
    const int natural = midi - alter;
    step = 7 * (floorDiv (natural, 12) - 1) + letter;   // C0 is midi 12
}

int fifthsFor (const std::vector<std::pair<int, double>>& notes)
{
    if (notes.empty())
        return 0;
    int best = 0;
    double bestScore = -1.0;
    for (int k = -7; k <= 7; ++k)
    {
        double score = 0.0;
        for (auto& [midi, weight] : notes)
        {
            const int pc = ((midi % 12) + 12) % 12;
            bool inKey = false;
            for (int letter = 0; letter < 7 && ! inKey; ++letter)
                inKey = ((naturalPc (letter) + keyAlter (letter, k)) % 12 + 12) % 12 == pc;
            if (inKey)
                score += weight;
        }
        score -= 0.001 * std::abs (k) * (double) notes.size();   // the plainer key when two fit alike
        if (score > bestScore)
        {
            bestScore = score;
            best = k;
        }
    }
    return best;
}

namespace
{
// Cuts [a, b) (ticks, no bar line inside) into written values; the pieces share ids and rest
void cutRange (std::vector<Piece>& out, int a, int b, bool rest, const std::vector<int>& ids, int barTicks, int num, int den, const std::vector<bool>& triplet, int& tupletCounter)
{
    auto beatTriplet = [&] (int pos) { const int j = pos / beatSub; return j >= 0 && j < (int) triplet.size() && triplet[(size_t) j]; };
    while (a < b)
    {
        const int j = a / beatSub;
        if (beatTriplet (a))
        {
            const int beatStart = j * beatSub, beatEnd = beatStart + beatSub, e = std::min (b, beatEnd);
            if (a == beatStart && e == beatEnd)
            {
                Piece p;
                p.start = a;
                p.length = beatSub;
                p.rest = rest;
                p.ids = ids;
                out.push_back (std::move (p));
            }
            else
                for (int x = a; x < e; x += 16)
                {
                    Piece p;
                    p.start = x;
                    p.length = 16;
                    p.rest = rest;
                    p.tuplet = tupletCounter + j + 1;
                    p.ids = ids;
                    out.push_back (std::move (p));
                }
            a = e;
            continue;
        }
        int e = b;   // a run of plain beats
        for (int k = j; k * beatSub < b; ++k)
            if (beatTriplet (k * beatSub))
            {
                e = std::min (e, k * beatSub);
                break;
            }
        while (a < e)
        {
            const int p = a % barTicks;
            int chosen = 6;
            for (int v : { 192, 144, 96, 72, 48, 36, 24, 18, 12, 6 })
                if (v <= e - a && allowed (p, v, rest, num, den))
                {
                    chosen = v;
                    break;
                }
            if (chosen > e - a)
                chosen = e - a;
            Piece q;
            q.start = a;
            q.length = chosen;
            q.rest = rest;
            q.ids = ids;
            out.push_back (std::move (q));
            a += chosen;
        }
    }
}
}

Score build (const Project& project, const Clip& clip, bool singleStaff)
{
    Score score;
    struct Abs { double start, end; int midi; int string, fret; NoteFx fx; };
    std::vector<Abs> all;
    constexpr double maxSeconds = 3.0 * 3600.0;   // a file or a script may put notes anywhere: a score is not written for more than three hours
    auto add = [&] (const Note& n)
    {
        const double end = clip.start + n.start + n.length;
        if (! std::isfinite (end) || ! std::isfinite (n.start) || n.start < 0.0 || end > maxSeconds)
            return;
        if (n.length > 1.0e-4)
            all.push_back ({ clip.start + n.start, clip.start + n.start + n.length, n.note, n.string, n.fret, n.fx });
    };
    for (auto& n : clip.notes)
        add (n);
    for (auto& n : clip.repeatedNotes())
        add (n);
    if (all.empty())
        return score;

    std::vector<std::pair<int, double>> weights;
    for (auto& n : all)
        weights.push_back ({ n.midi, n.end - n.start });
    score.fifths = fifthsFor (weights);

    const auto segments = project.tempoSegments();
    int tupletCounter = 0, barCounter = 0;
    std::set<std::pair<int, int>> signatures;
    int lastNum = 0, lastDen = 0;

    for (size_t si = 0, next = 0; si < segments.size(); si = next)
    {
        const auto& seg = segments[si];
        for (next = si + 1; next < segments.size() && segments[next].joined;)   // the beats of a gradual tempo change are one stretch
            ++next;
        const double segEnd = segments[next - 1].end;
        auto beatAt = [&] (double t)   // beats from the start of the stretch
        {
            size_t k = next - 1;
            while (k > si && t < segments[k].start)
                --k;
            return (double) (k - si) + (t - segments[k].start) / segments[k].secondsPerBeat();
        };
        auto timeOfBeat = [&] (double beat)
        {
            const size_t k = si + (size_t) juce::jlimit (0.0, (double) (next - 1 - si), std::floor (beat));
            return segments[k].start + (beat - (double) (k - si)) * segments[k].secondsPerBeat();
        };
        std::vector<RawNote> staffNotes[2];
        for (auto& n : all)
            if (n.start >= seg.start - 1.0e-9 && n.start < segEnd)
            {
                const double ticksPerBeat = (double) wholeTick / seg.den;
                RawNote r { beatAt (n.start) * ticksPerBeat, beatAt (std::min (n.end, segEnd)) * ticksPerBeat, n.midi, n.string, n.fret, n.fx };
                staffNotes[singleStaff || n.midi >= 60 ? 0 : 1].push_back (r);
            }
        if (staffNotes[0].empty() && staffNotes[1].empty())
            continue;

        const int beatTicks = wholeTick / seg.den, barTicks = beatTicks * seg.num;

        // the notes that nearly touch the next one are written as touching it
        for (auto& list : staffNotes)
        {
            std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.start < b.start; });
            for (auto& n : list)
            {
                double next = 1.0e18;
                for (auto& o : list)
                    if (o.start >= n.end - 1.0e-9)
                    {
                        next = o.start;
                        break;
                    }
                const double gap = next - n.end, len = n.end - n.start;
                if (gap > 1.0e-9 && gap < 0.5 * len && gap <= 24.0)
                    n.end = next;
            }
        }

        // straight sixteenths or triplet eighths, beat by beat
        double lastBoundary = 0.0;
        for (auto& list : staffNotes)
            for (auto& n : list)
                lastBoundary = std::max (lastBoundary, n.end);
        const int beats = (int) std::ceil (lastBoundary / beatSub) + 2;
        std::vector<double> errStraight ((size_t) beats, 0.0), errTriplet ((size_t) beats, 0.0), errFine ((size_t) beats, 0.0);
        for (auto& list : staffNotes)
            for (auto& n : list)
                for (double b : { n.start, n.end })
                {
                    const int j = std::max (0, (int) std::floor (b / beatSub));
                    errStraight[(size_t) j] += std::abs (b - std::round (b / 12.0) * 12.0);
                    errTriplet[(size_t) j] += std::abs (b - std::round (b / 16.0) * 16.0);
                    errFine[(size_t) j] += std::abs (b - std::round (b / 6.0) * 6.0);
                }
        std::vector<bool> triplet ((size_t) beats, false), fine ((size_t) beats, false);   // a beat of triplets, or of thirty-seconds
        if (seg.den <= 4)
            for (size_t j = 0; j < triplet.size(); ++j)
            {
                const bool loose = errStraight[j] >= 6.0;
                const bool t = loose && errTriplet[j] < 0.5 * errStraight[j], f32 = loose && errFine[j] < 0.5 * errStraight[j];
                triplet[j] = t && (! f32 || errTriplet[j] <= errFine[j]);
                fine[j] = f32 && ! triplet[j];
            }

        auto snap = [&] (double b)
        {
            const int j = std::max (0, std::min ((int) std::floor (b / beatSub), beats - 1));
            const double g = triplet[(size_t) j] ? 16.0 : fine[(size_t) j] ? 6.0 : 12.0;
            return (int) std::llround (std::round (b / g) * g);
        };

        std::vector<QNote> quant[2];
        int firstTick = 1 << 30, lastTick = 0;
        for (int s = 0; s < 2; ++s)
            for (auto& n : staffNotes[s])
            {
                QNote q { snap (n.start), snap (n.end), n.midi, n.string, n.fret, n.fx };
                if (q.end <= q.start)
                {
                    const int j = std::max (0, std::min (q.start / beatSub, beats - 1));
                    q.end = q.start + (triplet[(size_t) j] ? 16 : fine[(size_t) j] ? 6 : 12);
                }
                firstTick = std::min (firstTick, q.start);
                lastTick = std::max (lastTick, q.end);
                quant[s].push_back (q);
            }
        const int firstBar = firstTick / barTicks, lastBar = (lastTick - 1) / barTicks;
        const int rangeStart = firstBar * barTicks, rangeEnd = (lastBar + 1) * barTicks;

        std::vector<Bar> bars;
        for (int bi = firstBar; bi <= lastBar; ++bi)
        {
            Bar bar;
            bar.number = (int) seg.firstBar + bi + 1;
            bar.start = timeOfBeat ((double) (bi * seg.num));
            bar.end = timeOfBeat ((double) ((bi + 1) * seg.num));
            bar.num = seg.num;
            bar.den = seg.den;
            bars.push_back (std::move (bar));
        }
        bars.front().showSignature = ! (seg.num == lastNum && seg.den == lastDen);
        lastNum = seg.num;
        lastDen = seg.den;

        for (int s = 0; s < 2; ++s)
        {
            auto& notes = quant[s];
            std::set<int> cuts { rangeStart, rangeEnd };
            for (auto& n : notes)
            {
                cuts.insert (n.start);
                cuts.insert (n.end);
            }
            for (int bi = firstBar; bi <= lastBar + 1; ++bi)
                cuts.insert (bi * barTicks);
            std::vector<Piece> pieces;
            for (auto it = cuts.begin(); std::next (it) != cuts.end(); ++it)
            {
                const int x = *it, y = *std::next (it);
                std::vector<int> ids;
                for (size_t i = 0; i < notes.size(); ++i)
                    if (notes[i].start <= x && notes[i].end >= y)
                        ids.push_back ((int) i);
                if (ids.empty() && x % barTicks == 0 && y - x == barTicks)
                {
                    Piece p;
                    p.start = x;
                    p.length = barTicks;
                    p.rest = p.wholeBar = true;
                    pieces.push_back (std::move (p));
                }
                else
                    cutRange (pieces, x, y, ids.empty(), ids, barTicks, seg.num, seg.den, triplet, tupletCounter);
            }

            // the written events, with the spelling and the accidentals bar by bar
            struct Where { int bar; size_t index; };
            std::vector<Where> order;
            int accidentalBar = -1;
            std::map<int, int> state;   // step -> the alteration in force
            for (size_t pi = 0; pi < pieces.size(); ++pi)
            {
                auto& p = pieces[pi];
                const int bi = p.start / barTicks - firstBar;
                auto& events = bars[(size_t) bi].staff[s];
                if (bi != accidentalBar)
                {
                    accidentalBar = bi;
                    state.clear();
                }
                Event e;
                e.onset = p.start % barTicks;
                e.length = p.length;
                e.rest = p.rest;
                e.wholeBar = p.wholeBar;
                e.tuplet = p.tuplet;
                if (p.wholeBar)
                {
                    e.type = 0;
                    e.length = barTicks;
                }
                else if (p.tuplet != 0)
                    e.type = 3;
                else
                    valueFor (p.length, e.type, e.dots);
                if (! p.rest)
                {
                    auto ids = p.ids;
                    std::sort (ids.begin(), ids.end(), [&] (int a, int b) { return notes[(size_t) a].midi < notes[(size_t) b].midi; });
                    for (int id : ids)
                    {
                        Head h;
                        h.midi = notes[(size_t) id].midi;
                        h.string = notes[(size_t) id].string;
                        h.fret = notes[(size_t) id].fret;
                        h.fx = notes[(size_t) id].fx;
                        int alter = 0;
                        spell (h.midi, score.fifths, h.step, alter);
                        const int letter = ((h.step % 7) + 7) % 7;
                        const int inForce = state.count (h.step) ? state[h.step] : keyAlter (letter, score.fifths);
                        const bool continued = pi > 0 && ! pieces[pi - 1].rest && std::find (pieces[pi - 1].ids.begin(), pieces[pi - 1].ids.end(), id) != pieces[pi - 1].ids.end()
                                               && pieces[pi - 1].start + pieces[pi - 1].length == p.start;
                        if (alter != inForce && ! continued)
                            h.accidental = alter == 0 ? 9 : alter;
                        state[h.step] = alter;
                        e.heads.push_back (h);
                    }
                }
                events.push_back (std::move (e));
                order.push_back ({ bi, events.size() - 1 });
            }
            // ties: a note that goes on into the next event
            for (size_t pi = 0; pi + 1 < pieces.size(); ++pi)
            {
                auto& p = pieces[pi];
                auto& q = pieces[pi + 1];
                if (p.rest || q.rest || p.start + p.length != q.start)
                    continue;
                auto& heads = bars[(size_t) order[pi].bar].staff[s][order[pi].index].heads;
                auto ids = p.ids;
                std::sort (ids.begin(), ids.end(), [&] (int a, int b) { return notes[(size_t) a].midi < notes[(size_t) b].midi; });
                for (size_t k = 0; k < ids.size(); ++k)
                    if (std::find (q.ids.begin(), q.ids.end(), ids[k]) != q.ids.end())
                        heads[k].tie = true;
            }
        }

        // beams: eighths and shorter inside a beat, no rest between
        const auto groupBounds = groupEnds (seg.num, seg.den);
        auto groupOf = [&] (int onset)   // the beam group of a tick: the groups of an eighth-note meter, else the beat
        {
            if (seg.den < 8)
                return onset / 48;
            return groupBounds.empty() ? onset / 48 : groupStartOf (groupBounds, onset);
        };
        for (auto& bar : bars)
            for (auto& events : bar.staff)
            {
                int current = 0, currentGroup = -1;
                std::vector<Event*> run;
                auto close = [&]
                {
                    if (run.size() >= 2)
                        for (auto* e : run)
                            e->beam = current;
                    run.clear();
                };
                for (auto& e : events)
                {
                    const bool beamable = ! e.rest && e.type >= 3;
                    const int g = groupOf (e.onset);
                    if (! beamable || g != currentGroup)
                    {
                        close();
                        if (beamable)
                        {
                            current = ++barCounter;
                            currentGroup = g;
                            run.push_back (&e);
                        }
                        else
                            currentGroup = -1;
                    }
                    else
                        run.push_back (&e);
                }
                close();
            }
        tupletCounter += beats + 2;
        for (auto& bar : bars)
            score.bars.push_back (std::move (bar));
    }
    return score;
}
}
