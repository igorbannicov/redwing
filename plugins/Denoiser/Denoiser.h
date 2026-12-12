#pragma once

#include "../Shared/Effect.h"
#include "RnnDenoiser.h"
#include "SpectralDenoiser.h"

// Noise removal for a voice: RNNoise (AI) or a classic spectral gate. Mono in -> both outputs.
class DenoiserFx final : public Effect
{
public:
    enum { mode, amount, power };

    DenoiserFx()
    {
        params = { ParamDef::choice ("mode", "Mode", { "AI", "Classic" }, 0),
                   ParamDef::make ("amount", "Amount", 0.0f, 100.0f, 1.0f, 70.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    float voiceProbability() const { return denoiser.voiceProbability(); }
    int latency() const override { return delay; }
    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        denoiser.prepare (sampleRate);
        spectral.prepare();
        delay = std::max (denoiser.latency(), spectral.latency());   // both denoisers come out this late
        aiExtra.prepare (delay - denoiser.latency());
        classicExtra.prepare (delay - spectral.latency());
        dryLine.assign ((size_t) std::max (1, delay), 0.0f);
        dryPos = 0;
        denoised.assign ((size_t) blockSize, 0.0f);
        classic.assign ((size_t) blockSize, 0.0f);
        modeMix.reset (sampleRate, 0.03);
        modeMix.setCurrentAndTarget (0.0f);
        amountMix.reset (sampleRate, 0.03);
        amountMix.setCurrentAndTarget (0.0f);
    }

    // Both run all the time (so their state is warm and the delay never changes), padded to the same delay as the dry
    // signal; the mode picks which one is heard
    void processDsp (float* x, float* right, int n, const float* v) override
    {
        denoiser.process (x, denoised.data(), n);
        spectral.process (x, classic.data(), n);
        amountMix.setTarget (v[amount] * 0.01f);
        modeMix.setTarget (v[mode] >= 0.5f ? 1.0f : 0.0f);
        const auto length = (int) dryLine.size();
        for (int i = 0; i < n; ++i)
        {
            const auto waited = dryLine[(size_t) dryPos];
            dryLine[(size_t) dryPos] = x[i];
            dryPos = dryPos + 1 < length ? dryPos + 1 : 0;
            const auto ai = aiExtra.process (denoised[(size_t) i]), cl = classicExtra.process (classic[(size_t) i]);
            const auto cleaned = ai + (cl - ai) * modeMix.getNext();
            x[i] = waited + (cleaned - waited) * amountMix.getNext();
        }
        std::copy (x, x + n, right);
    }

private:
    // A delay of a fixed number of samples (0: passes through)
    struct Wait
    {
        void prepare (int n) { line.assign ((size_t) std::max (0, n), 0.0f); pos = 0; }
        float process (float x)
        {
            if (line.empty()) return x;
            std::swap (x, line[(size_t) pos]);
            pos = pos + 1 < (int) line.size() ? pos + 1 : 0;
            return x;
        }
        std::vector<float> line;
        int pos = 0;
    };

    Denoiser denoiser;
    SpectralDenoiser spectral;
    Wait aiExtra, classicExtra;
    dsp::Smoothed modeMix, amountMix;
    std::vector<float> denoised, classic, dryLine;
    int delay = 1, dryPos = 0;
};
