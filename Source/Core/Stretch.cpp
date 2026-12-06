#include "Stretch.h"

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

juce::AudioBuffer<float> stretchRender (const juce::AudioBuffer<float>& src, double rate, const Clip& clip)
{
    if (std::abs (clip.pitch) > 1.0e-6)
    {
        // pitch by a ratio p with the length kept: stretch by p, then play p times faster (resampling)
        const double p = std::pow (2.0, juce::jlimit (-24.0, 24.0, clip.pitch) / 12.0);
        Clip longer = clip;
        longer.pitch = 0.0;
        longer.length = clip.length * p;
        for (auto& m : longer.stretch)
            m.pos *= p;
        const auto big = stretchRender (src, rate, longer);
        const int nOut = (int) std::llround (clip.length * rate);
        juce::AudioBuffer<float> out (big.getNumChannels(), juce::jmax (1, nOut));
        out.clear();
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
        {
            auto* in = big.getReadPointer (ch);
            auto* o = out.getWritePointer (ch);
            for (int i = 0; i < nOut; ++i)
            {
                const double at = (double) i * p;
                const int i0 = (int) at;
                if (i0 + 2 >= big.getNumSamples())
                    break;
                const float f = (float) (at - i0), a = in[juce::jmax (0, i0 - 1)], b = in[i0], c = in[i0 + 1], d = in[i0 + 2];
                o[i] = b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));   // cubic
            }
        }
        return out;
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

    const int N = 2 * juce::jmax (64, (int) (rate * 0.02));   // a frame of about 40 ms, overlapped by half
    const int H = N / 2;
    const int tol = juce::jmax (8, (int) (rate * 0.012));      // how far a frame may slide to find the best join
    constexpr int D = 4;                                       // the coarse search runs on a signal decimated by this
    const int pad = ((N + tol + 64 + D - 1) / D) * D;

    // the source as one channel with silence around it, and a decimated copy of that
    std::vector<float> mono ((size_t) total + 2 * (size_t) pad, 0.0f);
    {
        const auto m = monoOf (src);
        std::copy (m.begin(), m.end(), mono.begin() + pad);
    }
    std::vector<float> dec (mono.size() / D, 0.0f);
    for (size_t i = 0; i < dec.size(); ++i)
    {
        float s = 0.0f;
        for (int k = 0; k < D; ++k)
            s += mono[i * D + (size_t) k];
        dec[i] = s / (float) D;
    }

    std::vector<float> window ((size_t) N);
    for (int i = 0; i < N; ++i)
        window[(size_t) i] = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));

    // how well the frame starting at a (file samples) continues what the previous frame left, which starts at ref
    auto coarse = [&] (int a, int ref)
    {
        const int L = H / D;
        const int ai = (a + pad) / D, ri = (ref + pad) / D;
        if (ai < 0 || ri < 0 || (size_t) (ai + L) > dec.size() || (size_t) (ri + L) > dec.size())
            return -2.0f;
        float dot = 0.0f, ea = 1.0e-9f, er = 1.0e-9f;
        for (int i = 0; i < L; ++i)
        {
            const float x = dec[(size_t) (ai + i)], y = dec[(size_t) (ri + i)];
            dot += x * y;
            ea += x * x;
            er += y * y;
        }
        return dot / std::sqrt (ea * er);
    };
    auto fine = [&] (int a, int ref)
    {
        if (a + pad < 0 || ref + pad < 0 || (size_t) (a + pad + H) > mono.size() || (size_t) (ref + pad + H) > mono.size())
            return -2.0f;
        float dot = 0.0f, ea = 1.0e-9f, er = 1.0e-9f;
        for (int i = 0; i < H; i += 2)
        {
            const float x = mono[(size_t) (a + pad + i)], y = mono[(size_t) (ref + pad + i)];
            dot += x * y;
            ea += x * x;
            er += y * y;
        }
        return dot / std::sqrt (ea * er);
    };

    int prev = 0;
    bool first = true;
    for (int outPos = -H; outPos < nOut; outPos += H)
    {
        const double centreOut = (double) (outPos + H) / rate;   // seconds after the clip start
        int target = (int) std::llround (clip.sourceAt (centreOut) * rate) - H;
        target = juce::jlimit (-H, total, target);

        int s = target;
        if (! first)
        {
            const int ref = prev + H;
            int bestS = target;
            float best = -3.0f;
            for (int d = -tol / D; d <= tol / D; ++d)
            {
                const int a = target + d * D;
                const float score = coarse (a, ref) - 1.0e-4f * (float) std::abs (d * D) / (float) tol;   // on a tie, stay near the target
                if (score > best)
                {
                    best = score;
                    bestS = a;
                }
            }
            best = -3.0f;
            for (int d = -D; d <= D; ++d)
            {
                const int a = bestS + d;
                const float score = fine (a, ref) - 1.0e-4f * (float) std::abs (a - target) / (float) tol;
                if (score > best)
                {
                    best = score;
                    s = a;
                }
            }
        }

        const int from = juce::jmax (0, -outPos), to = juce::jmin (N, nOut - outPos);
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* o = out.getWritePointer (ch);
            auto* in = src.getReadPointer (ch);
            for (int i = from; i < to; ++i)
            {
                const int si = s + i;
                if (si >= 0 && si < total)
                    o[outPos + i] += window[(size_t) i] * in[si];
            }
        }
        prev = s;
        first = false;
    }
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
