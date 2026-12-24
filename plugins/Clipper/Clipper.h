#pragma once

#include "../Shared/Effect.h"
#include <atomic>

// Clipper: cuts the peaks off at a ceiling with no attack or release, so a drum bus gets louder without pumping. Softness
// bends the curve in below the ceiling; under the bend the sound is untouched. The curve runs at four times the sample rate.
// The filter on the way down rings over the ceiling, and clipping that again would bring the aliasing back: a short dip in
// the gain, smooth and ready before the peak comes, takes it down instead. The same dip for both channels.
class ClipperFx final : public Effect
{
public:
    enum { drive, ceiling, softness, output, matchLevel, power };

    ClipperFx()
    {
        params = { ParamDef::make ("drive", "Drive", 0.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("ceiling", "Ceiling", -24.0f, 0.0f, 0.1f, -1.0f, "dB"),
                   ParamDef::make ("softness", "Softness", 0.0f, 100.0f, 1.0f, 25.0f, "%"),
                   ParamDef::make ("output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("matchLevel", "Match Level", false),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return (int) std::round (channels[0].oversampling.latency()) + lookahead(); }

    bool supportsStereo() const override { return true; }

    float cut() const { return shown.load(); }   // dB off the highest peaks lately (0 or below), for the plugin's window

protected:
    void prepareDsp() override
    {
        for (auto& c : channels)
        {
            c.oversampling.prepare (blockSize);
            c.wait.prepare (lookahead());
            c.wait.setLength (lookahead());
            c.driveGain.prepare (sampleRate, 0.02);
            c.outputGain.prepare (sampleRate, 0.02);
        }
        deepest.prepare (lookahead() + 1);
        deepest.setWindow (lookahead() + 1);
        for (auto& a : averages)
            a.prepare (lookahead() / 2 + 1);
        shown = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        const auto top = cx::dbToGain (v[ceiling]);
        const auto bend = top * (1.0f - 0.01f * v[softness]), room = top - bend;   // straight up to `bend`, then rounded into the ceiling
        float* data[] { x, right };
        const auto count = stereo() ? 2 : 1;

        float kept = 1.0f;   // of the highest peak in this block
        for (int c = 0; c < count; ++c)
        {
            auto& ch = channels[c];
            ch.driveGain.setDecibels (v[drive]);
            ch.driveGain.process (data[c], n);
            auto* up = ch.oversampling.up (data[c], n);
            for (int i = 0; i < 4 * n; ++i)
            {
                const auto size = std::abs (up[i]);
                if (size > bend)
                {
                    const auto clipped = room > 0.0f ? bend + room * std::tanh ((size - bend) / room) : top;
                    kept = std::min (kept, clipped / size);
                    up[i] = std::copysign (clipped, up[i]);
                }
            }
            ch.oversampling.down (data[c], n);
        }

        for (int i = 0; i < n; ++i)
        {
            const auto peak = count == 2 ? std::max (std::abs (x[i]), std::abs (right[i])) : std::abs (x[i]);
            const auto dip = averages[1].process (averages[0].process (deepest.process (peak > top ? 1.0f - top / peak : 0.0f)));
            for (int c = 0; c < count; ++c)
                data[c][i] = channels[c].wait.process (data[c][i]) * (1.0f - dip);
        }

        for (int c = 0; c < count; ++c)
        {
            channels[c].outputGain.setDecibels (v[output] - (v[matchLevel] >= 0.5f ? v[drive] : 0.0f));
            channels[c].outputGain.process (data[c], n);
        }
        if (count == 1)
            std::copy (x, x + n, right);
        shown = std::min (cx::gainToDb (kept, -60.0f), std::min (0.0f, shown + 20.0f * (float) (n / sampleRate)));   // falls back 20 dB a second
    }

private:
    struct Average
    {
        void prepare (int length) { past.assign ((size_t) length, 0.0f); sum = 0.0; at = 0; }
        float process (float x)
        {
            sum += (double) x - past[at];
            past[at] = x;
            at = at + 1 < past.size() ? at + 1 : 0;
            return std::max (0.0f, (float) (sum / (double) past.size()));
        }

        std::vector<float> past;
        double sum = 0.0;
        size_t at = 0;
    };

    struct Channel
    {
        dsp::Oversampler4x oversampling;
        dsp::DelayLine wait;
        dsp::Gain driveGain, outputGain;
    };

    int lookahead() const { return 2 * (int) std::round (sampleRate / 3200.0); }   // 0.6 ms: what the two averages take together

    Channel channels[2];
    dsp::SlidingMax deepest;
    Average averages[2];
    std::atomic<float> shown { 0.0f };
};
