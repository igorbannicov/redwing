#pragma once

#include "../Shared/Effect.h"

// Guitar compressor in the spirit of the Dyna Comp: SUSTAIN lowers the threshold and raises the ratio with one knob
// (the level is brought back up automatically), ATTACK — how fast it grabs the pick, LEVEL — output volume,
// BLEND — how much of the compressed signal is mixed with the dry one (parallel compression).
class CompressorFx final : public Effect
{
public:
    enum { sustain, attack, level, blend, power };
    std::atomic<float> reduction { 0.0f };   // the largest gain reduction (dB) since the editor last looked

    CompressorFx()
    {
        // Off until switched on: in a ready chain the compressor shouldn't change the sound at once
        params = { ParamDef::make ("sustain", "Sustain", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("attack", "Attack", 1.0f, 50.0f, 0.1f, 1.0f, "ms", 8.0f),
                   ParamDef::make ("level", "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("blend", "Blend", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::toggle ("power", "Power", false) };
    }

    float takeReduction() { return reduction.exchange (0.0f); }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        envelope = 0.0f;
        blendSmooth.reset (sampleRate, 0.05);
        blendSmooth.setCurrentAndTarget (params[blend].def / 100.0f);
        levelSmooth.reset (sampleRate, 0.05);
        levelSmooth.setCurrentAndTarget (params[level].def);
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)   // start from the knobs' values, not the defaults
        {
            blendSmooth.setCurrentAndTarget (v[blend] / 100.0f);
            levelSmooth.setCurrentAndTarget (v[level]);
            first = false;
        }

        if (v[power] >= 0.5f)
        {
            const auto sr = (float) sampleRate;

            // SUSTAIN 0-10: threshold from -20 to -50 dBFS, ratio from 2:1 to 10:1, 6 dB soft knee.
            // The automatic makeup gives back three quarters of the reduction of a -12 dBFS signal.
            const auto s = v[sustain] / 10.0f;
            const auto threshold = -20.0f - 30.0f * s;
            const auto slope = 1.0f - 1.0f / (2.0f + 8.0f * s);
            constexpr float knee = 6.0f;
            const auto makeup = 0.75f * std::max (0.0f, -12.0f - threshold) * slope;

            const auto att = std::exp (-1000.0f / (v[attack] * sr));
            const auto rel = std::exp (-1000.0f / (200.0f * sr));
            blendSmooth.setTarget (v[blend] / 100.0f);
            levelSmooth.setTarget (v[level]);

            float maxReduction = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                // Envelope of the amplitude (not in dB): from silence to a pick attack it gets there in ATTACK
                const auto magnitude = std::abs (x[i]);
                const auto coef = magnitude > envelope ? att : rel;
                envelope = magnitude + coef * (envelope - magnitude);

                const auto over = cx::gainToDb (envelope, -100.0f) - threshold;
                const auto reductionDb = over <= -knee / 2.0f ? 0.0f
                                       : over >= knee / 2.0f  ? over * slope
                                                              : slope * (over + knee / 2.0f) * (over + knee / 2.0f) / (2.0f * knee);
                maxReduction = std::max (maxReduction, reductionDb);

                const auto compressed = x[i] * cx::dbToGain (makeup - reductionDb);
                const auto b = blendSmooth.getNext();
                x[i] = cx::dbToGain (levelSmooth.getNext()) * (b * compressed + (1.0f - b) * x[i]);
            }

            if (maxReduction > reduction.load())
                reduction.store (maxReduction);
        }
        std::copy (x, x + n, right);
    }

private:
    float envelope = 0.0f;
    dsp::Smoothed blendSmooth, levelSmooth;
    bool first = true;
};
