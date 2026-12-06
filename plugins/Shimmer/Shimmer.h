#pragma once

#include "../Shared/Effect.h"

// Shimmer: a reverb whose tail is shifted up an octave and fed back in. DECAY, SHIMMER (how much comes back),
// TONE, MIX.
class ShimmerFx final : public Effect
{
public:
    enum { decay, shimmer, tone, mix, power };

    ShimmerFx()
    {
        // Off until switched on
        params = { ParamDef::make ("decay", "Decay", 0.0f, 10.0f, 0.1f, 6.0f),
                   ParamDef::make ("shimmer", "Shimmer", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("tone", "Tone", 0.0f, 10.0f, 0.1f, 6.0f),
                   ParamDef::make ("mix", "Mix", 0.0f, 10.0f, 0.1f, 4.0f),
                   ParamDef::toggle ("power", "Power", false) };
    }

    bool trails() const override { return true; }

protected:
    static constexpr int grain = 2048;   // the shifting window, ~43 ms at 48 kHz

    void prepareDsp() override
    {
        reverb.setSampleRate (sampleRate);
        reverb.reset();
        wetLeft.assign ((size_t) blockSize, 0.0f);
        wetRight.assign ((size_t) blockSize, 0.0f);

        // The shifted tail goes back into the reverb after 30 ms
        feedbackDelay = (int) (sampleRate * 0.03);
        feedback.assign ((size_t) feedbackDelay, 0.0f);
        feedbackPos = 0;
        grainLine.assign (2 * grain, 0.0f);
        grainPos = 0;
        grainPhase = 0.0f;
        highPass = lowPass = 0.0f;
    }

    void processDsp (float* outLeft, float* outRight, int n, const float* v) override
    {
        std::copy (outLeft, outLeft + n, outRight);

        // Off: bypass; switched on, the old tail doesn't come back
        const auto on = v[power] >= 0.5f;
        if (on && ! wasOn)
        {
            reverb.reset();
            std::fill (feedback.begin(), feedback.end(), 0.0f);
        }
        wasOn = on;
        if (! on)
            return;

        dsp::Reverb::Parameters p;
        p.roomSize = 0.5f + 0.48f * v[decay] / 10.0f;
        p.damping = 0.8f - 0.7f * v[tone] / 10.0f;
        p.wetLevel = 1.0f;
        p.dryLevel = 0.0f;
        p.width = 1.0f;
        reverb.setParameters (p);

        // In the loop: low cut at 300 Hz (or it booms), high cut by TONE from 2 to 12 kHz
        const auto sr = (float) sampleRate;
        const auto highPassCoef = 1.0f - std::exp (-cx::twoPi * 300.0f / sr);
        const auto lowPassCoef = 1.0f - std::exp (-cx::twoPi * 2000.0f * std::pow (6.0f, v[tone] / 10.0f) / sr);
        const auto amount = 0.3f * v[shimmer] / 10.0f;
        const auto wetMix = v[mix] / 10.0f;

        if ((int) wetLeft.size() < n)
        {
            wetLeft.resize ((size_t) n);
            wetRight.resize ((size_t) n);
        }

        // In pieces no longer than the loop delay: then whatever the reverb reads from the loop is already computed
        for (int start = 0; start < n;)
        {
            const auto len = std::min (n - start, feedbackDelay - feedbackPos);
            for (int i = 0; i < len; ++i)
                wetLeft[(size_t) i] = wetRight[(size_t) i] = outLeft[start + i] + feedback[(size_t) (feedbackPos + i)];

            reverb.processStereo (wetLeft.data(), wetRight.data(), len);

            for (int i = 0; i < len; ++i)
            {
                const auto m = 0.5f * (wetLeft[(size_t) i] + wetRight[(size_t) i]);
                highPass += highPassCoef * (m - highPass);
                lowPass += lowPassCoef * (shiftOctaveUp (m - highPass) - lowPass);
                feedback[(size_t) (feedbackPos + i)] = std::tanh (amount * lowPass);   // soft limit: the loop can't run away

                outLeft[start + i] += wetMix * wetLeft[(size_t) i];
                outRight[start + i] += wetMix * wetRight[(size_t) i];
            }

            start += len;
            feedbackPos += len;
            if (feedbackPos >= feedbackDelay)
                feedbackPos = 0;
        }
    }

private:
    // Octave up: the recording is read twice as fast, so the head's delay shrinks by a sample per sample, from grain
    // to 1. The second head is half a window behind; sin^2 and cos^2 weights sum to 1, so swapping heads doesn't click.
    float shiftOctaveUp (float x)
    {
        const auto size = (int) grainLine.size();
        grainLine[(size_t) grainPos] = x;

        auto head = [&] (float phase)
        {
            const auto delay = std::max (1, cx::roundInt ((1.0f - phase) * (float) grain));
            const auto index = (grainPos - delay + size) % size;
            const auto s = std::sin (cx::pi * phase);
            return grainLine[(size_t) index] * s * s;
        };
        const auto second = grainPhase + 0.5f;
        const auto y = head (grainPhase) + head (second >= 1.0f ? second - 1.0f : second);

        grainPhase += 1.0f / (float) grain;
        if (grainPhase >= 1.0f)
            grainPhase -= 1.0f;
        if (++grainPos >= size)
            grainPos = 0;
        return y;
    }

    dsp::Reverb reverb;
    std::vector<float> wetLeft, wetRight, feedback, grainLine;
    int feedbackPos = 0, feedbackDelay = 0, grainPos = 0;
    float grainPhase = 0.0f, highPass = 0.0f, lowPass = 0.0f;
    bool wasOn = false;
};
