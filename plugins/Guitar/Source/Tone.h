#pragma once

#include <juce_dsp/juce_dsp.h>

namespace dg
{
// Small guitar amp in one knob: a drive stage (soft clipping with a little asymmetry), a tone lowpass and a cabinet made of a few filters.
class Tone
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, 4096, 1 };
        for (auto* f : { &preLp, &toneLp, &dcBlock, &cabHp, &cabLow, &cabMid, &cabLp1, &cabLp2 })
        {
            f->prepare (spec);
            f->reset();
        }
        preLp.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 6000.0f, 0.7f);
        dcBlock.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 25.0f, 0.7f);
        cabHp.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 90.0f, 0.7f);
        cabLow.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sr, 200.0f, 0.8f, juce::Decibels::decibelsToGain (2.5f));
        cabMid.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sr, 2800.0f, 1.0f, juce::Decibels::decibelsToGain (3.0f));
        cabLp1.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 5200.0f, 0.7f);
        cabLp2.coefficients = cabLp1.coefficients;
        level.reset (sampleRate, 0.02);
        lastTone = -1.0f;
    }

    // crunch 0..1 (0 = clean), tone 0..1, levelDb
    void process (float* x, int n, float crunch, float tone, bool cab, float levelDb)
    {
        if (tone != lastTone)
        {
            lastTone = tone;
            toneLp.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 2000.0f * std::pow (10.0f, tone * 0.9f), 0.7f);
        }
        level.setTargetValue (juce::Decibels::decibelsToGain (levelDb - 6.0f));   // 6 dB of headroom: the samples are hot and chords add up

        const bool drive = crunch > 0.001f;
        const float k = 1.0f + crunch * crunch * 30.0f;
        const float bias = 0.15f * crunch;
        const float makeup = 0.5f / std::tanh (0.5f * k);

        for (int i = 0; i < n; ++i)
        {
            float s = x[i];
            if (drive)
            {
                s = preLp.processSample (s);
                s = (std::tanh (k * s + bias) - std::tanh (bias)) * makeup;
                s = dcBlock.processSample (s);
                s = toneLp.processSample (s);
            }
            if (cab)
            {
                s = cabHp.processSample (s);
                s = cabLow.processSample (s);
                s = cabMid.processSample (s);
                s = cabLp1.processSample (s);
                s = cabLp2.processSample (s);
            }
            x[i] = s * level.getNextValue();
        }
    }

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    double sr = 44100.0;
    float lastTone = -1.0f;
    Filter preLp, toneLp, dcBlock, cabHp, cabLow, cabMid, cabLp1, cabLp2;
    juce::SmoothedValue<float> level;
};
}
