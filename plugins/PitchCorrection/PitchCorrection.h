#pragma once

#include "../Shared/Effect.h"

// Pitch Correction for one voice: the pitch is found with YIN, pulled to the nearest note of the key, and the sound is
// rebuilt from grains two periods long (TD-PSOLA), which keeps the voice's formants. Where there is no clear pitch
// (consonants, breath, silence) and where nothing has to move, the input comes out as it went in, only late.
class PitchCorrectionFx final : public Effect
{
public:
    enum { key, scale, speed, amount, voice, power };

    // The lowest note heard for each Voice: the higher it is, the shorter the delay
    static constexpr float lowestHz[] { 75.0f, 95.0f, 125.0f, 170.0f, 240.0f };
    static constexpr float maxHz = 1000.0f;

    // For the editor: the note heard (MIDI, fractional; < 0: none) and the note it is pulled to
    std::atomic<float> heard { -1.0f };
    std::atomic<int> target { -1 };

    PitchCorrectionFx()
    {
        params = { ParamDef::choice ("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0),
                   ParamDef::choice ("scale", "Scale", { "Chromatic", "Major", "Minor" }, 0),
                   ParamDef::make ("speed", "Speed", 0.0f, 400.0f, 1.0f, 40.0f, "ms", 80.0f),
                   ParamDef::make ("amount", "Amount", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::choice ("voice", "Voice", { "Bass", "Baritone", "Tenor", "Alto", "Soprano" }, 0),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return delay; }

    // Another voice: another delay, so everything starts afresh
    void settle (const float* v) override
    {
        const auto chosen = cx::clamp (0, (int) std::size (lowestHz) - 1, cx::roundInt (v[voice]));
        if (chosen != voiceNow)
        {
            voiceNow = chosen;
            restart();
        }
    }

    // The note of the scale nearest to `note`
    static int nearest (float note, int keyNote, int scaleKind)
    {
        static constexpr int masks[] { 0xfff, 0xab5, 0x5ad };   // bit n: n semitones above the key; chromatic, major, natural minor
        int best = 0;
        float distance = 100.0f;
        for (int n = (int) std::floor (note) - 2; n <= (int) std::floor (note) + 3; ++n)
            if ((masks[scaleKind] >> (((n - keyNote) % 12 + 12) % 12)) & 1)
                if (const auto d = std::abs ((float) n - note); d < distance)
                {
                    distance = d;
                    best = n;
                }
        return best;
    }

protected:
    void prepareDsp() override
    {
        step = std::max (1, cx::roundInt (sampleRate / 24000.0));   // the search runs on every `step`-th sample
        hop = std::max (1, cx::roundInt (sampleRate / 200.0));
        shortest = (int) std::floor (sampleRate / maxHz);

        const auto most = (size_t) (std::ceil (sampleRate / lowestHz[0]) / step) + 2;
        in.assign ((size_t) size, 0.0f);
        sum.assign ((size_t) size, 0.0f);
        weight.assign ((size_t) size, 0.0f);
        slow.assign (2 * most, 0.0f);
        difference.assign (most, 0.0f);
        reference.assign (most, 0.0f);
        restart();
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        for (int i = 0; i < n; ++i, ++now)
        {
            in[at (now)] = x[i];
            while ((long) place <= now - ahead)
                grain (v);
            const auto out = now - delay;
            float y = 0.0f;
            if (out >= 0)
            {
                const auto k = at (out);
                y = sum[k] / std::max (weight[k], 1.0e-6f);   // a weighted average of the grains over this sample
                sum[k] = weight[k] = 0.0f;
            }
            x[i] = y;
        }
        std::copy (x, x + n, right);
    }

private:
    static constexpr int size = 1 << 16;
    static size_t at (long i) { return (size_t) (i & (size - 1)); }
    float input (long i) const { return i < 0 ? 0.0f : in[at (i)]; }

    // The input between samples (four-point, third order)
    float inputAt (double pos) const
    {
        const auto i = (long) std::floor (pos);
        const auto f = (float) (pos - (double) i);
        const auto a = input (i - 1), b = input (i), c = input (i + 1), d = input (i + 2);
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
    }

    // A grain reaches 1.2 periods ahead of its place (its mark is never later than its place by more than 0.2), and
    // its place one period ahead of the output
    void restart()
    {
        longest = (int) std::ceil (sampleRate / lowestHz[voiceNow]);
        ahead = (int) std::ceil (1.2 * longest) + 4;
        delay = ahead + longest;

        std::fill (in.begin(), in.end(), 0.0f);
        std::fill (sum.begin(), sum.end(), 0.0f);
        std::fill (weight.begin(), weight.end(), 0.0f);
        now = 0;
        place = 0.0;
        mark = 0.0;
        analysed = -hop;
        period = 0.0f;
        correction = 0.0f;
        heard = -1.0f;
        target = -1;
    }

    // YIN around `centre`: the period in samples, or 0 when the sound has no clear pitch
    float findPeriod (long centre)
    {
        const auto window = longest / step, maxLag = longest / step, minLag = std::max (2, shortest / step);
        const auto from = centre - (long) (window + maxLag) * step / 2;
        double energy = 0.0;
        for (int i = 0; i < window + maxLag; ++i)
        {
            float a = 0.0f;
            for (int k = 0; k < step; ++k)
                a += input (from + (long) i * step + k);
            slow[(size_t) i] = a / (float) step;
            energy += (double) slow[(size_t) i] * slow[(size_t) i];
        }
        if (energy / (window + maxLag) < 1.0e-6)   // below -60 dB
            return 0.0f;

        // The cumulative mean normalised difference: low where the signal repeats after `lag`
        double running = 0.0;
        difference[0] = 1.0f;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            float d = 0.0f;
            for (int i = 0; i < window; ++i)
            {
                const auto e = slow[(size_t) i] - slow[(size_t) (i + lag)];
                d += e * e;
            }
            running += d;
            difference[(size_t) lag] = running > 0.0 ? (float) (d * lag / running) : 1.0f;
        }
        for (int lag = minLag; lag < maxLag; ++lag)
            if (difference[(size_t) lag] < 0.15f)
            {
                while (lag + 1 < maxLag && difference[(size_t) lag + 1] < difference[(size_t) lag])
                    ++lag;
                const auto a = difference[(size_t) lag - 1], b = difference[(size_t) lag], c = difference[(size_t) lag + 1];
                const auto bend = a - 2.0f * b + c;
                const auto offset = bend > 0.0f ? 0.5f * (a - c) / bend : 0.0f;
                return ((float) lag + offset) * (float) step;
            }
        return 0.0f;
    }

    // The next pitch mark at or just before `place`: whole periods on from the last one, then nudged (to a fraction of a sample)
    // to where the wave looks most like it did around the last one
    double nextMark (double here, float t)
    {
        const auto guess = mark + std::floor ((here - mark) / t) * t;   // from the past: no need to wait for more
        const auto reach = (long) (0.2f * t), half = (long) (0.5f * t);
        const auto count = (size_t) (2 * half / step + 1);
        for (size_t j = 0; j < count; ++j)
            reference[j] = inputAt (mark + (double) ((long) j * step - half));
        const auto base = (long) std::llround (guess);
        const auto score = [&] (long shift)
        {
            float s = 0.0f;
            for (size_t j = 0; j < count; ++j)
                s += reference[j] * input (base + shift + (long) j * step - half);
            return s;
        };
        long best = 0;
        auto top = score (0);
        for (long shift = -reach; shift <= reach; ++shift)
            if (const auto s = score (shift); s > top)
            {
                top = s;
                best = shift;
            }
        const auto before = score (best - 1), after = score (best + 1), bend = before - 2.0f * top + after;
        const auto fraction = bend < 0.0f ? cx::clamp (-0.5f, 0.5f, 0.5f * (before - after) / bend) : 0.0f;
        return (double) (base + best) + fraction;
    }

    // Lays one grain at `place` and moves `place` on by the new period
    void grain (const float* v)
    {
        const auto here = (long) place;
        if (here - analysed >= hop)
        {
            const auto elapsed = (float) (here - std::max (analysed, 0L));
            analysed = here;
            period = findPeriod (here);
            if (period > 0.0f)
            {
                const auto note = 69.0f + 12.0f * std::log2 ((float) sampleRate / period / 440.0f);
                const auto to = nearest (note, (int) v[key], (int) v[scale]);
                const auto wanted = ((float) to - note) * v[amount] * 0.01f;
                const auto keep = v[speed] > 0.0f ? std::exp (-elapsed / (v[speed] * 0.001f * (float) sampleRate)) : 0.0f;
                correction = wanted + (correction - wanted) * keep;
                heard = note;
                target = to;
            }
            else
            {
                correction = 0.0f;
                heard = -1.0f;
                target = -1;
            }
        }

        const auto voiced = period > 0.0f;
        const auto t = voiced ? period : (float) std::min (longest, cx::roundInt (sampleRate / 200.0));
        const auto ratio = voiced ? std::pow (2.0f, correction / 12.0f) : 1.0f;
        // Nothing to move: the grain comes from its own place, so the input is rebuilt exactly
        const auto still = std::abs (ratio - 1.0f) < 1.0e-6f;
        const auto from = still ? place : nextMark (place, t);
        mark = from;

        const auto half = (long) std::ceil (t);
        for (long k = -half; k <= half; ++k)
        {
            const auto d = (float) ((double) (here + k) - place) / t;   // the window sits at the exact place
            if (std::abs (d) >= 1.0f || here + k < 0)
                continue;
            const auto w = 0.5f + 0.5f * std::cos ((float) cx::pi * d);
            sum[at (here + k)] += w * (still ? input (here + k) : inputAt (from + ((double) (here + k) - place)));
            weight[at (here + k)] += w;
        }
        place += t / ratio;
    }

    std::vector<float> in, sum, weight, slow, difference, reference;
    long now = 0, analysed = 0;
    double place = 0.0, mark = 0.0;
    float period = 0.0f, correction = 0.0f;
    int voiceNow = 0, longest = 640, shortest = 48, step = 2, hop = 240, ahead = 772;
    std::atomic<int> delay { 1412 };   // read by the host's thread
};
