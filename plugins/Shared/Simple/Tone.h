#pragma once

#include <juce_dsp/juce_dsp.h>

namespace db
{
// A little amp in front of the output: Drive (soft clipping for grit), Tone (lowpass) and Level
class Tone
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, 4096, 1 };
        for (int c = 0; c < 2; ++c)
            for (auto* f : { &toneLp[c], &dcBlock[c] })
            {
                f->prepare (spec);
                f->reset();
            }
        for (auto& f : dcBlock)
            f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 25.0f, 0.7f);
        level.reset (sampleRate, 0.02);
        lastTone = -1.0f;
    }

    // drive 0..1 (0 = clean), tone 0..1, levelDb
    void process (float* left, float* right, int n, float drive, float tone, float levelDb)
    {
        if (tone != lastTone)
        {
            lastTone = tone;
            const auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 800.0f * std::pow (10.0f, tone * 1.3f), 0.7f);
            for (auto& f : toneLp)
                f.coefficients = c;
        }
        level.setTargetValue (juce::Decibels::decibelsToGain (levelDb - 6.0f));   // 6 dB of headroom, as the samples are hot

        const bool on = drive > 0.001f;
        const float k = 1.0f + drive * drive * 20.0f;
        const float makeup = 0.5f / std::tanh (0.5f * k);
        float* ch[2] = { left, right };
        for (int i = 0; i < n; ++i)
        {
            const float g = level.getNextValue();
            for (int c = 0; c < 2; ++c)
            {
                float s = ch[c][i];
                if (on)
                    s = dcBlock[c].processSample (std::tanh (k * s) * makeup);
                ch[c][i] = softClip (toneLp[c].processSample (s) * g);
            }
        }
    }

private:
    // Safety for loud presets: untouched up to 0.8, then bends smoothly towards 1
    static float softClip (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.8f)
            return x;
        return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x);
    }

    using Filter = juce::dsp::IIR::Filter<float>;
    double sr = 44100.0;
    float lastTone = -1.0f;
    Filter toneLp[2], dcBlock[2];
    juce::SmoothedValue<float> level;
};
}
