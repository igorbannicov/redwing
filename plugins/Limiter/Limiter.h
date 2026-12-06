#pragma once

#include "../Shared/Effect.h"

// Brick-wall limiter: Input pushes the guitar into a ceiling it never crosses. 1 ms lookahead: the gain starts to come
// down before the peak (the lowest gain needed in the next millisecond, averaged over that millisecond, so it moves
// smoothly) and comes back with Release.
class LimiterFx final : public Effect
{
public:
    enum { input, ceiling, release, power };

    LimiterFx()
    {
        params = { ParamDef::make ("input", "Input", 0.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, "dB"),
                   ParamDef::make ("release", "Release", 10.0f, 1000.0f, 1.0f, 100.0f, "ms", 150.0f),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return look; }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        look = std::max (1, cx::roundInt (sampleRate * 0.001));
        audio.assign ((size_t) look, 0.0f);
        wanted.assign ((size_t) look + 1, 1.0f);
        lowest.assign ((size_t) look, 1.0f);
        audioPos = wantedPos = lowestPos = 0;
        lowestSum = (double) look;
        gain = 1.0f;
        inputGain.prepare (sampleRate, 0.05);
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)
        {
            inputGain.setDecibelsNow (v[input]);
            first = false;
        }
        if (v[power] < 0.5f)
        {
            // Not limiting, but the lookahead delay stays, so on and off line up
            for (int i = 0; i < n; ++i)
            {
                std::swap (x[i], audio[(size_t) audioPos]);
                audioPos = audioPos + 1 < look ? audioPos + 1 : 0;
            }
            std::copy (x, x + n, right);
            return;
        }

        inputGain.setDecibels (v[input]);
        inputGain.process (x, n);
        const auto ceilingGain = cx::dbToGain (v[ceiling]);
        const auto releaseCoef = 1.0f - std::exp (-1.0f / (std::max (1.0f, v[release]) * 0.001f * (float) sampleRate));
        for (int i = 0; i < n; ++i)
        {
            const auto in = x[i];
            const auto magnitude = std::abs (in);

            // The gain this sample needs, the lowest of the last millisecond's, and the average of those lowest values
            wanted[(size_t) wantedPos] = magnitude > ceilingGain ? ceilingGain / magnitude : 1.0f;
            wantedPos = wantedPos + 1 < look + 1 ? wantedPos + 1 : 0;
            const auto low = *std::min_element (wanted.begin(), wanted.end());
            lowestSum += (double) low - (double) lowest[(size_t) lowestPos];
            lowest[(size_t) lowestPos] = low;
            lowestPos = lowestPos + 1 < look ? lowestPos + 1 : 0;
            const auto target = (float) (lowestSum / look);

            gain = std::min (target, gain + (1.0f - gain) * releaseCoef);

            // The guitar, one millisecond late, so the gain is ready when the peak arrives
            const auto delayed = audio[(size_t) audioPos];
            audio[(size_t) audioPos] = in;
            audioPos = audioPos + 1 < look ? audioPos + 1 : 0;
            x[i] = delayed * gain;
        }
        std::copy (x, x + n, right);
    }

private:
    int look = 48, audioPos = 0, wantedPos = 0, lowestPos = 0;
    std::vector<float> audio, wanted, lowest;
    double lowestSum = 0.0;
    float gain = 1.0f;
    dsp::Gain inputGain;
    bool first = true;
};
