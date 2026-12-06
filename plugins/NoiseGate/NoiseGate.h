#pragma once

#include "../Shared/Effect.h"

// Noise gate: guitar -> gate -> both outputs
class NoiseGateFx final : public Effect
{
public:
    enum { threshold, attack, release, power };
    std::atomic<bool> gateOpen { false };   // for the lamp: the last block was above the threshold

    NoiseGateFx()
    {
        // Times on a log scale: the short values matter more and get more of the knob's travel
        params = { ParamDef::make ("threshold", "Threshold", -90.0f, 0.0f, 0.1f, -60.0f, "dB"),
                   ParamDef::make ("attack", "Attack", 0.1f, 50.0f, 0.1f, 1.0f, "ms", 5.0f),
                   ParamDef::make ("release", "Release", 5.0f, 1000.0f, 1.0f, 100.0f, "ms", 100.0f),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override { gate.prepare (sampleRate); }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)   // off: the guitar passes untouched
        {
            gateOpen = false;
            std::copy (x, x + n, right);
            return;
        }
        gate.set (v[threshold], 100.0f, v[attack], v[release]);   // ratio 100: practically closed below the threshold

        double sum = 0.0;
        for (int i = 0; i < n; ++i) sum += (double) x[i] * x[i];
        gateOpen = n > 0 && std::sqrt (sum / n) > cx::dbToGain (v[threshold]);

        for (int i = 0; i < n; ++i)
            x[i] = gate.process (x[i]);
        std::copy (x, x + n, right);
    }

private:
    dsp::NoiseGate gate;
};
