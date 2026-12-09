#pragma once
// Soft saturation (tanh, normalised so full scale stays full scale), 4x oversampled with a linear-phase filter so the
// harmonics it makes do not fold back. The dry signal is delayed by the same amount, so the mix has no comb filtering
// and the plugin's latency does not change when the saturator is switched on or off.
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace mst
{
class Saturator
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        maxBlock = maxBlockSize;
        os = std::make_unique<juce::dsp::Oversampling<float>>(2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false);
        os->initProcessing((size_t) maxBlock);
        latencySamples = (int) std::lround(os->getLatencyInSamples());
        for (auto& d : dry) d.assign((size_t) latencySamples + (size_t) maxBlock, 0.f);
        driveSm.reset(sampleRate, 0.02);
        mixSm.reset(sampleRate, 0.02);
        reset();
    }

    int latency() const { return latencySamples; }

    void reset()
    {
        if (os) os->reset();
        for (auto& d : dry) std::fill(d.begin(), d.end(), 0.f);
        wasOn = false;
        driveSm.setCurrentAndTargetValue(1.f);
        mixSm.setCurrentAndTargetValue(0.f);
    }

    void process(float* l, float* r, int n, bool on, float driveDb, float mixPct)
    {
        for (int start = 0; start < n; start += maxBlock)
            chunk(l + start, r + start, std::min(maxBlock, n - start), on, driveDb, mixPct);
    }

    static float shape(float x, float g) { return std::tanh(g * x) / std::tanh(g); }

private:
    void chunk(float* l, float* r, int n, bool on, float driveDb, float mixPct)
    {
        float* ch[2] = { l, r };
        // dry path: a plain delay of `latencySamples`
        std::vector<float>* dryBuf = dry;
        std::vector<float> delayed[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& d = dryBuf[c];
            const size_t keep = (size_t) latencySamples;
            d.resize(keep + (size_t) n);
            std::copy(ch[c], ch[c] + n, d.begin() + (long) keep);
            delayed[c].assign(d.begin(), d.begin() + n);
            std::copy(d.begin() + n, d.begin() + n + (long) keep, d.begin());
        }

        if (on && !wasOn) os->reset();
        wasOn = on;
        if (on)
        {
            driveSm.setTargetValue(std::pow(10.f, driveDb / 20.f));
            mixSm.setTargetValue(mixPct * 0.01f);
            float* ptrs[2] = { l, r };
            juce::dsp::AudioBlock<float> block(ptrs, 2, (size_t) n);
            auto up = os->processSamplesUp(block);
            const size_t m = up.getNumSamples();
            // the drive and mix ramps run at the base rate; per oversampled sample they are looked up by position
            std::vector<float> g((size_t) n), mx((size_t) n);
            for (int i = 0; i < n; ++i) { g[(size_t) i] = driveSm.getNextValue(); mx[(size_t) i] = mixSm.getNextValue(); }
            const size_t factor = m / (size_t) n;
            for (int c = 0; c < 2; ++c)
            {
                auto* x = up.getChannelPointer((size_t) c);
                for (size_t i = 0; i < m; ++i)
                    x[i] = shape(x[i], g[i / factor]);
            }
            os->processSamplesDown(block);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    ch[c][i] = delayed[c][(size_t) i] + (ch[c][i] - delayed[c][(size_t) i]) * mx[(size_t) i];
        }
        else
        {
            driveSm.setCurrentAndTargetValue(std::pow(10.f, driveDb / 20.f));
            mixSm.setCurrentAndTargetValue(0.f);
            for (int c = 0; c < 2; ++c)
                std::copy(delayed[c].begin(), delayed[c].end(), ch[c]);
        }
    }

    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    std::vector<float> dry[2];
    juce::SmoothedValue<float> driveSm, mixSm;
    int maxBlock = 512, latencySamples = 0;
    bool wasOn = false;
};
}
