#include "TroubleSpot.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace daw::troubleSpot
{
namespace
{
constexpr int fftOrder = 13, fftSize = 1 << fftOrder;

float toDb (double power) { return (float) (10.0 * std::log10 (power + 1.0e-12)); }

float median (std::vector<float> v)
{
    if (v.empty())
        return 0.0f;
    std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) (v.size() / 2), v.end());
    return v[v.size() / 2];
}

double total (const Spectrum& s)
{
    double sum = 0.0;
    for (auto p : s)
        sum += p;
    return sum;
}
}

float centre (int band) { return 60.0f * std::pow (2.0f, ((float) band + 0.5f) / 6.0f); }

Spectrum spectrum (const juce::AudioBuffer<float>& audio, double rate, int start, int num)
{
    Spectrum out ((size_t) numBands, 0.0);
    start = juce::jlimit (0, audio.getNumSamples(), start);
    num = juce::jmin (num, audio.getNumSamples() - start);
    if (num <= 0 || rate <= 0.0)
        return out;

    juce::dsp::FFT fft (fftOrder);
    juce::dsp::WindowingFunction<float> window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> data ((size_t) fftSize * 2);
    std::vector<double> bins ((size_t) fftSize / 2 + 1, 0.0);
    int frames = 0;
    for (int at = 0; at == 0 || at + fftSize <= num; at += fftSize / 2, ++frames)
        for (int c = 0; c < audio.getNumChannels(); ++c)
        {
            std::fill (data.begin(), data.end(), 0.0f);
            std::copy_n (audio.getReadPointer (c, start + at), juce::jmin (fftSize, num - at), data.begin());
            window.multiplyWithWindowingTable (data.data(), (size_t) fftSize);
            fft.performFrequencyOnlyForwardTransform (data.data(), true);
            for (size_t i = 0; i < bins.size(); ++i)
                bins[i] += (double) data[i] * data[i];
        }

    const double binHz = rate / fftSize, scale = 1.0 / ((double) frames * audio.getNumChannels() * fftSize * fftSize);
    for (int b = 0; b < numBands; ++b)
    {
        const double lo = 60.0 * std::pow (2.0, b / 6.0), hi = 60.0 * std::pow (2.0, (b + 1) / 6.0);
        // a bin counts for the part of it that lies in the band (the low bands are only a bin or two wide)
        for (int i = (int) (lo / binHz); i < (int) bins.size() && (i - 0.5) * binHz < hi; ++i)
        {
            const double part = (juce::jmin (hi, (i + 0.5) * binHz) - juce::jmax (lo, (i - 0.5) * binHz)) / binHz;
            if (part > 0.0)
                out[(size_t) b] += bins[(size_t) i] * part * scale;
        }
    }
    return out;
}

std::vector<Peak> find (const juce::AudioBuffer<float>& mix, double rate, double from, double to)
{
    const int start = juce::jlimit (0, mix.getNumSamples(), (int) (from * rate));
    const int num = juce::jlimit (0, mix.getNumSamples() - start, (int) ((to - from) * rate));
    const auto here = spectrum (mix, rate, start, num);
    const double hereTotal = total (here);
    if (hereTotal < 1.0e-9)
        return {};

    // pieces of the same length all over the song, the silent ones left out
    std::vector<std::vector<float>> usual ((size_t) numBands);
    for (int at = 0; at + num <= mix.getNumSamples(); at += juce::jmax (1, num / 2))
    {
        const auto s = spectrum (mix, rate, at, num);
        const double t = total (s);
        if (t < hereTotal * 0.01)
            continue;
        for (int b = 0; b < numBands; ++b)
            usual[(size_t) b].push_back (toDb (s[(size_t) b]) - toDb (t));
    }

    std::vector<float> level ((size_t) numBands), score ((size_t) numBands);
    for (int b = 0; b < numBands; ++b)
        level[(size_t) b] = toDb (here[(size_t) b]);
    const float loudest = *std::max_element (level.begin(), level.end());
    for (int b = 0; b < numBands; ++b)
    {
        if (level[(size_t) b] < loudest - 20.0f)   // too quiet to be heard as a hum
            continue;
        const auto first = level.begin() + juce::jmax (0, b - 6), last = level.begin() + juce::jmin (numBands, b + 7);
        const float shape = level[(size_t) b] - median ({ first, last });
        const float time = level[(size_t) b] - toDb (hereTotal) - median (usual[(size_t) b]);
        score[(size_t) b] = 0.5f * (juce::jmax (0.0f, shape) + juce::jmax (0.0f, time));
    }

    std::vector<Peak> peaks;
    while (peaks.size() < 3)
    {
        const auto best = std::max_element (score.begin(), score.end());
        if (*best < 3.0f)
            break;
        const int b = (int) (best - score.begin());
        peaks.push_back ({ b, *best });
        for (int i = juce::jmax (0, b - 3); i < juce::jmin (numBands, b + 4); ++i)
            score[(size_t) i] = 0.0f;
    }
    return peaks;
}

std::vector<float> shares (const std::vector<Spectrum>& tracks, int band)
{
    std::vector<double> power;
    double sum = 0.0;
    for (auto& s : tracks)
    {
        double p = 0.0;
        for (int b = juce::jmax (0, band - 1); b <= juce::jmin (numBands - 1, band + 1); ++b)
            p += s[(size_t) b];
        power.push_back (p);
        sum += p;
    }
    std::vector<float> out;
    for (auto p : power)
        out.push_back (sum > 0.0 ? (float) (p / sum) : 0.0f);
    return out;
}

juce::AudioBuffer<float> bandOnly (const juce::AudioBuffer<float>& audio, double rate, float hz)
{
    juce::AudioBuffer<float> out;
    out.makeCopyOf (audio);
    const auto band = juce::IIRCoefficients::makeBandPass (rate, hz, 4.3);
    for (int c = 0; c < out.getNumChannels(); ++c)
        for (int pass = 0; pass < 2; ++pass)
        {
            juce::IIRFilter filter;
            filter.setCoefficients (band);
            filter.processSamples (out.getWritePointer (c), out.getNumSamples());
        }
    // short fades, so that the loop does not click
    const int fade = juce::jmin (out.getNumSamples() / 2, (int) (0.01 * rate));
    out.applyGainRamp (0, fade, 0.0f, 1.0f);
    out.applyGainRamp (out.getNumSamples() - fade, fade, 1.0f, 0.0f);
    return out;
}
}
