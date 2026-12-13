#pragma once

#include "../Shared/Effect.h"

// Utility: phase invert, width and mono, gain and balance. Stereo in and out; a mono input feeds both sides.
class UtilityFx final : public Effect
{
public:
    enum { gain, width, balance, mono, invertL, invertR, power };

    UtilityFx()
    {
        params = { ParamDef::make ("gain", "Gain", -24.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("width", "Width", 0.0f, 200.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("balance", "Balance", -100.0f, 100.0f, 1.0f, 0.0f, "%"),
                   ParamDef::toggle ("mono", "Mono", false),
                   ParamDef::toggle ("invertL", "Invert Left", false),
                   ParamDef::toggle ("invertR", "Invert Right", false),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool supportsStereo() const override { return true; }

protected:
    void prepareDsp() override
    {
        for (auto* s : { &signL, &signR, &side, &gainL, &gainR })
            s->reset (sampleRate, 0.02);
        first = true;
    }

    void processDsp (float* left, float* right, int n, const float* v) override
    {
        if (! stereo())
            std::copy (left, left + n, right);
        const auto g = cx::dbToGain (v[gain]), bal = v[balance] * 0.01f;
        const float targets[] { v[invertL] >= 0.5f ? -1.0f : 1.0f, v[invertR] >= 0.5f ? -1.0f : 1.0f,
                                v[mono] >= 0.5f ? 0.0f : v[width] * 0.01f,
                                g * std::min (1.0f, 1.0f - bal), g * std::min (1.0f, 1.0f + bal) };
        dsp::Smoothed* smoothed[] { &signL, &signR, &side, &gainL, &gainR };
        for (int k = 0; k < 5; ++k)
            if (first) smoothed[k]->setCurrentAndTarget (targets[k]);
            else       smoothed[k]->setTarget (targets[k]);
        first = false;

        // Invert first, so that it can mend an out-of-phase side before the two are mixed
        for (int i = 0; i < n; ++i)
        {
            const auto l = left[i] * signL.getNext(), r = right[i] * signR.getNext();
            const auto m = 0.5f * (l + r), s = 0.5f * (l - r) * side.getNext();
            left[i] = (m + s) * gainL.getNext();
            right[i] = (m - s) * gainR.getNext();
        }
    }

private:
    dsp::Smoothed signL, signR, side, gainL, gainR;
    bool first = true;
};
