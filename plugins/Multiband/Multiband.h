#pragma once

#include "../Shared/Effect.h"

// Multiband compressor: the guitar split into low, mid and high with Linkwitz-Riley crossovers (they add back flat),
// each band compressed by its own Threshold and Ratio and given its own Gain; Attack and Release are shared.
class MultibandFx final : public Effect
{
public:
    static constexpr int bands = 3;
    enum { lowCut, highCut };   // the crossovers
    static constexpr int crossover (int i) { return i; }
    static constexpr int thresholdOf (int band) { return 2 + band * 3; }
    static constexpr int ratioOf (int band) { return 3 + band * 3; }
    static constexpr int gainOf (int band) { return 4 + band * 3; }
    static constexpr int attack = 2 + bands * 3, release = attack + 1, output = attack + 2, power = attack + 3;

    MultibandFx()
    {
        params = { ParamDef::make ("lowCross", "Low / Mid", 60.0f, 800.0f, 1.0f, 200.0f, "Hz", 200.0f),
                   ParamDef::make ("highCross", "Mid / High", 800.0f, 8000.0f, 1.0f, 2500.0f, "Hz", 2500.0f) };
        const char* ids[] { "low", "mid", "high" };
        const char* names[] { "Low", "Mid", "High" };
        for (int b = 0; b < bands; ++b)
        {
            const std::string id = ids[b], name = names[b];
            params.push_back (ParamDef::make (id + "Threshold", name + " Threshold", -60.0f, 0.0f, 0.1f, -24.0f, "dB"));
            params.push_back (ParamDef::make (id + "Ratio", name + " Ratio", 1.0f, 20.0f, 0.1f, 4.0f, ":1", 4.0f));
            params.push_back (ParamDef::make (id + "Gain", name + " Gain", -12.0f, 12.0f, 0.1f, 0.0f, "dB"));
        }
        params.push_back (ParamDef::make ("attack", "Attack", 0.5f, 100.0f, 0.1f, 10.0f, "ms", 10.0f));
        params.push_back (ParamDef::make ("release", "Release", 20.0f, 1000.0f, 1.0f, 150.0f, "ms", 150.0f));
        params.push_back (ParamDef::make ("output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, "dB"));
        params.push_back (ParamDef::toggle ("power", "Power", true));
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    void prepareDsp() override
    {
        for (auto* f : { &lowSplit, &highSplit, &lowAllpass })
            f->prepare (sampleRate);
        for (auto& b : detectors)
            b.prepare (sampleRate);
        outputGain.prepare (sampleRate, 0.05);
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)
        {
            outputGain.setDecibelsNow (v[output]);
            first = false;
        }
        if (v[power] >= 0.5f)
        {
            const auto maxHz = (float) sampleRate * 0.45f;
            lowSplit.setCutoff (std::min (v[crossover (lowCut)], maxHz));
            highSplit.setCutoff (std::min (v[crossover (highCut)], maxHz));
            lowAllpass.setCutoff (std::min (v[crossover (highCut)], maxHz));
            for (auto& d : detectors)
            {
                d.setAttack (v[attack]);
                d.setRelease (v[release]);
            }
            outputGain.setDecibels (v[output]);

            for (int i = 0; i < n; ++i)
            {
                // Low and the rest; the rest into mid and high; the low band through the second crossover's all-pass too,
                // so all three have the same phase and add back flat
                const auto in = x[i];
                const auto low = lowSplit.low (in), rest = lowSplit.high (in);
                const float split[bands] { lowAllpass.low (low) + lowAllpass.high (low), highSplit.low (rest), highSplit.high (rest) };
                float sum = 0.0f;
                for (int b = 0; b < bands; ++b)
                {
                    const auto level = cx::gainToDb (detectors[b].process (split[b]), -100.0f);
                    const auto over = level - v[thresholdOf (b)];
                    const auto reduction = over > 0.0f ? over * (1.0f - 1.0f / v[ratioOf (b)]) : 0.0f;
                    sum += split[b] * cx::dbToGain (v[gainOf (b)] - reduction);
                }
                x[i] = sum;
            }
            outputGain.process (x, n);
        }
        std::copy (x, x + n, right);
    }

private:
    // A 24 dB/oct Linkwitz-Riley crossover: two 12 dB Butterworth filters in a row, low and high
    struct Crossover
    {
        void prepare (double sr)
        {
            for (auto* f : { &lowA, &lowB, &highA, &highB })
            {
                f->prepare (sr);
                f->setResonance (0.70710678f);
            }
            lowA.type = lowB.type = dsp::Svf::lowpass;
            highA.type = highB.type = dsp::Svf::highpass;
        }
        void setCutoff (float hz) { for (auto* f : { &lowA, &lowB, &highA, &highB }) f->setCutoff (hz); }
        float low (float x) { return lowB.process (lowA.process (x)); }
        float high (float x) { return highB.process (highA.process (x)); }

        dsp::Svf lowA, lowB, highA, highB;
    };

    Crossover lowSplit, highSplit, lowAllpass;
    dsp::Ballistics detectors[bands];
    dsp::Gain outputGain;
    bool first = true;
};
