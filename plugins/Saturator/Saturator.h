#pragma once

#include "../Shared/Effect.h"

// Saturator: a soft clipper with a little asymmetry (even harmonics), mixed in parallel. Mono in -> both outputs.
class SaturatorFx final : public Effect
{
public:
    enum { drive, mix, power };

    SaturatorFx()
    {
        params = { ParamDef::make ("drive", "Drive", 0.0f, 100.0f, 1.0f, 25.0f, "%"),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        dcBlock.highPass = true;
        dcBlock.prepare (sampleRate);
        dcBlock.setCutoff (20.0f);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[drive] > 0.0f && v[mix] > 0.0f)
        {
            const auto d = v[drive] * 0.01f, g = 1.0f + 9.0f * d, bias = 0.15f * d, wet = v[mix] * 0.01f;
            const auto offset = std::tanh (g * bias);
            for (int i = 0; i < n; ++i)
            {
                const auto y = dcBlock.process ((std::tanh (g * (x[i] + bias)) - offset) / g);
                x[i] += (y - x[i]) * wet;
            }
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::OnePole dcBlock;
};
