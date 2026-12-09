#pragma once
// Four-band compressor on Linkwitz-Riley (24 dB/oct) crossovers. The lower bands pass through all-pass copies of the
// upper crossovers, so with every band untouched the sum is flat in level and phase-consistent.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

namespace mst
{
struct BandParams
{
    float thresholdDb = -18.f, ratio = 1.5f, attackMs = 20.f, releaseMs = 200.f, gainDb = 0.f;
    bool bypass = false;
};

class Multiband
{
public:
    static constexpr int bands = 4;

    void prepare(double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
        for (auto* f : { &xo1, &xo2, &xo3, &ap2for1, &ap3for1, &ap3for2 })
            f->prepare(spec);
        xo1.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        xo2.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        xo3.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        for (auto* f : { &ap2for1, &ap3for1, &ap3for2 })
            f->setType(juce::dsp::LinkwitzRileyFilterType::allpass);
        lastF = { 0.f, 0.f, 0.f };
        reset();
    }

    void reset()
    {
        for (auto* f : { &xo1, &xo2, &xo3, &ap2for1, &ap3for1, &ap3for2 })
            f->reset();
        grState.fill(0.f);
        detEnv.fill(0.f);
        makeupSm.fill(0.f);
    }

    void setCrossovers(float f1, float f2, float f3)
    {
        const float nyq = (float) fs * 0.45f;
        f1 = std::clamp(f1, 20.f, nyq);
        f2 = std::clamp(std::max(f2, f1 * 1.25f), 20.f, nyq);
        f3 = std::clamp(std::max(f3, f2 * 1.25f), 20.f, nyq);
        if (f1 != lastF[0]) xo1.setCutoffFrequency(f1);
        if (f2 != lastF[1]) { xo2.setCutoffFrequency(f2); ap2for1.setCutoffFrequency(f2); }
        if (f3 != lastF[2]) { xo3.setCutoffFrequency(f3); ap3for1.setCutoffFrequency(f3); ap3for2.setCutoffFrequency(f3); }
        lastF = { f1, f2, f3 };
    }

    void process(float* l, float* r, int n, const std::array<BandParams, bands>& bp, const std::array<bool, bands>& solo)
    {
        const bool anySolo = solo[0] || solo[1] || solo[2] || solo[3];

        std::array<float, bands> att {}, rel {}, thr {}, slope {}, gTarget {};
        for (int b = 0; b < bands; ++b)
        {
            att[(size_t) b] = std::exp(-1.f / (bp[(size_t) b].attackMs * 0.001f * (float) fs));
            rel[(size_t) b] = std::exp(-1.f / (bp[(size_t) b].releaseMs * 0.001f * (float) fs));
            thr[(size_t) b] = bp[(size_t) b].thresholdDb;
            slope[(size_t) b] = bp[(size_t) b].bypass ? 0.f : 1.f / std::max(bp[(size_t) b].ratio, 1.f) - 1.f;
            gTarget[(size_t) b] = bp[(size_t) b].gainDb;
        }

        const float detRelease = std::exp(-1.f / (0.010f * (float) fs));
        std::array<float, bands> maxGr {};
        constexpr float knee = 6.f;

        for (int i = 0; i < n; ++i)
        {
            std::array<float, bands> bl {}, br {};
            split(0, l[i], bl);
            split(1, r[i], br);

            float outL = 0.f, outR = 0.f;
            for (int b = 0; b < bands; ++b)
            {
                const auto ub = (size_t) b;
                // peak envelope: instant attack, 10 ms release, so a sine reads as its amplitude, not as |x|
                detEnv[ub] = std::max(std::max(std::abs(bl[ub]), std::abs(br[ub])), detEnv[ub] * detRelease);
                const float peak = detEnv[ub];
                const float lvl = 20.f * std::log10(std::max(peak, 1e-6f));
                const float over = lvl - thr[ub];
                float gr = 0.f;                                     // soft knee, always <= 0
                if (2.f * over > knee)
                    gr = slope[ub] * over;
                else if (2.f * over >= -knee)
                {
                    const float t = over + knee * 0.5f;
                    gr = slope[ub] * t * t / (2.f * knee);
                }
                const float coef = gr < grState[ub] ? att[ub] : rel[ub];
                grState[ub] = gr + coef * (grState[ub] - gr);
                makeupSm[ub] += (gTarget[ub] - makeupSm[ub]) * 0.002f;
                maxGr[ub] = std::min(maxGr[ub], grState[ub]);

                if (anySolo && !solo[ub])
                    continue;
                const float g = std::exp((grState[ub] + makeupSm[ub]) * 0.11512925f);
                outL += bl[ub] * g;
                outR += br[ub] * g;
            }
            l[i] = outL;
            r[i] = outR;
        }

        for (int b = 0; b < bands; ++b)
        {
            const auto ub = (size_t) b;
            auto cur = grMeter[ub].load();
            const float v = -maxGr[ub];
            while (v > cur && !grMeter[ub].compare_exchange_weak(cur, v)) {}
        }
    }

    // largest gain reduction (positive dB) of a band since the last call; for the UI
    float takeReduction(int band) { return grMeter[(size_t) band].exchange(0.f); }

private:
    void split(int ch, float x, std::array<float, bands>& out)
    {
        float b1, h1, b2, h2, b3, b4;
        xo1.processSample(ch, x, b1, h1);
        xo2.processSample(ch, h1, b2, h2);
        xo3.processSample(ch, h2, b3, b4);
        out[0] = ap3for1.processSample(ch, ap2for1.processSample(ch, b1));
        out[1] = ap3for2.processSample(ch, b2);
        out[2] = b3;
        out[3] = b4;
    }

    double fs = 48000;
    juce::dsp::LinkwitzRileyFilter<float> xo1, xo2, xo3, ap2for1, ap3for1, ap3for2;
    std::array<float, 3> lastF {};
    std::array<float, bands> grState {}, makeupSm {}, detEnv {};
    std::array<std::atomic<float>, bands> grMeter {};
};
}
