#pragma once

#include "../Shared/Effect.h"

// Ring modulator: the guitar multiplied by a carrier (sine, square or saw), blended with the clean guitar. The sum and
// difference tones make the metallic, inharmonic clang.
class RingModFx final : public Effect
{
public:
    enum { freq, wave, mix, level, power };

    RingModFx()
    {
        params = { ParamDef::make ("freq", "Freq", 20.0f, 5000.0f, 1.0f, 300.0f, "Hz", 300.0f),
                   ParamDef::choice ("wave", "Wave", { "Sine", "Square", "Saw" }, 0),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("level", "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        phase = 0.0;
        mixSmooth.reset (sampleRate, 0.05);
        levelGain.reset (sampleRate, 0.05);
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)
        {
            mixSmooth.setCurrentAndTarget (v[mix] / 100.0f);
            levelGain.setCurrentAndTarget (cx::dbToGain (v[level]));
            first = false;
        }
        if (v[power] >= 0.5f)
        {
            mixSmooth.setTarget (v[mix] / 100.0f);
            levelGain.setTarget (cx::dbToGain (v[level]));
            const auto kind = cx::roundInt (v[wave]);
            const auto step = (double) v[freq] / sampleRate;
            for (int i = 0; i < n; ++i)
            {
                const auto p = (float) phase;
                const auto carrier = kind == 0 ? std::sin (cx::twoPi * p)
                                   : kind == 1 ? std::tanh (8.0f * std::sin (cx::twoPi * p))
                                               : 2.0f * p - 1.0f;
                phase += step;
                if (phase >= 1.0)
                    phase -= 1.0;
                const auto clean = x[i], m = mixSmooth.getNext();
                x[i] = (clean + (clean * carrier - clean) * m) * levelGain.getNext();
            }
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Smoothed mixSmooth, levelGain;
    double phase = 0.0;
    bool first = true;
};
