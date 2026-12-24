#pragma once

#include "../Shared/Effect.h"
#include <atomic>

// Vocal Rider: a hand on the fader. A slow gain, the same for both channels, brings the voice to a target level within a set
// range and stands still while the voice is below the floor (pauses, breaths). The target is a fixed level or, with the music
// on the sidechain, a level above or below the music. Both are measured without the lows, so rumble and pops don't move it.
class VocalRiderFx final : public Effect
{
public:
    enum { target, follow, aboveMusic, range, speed, floor, output, power };

    VocalRiderFx()
    {
        params = { ParamDef::make ("target", "Target", -40.0f, -6.0f, 0.1f, -18.0f, "dB"),
                   ParamDef::choice ("follow", "Follow", { "Fixed", "Music" }, 0),
                   ParamDef::make ("aboveMusic", "Above Music", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("range", "Range", 0.0f, 12.0f, 0.1f, 6.0f, "dB"),
                   ParamDef::make ("speed", "Speed", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::make ("floor", "Floor", -70.0f, -20.0f, 1.0f, -45.0f, "dB"),
                   ParamDef::make ("output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    bool supportsStereo() const override { return true; }

    float ride() const { return shown.load(); }   // dB, for the plugin's window

protected:
    void prepareDsp() override
    {
        voice.prepare (sampleRate, 60.0f, 400.0f);
        music.prepare (sampleRate, 150.0f, 800.0f);   // slower: the beat should not shake the voice
        for (auto& g : outputGain)
            g.prepare (sampleRate, 0.05);
        rideDb = 0.0f;
        shown = 0.0f;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (! stereo())
            std::copy (x, x + n, right);
        const auto seconds = 1.5f * std::pow (15.0f, -0.01f * v[speed]);   // 1.5 s at 0 %, 0.1 s at 100 %
        const auto up = std::exp (-1.0f / (seconds * (float) sampleRate)), down = up * up;   // twice as fast down as up
        const auto lowest = cx::dbToGain (v[floor]), musicLowest = cx::dbToGain (-60.0f);
        const auto* key = v[follow] >= 0.5f ? sidechainIn() : nullptr;
        for (int i = 0; i < n; ++i)
        {
            if (key != nullptr)
                music.hear (key[i], key[i], musicLowest);
            if (voice.hear (x[i], right[i], lowest))
            {
                const auto goal = key != nullptr && music.heard ? music.db() + v[aboveMusic] : v[target];   // no music yet: the fixed target
                const auto wanted = cx::clamp (-v[range], v[range], goal - voice.db());
                rideDb = wanted + (wanted < rideDb ? down : up) * (rideDb - wanted);
            }
            const auto gain = cx::dbToGain (rideDb);
            x[i] *= gain;
            right[i] *= gain;
        }
        shown = rideDb;
        for (auto [g, data] : { std::pair { &outputGain[0], x }, std::pair { &outputGain[1], right } })
        {
            g->setDecibels (v[output]);
            g->process (data, n);
        }
    }

private:
    // How loud a sound is above 120 Hz. In a pause the measured level stands still, or its slow fall would pull the gain up.
    struct Detector
    {
        void prepare (double sampleRate, float attackMs, float releaseMs)
        {
            for (auto& f : lowCut)
            {
                f = {};
                f.makeHighPass (sampleRate, 120.0, 0.7071);
            }
            for (auto* d : { &level, &presence })
            {
                d->rms = true;
                d->prepare (sampleRate);
            }
            level.setAttack (attackMs);
            level.setRelease (releaseMs);
            presence.setAttack (20.0f);
            presence.setRelease (50.0f);
            loud = 0.0f;
            heard = false;
        }

        bool hear (float left, float right, float lowest)   // false in a pause
        {
            left = lowCut[0].process (left);
            right = lowCut[1].process (right);
            const auto now = std::sqrt (0.5f * (left * left + right * right));
            if (presence.process (now) <= lowest)
                return false;
            loud = level.process (now);
            return heard = true;
        }

        float db() const { return cx::gainToDb (loud, -120.0f); }

        dsp::Biquad lowCut[2];
        dsp::Ballistics level, presence;
        float loud = 0.0f;
        bool heard = false;
    };

    Detector voice, music;
    dsp::Gain outputGain[2];
    float rideDb = 0.0f;
    std::atomic<float> shown { 0.0f };
};
