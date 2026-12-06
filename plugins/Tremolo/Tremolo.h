#pragma once

#include "../Shared/Effect.h"

// Tremolo: an LFO (sine, triangle or a soft square for stutter and gating) swaying the volume
class TremoloFx final : public Effect
{
public:
    enum { rate, depth, shape, power };

    TremoloFx()
    {
        params = { ParamDef::make ("rate", "Rate", 0.5f, 30.0f, 0.01f, 5.0f, "Hz", 5.0f),
                   ParamDef::make ("depth", "Depth", 0.0f, 100.0f, 1.0f, 60.0f, "%"),
                   ParamDef::choice ("shape", "Shape", { "Sine", "Triangle", "Square" }, 0),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override { phase = 0.0; }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] >= 0.5f)
        {
            const auto d = v[depth] / 100.0f;
            const auto kind = cx::roundInt (v[shape]);
            const auto step = (double) v[rate] / sampleRate;
            for (int i = 0; i < n; ++i)
            {
                const auto p = (float) phase;
                const auto lfo = kind == 0 ? 0.5f + 0.5f * std::sin (cx::twoPi * p)               // 0..1
                               : kind == 1 ? 1.0f - std::abs (2.0f * p - 1.0f)
                                           : 0.5f + 0.5f * std::tanh (6.0f * std::sin (cx::twoPi * p));
                phase += step;
                if (phase >= 1.0)
                    phase -= 1.0;
                x[i] *= 1.0f - d * (1.0f - lfo);
            }
        }
        std::copy (x, x + n, right);
    }

private:
    double phase = 0.0;
};
