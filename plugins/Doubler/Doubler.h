#pragma once

#include "../Shared/Effect.h"

// A double of the take: two copies of the sound, one to each side, each a little late and its timing wandering
// the way a second performance would, kept under the original. Both copies are always late, so the effect has no latency.
class DoublerFx final : public Effect
{
public:
    enum { delay, variation, speed, width, mix, power };

    DoublerFx()
    {
        params = { ParamDef::make ("delay", "Delay", 10.0f, 60.0f, 0.1f, 25.0f, "ms"),
                   ParamDef::make ("variation", "Variation", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::make ("speed", "Speed", 0.1f, 3.0f, 0.01f, 0.6f, "Hz", 0.6f),
                   ParamDef::make ("width", "Width", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

protected:
    void prepareDsp() override
    {
        line.assign ((size_t) (sampleRate * 0.12) + 8, 0.0f);   // 60 ms * 1.2, plus the wandering
        writePos = 0;
        voices[0] = { 0x9e3779b9u, 0.0, 0.0f, 0.0f };
        voices[1] = { 0x85ebca6bu, 0.5, 0.0f, 0.0f };   // out of step with the first, so they never turn together
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        const auto size = (int) line.size();
        const auto base = v[delay] * (float) sampleRate / 1000.0f;
        const auto swing = 0.35f * v[variation] / 100.0f;   // up to a third of the delay, each way
        const auto step = (double) v[speed] / sampleRate;
        const auto spread = v[width] / 100.0f, m = v[mix] / 100.0f;
        const auto scale = m / (1.0f + (1.0f - spread));   // the copies sum to about one voice when they are in the middle
        for (int i = 0; i < n; ++i)
        {
            const auto clean = x[i];
            line[(size_t) writePos] = clean;
            const auto copyL = tap (size, base * (0.8f + swing * voices[0].next (step)));
            const auto copyR = tap (size, base * (1.2f + swing * voices[1].next (step)));
            writePos = writePos + 1 < size ? writePos + 1 : 0;

            x[i] = clean + scale * (copyL + (1.0f - spread) * copyR);
            right[i] = clean + scale * (copyR + (1.0f - spread) * copyL);
        }
    }

private:
    // A wandering value between -1 and 1: it glides from one random point to the next, a new one every 1 / speed seconds
    struct Wander
    {
        uint32_t state;
        double phase;
        float from, to;

        float next (double step)
        {
            phase += step;
            if (phase >= 1.0)
            {
                phase -= 1.0;
                from = to;
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                to = (float) (state >> 8) / 8388608.0f - 1.0f;
            }
            const auto t = (float) phase;
            return from + (to - from) * (0.5f - 0.5f * std::cos (cx::pi * t));
        }
    };

    // The line `delaySamples` back, between two samples
    float tap (int size, float delaySamples) const
    {
        const auto d = cx::clamp (1.0f, (float) size - 3.0f, delaySamples);
        const auto whole = (int) d;
        const auto frac = d - (float) whole;
        auto read = [&] (int back) { return line[(size_t) ((writePos - back + 2 * size) % size)]; };
        return read (whole) * (1.0f - frac) + read (whole + 1) * frac;
    }

    std::vector<float> line;
    int writePos = 0;
    Wander voices[2] {};
};
