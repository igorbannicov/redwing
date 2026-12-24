#pragma once

#include "../Shared/Effect.h"
#include <atomic>

// Imager: the stereo width of the lows, mids and highs, each on its own. The sound is split into mid and side; the side goes
// through 24 dB/oct Linkwitz-Riley crossovers and every band of it is scaled. The mid takes the same path at full level, so
// the two stay in phase and at 100 % everywhere the response is flat. The mono sum is the same at any width.
class ImagerFx final : public Effect
{
public:
    enum { lowWidth, midWidth, highWidth, lowMid, midHigh, solo, power };
    static constexpr int bands = 3;

    ImagerFx()
    {
        params = { ParamDef::make ("lowWidth", "Low Width", 0.0f, 200.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("midWidth", "Mid Width", 0.0f, 200.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("highWidth", "High Width", 0.0f, 200.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("lowMid", "Low / Mid", 40.0f, 800.0f, 1.0f, 150.0f, "Hz", 150.0f),
                   ParamDef::make ("midHigh", "Mid / High", 1000.0f, 12000.0f, 1.0f, 4000.0f, "Hz", 4000.0f),
                   ParamDef::choice ("solo", "Solo", { "Off", "Low", "Mid", "High" }, 0),   // hear one band alone
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool supportsStereo() const override { return true; }

    float correlation() const { return shown.load(); }   // of the output: 1 the same in both channels, 0 unrelated, -1 opposite

protected:
    void prepareDsp() override
    {
        for (auto& path : paths)
            path = {};
        for (int b = 0; b < bands; ++b)
            for (auto* s : { &width[b], &audible[b] })
                s->reset (sampleRate, 0.05);
        fresh = true;
        both = lefts = rights = 0.0f;
        shown = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (! stereo())
            std::copy (x, x + n, right);   // no side: it goes through as it is, only the crossovers' phase is added
        for (auto& path : paths)
            path.tune (sampleRate, v[lowMid], v[midHigh]);
        for (int b = 0; b < bands; ++b)
        {
            width[b].setTarget (0.01f * v[lowWidth + b]);
            audible[b].setTarget (isAudible (b, v));
            if (fresh)   // no ramp from nothing at the start
            {
                width[b].setCurrentAndTarget (0.01f * v[lowWidth + b]);
                audible[b].setCurrentAndTarget (isAudible (b, v));
            }
        }
        fresh = false;

        const auto keep = std::exp (-1.0f / (0.3f * (float) sampleRate));
        for (int i = 0; i < n; ++i)
        {
            float mid[bands], side[bands];
            paths[0].split (0.5f * (x[i] + right[i]), mid);
            paths[1].split (0.5f * (x[i] - right[i]), side);
            float m = 0.0f, s = 0.0f;
            for (int b = 0; b < bands; ++b)
            {
                const auto gain = audible[b].getNext();
                m += gain * mid[b];
                s += gain * width[b].getNext() * side[b];
            }
            x[i] = m + s;
            right[i] = m - s;
            both = keep * both + (1.0f - keep) * x[i] * right[i];
            lefts = keep * lefts + (1.0f - keep) * x[i] * x[i];
            rights = keep * rights + (1.0f - keep) * right[i] * right[i];
        }
        const auto power2 = lefts * rights;
        shown = power2 > 1.0e-16f ? cx::clamp (-1.0f, 1.0f, both / std::sqrt (power2)) : 0.0f;
    }

private:
    static float isAudible (int band, const float* v)
    {
        const auto alone = cx::roundInt (v[solo]);
        return alone == 0 || alone == band + 1 ? 1.0f : 0.0f;
    }

    struct Path
    {
        dsp::Biquad low[2], rest[2], mid[2], high[2], lowPhase[2][2];   // a Linkwitz-Riley filter is two Butterworth ones in a row

        void tune (double sampleRate, float f1, float f2)
        {
            const auto top = (float) sampleRate * 0.45f;
            f1 = std::min (f1, top);
            f2 = std::min (f2, top);
            constexpr auto q = 0.70710678;
            dsp::Biquad lp1, hp1, lp2, hp2;
            lp1.makeLowPass (sampleRate, f1, q);
            hp1.makeHighPass (sampleRate, f1, q);
            lp2.makeLowPass (sampleRate, f2, q);
            hp2.makeHighPass (sampleRate, f2, q);
            for (int s = 0; s < 2; ++s)
            {
                low[s].copyCoefficients (lp1);
                rest[s].copyCoefficients (hp1);
                mid[s].copyCoefficients (lp2);
                high[s].copyCoefficients (hp2);
                lowPhase[0][s].copyCoefficients (lp2);
                lowPhase[1][s].copyCoefficients (hp2);
            }
        }

        void split (float x, float* out)
        {
            const auto twice = [] (dsp::Biquad* f, float y) { return f[1].process (f[0].process (y)); };
            const auto lows = twice (low, x), others = twice (rest, x);
            out[0] = twice (lowPhase[0], lows) + twice (lowPhase[1], lows);   // the second crossover's phase, for the lows too
            out[1] = twice (mid, others);
            out[2] = twice (high, others);
        }
    };

    Path paths[2];   // mid, side
    dsp::Smoothed width[bands], audible[bands];
    bool fresh = true;
    float both = 0.0f, lefts = 0.0f, rights = 0.0f;
    std::atomic<float> shown { 0.0f };
};
