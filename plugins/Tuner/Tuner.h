#pragma once

#include "../Shared/Effect.h"
#include "../Shared/Pitch.h"

// Chromatic or guitar tuner. Its switch (named Power for the chain) mutes the output, like a floor tuner. In guitar
// mode the display snaps to the nearest string of the chosen tuning instead of the nearest chromatic semitone.
class TunerFx final : public Effect
{
public:
    enum { mute, mode, tuning };
    PitchRing pitch;

    TunerFx()
    {
        std::vector<std::string> names;
        for (auto& t : guitarTunings)
            names.push_back (t.name);
        params = { ParamDef::toggle ("mute", "Power", false),
                   ParamDef::choice ("mode", "Mode", { "Chromatic", "Guitar" }, 0),
                   ParamDef::choice ("tuning", "Tuning", names, 0) };
    }

    // The 6 string notes for the given mode and tuning parameter values, or nullptr in chromatic mode
    static const int* currentTuning (float modeValue, float tuningValue)
    {
        if (modeValue < 0.5f)
            return nullptr;
        const auto i = cx::clamp (0, (int) (sizeof (guitarTunings) / sizeof (guitarTunings[0])) - 1, cx::roundInt (tuningValue));
        return guitarTunings[(size_t) i].notes;
    }

protected:
    void prepareDsp() override {}

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        pitch.push (x, n);
        if (v[mute] >= 0.5f)   // lamp on: silent, to tune without sound
        {
            std::fill (x, x + n, 0.0f);
            std::fill (right, right + n, 0.0f);
        }
        else
            std::copy (x, x + n, right);
    }
};
