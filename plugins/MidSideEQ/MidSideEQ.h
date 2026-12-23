#pragma once

#include "../Shared/Effect.h"

// Mid-Side EQ: a stereo sound split into what both channels share (mid) and what sets them apart (side), each with its own
// low shelf, peak and high shelf and level, then put back together. A mono input has no side: it comes out as the mid.
class MidSideEqFx final : public Effect
{
public:
    // The settings of one path (0 mid, 1 side), then the power
    enum { lowGain, lowFreq, midGain, midFreq, midQ, highGain, highFreq, level, perPath };
    static constexpr int at (int path, int setting) { return path * perPath + setting; }
    static constexpr int monoBelow = 2 * perPath, power = monoBelow + 1;   // after the two paths: the side's low cut, then the power

    MidSideEqFx()
    {
        for (const char* path : { "mid", "side" })
        {
            const std::string id = path, name = id == "mid" ? "Mid " : "Side ";
            params.push_back (ParamDef::make (id + "LowGain", name + "Low Gain", -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
            params.push_back (ParamDef::make (id + "LowFreq", name + "Low Freq", 30.0f, 400.0f, 1.0f, 100.0f, "Hz", 100.0f));
            params.push_back (ParamDef::make (id + "MidGain", name + "Mid Gain", -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
            params.push_back (ParamDef::make (id + "MidFreq", name + "Mid Freq", 100.0f, 8000.0f, 1.0f, 1000.0f, "Hz", 1000.0f));
            params.push_back (ParamDef::make (id + "MidQ", name + "Mid Q", 0.2f, 8.0f, 0.01f, 1.0f, {}, 1.0f));
            params.push_back (ParamDef::make (id + "HighGain", name + "High Gain", -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
            params.push_back (ParamDef::make (id + "HighFreq", name + "High Freq", 2000.0f, 16000.0f, 1.0f, 6000.0f, "Hz", 6000.0f));
            params.push_back (ParamDef::make (id + "Level", name + "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"));
        }
        params.push_back (ParamDef::make ("monoBelow", "Mono Below", 20.0f, 400.0f, 1.0f, 20.0f, "Hz", 80.0f));   // at 20 Hz it is off
        params.push_back (ParamDef::toggle ("power", "Power", true));
    }

    bool supportsStereo() const override { return true; }

    // The three filters of a path as the settings ask for them (the plugin's picture of the response draws the same ones)
    static void makeFilters (dsp::Biquad (&f)[3], double sampleRate, const float* v, int path)
    {
        const auto top = (float) sampleRate * 0.45f;
        f[0].makeLowShelf (sampleRate, std::min (v[at (path, lowFreq)], top), 0.7, cx::dbToGain (v[at (path, lowGain)]));
        f[1].makePeak (sampleRate, std::min (v[at (path, midFreq)], top), v[at (path, midQ)], cx::dbToGain (v[at (path, midGain)]));
        f[2].makeHighShelf (sampleRate, std::min (v[at (path, highFreq)], top), 0.7, cx::dbToGain (v[at (path, highGain)]));
    }

    // What keeps the sound below `monoBelow` out of the side: a 24 dB/oct high pass (two Butterworth sections), off at its lowest setting
    static bool monoBelowOn (const float* v) { return v[monoBelow] > 20.5f; }
    static void makeMonoBelow (dsp::Biquad (&f)[2], double sampleRate, const float* v)
    {
        const auto hz = std::min (v[monoBelow], (float) sampleRate * 0.45f);
        f[0].makeHighPass (sampleRate, hz, 0.5412);
        f[1].makeHighPass (sampleRate, hz, 1.3066);
    }

protected:
    void prepareDsp() override
    {
        for (auto& path : filters)
            for (auto& f : path)
                f.reset();
        for (auto& f : sideCut)
            f.reset();
        for (auto& g : levelGain)
            g.prepare (sampleRate, 0.05);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            if (! stereo())
                std::copy (x, x + n, right);
            return;
        }

        if (stereo())
            for (int i = 0; i < n; ++i)
            {
                const auto m = 0.5f * (x[i] + right[i]), s = 0.5f * (x[i] - right[i]);
                x[i] = m;
                right[i] = s;
            }

        for (int path = 0; path < (stereo() ? 2 : 1); ++path)
        {
            auto* data = path == 0 ? x : right;
            dsp::Biquad made[3];
            makeFilters (made, sampleRate, v, path);
            for (int b = 0; b < 3; ++b)
            {
                filters[path][b].copyCoefficients (made[b]);
                filters[path][b].process (data, n);
            }
            if (path == 1 && monoBelowOn (v))
            {
                dsp::Biquad cut[2];
                makeMonoBelow (cut, sampleRate, v);
                for (int s = 0; s < 2; ++s)
                {
                    sideCut[s].copyCoefficients (cut[s]);
                    sideCut[s].process (data, n);
                }
            }
            levelGain[path].setDecibels (v[at (path, level)]);
            levelGain[path].process (data, n);
        }

        if (stereo())
            for (int i = 0; i < n; ++i)
            {
                const auto m = x[i], s = right[i];
                x[i] = m + s;
                right[i] = m - s;
            }
        else
            std::copy (x, x + n, right);
    }

private:
    dsp::Biquad filters[2][3];   // per path
    dsp::Biquad sideCut[2];
    dsp::Gain levelGain[2];
};
