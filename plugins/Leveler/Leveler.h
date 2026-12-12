#pragma once

#include "../Shared/Effect.h"

// Leveler: a slow gain that pulls the loudness toward a target, standing still in the pauses. Mono in -> both outputs.
class LevelerFx final : public Effect
{
public:
    enum { amount, power };

    LevelerFx()
    {
        params = { ParamDef::make ("amount", "Amount", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        level.rms = true;
        level.prepare (sampleRate);
        level.setAttack (60.0f);
        level.setRelease (400.0f);
        gainDb = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        const auto sr = (float) sampleRate;
        const auto reach = v[amount] * 0.12f;   // up to +-12 dB
        const auto down = std::exp (-1.0f / (0.15f * sr)), up = std::exp (-1.0f / (0.6f * sr));
        for (int i = 0; i < n; ++i)
        {
            const auto db = cx::gainToDb (level.process (x[i]), -120.0f);
            if (db > -50.0f)
            {
                const auto target = cx::clamp (-reach, reach, (-20.0f - db) * 0.8f);
                const auto c = target < gainDb ? down : up;
                gainDb = target + c * (gainDb - target);
            }
            x[i] *= cx::dbToGain (gainDb);
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Ballistics level;
    float gainDb = 0.0f;
};
