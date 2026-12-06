#pragma once

#include "../Shared/Effect.h"
#include <NAM/get_dsp.h>

// Amp sim: input gain, a 4-band tone stack in front of a Neural Amp Modeler model, a presence shelf after it, output level
class AmpSimFx final : public Effect
{
public:
    enum { input, bass, lowMid, highMid, treble, presence, output, power };

    AmpSimFx()
    {
        params = { ParamDef::make ("input", "Input", -20.0f, 20.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("bass", "Bass", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("mid", "Low Mid", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),     // ids "mid" and "treble" kept so saved presets still load
                   ParamDef::make ("highmid", "High Mid", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("treble", "High", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("presence", "Presence", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("output", "Output", -40.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    const char* fileKey (int slot = 0) const override { return slot == 0 ? "modelPath" : nullptr; }

    // Message thread: reads and warms up the model before swapping it in. Returns an error or empty.
    std::string loadFile (const fs::path& file, int = 0) override
    {
        std::unique_ptr<nam::DSP> loaded;
        try
        {
            loaded = nam::get_dsp (file);
        }
        catch (const std::exception& e)
        {
            return std::string ("Could not load the model: ") + e.what();
        }
        if (loaded == nullptr)
            return "Could not load the model";

        loaded->Reset (sampleRate, blockSize);
        modelRate = loaded->GetExpectedSampleRate();
        anyRate = loaded->SupportsArbitrarySampleRate();
        {
            const std::scoped_lock l (modelLock);
            std::swap (model, loaded);
        }
        setFile (file);
        return {};
    }

    // The model's sample rate (0 = unknown) and whether it plays at any rate: the editor warns about a mismatch
    double modelRate = 0.0;
    bool anyRate = false;
    bool hasModel() { const std::scoped_lock l (modelLock); return model != nullptr; }

protected:
    static constexpr float bassFreq = 100.0f, lowMidFreq = 400.0f, highMidFreq = 1800.0f, trebleFreq = 3000.0f, presenceFreq = 5500.0f;

    void prepareDsp() override
    {
        inputGain.prepare (sampleRate, 0.05);
        outputGain.prepare (sampleRate, 0.05);
        for (auto* f : { &bassEq, &lowMidEq, &highMidEq, &trebleEq, &presenceEq })
            f->reset();
        modelOut.assign ((size_t) blockSize, 0.0f);
        const std::scoped_lock l (modelLock);
        if (model != nullptr)
            model->Reset (sampleRate, blockSize);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }

        inputGain.setDecibels (v[input]);
        inputGain.process (x, n);
        bassEq.makeLowShelf (sampleRate, bassFreq, 0.707, cx::dbToGain (v[bass]));
        lowMidEq.makePeak (sampleRate, lowMidFreq, 0.8, cx::dbToGain (v[lowMid]));
        highMidEq.makePeak (sampleRate, highMidFreq, 0.8, cx::dbToGain (v[highMid]));
        trebleEq.makeHighShelf (sampleRate, trebleFreq, 0.707, cx::dbToGain (v[treble]));
        bassEq.process (x, n);
        lowMidEq.process (x, n);
        highMidEq.process (x, n);
        trebleEq.process (x, n);
        {
            std::unique_lock<std::mutex> l (modelLock, std::try_to_lock);   // a model being swapped in: skip it this block
            if (l.owns_lock() && model != nullptr && n <= (int) modelOut.size())
            {
                float* in = x;
                float* out = modelOut.data();
                model->process (&in, &out, n);
                std::copy (out, out + n, x);
            }
        }

        presenceEq.makeHighShelf (sampleRate, presenceFreq, 0.707, cx::dbToGain (v[presence]));
        presenceEq.process (x, n);

        outputGain.setDecibels (v[output]);
        outputGain.process (x, n);
        std::copy (x, x + n, right);
    }

private:
    std::unique_ptr<nam::DSP> model;
    std::mutex modelLock;
    std::vector<float> modelOut;
    dsp::Gain inputGain, outputGain;
    dsp::Biquad bassEq, lowMidEq, highMidEq, trebleEq, presenceEq;
};
