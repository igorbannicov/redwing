#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

// Transient shaper without a threshold: both detectors are ratios of two envelopes, so the level of the signal does not matter
// (down to the floor of -60 dBFS). Stereo linked, zero latency.
namespace ares
{
struct Params
{
    float attackDb = 0.0f, sustainDb = 0.0f, outputDb = 0.0f, mix = 1.0f;
    int speed = 1;   // fast, normal, slow
    bool clip = false;
};

class Engine
{
public:
    static constexpr int historySize = 400;   // 4 s of 10 ms columns for the display
    std::atomic<float> peakHistory[historySize] {}, gainHistory[historySize] {};
    std::atomic<int> historyPos { 0 };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        holdSamples = (int) (0.012 * sr);   // longer than half a period at 50 Hz: a steady note gives a flat envelope
        columnSamples = (int) (0.01 * sr);
        reset();
    }

    void reset()
    {
        env = slowRise = slowFall = floorLevel;
        gainDb = 0.0f;
        hold = column = 0;
        columnPeak = columnGain = 0.0f;
    }

    void process (float* left, float* right, int n, const Params& p)
    {
        static constexpr float riseMs[] = { 10.0f, 25.0f, 60.0f }, fallMs[] = { 200.0f, 500.0f, 1200.0f };
        const int speed = std::clamp (p.speed, 0, 2);
        const float rise = 1.0f - coef (riseMs[speed]), fall = coef (fallMs[speed]), release = coef (20.0f), smooth = 1.0f - coef (0.5f);
        const float out = std::pow (10.0f, p.outputDb / 20.0f);

        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (left[i]), std::abs (right[i]));
            if (peak >= env * 0.99f) { env = std::max (env, peak); hold = holdSamples; }   // 1%: the sampled crests of a note differ a little
            else if (hold > 0)     --hold;
            else                   env *= release;
            env = std::max (env, floorLevel);

            slowRise = env < slowRise ? env : slowRise + rise * (env - slowRise);   // lags behind an onset
            slowFall = std::max (env, slowFall * fall);                             // lags behind a decay

            const float onset = std::min (1.0f, 20.0f * std::log10 (env / slowRise) / 12.0f);
            const float tail = std::min (1.0f, 20.0f * std::log10 (slowFall / env) / 12.0f) * (1.0f - onset);   // a new hit ends the old tail
            gainDb += smooth * (p.attackDb * onset + p.sustainDb * tail - gainDb);

            const float gain = std::pow (10.0f, gainDb / 20.0f);
            auto shape = [&] (float x)
            {
                float y = (x * (1.0f - p.mix) + x * gain * p.mix) * out;
                if (p.clip && std::abs (y) > knee)
                    y = std::copysign (knee + (1.0f - knee) * std::tanh ((std::abs (y) - knee) / (1.0f - knee)), y);
                return y;
            };
            left[i] = shape (left[i]);
            right[i] = shape (right[i]);

            columnPeak = std::max (columnPeak, peak);
            if (std::abs (gainDb) > std::abs (columnGain))
                columnGain = gainDb;
            if (++column >= columnSamples)
            {
                const int pos = historyPos.load();
                peakHistory[pos] = columnPeak;
                gainHistory[pos] = columnGain;
                historyPos = (pos + 1) % historySize;
                column = 0;
                columnPeak = columnGain = 0.0f;
            }
        }
    }

private:
    static constexpr float floorLevel = 0.001f, knee = 0.7f;
    float coef (float ms) const { return (float) std::exp (-1.0 / (0.001 * ms * sr)); }

    double sr = 48000.0;
    float env = floorLevel, slowRise = floorLevel, slowFall = floorLevel, gainDb = 0.0f, columnPeak = 0.0f, columnGain = 0.0f;
    int hold = 0, holdSamples = 576, column = 0, columnSamples = 480;
};
}
