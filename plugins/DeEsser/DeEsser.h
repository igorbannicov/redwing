#pragma once

#include "../Shared/Effect.h"

// De-esser: the band around the frequency is turned down when it gets louder than the threshold. Mono in -> both outputs.
class DeEsserFx final : public Effect
{
public:
    enum { freq, threshold, range, power };

    DeEsserFx()
    {
        params = { ParamDef::make ("freq", "Frequency", 3000.0f, 10000.0f, 10.0f, 6500.0f, "Hz", 6000.0f),
                   ParamDef::make ("threshold", "Threshold", -50.0f, 0.0f, 0.1f, -28.0f, "dB"),
                   ParamDef::make ("range", "Range", 0.0f, 20.0f, 0.1f, 6.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        band.type = dsp::Svf::bandpass;
        band.prepare (sampleRate);
        band.setResonance (1.0f);
        cutoff = -1.0f;
        env = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[range] > 0.0f)
        {
            const auto sr = (float) sampleRate;
            if (v[freq] != cutoff) { cutoff = v[freq]; band.setCutoff (cutoff); }
            const auto attack = std::exp (-1.0f / (0.0003f * sr)), release = std::exp (-1.0f / (0.03f * sr));
            for (int i = 0; i < n; ++i)
            {
                const auto b = band.process (x[i]);
                const auto mag = std::abs (b);
                env = mag > env ? mag + attack * (env - mag) : mag + release * (env - mag);
                const auto over = cx::gainToDb (env, -120.0f) - v[threshold];
                const auto reduction = cx::clamp (0.0f, v[range], over * 0.75f);
                x[i] -= b * (1.0f - cx::dbToGain (-reduction));
            }
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Svf band;
    float cutoff = -1.0f, env = 0.0f;
};
