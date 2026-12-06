#pragma once

#include "../Shared/Effect.h"

// Parametric EQ: low shelf, two peaks and a high shelf, each with gain, frequency and Q (a shelf's Q is its slope), and Level
class ParametricEqFx final : public Effect
{
public:
    static constexpr int bands = 4;
    // Per band: gain, freq, Q; the level and the power after them
    static constexpr int gainOf (int band) { return band * 3; }
    static constexpr int freqOf (int band) { return band * 3 + 1; }
    static constexpr int qOf (int band) { return band * 3 + 2; }
    static constexpr int level = bands * 3, power = bands * 3 + 1;

    ParametricEqFx()
    {
        struct Band { const char* id; const char* name; float lo, hi, def, q; };
        const Band all[bands] { { "low", "Low", 30.0f, 400.0f, 100.0f, 0.7f }, { "lowMid", "Low Mid", 100.0f, 2000.0f, 400.0f, 1.0f },
                                { "highMid", "High Mid", 500.0f, 8000.0f, 2000.0f, 1.0f }, { "high", "High", 2000.0f, 16000.0f, 6000.0f, 0.7f } };
        for (auto& b : all)
        {
            const std::string id = b.id, name = b.name;
            params.push_back (ParamDef::make (id + "Gain", name + " Gain", -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
            params.push_back (ParamDef::make (id + "Freq", name + " Freq", b.lo, b.hi, 1.0f, b.def, "Hz", b.def));
            params.push_back (ParamDef::make (id + "Q", name + " Q", 0.2f, 8.0f, 0.01f, b.q, {}, 1.0f));
        }
        params.push_back (ParamDef::make ("level", "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"));
        params.push_back (ParamDef::toggle ("power", "Power", true));
        addDuckParams();
    }

    bool supportsStereo() const override { return true; }

protected:
    void prepareDsp() override
    {
        for (auto& channel : filters)
            for (auto& f : channel)
                f.reset();
        for (auto& g : levelGain)
            g.prepare (sampleRate, 0.05);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] >= 0.5f)
        {
            for (int b = 0; b < bands; ++b)
            {
                const auto f = std::min (v[freqOf (b)], (float) sampleRate * 0.45f);
                const auto g = cx::dbToGain (v[gainOf (b)]);
                const auto q = v[qOf (b)];
                auto& left = filters[0][(size_t) b];
                if (b == 0)      left.makeLowShelf (sampleRate, f, q, g);
                else if (b == 3) left.makeHighShelf (sampleRate, f, q, g);
                else             left.makePeak (sampleRate, f, q, g);
                left.process (x, n);
                if (stereo())
                {
                    filters[1][(size_t) b].copyCoefficients (left);
                    filters[1][(size_t) b].process (right, n);
                }
            }
            for (auto& g : levelGain)
                g.setDecibels (v[level]);
            levelGain[0].process (x, n);
            if (stereo())
                levelGain[1].process (right, n);
        }
        if (! stereo())
            std::copy (x, x + n, right);
    }

private:
    dsp::Biquad filters[2][bands];   // per channel
    dsp::Gain levelGain[2];
};
