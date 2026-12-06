#pragma once

#include "../Shared/Effect.h"

// Chorus and flanger: the guitar mixed with a copy from a delay line whose time an LFO sways. The right channel's
// LFO runs a quarter turn behind the left, so the wet signal is wide. The flanger's short delay and feedback give
// the comb filter sweep; the chorus's longer delay gives the thickening.
class ModDelayFx final : public Effect
{
public:
    enum { rate, depth, delay, feedback, mix, power };

    // type 0: chorus, 1: flanger
    explicit ModDelayFx (int type)
    {
        const auto flange = type == 1;
        params = { ParamDef::make ("rate", "Rate", 0.05f, 10.0f, 0.01f, flange ? 0.25f : 0.8f, "Hz", 1.0f),
                   ParamDef::make ("depth", "Depth", 0.0f, 100.0f, 1.0f, flange ? 70.0f : 50.0f, "%"),
                   flange ? ParamDef::make ("delay", "Delay", 0.3f, 8.0f, 0.01f, 2.0f, "ms", 2.0f)
                          : ParamDef::make ("delay", "Delay", 5.0f, 30.0f, 0.1f, 12.0f, "ms"),
                   ParamDef::make ("feedback", "Feedback", -90.0f, 90.0f, 1.0f, flange ? 50.0f : 0.0f, "%"),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

protected:
    void prepareDsp() override
    {
        line.assign ((size_t) (sampleRate * 0.04) + 8, 0.0f);   // 30 ms at most, plus the swing
        writePos = 0;
        phase = 0.0;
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
        const auto swing = 0.9f * v[depth] / 100.0f;
        const auto fb = v[feedback] / 100.0f, m = v[mix] / 100.0f;
        const auto step = (double) v[rate] / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            const auto clean = x[i];
            const auto lfoLeft = std::sin (cx::twoPi * (float) phase);
            const auto lfoRight = std::sin (cx::twoPi * (float) (phase + 0.25));
            phase += step;
            if (phase >= 1.0)
                phase -= 1.0;

            const auto wetL = tap (size, base * (1.0f + swing * lfoLeft));
            const auto wetR = tap (size, base * (1.0f + swing * lfoRight));
            line[(size_t) writePos] = clean + fb * wetL;
            writePos = writePos + 1 < size ? writePos + 1 : 0;

            x[i] = clean + (wetL - clean) * m;
            right[i] = clean + (wetR - clean) * m;
        }
    }

private:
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
    double phase = 0.0;
};
