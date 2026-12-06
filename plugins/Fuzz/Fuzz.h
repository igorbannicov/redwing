#pragma once

#include "../Shared/Effect.h"

// Fuzz in the spirit of the Big Muff: two clipping stages in a row (the first one biased, so the clipping is asymmetric),
// 4x oversampled, then a Tone that blends a dark low-pass with a bright high-pass (the mids scooped in the middle)
class FuzzFx final : public Effect
{
public:
    enum { fuzz, tone, level, bias, power };

    FuzzFx()
    {
        params = { ParamDef::make ("fuzz", "Fuzz", 0.0f, 10.0f, 0.1f, 7.0f),
                   ParamDef::make ("tone", "Tone", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("level", "Level", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("bias", "Bias", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return (int) std::round (oversampling.latency()); }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        oversampling.prepare (blockSize);
        inputLow.prepare (sampleRate * 4.0);
        inputLow.setCutoff (7000.0f);
        dcBlock.highPass = true;
        dcBlock.prepare (sampleRate);
        dcBlock.setCutoff (25.0f);
        toneLow.prepare (sampleRate);
        toneLow.setCutoff (450.0f);
        toneHigh.highPass = true;
        toneHigh.prepare (sampleRate);
        toneHigh.setCutoff (1600.0f);
        levelSmooth.reset (sampleRate, 0.05);
        levelSmooth.setCurrentAndTarget (0.0f);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        const auto f = v[fuzz] / 10.0f;
        const auto gain1 = 1.0f + 80.0f * f * f, gain2 = 6.0f;
        const auto offset = (v[bias] - 5.0f) / 5.0f * 0.5f;
        const auto centre = std::tanh (offset);
        auto* up = oversampling.up (x, n);
        for (int i = 0; i < 4 * n; ++i)
        {
            const auto in = inputLow.process (up[i]);
            const auto first = std::tanh (gain1 * in + offset) - centre;
            up[i] = std::tanh (gain2 * first) * 0.5f;
        }
        oversampling.down (x, n);

        const auto t = v[tone] / 10.0f;
        levelSmooth.setTarget (std::pow (v[level] / 10.0f, 2.0f) * 2.0f);
        for (int i = 0; i < n; ++i)
        {
            const auto s = dcBlock.process (x[i]);
            x[i] = ((1.0f - t) * toneLow.process (s) + t * toneHigh.process (s)) * 1.6f * levelSmooth.getNext();
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Oversampler4x oversampling;
    dsp::OnePole inputLow, dcBlock, toneLow, toneHigh;
    dsp::Smoothed levelSmooth;
};
