#include "PitchTrack.h"

namespace daw
{
namespace
{
constexpr double analysisRate = 16000.0;
constexpr int window = 512;                     // 32 ms of the signal the difference is summed over
constexpr int minLag = 16, maxLag = 266;        // 1000 Hz .. 60 Hz at 16 kHz
constexpr double hopSeconds = 0.010;
constexpr float voicedBelow = 0.15f;            // YIN: a normalised difference under this is a periodic sound
constexpr float quietRms = 0.003f;              // about -50 dBFS
}

std::vector<PitchFrame> trackPitch (const juce::AudioBuffer<float>& src, double rate, double from, double to)
{
    const int total = src.getNumSamples();
    const int a = juce::jlimit (0, total, (int) (from * rate)), b = juce::jlimit (0, total, (int) (to * rate));
    if (b - a < (int) (rate * 0.1) || rate <= 0.0)
        return {};

    // mono, low-passed by averaging and brought down to about 16 kHz
    const int step = juce::jmax (1, (int) std::lround (rate / analysisRate));
    const double lowRate = rate / step;
    std::vector<float> x ((size_t) ((b - a) / step), 0.0f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        float s = 0.0f;
        for (int k = 0; k < step; ++k)
            for (int ch = 0; ch < src.getNumChannels(); ++ch)
                s += src.getSample (ch, a + (int) i * step + k);
        x[i] = s / (float) (step * src.getNumChannels());
    }

    const int lagLo = juce::jmax (2, (int) std::lround (minLag * lowRate / analysisRate));
    const int lagHi = juce::jmin (window - 1, (int) std::lround (maxLag * lowRate / analysisRate));
    const int hop = juce::jmax (1, (int) std::lround (hopSeconds * lowRate));
    std::vector<float> d ((size_t) lagHi + 2), cmnd ((size_t) lagHi + 2);
    std::vector<PitchFrame> frames;

    for (int at = 0; at + window + lagHi < (int) x.size(); at += hop)
    {
        PitchFrame f;
        f.time = from + (double) (at + (window + lagHi) / 2) * step / rate;

        float energy = 0.0f;
        for (int i = 0; i < window; ++i)
            energy += x[(size_t) (at + i)] * x[(size_t) (at + i)];
        if (std::sqrt (energy / (float) window) >= quietRms)
        {
            // the difference function and its cumulative mean normalisation
            for (int lag = 1; lag <= lagHi + 1; ++lag)
            {
                float sum = 0.0f;
                for (int i = 0; i < window; ++i)
                {
                    const float diff = x[(size_t) (at + i)] - x[(size_t) (at + i + lag)];
                    sum += diff * diff;
                }
                d[(size_t) lag] = sum;
            }
            float running = 0.0f;
            cmnd[0] = 1.0f;
            for (int lag = 1; lag <= lagHi + 1; ++lag)
            {
                running += d[(size_t) lag];
                cmnd[(size_t) lag] = running > 0.0f ? d[(size_t) lag] * (float) lag / running : 1.0f;
            }

            // the first dip under the threshold, followed down to its bottom
            int found = 0;
            for (int lag = lagLo; lag <= lagHi; ++lag)
                if (cmnd[(size_t) lag] < voicedBelow)
                {
                    while (lag + 1 <= lagHi && cmnd[(size_t) lag + 1] < cmnd[(size_t) lag])
                        ++lag;
                    found = lag;
                    break;
                }
            if (found > 0)
            {
                const float l = cmnd[(size_t) found - 1], m = cmnd[(size_t) found], r = cmnd[(size_t) found + 1];
                const float curve = l - 2.0f * m + r;
                const double lag = found + (curve > 1.0e-9f ? 0.5 * (double) (l - r) / (double) curve : 0.0);
                f.midi = (float) (69.0 + 12.0 * std::log2 (lowRate / lag / 440.0));
                f.voiced = true;
            }
        }
        frames.push_back (f);
    }
    return frames;
}

std::vector<PitchNote> splitNotes (const std::vector<PitchFrame>& frames)
{
    std::vector<PitchNote> notes;
    std::vector<float> pitches;   // of the note being collected
    double start = 0.0, last = 0.0;
    int away = 0;                 // frames in a row that are more than 70 cents from the median

    auto median = [&]
    {
        auto sorted = pitches;
        std::nth_element (sorted.begin(), sorted.begin() + (long) sorted.size() / 2, sorted.end());
        return sorted[sorted.size() / 2];
    };
    auto close = [&] (double end)
    {
        if (! pitches.empty() && end - start >= 0.06)
            notes.push_back ({ start, end, median() });
        pitches.clear();
        away = 0;
    };

    for (size_t i = 0; i < frames.size(); ++i)
    {
        const auto& f = frames[i];
        if (! f.voiced)
        {
            close (last);
            continue;
        }
        if (! pitches.empty() && std::abs (f.midi - median()) > 0.7f)
        {
            if (++away >= 3)
            {
                // the note really changed: it ended where the move began
                const double changed = frames[i - 2].time;
                close (changed);
                start = changed;
                for (size_t k = i - 2; k <= i; ++k)
                    pitches.push_back (frames[k].midi);
                last = f.time;
                continue;
            }
        }
        else
            away = 0;
        if (pitches.empty())
            start = f.time;
        pitches.push_back (f.midi);
        last = f.time;
    }
    close (last);
    return notes;
}

std::vector<NoteEdit> editsOf (const std::vector<PitchNote>& notes)
{
    std::vector<NoteEdit> out;
    for (auto& n : notes)
    {
        NoteEdit e;
        e.start = n.start;
        e.end = n.end;
        e.midi = n.midi;
        out.push_back (e);
    }
    return out;
}

float medianPitch (const std::vector<PitchFrame>& frames, double from, double to, float fallback)
{
    std::vector<float> p;
    for (auto& f : frames)
        if (f.voiced && f.time >= from && f.time <= to)
            p.push_back (f.midi);
    if (p.empty())
        return fallback;
    std::nth_element (p.begin(), p.begin() + (long) p.size() / 2, p.end());
    return p[p.size() / 2];
}

bool splitEdit (std::vector<NoteEdit>& edits, size_t i, double at, const std::vector<PitchFrame>& frames)
{
    if (i >= edits.size() || at - edits[i].start < 0.03 || edits[i].end - at < 0.03)
        return false;
    auto second = edits[i];
    edits[i].end = at;
    second.start = at;
    edits[i].midi = medianPitch (frames, edits[i].start, at, edits[i].midi);
    second.midi = medianPitch (frames, at, second.end, second.midi);
    edits.insert (edits.begin() + (long) i + 1, second);
    return true;
}

void joinEdits (std::vector<NoteEdit>& edits, size_t first, size_t last, const std::vector<PitchFrame>& frames)
{
    if (first >= last || last >= edits.size())
        return;
    edits[first].end = edits[last].end;
    edits[first].midi = medianPitch (frames, edits[first].start, edits[first].end, edits[first].midi);
    edits.erase (edits.begin() + (long) first + 1, edits.begin() + (long) last + 1);
}

bool setNoteBounds (std::vector<NoteEdit>& edits, size_t i, double start, double end, const std::vector<PitchFrame>& frames)
{
    if (i >= edits.size())
        return false;
    // deleted notes are gone for the user: they neither block an edge nor follow it; what an edge covers of them is cut away
    long prev = (long) i - 1, next = (long) i + 1;
    while (prev >= 0 && edits[(size_t) prev].deleted)
        --prev;
    while (next < (long) edits.size() && edits[(size_t) next].deleted)
        ++next;
    const bool hasPrev = prev >= 0, hasNext = next < (long) edits.size();
    auto& n = edits[i];
    const bool prevTouches = hasPrev && std::abs (edits[(size_t) prev].end - n.start) < 0.001;
    const bool nextTouches = hasNext && std::abs (edits[(size_t) next].start - n.end) < 0.001;
    const double lowest = ! hasPrev ? 0.0 : (prevTouches ? edits[(size_t) prev].start + 0.03 : edits[(size_t) prev].end);
    const double highest = ! hasNext ? 1.0e9 : (nextTouches ? edits[(size_t) next].end - 0.03 : edits[(size_t) next].start);
    start = juce::jlimit (lowest, n.end - 0.03, start);
    end = juce::jlimit (start + 0.03, highest, end);
    start = juce::jmin (start, end - 0.03);
    if (std::abs (start - n.start) < 1.0e-9 && std::abs (end - n.end) < 1.0e-9)
        return false;
    if (prevTouches && std::abs (start - n.start) > 1.0e-9)
    {
        edits[(size_t) prev].end = start;
        edits[(size_t) prev].midi = medianPitch (frames, edits[(size_t) prev].start, start, edits[(size_t) prev].midi);
    }
    if (nextTouches && std::abs (end - n.end) > 1.0e-9)
    {
        edits[(size_t) next].start = end;
        edits[(size_t) next].midi = medianPitch (frames, end, edits[(size_t) next].end, edits[(size_t) next].midi);
    }
    n.start = start;
    n.end = end;
    n.midi = medianPitch (frames, start, end, n.midi);
    for (size_t j = edits.size(); j-- > 0;)   // the deleted notes the note now covers
        if (j != i && edits[j].deleted && edits[j].start < end && edits[j].end > start)
        {
            if (edits[j].start >= start && edits[j].end <= end)
                edits.erase (edits.begin() + (long) j);
            else if (edits[j].start < start)
                edits[j].end = start;
            else
                edits[j].start = end;
        }
    return true;
}

bool timeNote (Clip& c, size_t i, double startPos, double endPos)
{
    if (i >= c.edits.size())
        return false;
    const double s = c.edits[i].start, e = c.edits[i].end;
    auto& m = c.stretch;
    // the markers around the note limit how far it can go
    double lowest = s - c.offset > 0.02 ? 0.02 : 0.0, highest = c.length;
    for (auto& k : m)
    {
        if (k.src < s - 0.002)
            lowest = juce::jmax (lowest, k.pos + 0.02);
        else if (k.src > e + 0.002)
            highest = juce::jmin (highest, k.pos - 0.02);
    }
    if (highest - lowest < 0.03)
        return false;
    startPos = juce::jlimit (lowest, highest - 0.03, startPos);
    endPos = juce::jlimit (startPos + 0.03, highest, endPos);
    std::erase_if (m, [s, e] (auto& k) { return k.src > s - 0.002 && k.src < e + 0.002; });
    m.push_back ({ s, startPos });
    m.push_back ({ e, endPos });
    std::sort (m.begin(), m.end(), [] (auto& x, auto& y) { return x.pos < y.pos; });
    return true;
}
}
