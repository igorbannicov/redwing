#pragma once

#include "../Shared/Effect.h"

// Overdrive in the spirit of the Ibanez TS808: guitar -> clipping in the feedback loop -> tone -> level
class OverdriveFx final : public Effect
{
public:
    enum { drive, tone, level, power };

    OverdriveFx()
    {
        params = { ParamDef::make ("drive", "Drive", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("tone", "Tone", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("level", "Level", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return (int) std::round (oversampling.latency()); }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    // Component values of the TS808 the gain and frequencies follow
    static constexpr float r51k = 51e3f, rDriveMax = 500e3f, r4k7 = 4.7e3f, c51p = 51e-12f;
    static constexpr float diodeVoltage = 0.6f;   // silicon diodes in the feedback loop

    void prepareDsp() override
    {
        // The clipping runs 4x oversampled, so it doesn't alias
        oversampling.prepare (blockSize);
        oversampledRate = sampleRate * 4.0;

        clipHighPass.highPass = true;
        clipHighPass.prepare (oversampledRate);
        clipHighPass.setCutoff (1.0f / (cx::twoPi * r4k7 * 47e-9f));   // ~720 Hz
        clipLowPass.prepare (oversampledRate);
        toneLowPass.prepare (sampleRate);
        toneLowPass.setCutoff (723.0f);
        levelGain.reset (sampleRate, 0.05);
        levelGain.setCurrentAndTarget (0.0f);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        // Drive: a 500k pot with a log taper
        const auto d = v[drive] / 10.0f;
        const auto rDrive = rDriveMax * d * d;
        const auto clipGain = (r51k + rDrive) / r4k7;
        const auto lowPassHz = 1.0f / (cx::twoPi * (r51k + rDrive) * c51p);
        clipLowPass.setCutoff (std::min (lowPassHz, (float) oversampledRate * 0.45f));

        // Clipping stage: the clean signal plus the diode-limited, boosted mids
        auto* up = oversampling.up (x, n);
        for (int i = 0; i < 4 * n; ++i)
        {
            const auto in = up[i];
            const auto boosted = clipGain * clipHighPass.process (in);
            const auto clipped = diodeVoltage * std::tanh (boosted / diodeVoltage);
            up[i] = clipLowPass.process (in + clipped);
        }
        oversampling.down (x, n);

        // Tone: the dark low-pass mixed with the highs; mid travel ~ flat, to the right brighter
        const auto t = v[tone] / 10.0f;
        levelGain.setTarget (std::pow (v[level] / 10.0f, 2.0f) * 2.0f);
        for (int i = 0; i < n; ++i)
        {
            const auto low = toneLowPass.process (x[i]);
            x[i] = (low + t * 1.5f * (x[i] - low)) * levelGain.getNext();
        }
        std::copy (x, x + n, right);
    }

private:
    dsp::Oversampler4x oversampling;
    double oversampledRate = 0.0;
    dsp::OnePole clipHighPass, clipLowPass, toneLowPass;
    dsp::Smoothed levelGain;
};
