#pragma once

#include "../Shared/Effect.h"

// Bit crusher: Drive into a sample-and-hold at Rate (no anti-alias filter, the aliasing is the sound) and a quantiser
// of Bits, blended with the clean guitar
class BitCrusherFx final : public Effect
{
public:
    enum { drive, bits, rate, mix, level, power };

    BitCrusherFx()
    {
        params = { ParamDef::make ("drive", "Drive", 0.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("bits", "Bits", 1.0f, 16.0f, 0.1f, 8.0f),
                   ParamDef::make ("rate", "Rate", 1000.0f, 48000.0f, 1.0f, 12000.0f, "Hz", 8000.0f),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("level", "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        for (auto* s : { &driveGain, &mixSmooth, &levelGain })
            s->reset (sampleRate, 0.05);
        phase = 1.0f;
        held = 0.0f;
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)
        {
            driveGain.setCurrentAndTarget (cx::dbToGain (v[drive]));
            mixSmooth.setCurrentAndTarget (v[mix] / 100.0f);
            levelGain.setCurrentAndTarget (cx::dbToGain (v[level]));
            first = false;
        }
        if (v[power] >= 0.5f)
        {
            driveGain.setTarget (cx::dbToGain (v[drive]));
            mixSmooth.setTarget (v[mix] / 100.0f);
            levelGain.setTarget (cx::dbToGain (v[level]));
            const auto step = std::min (1.0f, v[rate] / (float) sampleRate);
            const auto steps = std::pow (2.0f, v[bits] - 1.0f);   // levels on each side of zero
            for (int i = 0; i < n; ++i)
            {
                const auto clean = x[i];
                const auto d = driveGain.getNext();
                phase += step;
                if (phase >= 1.0f)
                {
                    phase -= 1.0f;
                    held = std::round (cx::clamp (-1.0f, 1.0f, clean * d) * steps) / steps;
                }
                const auto m = mixSmooth.getNext();
                x[i] = (clean + (held - clean) * m) * levelGain.getNext();
            }
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Smoothed driveGain, mixSmooth, levelGain;
    float phase = 1.0f, held = 0.0f;
    bool first = true;
};
