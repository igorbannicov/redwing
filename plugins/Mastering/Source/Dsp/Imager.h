#pragma once
// Three-band stereo width. Each band's side signal is scaled (0 % = mono, 100 % = as is, 200 % = twice as wide); the mid
// is left alone. Linkwitz-Riley crossovers with an all-pass on the low band keep the sum flat at 100 % everywhere.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

namespace mst
{
class Imager
{
public:
    void prepare(double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
        for (auto* f : { &xo1, &xo2, &ap2 })
            f->prepare(spec);
        xo1.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        xo2.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        ap2.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
        lastF = { 0.f, 0.f };
        reset();
    }

    void reset()
    {
        for (auto* f : { &xo1, &xo2, &ap2 })
            f->reset();
        smoothed = { -1.f, -1.f, -1.f };
    }

    // widths in percent
    void process(float* l, float* r, int n, float f1, float f2, const std::array<float, 3>& widthPct)
    {
        const float nyq = (float) fs * 0.45f;
        f1 = std::clamp(f1, 20.f, nyq);
        f2 = std::clamp(std::max(f2, f1 * 1.25f), 20.f, nyq);
        if (std::abs(f1 - lastF[0]) > 1e-3f) xo1.setCutoffFrequency(f1);
        if (std::abs(f2 - lastF[1]) > 1e-3f) { xo2.setCutoffFrequency(f2); ap2.setCutoffFrequency(f2); }
        lastF = { f1, f2 };

        for (size_t b = 0; b < 3; ++b)
            if (smoothed[b] < 0.f) smoothed[b] = widthPct[b] * 0.01f;

        for (int i = 0; i < n; ++i)
        {
            for (size_t b = 0; b < 3; ++b)
                smoothed[b] += (widthPct[b] * 0.01f - smoothed[b]) * 0.002f;

            float bl[3], br[3];
            split(0, l[i], bl);
            split(1, r[i], br);
            float outL = 0.f, outR = 0.f;
            for (size_t b = 0; b < 3; ++b)
            {
                const float m = 0.5f * (bl[b] + br[b]), s = 0.5f * (bl[b] - br[b]) * smoothed[b];
                outL += m + s;
                outR += m - s;
            }
            l[i] = outL;
            r[i] = outR;
        }
    }

private:
    void split(int ch, float x, float* out)
    {
        float lo, hi, mid, top;
        xo1.processSample(ch, x, lo, hi);
        xo2.processSample(ch, hi, mid, top);
        out[0] = ap2.processSample(ch, lo);
        out[1] = mid;
        out[2] = top;
    }

    double fs = 48000;
    juce::dsp::LinkwitzRileyFilter<float> xo1, xo2, ap2;
    std::array<float, 2> lastF {};
    std::array<float, 3> smoothed {};
};
}
