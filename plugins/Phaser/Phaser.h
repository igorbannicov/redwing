#pragma once

#include "../Shared/Effect.h"

// Phaser: a chain of first-order all-pass filters whose frequency an LFO sweeps, mixed with the clean guitar (the notches
// where they cancel), Feedback around the chain for the resonance. The right channel's LFO runs a quarter turn behind.
class PhaserFx final : public Effect
{
public:
    enum { rate, depth, feedback, stages, mix, power };
    static constexpr int maxStages = 12;
    static constexpr int stageCounts[] { 4, 6, 8, 12 };

    PhaserFx()
    {
        params = { ParamDef::make ("rate", "Rate", 0.05f, 5.0f, 0.01f, 0.5f, "Hz", 0.5f),
                   ParamDef::make ("depth", "Depth", 0.0f, 100.0f, 1.0f, 70.0f, "%"),
                   ParamDef::make ("feedback", "Feedback", -90.0f, 90.0f, 1.0f, 50.0f, "%"),
                   ParamDef::choice ("stages", "Stages", { "4", "6", "8", "12" }, 2),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

protected:
    void prepareDsp() override
    {
        for (auto& c : chain)
            std::fill (std::begin (c.z), std::end (c.z), 0.0f);
        phase = 0.0;
        feedbackState[0] = feedbackState[1] = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        const auto count = stageCounts[cx::clamp (0, 3, cx::roundInt (v[stages]))];
        const auto sweep = 2.5f * v[depth] / 100.0f;   // octaves each way
        const auto fb = v[feedback] / 100.0f, m = 0.5f * v[mix] / 100.0f;
        const auto step = (double) v[rate] / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            const auto clean = x[i];
            float out[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto lfo = std::sin (cx::twoPi * (float) (phase + 0.25 * ch));
                const auto hz = cx::clamp (40.0f, (float) sampleRate * 0.45f, 700.0f * std::pow (2.0f, sweep * lfo));
                const auto t = std::tan (cx::pi * hz / (float) sampleRate);
                const auto a = (t - 1.0f) / (t + 1.0f);
                auto s = clean + fb * feedbackState[ch];
                for (int k = 0; k < count; ++k)
                {
                    const auto y = a * s + chain[ch].z[k];
                    chain[ch].z[k] = s - a * y;
                    s = y;
                }
                feedbackState[ch] = s;
                out[ch] = clean + (s - clean) * m;
            }
            phase += step;
            if (phase >= 1.0)
                phase -= 1.0;
            x[i] = out[0];
            right[i] = out[1];
        }
    }

private:
    struct Chain { float z[maxStages] {}; };
    Chain chain[2];
    float feedbackState[2] {};
    double phase = 0.0;
};
