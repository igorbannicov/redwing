#include "Stretch.h"
#include <map>
#include <rubberband/RubberBandStretcher.h>
#include "PitchTrack.h"

namespace daw
{
namespace
{
std::vector<float> monoOf (const juce::AudioBuffer<float>& b)
{
    std::vector<float> m ((size_t) b.getNumSamples(), 0.0f);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* p = b.getReadPointer (ch);
        for (size_t i = 0; i < m.size(); ++i)
            m[i] += p[i];
    }
    if (b.getNumChannels() > 1)
        for (auto& v : m)
            v /= (float) b.getNumChannels();
    return m;
}
}

// A note's sound with its pitch curve and loudness edited. The sung pitch's distance from the note's median (dev, semitones, every
// 10 ms) gives the pitch residual r = (vibrato - 1) * dev - drift * slow(dev) + the glide from the note before; it is taken out (or
// doubled) by reading the sound at a speed that follows it, rescaled so the note keeps its length: exact, and the formants move by
// a few cents only. The loudness wobble (dev of the level from its slow trend) is scaled by tremolo. Then, if the note is moved, one
// offline Rubber Band pass over the result. prevOffset is how far the note before (when it touches) is moved, or NaN.
// Returns the sound of [from, to) of the file.
static juce::AudioBuffer<float> shiftedSound (const juce::AudioBuffer<float>& src, double rate, const NoteEdit& e, int from, int to, double prevOffset)
{
    using RB = RubberBand::RubberBandStretcher;
    const int channels = src.getNumChannels(), n = to - from;
    juce::AudioBuffer<float> got (channels, n);
    for (int ch = 0; ch < channels; ++ch)
        got.copyFrom (ch, 0, src, ch, from, n);

    auto slowMean = [] (const std::vector<std::pair<double, double>>& pts, double window)   // each point's mean over +-window
    {
        std::vector<double> m (pts.size(), 0.0);
        for (size_t k = 0; k < pts.size(); ++k)
        {
            double sum = 0.0;
            int count = 0;
            for (auto& q : pts)
                if (std::abs (q.first - pts[k].first) <= window)
                {
                    sum += q.second;
                    ++count;
                }
            m[k] = count > 0 ? sum / count : 0.0;
        }
        return m;
    };
    // a curve given at points (time in the file, value) as one value per sample of [from, to); no value across gaps over 30 ms
    auto perSample = [&] (const std::vector<std::pair<double, double>>& pts, const std::vector<double>& values)
    {
        std::vector<double> out ((size_t) n, 0.0);
        for (size_t k = 0; k + 1 < pts.size(); ++k)
        {
            if (pts[k + 1].first - pts[k].first > 0.03)
                continue;
            const int i0 = juce::jmax (0, (int) std::floor (pts[k].first * rate) - from), i1 = juce::jmin (n, (int) std::floor (pts[k + 1].first * rate) - from);
            for (int i = i0; i < i1; ++i)
            {
                const double u = (((double) (from + i)) / rate - pts[k].first) / (pts[k + 1].first - pts[k].first);
                out[(size_t) i] = values[k] + u * (values[k + 1] - values[k]);
            }
        }
        return out;
    };

    const bool glides = e.glide > 1.0e-3 && std::isfinite (prevOffset) && std::abs (prevOffset - e.semitones) > 1.0e-6;
    if (std::abs (e.vibrato - 1.0) > 1.0e-6 || e.drift > 1.0e-6 || glides)
    {
        std::vector<double> r ((size_t) n, 0.0);
        if (std::abs (e.vibrato - 1.0) > 1.0e-6 || e.drift > 1.0e-6)
        {
            std::vector<std::pair<double, double>> pts;   // time in the file, deviation in semitones
            for (auto& f : trackPitch (src, rate, e.start, e.end))
                if (f.voiced)
                    pts.push_back ({ f.time, (double) f.midi - (double) e.midi });
            const auto slow = slowMean (pts, 0.15);
            std::vector<double> values (pts.size());
            for (size_t k = 0; k < pts.size(); ++k)
                values[k] = (e.vibrato - 1.0) * pts[k].second - e.drift * slow[k];
            r = perSample (pts, values);
        }
        if (glides)
            for (int i = 0; i < n; ++i)
            {
                const double u = ((double) (from + i) / rate - e.start) / e.glide;
                if (u >= 0.0 && u < 1.0)
                    r[(size_t) i] += (prevOffset - e.semitones) * (1.0 - u * u * (3.0 - 2.0 * u));
            }

        std::vector<double> pos ((size_t) n, 0.0);   // where in the sound each output sample reads
        for (int i = 1; i < n; ++i)
            pos[(size_t) i] = pos[(size_t) i - 1] + std::pow (2.0, r[(size_t) i] / 12.0);
        const double scale = pos[(size_t) n - 1] > 0.0 ? (double) (n - 1) / pos[(size_t) n - 1] : 1.0;
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* d = got.getWritePointer (ch);
            auto* in = src.getReadPointer (ch) + from;
            auto at = [&] (int i) { return in[juce::jlimit (0, n - 1, i)]; };
            for (int i = 0; i < n; ++i)   // Catmull-Rom between the samples
            {
                const double p = pos[(size_t) i] * scale;
                const int k = (int) std::floor (p);
                const float t = (float) (p - k), y0 = at (k - 1), y1 = at (k), y2 = at (k + 1), y3 = at (k + 2);
                d[i] = y1 + 0.5f * t * (y2 - y0 + t * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + t * (3.0f * (y1 - y2) + y3 - y0)));
            }
        }
    }

    if (std::abs (e.tremolo - 1.0) > 1.0e-6)
    {
        // the level every 10 ms (natural log of the RMS of 20 ms), and its distance from the slow trend
        std::vector<std::pair<double, double>> pts;
        const int win = juce::jmax (1, (int) (0.02 * rate)), hop = juce::jmax (1, (int) (0.01 * rate));
        const int first = (int) juce::jlimit (0.0, (double) src.getNumSamples(), e.start * rate), last = (int) juce::jlimit (0.0, (double) src.getNumSamples(), e.end * rate);
        for (int at = first; at + win < last; at += hop)
        {
            double sum = 0.0;
            for (int i = 0; i < win; ++i)
                for (int ch = 0; ch < src.getNumChannels(); ++ch)
                    sum += (double) src.getSample (ch, at + i) * src.getSample (ch, at + i);
            const double level = std::sqrt (sum / (win * src.getNumChannels()));
            if (level > 1.0e-4)
                pts.push_back ({ (double) (at + win / 2) / rate, std::log (level) });
        }
        const auto slow = slowMean (pts, 0.2);
        std::vector<double> values (pts.size());
        for (size_t k = 0; k < pts.size(); ++k)
            values[k] = (e.tremolo - 1.0) * (pts[k].second - slow[k]);
        const auto g = perSample (pts, values);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < n; ++i)
                got.setSample (ch, i, got.getSample (ch, i) * (float) std::exp (juce::jlimit (-1.4, 1.4, g[(size_t) i])));
    }

    if (std::abs (e.semitones) > 1.0e-6)
    {
        RB rb ((size_t) std::llround (rate), (size_t) channels,
               RB::OptionProcessOffline | RB::OptionEngineFiner | RB::OptionChannelsTogether | RB::OptionPitchHighQuality | RB::OptionFormantPreserved);
        rb.setPitchScale (std::pow (2.0, e.semitones / 12.0));
        rb.setExpectedInputDuration ((size_t) n);
        std::vector<const float*> in ((size_t) channels);
        std::vector<float*> dst ((size_t) channels);
        for (int ch = 0; ch < channels; ++ch)
            in[(size_t) ch] = got.getReadPointer (ch);
        rb.study (in.data(), (size_t) n, true);
        rb.process (in.data(), (size_t) n, true);
        juce::AudioBuffer<float> moved (channels, n);
        moved.clear();
        int written = 0;
        while (rb.available() > 0 && written < n)
        {
            for (int ch = 0; ch < channels; ++ch)
                dst[(size_t) ch] = moved.getWritePointer (ch) + written;
            written += (int) rb.retrieve (dst.data(), (size_t) juce::jmin (rb.available(), n - written));
        }
        return moved;
    }
    return got;
}

