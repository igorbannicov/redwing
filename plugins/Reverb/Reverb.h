#pragma once

#include "../Shared/Effect.h"

// Stereo reverb (Freeverb): DECAY — the tail's length, TONE — dark to bright, MIX — the tail's volume (the dry guitar
// stays as it is)
class ReverbFx final : public Effect
{
public:
    enum { decay, tone, mix, power };

    ReverbFx()
    {
        params = { ParamDef::make ("decay", "Decay", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("tone", "Tone", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("mix", "Mix", 0.0f, 10.0f, 0.1f, 3.0f),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool trails() const override { return true; }

protected:
    void prepareDsp() override
    {
        reverb.setSampleRate (sampleRate);
        reverb.reset();
    }

    void processDsp (float* left, float* right, int n, const float* v) override
    {
        std::copy (left, left + n, right);
        if (v[power] < 0.5f)
            return;
        dsp::Reverb::Parameters p;
        p.roomSize = 0.3f + 0.68f * v[decay] / 10.0f;
        p.damping  = 0.9f - 0.8f * v[tone] / 10.0f;
        p.wetLevel = v[mix] / 10.0f;
        p.dryLevel = 1.0f;
        p.width    = 1.0f;
        reverb.setParameters (p);
        reverb.processStereo (left, right, n);
    }

private:
    dsp::Reverb reverb;
};
