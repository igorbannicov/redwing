#pragma once

#include "../Shared/Effect.h"

// Filter with resonance: High Pass (type 0), Low Pass (1) or Band Pass (2). Ranges suit the guitar: the high pass
// removes hum and boom, the low pass fizz and top, the band pass makes a "wah". The high and low pass have a SLOPE of
// 6-48 dB/oct: a Butterworth cascade (a one-pole stage for an odd order, the rest 2-pole stages) whose steepest
// stage carries RESONANCE. The band pass is a single 12 dB/oct stage.
class FilterFx final : public Effect
{
public:
    enum { freq, resonance, power, slope };   // slope: high and low pass only
    static constexpr int slopes[] { 6, 12, 18, 24, 36, 48 };   // dB/oct, 6 per filter order
    static constexpr int defaultSlope = 1;
    static constexpr int maxStages = 4;
    const int type;

    // The order of the filter for a SLOPE choice; the band pass is always 2
    static int orderFor (int filterType, float slopeChoice)
    {
        return filterType == 2 ? 2 : slopes[cx::clamp (0, 5, cx::roundInt (slopeChoice))] / 6;
    }

    // Q of the k-th 2-pole stage (0 is the steepest one) of a filter of `order`: Butterworth, RESONANCE scaling the steepest.
    // At RESONANCE 0.707 the cascade is flat (Butterworth); at order 2 the stage's Q is RESONANCE itself.
    static float stageQ (int filterType, int order, int k, float resonanceQ)
    {
        if (filterType == 2)
            return resonanceQ;
        const auto butterworth = 0.5f / std::sin ((2.0f * (float) k + 1.0f) * cx::pi / (2.0f * (float) order));
        return k == 0 ? butterworth * resonanceQ / 0.70710678f : butterworth;
    }

    explicit FilterFx (int filterType) : type (filterType)
    {
        const float ranges[3][3] { { 20.0f, 2000.0f, 200.0f }, { 500.0f, 20000.0f, 4000.0f }, { 100.0f, 5000.0f, 800.0f } };
        const float defaults[3] { 80.0f, 6000.0f, 800.0f };
        const auto* r = ranges[type];
        // RESONANCE is the Q: 0.707 is flat, no bump. Off until switched on.
        params = { ParamDef::make ("freq", "Freq", r[0], r[1], 1.0f, defaults[type], "Hz", r[2]),
                   ParamDef::make ("resonance", "Resonance", 0.5f, 10.0f, 0.01f, type == 2 ? 2.0f : 0.707f, {}, 2.0f),
                   ParamDef::toggle ("power", "Power", false) };
        if (type != 2)
        {
            params.push_back (ParamDef::choice ("slope", "Slope", { "6", "12", "18", "24", "36", "48" }, defaultSlope));
            params.back().unit = "dB/oct";
        }
        addDuckParams();
        for (auto& channel : stages)
            for (auto& s : channel)
                s.type = type == 0 ? dsp::Svf::highpass : type == 1 ? dsp::Svf::lowpass : dsp::Svf::bandpass;
        for (auto& p : pole)
            p.highPass = type == 0;
    }

    bool supportsStereo() const override { return true; }

protected:
    void prepareDsp() override
    {
        for (auto& channel : stages)
            for (auto& s : channel)
                s.prepare (sampleRate);
        for (auto& p : pole)
            p.prepare (sampleRate);
        freqSmooth.reset (sampleRate, 0.05);
        freqSmooth.setCurrentAndTarget (params[freq].def);
        order = 2;
        applyCutoff (freqSmooth.getCurrent());
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        // Off: bypass; switched on, the filter starts from a clean state
        const auto on = v[power] >= 0.5f;
        if (on && ! wasOn)
            reset();
        wasOn = on;

        if (on)
        {
            // No higher than 0.45 of the sample rate, so the filter stays stable
            const auto maxFreq = (float) sampleRate * 0.45f;
            const auto newOrder = orderFor (type, type == 2 ? 0.0f : v[slope]);
            if (newOrder != order)
            {
                order = newOrder;
                reset();
            }
            if (first)
            {
                freqSmooth.setCurrentAndTarget (std::min (v[freq], maxFreq));
                first = false;
            }
            freqSmooth.setTarget (std::min (v[freq], maxFreq));
            for (auto& channel : stages)
                for (int k = 0; k < order / 2; ++k)
                    channel[(size_t) k].setResonance (stageQ (type, order, k, v[resonance]));
            applyCutoff (freqSmooth.getCurrent());
            // The band pass gains Q at its centre: divide it out, so RESONANCE doesn't change the volume
            const auto makeup = type == 2 ? 1.0f / v[resonance] : 1.0f;
            auto run = [this, makeup] (float y, int channel)
            {
                if (order % 2 == 1)
                    y = pole[(size_t) channel].process (y);
                for (int k = 0; k < order / 2; ++k)
                    y = stages[(size_t) channel][(size_t) k].process (y);
                return makeup * y;
            };
            for (int i = 0; i < n; ++i)
            {
                if (freqSmooth.isSmoothing())
                    applyCutoff (freqSmooth.getNext());
                x[i] = run (x[i], 0);
                if (stereo())
                    right[i] = run (right[i], 1);
            }
        }
        if (! stereo())
            std::copy (x, x + n, right);
    }

private:
    void reset()
    {
        for (auto& channel : stages)
            for (auto& s : channel)
                s.reset();
        for (auto& p : pole)
            p.reset();
    }

    void applyCutoff (float hz)
    {
        for (auto& channel : stages)
            for (int k = 0; k < order / 2; ++k)
                channel[(size_t) k].setCutoff (hz);
        if (order % 2 == 1)
            for (auto& p : pole)
                p.setCutoff (hz);
    }

    dsp::Svf stages[2][maxStages];   // per channel
    dsp::OnePole pole[2];
    dsp::SmoothedMultiplicative freqSmooth;
    int order = 2;
    bool wasOn = false, first = true;
};