// The recording with its edited notes applied. Each note is made on its own (shiftedSound, silence for a deleted one, then its gain)
// and put in with 10 ms crossfades, so its length and place stay. Notes that touch cross into each other instead of the original.
static juce::AudioBuffer<float> editNotes (const juce::AudioBuffer<float>& src, double rate, const std::vector<NoteEdit>& edits)
{
    juce::AudioBuffer<float> out;
    out.makeCopyOf (src);
    const int total = src.getNumSamples(), channels = src.getNumChannels();
    const int context = (int) (0.06 * rate), fade = juce::jmax (1, (int) (0.01 * rate));

    std::vector<const NoteEdit*> active;
    for (auto& e : edits)
        if (e.active())
            active.push_back (&e);

    for (size_t k = 0; k < active.size(); ++k)
    {
        const auto& e = *active[k];
        const int a = juce::jlimit (0, total, (int) std::llround (e.start * rate)), b = juce::jlimit (0, total, (int) std::llround (e.end * rate));
        if (b - a < 2 * fade)
            continue;
        const bool touchesPrev = k > 0 && std::abs (active[k - 1]->end - e.start) < 0.001;
        const bool touchesNext = k + 1 < active.size() && std::abs (active[k + 1]->start - e.end) < 0.001;

        const int from = juce::jmax (0, a - context), to = juce::jmin (total, b + context);
        juce::AudioBuffer<float> got;
        if (e.deleted)
        {
            got.setSize (channels, to - from);
            got.clear();
        }
        else
        {
            const auto index = (size_t) (&e - edits.data());
            const bool after = index > 0 && ! edits[index - 1].deleted && std::abs (edits[index - 1].end - e.start) < 0.05;
            got = shiftedSound (src, rate, e, from, to, after ? edits[index - 1].semitones : std::numeric_limits<double>::quiet_NaN());
        }
        const float gain = juce::Decibels::decibelsToGain ((float) e.gainDb);

        // a note that touches the one before starts its fade early, over the end of that note
        const int begin = touchesPrev ? juce::jmax (0, a - fade) : a;
        for (int i = begin; i < b; ++i)
        {
            const float in = juce::jmin (1.0f, (float) (i - begin) / (float) fade);
            const float outg = touchesNext ? 1.0f : juce::jmin (1.0f, (float) (b - 1 - i) / (float) fade);
            const float w = juce::jmin (in, outg);
            for (int ch = 0; ch < channels; ++ch)
                out.setSample (ch, i, out.getSample (ch, i) * (1.0f - w) + got.getSample (ch, i - from) * gain * w);
        }
    }
    return out;
}

