#pragma once

#include "../Shared/Effect.h"

// A resonant band-pass whose frequency follows how hard the guitar is played
class AutoWahFx final : public Effect
{
public:
    enum { sense, attack, release, bottom, top, resonance, direction, mix, power };

    AutoWahFx()
    {
        params = { ParamDef::make ("sense", "Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::make ("attack", "Attack", 1.0f, 100.0f, 1.0f, 10.0f, "ms", 20.0f),
                   ParamDef::make ("release", "Release", 10.0f, 1000.0f, 1.0f, 150.0f, "ms", 150.0f),
                   ParamDef::make ("bottom", "Bottom", 100.0f, 800.0f, 1.0f, 300.0f, "Hz", 300.0f),
                   ParamDef::make ("top", "Top", 800.0f, 5000.0f, 1.0f, 2200.0f, "Hz", 2000.0f),
                   ParamDef::make ("resonance", "Resonance", 1.0f, 12.0f, 0.1f, 4.0f),
                   ParamDef::choice ("direction", "Direction", { "Up", "Down" }, 0),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        envelope.prepare (sampleRate);
        filter.type = dsp::Svf::bandpass;
        filter.prepare (sampleRate);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        envelope.setAttack (v[attack]);
        envelope.setRelease (v[release]);
        filter.setResonance (v[resonance]);
        const auto drive = std::pow (10.0f, 0.4f * v[sense] / 100.0f) * (v[sense] > 0.0f ? 1.0f : 0.0f) * 2.0f;   // up to +14 dB
        const auto range = v[top] / v[bottom];
        const auto down = v[direction] > 0.5f;
        const auto level = 1.0f / std::sqrt (v[resonance]);   // keeps a sharp peak from jumping out
        const auto m = v[mix] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const auto clean = x[i];
            const auto open = cx::clamp (0.0f, 1.0f, envelope.process (clean) * drive);
            filter.setCutoff (v[bottom] * std::pow (range, down ? 1.0f - open : open));
            const auto wet = level * filter.process (clean);
            x[i] = right[i] = clean + (wet - clean) * m;
        }
    }

private:
    dsp::Ballistics envelope;
    dsp::Svf filter;
};
