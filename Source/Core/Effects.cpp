#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace daw::effects
{
namespace
{
constexpr int centre = 8192;
constexpr double bendRange = 2.0;   // semitones either way: what our instruments (and most others) play for the whole wheel

int wheel (double semitones)
{
    return juce::jlimit (0, 16383, centre + (int) std::lround (semitones / bendRange * 8191.0));
}

struct Maker
{
    std::vector<Note>& notes;
    std::vector<CcEvent>& cc;

    void bend (double t, double semitones) { cc.push_back ({ t, CcEvent::pitchBend, wheel (semitones) }); }

    // from `v0` at `t0` to `v1` at `t1`, in steps of about 15 ms
    void ramp (double t0, double v0, double t1, double v1)
    {
        const int steps = juce::jlimit (1, 24, (int) std::ceil ((t1 - t0) / 0.015));
        for (int i = 0; i <= steps; ++i)
            bend (t0 + (t1 - t0) * i / steps, v0 + (v1 - v0) * i / steps);
    }
};
}

int naturalHarmonic (int fret)
{
    switch (fret)
    {
        case 12: return 12;
        case 7: case 19: return 19;
        case 5: case 24: return 24;
        case 4: case 9: case 16: return 28;
        case 3: case 21: return 31;
        case 2: case 14: return 34;   // near enough: the seventh partial
        default: return fret + 12;
    }
}

bool anyEffects (const std::vector<Note>& v)
{
    for (auto& n : v)
        if (n.fx.any())
            return true;
    return false;
}

void realize (const std::vector<Note>& in, const std::function<double (double)>& spq, std::vector<Note>& out, std::vector<CcEvent>& cc)
{
    std::vector<Note> notes = in;
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });

    // strokes: the notes of one beat, a little apart
    for (size_t i = 0; i < notes.size();)
    {
        size_t j = i + 1;
        while (j < notes.size() && std::abs (notes[j].start - notes[i].start) < 1.0e-4)
            ++j;
        if (j - i >= 2)
        {
            const Note* with = nullptr;
            for (size_t k = i; k < j && with == nullptr; ++k)
                if (notes[k].fx.has (NoteFx::strokeUp | NoteFx::strokeDown))
                    with = &notes[k];
            if (with != nullptr)
            {
                const bool down = with->fx.has (NoteFx::strokeDown);
                const double gap = 4.0 / juce::jmax (4, (int) with->fx.strokeSpeed) * spq (notes[i].start);
                std::stable_sort (notes.begin() + (long) i, notes.begin() + (long) j, [down] (const Note& a, const Note& b)
                                  { return down ? a.note < b.note : a.note > b.note; });
                double shortest = 1.0e9;
                for (size_t k = i; k < j; ++k)
                    shortest = juce::jmin (shortest, notes[k].length);
                const double step = juce::jmin (gap, shortest * 0.5 / (double) (j - i));
                for (size_t k = i; k < j; ++k)
                {
                    const double off = step * (double) (k - i);
                    notes[k].start += off;
                    notes[k].length = juce::jmax (0.01, notes[k].length - off);
                }
            }
        }
        i = j;
    }
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });

    Maker make { out, cc };
    const size_t count = notes.size();
    constexpr size_t budget = 2000000;   // what is played may not be many times more than what is written
    for (size_t i = 0; i < count; ++i)
    {
        if (out.size() + cc.size() > budget)   // over it: the rest are played as they are
        {
            for (size_t k = i; k < count; ++k)
                out.push_back (notes[k]);
            break;
        }
        Note n = notes[i];
        const auto& fx = n.fx;
        const double nominalEnd = n.start + n.length;

        // the next note after this one on the same string (any string, when the note has none)
        const Note* next = nullptr;
        for (size_t k = i + 1; k < count && k < i + 64 && next == nullptr; ++k)   // a few notes ahead are enough
            if (notes[k].start > n.start + 1.0e-4 && (n.string == 0 || notes[k].string == n.string))
                next = &notes[k];

        if (fx.has (NoteFx::harmonic))
        {
            const int open = n.note - n.fret;
            n.note = juce::jlimit (0, 127, fx.harmonicKind == NoteFx::natural ? open + naturalHarmonic (n.fret) : n.note + 12);
            n.velocity = juce::jmax (1, n.velocity * 85 / 100);
        }
        if (fx.has (NoteFx::ghost))
            n.velocity = n.velocity * 6 / 10;
        if (fx.has (NoteFx::accent))
            n.velocity = juce::jmin (127, n.velocity * 12 / 10);
        if (fx.has (NoteFx::heavyAccent))
            n.velocity = juce::jmin (127, n.velocity * 14 / 10);
        if (fx.has (NoteFx::slap | NoteFx::pop))
            n.velocity = juce::jmin (127, n.velocity * 11 / 10);
        if (fx.has (NoteFx::fadeIn))
            n.velocity = n.velocity * 3 / 4;

        if (fx.has (NoteFx::dead))
        {
            n.length = juce::jmin (n.length, 0.05);
            n.velocity = juce::jmax (1, n.velocity * 55 / 100);
            out.push_back (n);
            continue;
        }
        if (fx.has (NoteFx::palmMute))
        {
            n.length = juce::jmin (n.length * 0.5, 0.25);
            n.velocity = n.velocity * 9 / 10;
        }
        if (fx.has (NoteFx::staccato))
            n.length *= 0.5;
        if (fx.has (NoteFx::letRing))
        {
            const double limit = next != nullptr ? next->start : n.start + n.length + 4.0;
            n.length = juce::jmax (n.length, juce::jmin (limit, n.start + n.length + 4.0) - n.start);
        }

        // a note that goes on as another: they overlap, the instrument does not pick the second
        const bool joins = fx.has (NoteFx::hopo | NoteFx::slideShift | NoteFx::slideLegato) && next != nullptr;
        if (joins)
            n.length = juce::jmax (n.length, next->start - n.start + 0.03);

        // the pitch bend of this note
        const double len = juce::jmax (0.02, nominalEnd - n.start);
        bool bent = false;
        if (fx.bendCount > 0)
        {
            bent = true;
            for (int p = 0; p < fx.bendCount; ++p)
            {
                const double t = n.start + len * fx.bendPos[p] / 12.0, v = fx.bendVal[p] / 2.0;
                if (p == 0 && fx.bendPos[0] > 0)
                    make.bend (n.start, v);
                if (p > 0)
                {
                    const double t0 = n.start + len * fx.bendPos[p - 1] / 12.0, v0 = fx.bendVal[p - 1] / 2.0;
                    if (t > t0 + 1.0e-6)
                        make.ramp (t0, v0, t, v);
                    else
                        make.bend (t, v);
                }
                else
                    make.bend (t, v);
            }
            make.bend (nominalEnd, 0.0);
        }
        else if (fx.has (NoteFx::slideInBelow | NoteFx::slideInAbove))
        {
            bent = true;
            const double from = fx.has (NoteFx::slideInBelow) ? -2.0 : 2.0;
            make.ramp (n.start, from, n.start + len * 0.25, 0.0);
            make.bend (nominalEnd, 0.0);
        }
        else if (fx.has (NoteFx::slideOutDown | NoteFx::slideOutUp))
        {
            bent = true;
            const double to = fx.has (NoteFx::slideOutDown) ? -2.0 : 2.0;
            make.bend (n.start, 0.0);
            make.ramp (n.start + len * 0.6, 0.0, nominalEnd, to);
            make.bend (nominalEnd + 0.001, 0.0);
        }
        else if (fx.has (NoteFx::slideShift | NoteFx::slideLegato) && next != nullptr)
        {
            const int interval = next->note - n.note;
            if (interval != 0 && std::abs (interval) <= 2)
            {
                bent = true;
                const double glide = juce::jmin (len * 0.6, 0.2);
                make.ramp (next->start - glide, 0.0, next->start, (double) interval);
                make.bend (next->start + 0.001, 0.0);
            }
        }
        else if (fx.has (NoteFx::vibrato | NoteFx::wideVibrato))
        {
            bent = true;
            const double depth = fx.has (NoteFx::wideVibrato) ? 0.5 : 0.25;
            const double from = n.start + len * 0.2;
            int events = 0;
            for (double t = from; t < nominalEnd && events < 300; t += 0.02, ++events)
                make.bend (t, depth * std::sin ((t - from) * juce::MathConstants<double>::twoPi * 5.5));
            make.bend (nominalEnd, 0.0);
        }
        juce::ignoreUnused (bent);

        // one note to several
        if (fx.has (NoteFx::tremoloPicking | NoteFx::trill) && ! joins)
        {
            const double each = 4.0 / juce::jmax (4, (int) fx.speed == 0 ? 16 : (int) fx.speed) * spq (n.start);
            const int alt = fx.has (NoteFx::trill) ? juce::jlimit (0, 127, n.note + fx.trillFret - n.fret) : n.note;
            int pieces = juce::jlimit (1, 400, (int) std::floor (n.length / each));
            for (int k = 0; k < pieces; ++k)
            {
                Note piece = n;
                piece.start = n.start + each * k;
                piece.length = k == pieces - 1 ? n.length - each * k : each;
                if (fx.has (NoteFx::trill) && (k & 1))
                    piece.note = alt;
                out.push_back (piece);
            }
            continue;
        }
        out.push_back (n);
    }

    std::stable_sort (cc.begin(), cc.end(), [] (const CcEvent& a, const CcEvent& b) { return a.time < b.time; });
}
}
