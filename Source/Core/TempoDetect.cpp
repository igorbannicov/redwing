#include "TempoDetect.h"
#include "Stretch.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace daw
{
namespace
{
constexpr double twoPi = 6.283185307179586;

// How well the onsets repeat with this period: the length of the weighted sum of one turn of a phasor per period, over the
// total weight (1 is all of them on one point of the period)
std::complex<double> pulse (const std::vector<Onset>& onsets, double period)
{
    std::complex<double> z;
    for (auto& o : onsets)
        z += (double) o.strength * std::polar (1.0, twoPi * o.time / period);
    return z;
}
}

TempoResult detectTempo (const juce::AudioBuffer<float>& src, double rate, double from, double to)
{
    TempoResult result;
    if (to - from < 4.0)
        return result;
    const auto onsets = detectOnsets (src, rate, from, to);
    if (onsets.size() < 8)
        return result;
    double total = 0.0;
    for (auto& o : onsets)
        total += (double) o.strength;
    if (total <= 0.0)
        return result;

    // the strength of a pulse at a tempo: the quarter notes, helped by the eighths between them; a pull towards the usual
    // 80..160 so that half and double tempo are not preferred
    auto score = [&] (double bpm, bool prior)
    {
        const double period = 60.0 / bpm;
        double s = (std::abs (pulse (onsets, period)) + 0.5 * std::abs (pulse (onsets, period / 2.0))) / total;
        if (prior)
        {
            const double octaves = std::log2 (bpm / 105.0) / 0.55;
            s *= std::exp (-0.5 * octaves * octaves);
        }
        return s;
    };

    double best = 0.0, bestBpm = 0.0, sum = 0.0;
    int n = 0;
    for (double bpm = 60.0; bpm <= 200.0; bpm += 0.25, ++n)
    {
        const double s = score (bpm, true);
        sum += s;
        if (s > best)
        {
            best = s;
            bestBpm = bpm;
        }
    }
    if (bestBpm <= 0.0)
        return result;
    double fine = score (bestBpm, false), fineBpm = bestBpm;
    for (double bpm = bestBpm - 0.5; bpm <= bestBpm + 0.5; bpm += 0.02)
        if (const double s = score (bpm, false); s > fine)
        {
            fine = s;
            fineBpm = bpm;
        }
    const double mean = sum / (double) juce::jmax (1, n);
    result.confidence = juce::jlimit (0.0, 1.0, (best / juce::jmax (1.0e-9, mean) - 1.0) / 4.0);
    if (fine < 0.3)
        return result;   // no steady pulse

    // the first beat: where the onsets pile up in the period
    double period = 60.0 / fineBpm;
    const auto z = pulse (onsets, period);
    double beat = std::fmod (std::arg (z) / twoPi * period, period);
    while (beat < from)
        beat += period;

    // follow the performance: each beat is pulled a little towards the strongest onset near where it is expected, and the
    // tempo follows (within 15 percent of the first estimate)
    const double basePeriod = period;
    auto nearOnset = [&] (double at, double window, double& found)
    {
        double bestValue = 0.0;
        bool any = false;
        for (auto& o : onsets)
        {
            const double d = o.time - at;
            if (std::abs (d) > window)
                continue;
            const double value = (double) o.strength * (1.0 - std::abs (d) / window);
            if (value > bestValue)
            {
                bestValue = value;
                found = o.time;
                any = true;
            }
        }
        return any;
    };
    double found = 0.0;
    if (nearOnset (beat, 0.2 * period, found))
        beat = found;
    while (beat <= to)
    {
        result.beats.push_back (beat);
        const double predicted = beat + period;
        double next = predicted;
        if (nearOnset (predicted, 0.2 * period, found))
        {
            const double error = found - predicted;
            next = predicted + 0.5 * error;
            period = juce::jlimit (basePeriod * 0.85, basePeriod * 1.15, period + 0.15 * error);
        }
        beat = next;
    }
    if (result.beats.size() < 4)
    {
        result.beats.clear();
        return result;
    }

    result.bpm = 60.0 * (double) (result.beats.size() - 1) / (result.beats.back() - result.beats.front());
    result.ok = true;
    return result;
}
}