juce::AudioBuffer<float> stretchRender (const juce::AudioBuffer<float>& src, double rate, const Clip& clip)
{
    if (std::any_of (clip.edits.begin(), clip.edits.end(), [] (auto& n) { return n.active(); }))
    {
        Clip plain = clip;
        plain.edits.clear();
        return stretchRender (editNotes (src, rate, clip.edits), rate, plain);
    }
    const int channels = src.getNumChannels();
    const int total = src.getNumSamples();
    // A clip is never stretched past twice its source (plus a minute of tail); anything longer is a damaged or hostile file
    const double wanted = std::isfinite (clip.length) ? clip.length * rate : 0.0;
    const bool sane = wanted > 0.0 && wanted <= 2.0 * (double) total + 60.0 * rate;
    const int nOut = sane ? (int) std::llround (wanted) : 0;
    juce::AudioBuffer<float> out (channels, juce::jmax (1, nOut));
    out.clear();
    if (nOut <= 0 || total <= 0)
        return out;

    // The part of the file the clip plays, as whole samples; before the start of the file it is silence
    const double firstD = clip.sourceAt (0.0) * rate, lastD = clip.sourceAt (clip.length) * rate;
    const double limit = 2.0 * (double) total + 60.0 * rate;   // a damaged session must not ask for a huge buffer
    if (! std::isfinite (firstD) || ! std::isfinite (lastD) || std::abs (firstD) > limit || std::abs (lastD) > limit)
        return out;
    const long long first = (long long) std::floor (firstD);
    const long long last = juce::jmax (first + 1, (long long) std::ceil (lastD));
    if ((double) (last - first) > limit)
        return out;
    const auto inLength = (size_t) (last - first);
    juce::AudioBuffer<float> in (channels, (int) inLength);
    in.clear();
    for (int ch = 0; ch < channels; ++ch)
        for (long long i = juce::jmax (0LL, first); i < juce::jmin ((long long) total, last); ++i)
            in.setSample (ch, (int) (i - first), src.getSample (ch, (int) i));

    // The sound is not stretched: it plays as it is
    if (clip.stretch.empty() && std::abs (clip.pitch) < 1.0e-6 && std::abs ((double) inLength - (double) nOut) < 1.5)
    {
        for (int ch = 0; ch < channels; ++ch)
            out.copyFrom (ch, 0, in, ch, 0, juce::jmin (nOut, (int) inLength));
        return out;
    }

    using RB = RubberBand::RubberBandStretcher;
    RB rb ((size_t) std::llround (rate), (size_t) channels,
           RB::OptionProcessOffline | RB::OptionEngineFiner | RB::OptionChannelsTogether | RB::OptionPitchHighQuality);
    rb.setTimeRatio ((double) nOut / (double) inLength);
    rb.setPitchScale (std::pow (2.0, juce::jlimit (-24.0, 24.0, clip.pitch) / 12.0));
    rb.setExpectedInputDuration (inLength);

    // the stretch markers say which input frame lands on which output frame
    std::map<size_t, size_t> keys;
    double prevFrom = 0.0, prevTo = 0.0;   // key frames rise in both, and no segment is stretched more than 16 times either way
    for (auto& m : clip.stretch)
    {
        const double from = std::round (m.src * rate - (double) first), to = std::round (m.pos * rate);
        if (! (from >= 1.0 && from < (double) inLength && to >= 1.0 && to < (double) nOut) || from <= prevFrom || to <= prevTo)
            continue;
        const double ratio = (to - prevTo) / (from - prevFrom);
        if (ratio < 1.0 / 16.0 || ratio > 16.0)
            continue;
        keys[(size_t) from] = (size_t) to;
        prevFrom = from;
        prevTo = to;
    }
    if (! keys.empty())
        rb.setKeyFrameMap (keys);

    constexpr int block = 4096;
    std::vector<const float*> ptr ((size_t) channels);
    auto feed = [&] (auto&& pass)
    {
        for (int at = 0; at < (int) inLength; at += block)
        {
            const int n = juce::jmin (block, (int) inLength - at);
            for (int ch = 0; ch < channels; ++ch)
                ptr[(size_t) ch] = in.getReadPointer (ch) + at;
            pass (ptr.data(), (size_t) n, at + n >= (int) inLength);
        }
    };
    feed ([&] (const float* const* p, size_t n, bool final) { rb.study (p, n, final); });

    int written = 0;
    std::vector<float*> dst ((size_t) channels);
    auto collect = [&]
    {
        while (rb.available() > 0 && written < nOut)
        {
            const int n = juce::jmin (rb.available(), nOut - written);
            for (int ch = 0; ch < channels; ++ch)
                dst[(size_t) ch] = out.getWritePointer (ch) + written;
            written += (int) rb.retrieve (dst.data(), (size_t) n);
        }
    };
    feed ([&] (const float* const* p, size_t n, bool final) { rb.process (p, n, final); collect(); });
    collect();
    return out;
}

