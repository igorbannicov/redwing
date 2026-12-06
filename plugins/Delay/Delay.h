#pragma once

#include "../Shared/Effect.h"

// Delay: Time, Feedback, Tone in the feedback loop like analog pedals, Mix, ping-pong; changing Time bends the pitch
// like tape (the time glides over 0.3 s)
class DelayFx final : public Effect
{
public:
    enum { time, feedback, tone, mix, pingpong, power, sync, division };   // new ones at the end: saved automation keeps its indexes
    static constexpr float maxTimeMs = 2000.0f;

    // Sync: the time is a note of the tempo (the host's); "." dotted, "T" triplet. In quarter notes:
    static constexpr std::pair<const char*, float> divisions[] { { "1/1", 4.0f }, { "1/2", 2.0f }, { "1/2.", 3.0f }, { "1/4", 1.0f },
        { "1/4.", 1.5f }, { "1/4T", 2.0f / 3.0f }, { "1/8", 0.5f }, { "1/8.", 0.75f }, { "1/8T", 1.0f / 3.0f }, { "1/16", 0.25f },
        { "1/16.", 0.375f }, { "1/16T", 1.0f / 6.0f } };

    DelayFx()
    {
        std::vector<std::string> names;
        for (auto& d : divisions)
            names.push_back (d.first);
        // TIME: 400 ms in the middle of the travel, so short delays are finer. Off until switched on.
        params = { ParamDef::make ("time", "Time", 20.0f, maxTimeMs, 1.0f, 400.0f, "ms", 400.0f),
                   ParamDef::make ("feedback", "Feedback", 0.0f, 95.0f, 1.0f, 35.0f, "%"),
                   ParamDef::make ("tone", "Tone", 0.0f, 10.0f, 0.1f, 6.0f),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 35.0f, "%"),
                   ParamDef::toggle ("pingpong", "Ping-Pong", false),
                   ParamDef::toggle ("power", "Power", false),
                   ParamDef::toggle ("sync", "Sync", false),
                   ParamDef::choice ("division", "Note", std::move (names), 4) };   // 1/4. by default
    }

    // The delay in ms the knobs ask for: Time, or with Sync the note at the tempo (not longer than the line)
    float timeMs (const float* v) const
    {
        if (v[sync] < 0.5f)
            return v[time];
        const auto beats = divisions[(size_t) cx::clamp (0, (int) std::size (divisions) - 1, cx::roundInt (v[division]))].second;
        return cx::clamp (20.0f, maxTimeMs, (float) (beats * 60000.0 / std::max (20.0, tempo)));
    }

    bool trails() const override { return true; }

protected:
    void prepareDsp() override
    {
        const auto size = (size_t) (sampleRate * maxTimeMs / 1000.0) + 4;
        left.assign (size, 0.0f);
        right.assign (size, 0.0f);
        writePos = 0;
        toneLeft = toneRight = 0.0f;
        timeSmooth.reset (sampleRate, 0.3);
        first = true;
    }

    void processDsp (float* outLeft, float* outRight, int n, const float* v) override
    {
        std::copy (outLeft, outLeft + n, outRight);
        if (first)
        {
            timeSmooth.setCurrentAndTarget (timeMs (v));
            first = false;
        }

        // Off: bypass; switched on, old repeats don't come back
        const auto on = v[power] >= 0.5f;
        if (on && ! wasOn)
        {
            std::fill (left.begin(), left.end(), 0.0f);
            std::fill (right.begin(), right.end(), 0.0f);
            toneLeft = toneRight = 0.0f;
        }
        wasOn = on;
        if (! on)
            return;

        const auto sr = (float) sampleRate;
        timeSmooth.setTarget (timeMs (v));
        const auto fb = v[feedback] / 100.0f;
        const auto wet = v[mix] / 100.0f;
        const auto pingPong = v[pingpong] >= 0.5f;
        // TONE 0-10: the filter's cutoff from 1 to 12 kHz
        const auto cutoff = 1000.0f * std::pow (12.0f, v[tone] / 10.0f);
        const auto toneCoef = 1.0f - std::exp (-cx::twoPi * cutoff / sr);

        const auto size = (int) left.size();
        for (int i = 0; i < n; ++i)
        {
            const auto x = outLeft[i];
            const auto delay = cx::clamp (1.0f, (float) size - 2.0f, timeSmooth.getNext() * sr / 1000.0f);
            toneLeft += toneCoef * (read (left, delay) - toneLeft);
            toneRight += toneCoef * (read (right, delay) - toneRight);

            if (pingPong)
            {
                // The guitar goes into the left line, the repeats bounce left to right and back
                left[(size_t) writePos] = x + fb * toneRight;
                right[(size_t) writePos] = fb * toneLeft;
                outLeft[i] = x + wet * toneLeft;
                outRight[i] = x + wet * toneRight;
            }
            else
            {
                left[(size_t) writePos] = x + fb * toneLeft;
                outLeft[i] = outRight[i] = x + wet * toneLeft;
            }
            if (++writePos >= size)
                writePos = 0;
        }
    }

private:
    // The sample delaySamples before the write position, linearly interpolated
    float read (const std::vector<float>& line, float delaySamples) const
    {
        const auto size = (int) line.size();
        auto position = (float) writePos - delaySamples;
        if (position < 0.0f)
            position += (float) size;
        const auto i = (int) position;
        const auto frac = position - (float) i;
        return line[(size_t) i] + frac * (line[(size_t) ((i + 1) % size)] - line[(size_t) i]);
    }

    std::vector<float> left, right;
    int writePos = 0;
    float toneLeft = 0.0f, toneRight = 0.0f;
    bool wasOn = false, first = true;
    dsp::Smoothed timeSmooth;
};
