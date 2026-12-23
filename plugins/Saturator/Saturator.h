#pragma once

#include "../Shared/Effect.h"

// Saturator: three clipping curves run 4x oversampled, level matched, with a tilt tone, mixed in parallel. Mono in -> both outputs.
class SaturatorFx final : public Effect
{
public:
    enum { drive, mix, power, type, tone, output };   // new ones after power: the first three keep their places
    enum { tube, tape, transistor };

    SaturatorFx()
    {
        params = { ParamDef::make ("drive", "Drive", 0.0f, 100.0f, 1.0f, 25.0f, "%"),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::toggle ("power", "Power", true),
                   ParamDef::choice ("type", "Type", { "Tube", "Tape", "Transistor" }, tube),
                   ParamDef::make ("tone", "Tone", -100.0f, 100.0f, 1.0f, 0.0f, "%"),
                   ParamDef::make ("output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, "dB") };
    }

    int latency() const override { return (int) std::round (oversampling.latency()); }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        oversampling.prepare (blockSize);
        const auto rate = sampleRate * 4.0;
        dcBlock.highPass = true;
        dcBlock.prepare (rate);
        dcBlock.setCutoff (20.0f);
        tapeLoss.prepare (rate);
        tilt.prepare (rate);
        tilt.setCutoff (800.0f);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        const auto kind = cx::clamp (0, 2, cx::roundInt (v[type]));
        const auto d = v[drive] * 0.01f, g = 1.0f + 9.0f * d, bias = 0.15f * d, wet = v[mix] * 0.01f;
        const auto offset = std::tanh (g * bias);
        auto shape = [&] (float s)
        {
            if (kind == tube)
                return (std::tanh (g * (s + bias)) - offset) / g;   // asymmetric: even harmonics
            const auto y = g * s;
            if (kind == tape)
                return y / std::sqrt (1.0f + y * y) / g;            // a wide soft knee
            return y / std::pow (1.0f + std::pow (y, 8.0f), 0.125f) / g;   // transistor: clean, then a hard knee
        };

        // Level match: a -12 dB sine comes out of the curve as loud as it went in, whatever the drive and type
        constexpr int points = 64;
        float sum = 0.0f, squares = 0.0f, reference = 0.0f;
        for (int i = 0; i < points; ++i)
        {
            const auto in = 0.25f * std::sin (cx::twoPi * (float) i / points);
            const auto out = shape (in);
            sum += out;
            squares += out * out;
            reference += in * in;
        }
        const auto match = std::sqrt (reference / std::max (1.0e-12f, squares - sum * sum / points));

        const auto t = v[tone] * 0.01f;
        const auto lows = std::pow (10.0f, -6.0f * t / 20.0f), highs = std::pow (10.0f, 6.0f * t / 20.0f);   // ±6 dB about 800 Hz
        const auto level = std::pow (10.0f, v[output] / 20.0f);
        tapeLoss.setCutoff (20000.0f - 12000.0f * d);   // tape dulls as it is driven

        auto* up = oversampling.up (x, n);
        for (int i = 0; i < 4 * n; ++i)
        {
            const auto in = up[i];
            auto y = dcBlock.process (match * shape (in));
            if (kind == tape)
                y = tapeLoss.process (y);
            const auto low = tilt.process (y);
            y = lows * low + highs * (y - low);
            up[i] = level * (in + (y - in) * wet);   // dry and wet mixed here, so they stay in time
        }
        oversampling.down (x, n);
        std::copy (x, x + n, right);
    }

private:
    dsp::Oversampler4x oversampling;
    dsp::OnePole dcBlock, tapeLoss, tilt;
};