std::vector<Onset> detectOnsets (const juce::AudioBuffer<float>& src, double rate, double from, double to)
{
    const int total = src.getNumSamples();
    const int a = juce::jlimit (0, total, (int) (from * rate)), b = juce::jlimit (0, total, (int) (to * rate));
    const int hop = juce::jmax (1, (int) std::lround (rate * 0.005));
    const int frames = (b - a) / hop;
    if (frames < 40)
        return {};

    const auto mono = monoOf (src);
    const float aLow = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 200.0f / (float) rate);
    const float aMid = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 2500.0f / (float) rate);
    std::vector<float> level[3];
    for (auto& l : level)
        l.assign ((size_t) frames, 0.0f);
    float lpLow = 0.0f, lpMid = 0.0f;
    for (int f = 0; f < frames; ++f)
    {
        double acc[3] { 0.0, 0.0, 0.0 };
        for (int i = 0; i < hop; ++i)
        {
            const float x = mono[(size_t) (a + f * hop + i)];
            lpLow += aLow * (x - lpLow);
            lpMid += aMid * (x - lpMid);
            const float low = lpLow, mid = lpMid - lpLow, high = x - lpMid;
            acc[0] += (double) low * low;
            acc[1] += (double) mid * mid;
            acc[2] += (double) high * high;
        }
        for (int k = 0; k < 3; ++k)
            level[k][(size_t) f] = std::log10 (1.0f + 1000.0f * (float) std::sqrt (acc[k] / hop));   // compressed, so quiet hits count too
    }

    std::vector<float> flux ((size_t) frames, 0.0f);
    const float weight[3] { 1.0f, 1.0f, 0.7f };
    float maxFlux = 0.0f;
    for (int f = 1; f < frames; ++f)
    {
        for (int k = 0; k < 3; ++k)
            flux[(size_t) f] += weight[k] * juce::jmax (0.0f, level[k][(size_t) f] - level[k][(size_t) f - 1]);
        maxFlux = juce::jmax (maxFlux, flux[(size_t) f]);
    }
    if (maxFlux < 0.05f)
        return {};

    const int wide = 20, narrow = 3, apart = 10;   // frames: threshold window, local maximum, closest two onsets (50 ms)
    std::vector<int> peaks;
    for (int f = 1; f < frames; ++f)
    {
        const float v = flux[(size_t) f];
        if (v < 0.12f * maxFlux)
            continue;
        bool top = true;
        for (int k = juce::jmax (0, f - narrow); k <= juce::jmin (frames - 1, f + narrow) && top; ++k)
            top = flux[(size_t) k] <= v;
        if (! top)
            continue;
        float mean = 0.0f;
        int n = 0;
        for (int k = juce::jmax (0, f - wide); k <= juce::jmin (frames - 1, f + wide); ++k, ++n)
            mean += flux[(size_t) k];
        if (v <= mean / (float) n * 1.5f)
            continue;
        if (! peaks.empty() && f - peaks.back() < apart)
        {
            if (v > flux[(size_t) peaks.back()])
                peaks.back() = f;
            continue;
        }
        peaks.push_back (f);
    }

    std::vector<Onset> onsets;
    for (int f : peaks)
    {
        int g = f;   // back to where the rise began
        while (g > 1 && f - g < 6 && flux[(size_t) g - 1] > 0.25f * flux[(size_t) f])
            --g;
        onsets.push_back ({ (double) (a + g * hop) / rate, flux[(size_t) f] / maxFlux });
    }
    return onsets;
}

