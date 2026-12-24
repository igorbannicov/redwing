#include <juce_dsp/juce_dsp.h>
#include "Media.h"

namespace daw
{
void Media::computeSpectrogram()
{
    constexpr int order = 11, size = 1 << order;   // 2048 samples: 23 Hz apart at 48 kHz
    if (! ready || length < 1 || ! (rate >= 2.0 * specLowHz * 2.0) || ! std::isfinite (rate))   // a file can claim any rate; the bands need room above 30 Hz
    {
        specState = 3;   // nothing to show: the clip keeps its waveform
        return;
    }
    juce::int64 hop = 512;
    while (length / hop > 400000)   // an hour and a half or more: a coarser time step, so the table stays small
        hop *= 2;
    specHop = (int) hop;
    const auto frames = (size_t) (length / hop + 1);

    // which FFT bins feed each band: a band narrower than a bin reads between two bins
    struct Span { int lo, hi; float frac; };
    std::vector<Span> spans (specBands);
    const double binHz = rate / (double) size;
    for (int b = 0; b < specBands; ++b)
    {
        const double f0 = specLowHz * std::pow (bandTop() / specLowHz, (double) b / (double) specBands);
        const double f1 = specLowHz * std::pow (bandTop() / specLowHz, (double) (b + 1) / (double) specBands);
        const double centre = bandHz (b) / binHz;
        if ((f1 - f0) / binHz < 1.0)
            spans[(size_t) b] = { juce::jlimit (0, size / 2, (int) std::floor (centre)), juce::jlimit (0, size / 2, (int) std::floor (centre) + 1), (float) (centre - std::floor (centre)) };
        else
            spans[(size_t) b] = { juce::jlimit (0, size / 2, (int) std::ceil (f0 / binHz)), juce::jlimit (0, size / 2, juce::jmax ((int) std::ceil (f0 / binHz), (int) std::floor (f1 / binHz))), -1.0f };
    }

    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) size), work ((size_t) size * 2);
    for (int i = 0; i < size; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
    const float norm = 4.0f / (float) size;   // a sine of amplitude 1 then reads 1
    const int channels = data.getNumChannels();

    std::vector<juce::uint8> out (frames * (size_t) specBands, 0);
    for (size_t f = 0; f < frames; ++f)
    {
        const juce::int64 start = (juce::int64) f * hop - size / 2;   // the frame is centred on its time
        for (int i = 0; i < size; ++i)
        {
            const auto s = start + i;
            float v = 0.0f;
            if (s >= 0 && s < length)
            {
                for (int c = 0; c < channels; ++c)
                    v += data.getReadPointer (c)[s];
                v /= (float) channels;
            }
            work[(size_t) i] = v * window[(size_t) i];
        }
        std::fill (work.begin() + size, work.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (work.data());
        for (int b = 0; b < specBands; ++b)
        {
            auto& sp = spans[(size_t) b];
            float mag;
            if (sp.frac >= 0.0f)
                mag = work[(size_t) sp.lo] * (1.0f - sp.frac) + work[(size_t) sp.hi] * sp.frac;
            else
            {
                mag = 0.0f;
                for (int k = sp.lo; k <= sp.hi; ++k)
                    mag = juce::jmax (mag, work[(size_t) k]);
            }
            const float db = juce::Decibels::gainToDecibels (mag * norm, -100.0f);
            out[f * (size_t) specBands + (size_t) b] = (juce::uint8) juce::jlimit (0, 255, (int) std::lround ((db + 100.0f) * 2.55f));
        }
    }
    spec = std::move (out);
    specState = 2;
}
}