std::vector<StretchMarker> autoStretchMarkers (const Project& project, const Clip& clip, const std::vector<Onset>& onsets, double from, double to)
{
    if (onsets.size() < 2)
        return {};

    struct Hit { double src, time; float weight; };   // time: where it sounds on the timeline now
    std::vector<Hit> hits;
    double totalWeight = 0.0;
    for (auto& o : onsets)
    {
        const double pos = clip.posAt (o.time);
        if (pos < from || pos > to)
            continue;
        hits.push_back ({ o.time, clip.start + pos, o.strength });
        totalWeight += o.strength;
    }
    if (hits.size() < 2)
        return {};

    // the nearest line of a grid with d lines per beat, and the distance between its lines there
    auto nearest = [&] (double t, int d, double& step)
    {
        const auto seg = project.tempoAt (t);
        step = seg.secondsPerBeat() / (double) d;
        const double line = seg.start + std::round ((t - seg.start) / step) * step;
        return seg.end < 1.0e11 ? juce::jmin (line, seg.end) : line;
    };

    const int divisions[] { 1, 2, 3, 4, 6, 8 };
    auto fit = [&] (int d)   // the share of the onsets (by strength) that already sit near a line
    {
        double ok = 0.0;
        for (auto& h : hits)
        {
            double step = 0.0;
            const double line = nearest (h.time, d, step);
            if (std::abs (h.time - line) < 0.18 * step)
                ok += h.weight;
        }
        return ok / juce::jmax (1.0e-9, totalWeight);
    };
    int chosen = 0;
    for (int d : divisions)
        if (fit (d) >= 0.8)
        {
            chosen = d;
            break;
        }
    if (chosen == 0)   // nothing fits well: the grid that fits best, finer ones being easier to fit
    {
        double best = -1.0;
        for (int d : divisions)
            if (const double score = fit (d) - 0.015 * d; score > best)
            {
                best = score;
                chosen = d;
            }
    }

    // each onset goes to its nearest line, not far; of two onsets for one line the stronger one counts
    struct Move { double src, line; float weight; };
    std::vector<Move> moves;
    for (auto& h : hits)
    {
        double step = 0.0;
        const double line = nearest (h.time, chosen, step);
        if (std::abs (line - h.time) > juce::jmin (0.45 * step, 0.12))
            continue;
        if (! moves.empty() && std::abs (moves.back().line - line) < 1.0e-6)
        {
            if (h.weight > moves.back().weight)
                moves.back() = { h.src, line, h.weight };
            continue;
        }
        moves.push_back ({ h.src, line, h.weight });
    }

    // in time order, with no section stretched by more than two or squeezed by more than half
    std::vector<StretchMarker> markers;
    double prevSrc = clip.offset, prevPos = 0.0, nextSrc = 1.0e18, nextPos = clip.length;   // the anchors around the part
    for (auto& m : clip.stretch)
        if (m.pos <= from + 1.0e-9)
        {
            prevSrc = m.src;
            prevPos = m.pos;
        }
        else if (m.pos >= to - 1.0e-9 && nextSrc > 1.0e17)
        {
            nextSrc = m.src;
            nextPos = m.pos;
        }
    if (from > prevPos)   // the edges of the part stay where they are
    {
        prevSrc = clip.sourceAt (from);
        prevPos = from;
    }
    if (to < nextPos)
    {
        nextSrc = clip.sourceAt (to);
        nextPos = to;
    }
    for (auto& m : moves)
    {
        const double pos = m.line - clip.start;
        if (pos <= prevPos + 0.03 || m.src <= prevSrc + 0.03 || pos >= juce::jmin (clip.length - 0.01, nextPos - 0.03) || m.src >= nextSrc - 0.03)
            continue;
        const double ratio = (pos - prevPos) / (m.src - prevSrc);
        if (ratio < 0.5 || ratio > 2.0)
            continue;
        markers.push_back ({ m.src, pos });
        prevSrc = m.src;
        prevPos = pos;
        if (markers.size() >= 512)
            break;
    }
    return markers;
}
}
