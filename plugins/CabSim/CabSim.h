#pragma once

#include "../Shared/Effect.h"
#include "../Shared/AudioFile.h"

// Cab sim: the guitar convolved with up to two cabinet impulse responses at once (WAV, AIFF, FLAC; first channel), each
// at its own level and summed, resampled to the project's rate and normalised so different impulses play about equally loud
class CabSimFx final : public Effect
{
public:
    enum { power, levelA, levelB };

    CabSimFx()
    {
        params = { ParamDef::toggle ("cab", "Power", true),
                   ParamDef::make ("levelA", "Level A", -24.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("levelB", "Level B", -24.0f, 12.0f, 0.1f, 0.0f, "dB") };
    }

    // Slot 0 is the impulse A, slot 1 the optional impulse B
    const char* fileKey (int slot = 0) const override { return slot == 0 ? "irPath" : slot == 1 ? "irPath2" : nullptr; }

    std::string loadFile (const fs::path& file, int slot = 0) override
    {
        auto& s = slots[(size_t) slot];
        if (file.empty() && slot > 0)
        {
            {
                const std::scoped_lock l (irLock);
                s.irSamples.clear();
            }
            {
                const std::scoped_lock l (convLock);
                s.conv.reset();
            }
            setFile ({}, slot);
            return {};
        }

        Wav::Audio audio;
        if (! AudioFile::read (file, audio) || audio.data.empty() || audio.length() == 0)
            return "Could not read " + cx::fromPath (file.filename());
        {
            const std::scoped_lock l (irLock);
            s.irSamples = audio.data[0];
            s.irRate = audio.sampleRate;
        }
        setFile (file, slot);
        rebuild (slot);
        return {};
    }

    int irSize() { const std::scoped_lock l (convLock); return slots[0].conv != nullptr ? slots[0].conv->size() : 0; }

protected:
    void prepareDsp() override
    {
        for (auto& s : slots)
            s.gain.prepare (sampleRate, 0.05);
        mixed.assign ((size_t) blockSize, 0.0f);
        for (int slot = 0; slot < maxFiles; ++slot)
            rebuild (slot);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] > 0.5f)
        {
            std::unique_lock<std::mutex> l (convLock, std::try_to_lock);
            if (l.owns_lock() && n <= (int) mixed.size())
            {
                slots[0].gain.setDecibels (v[levelA]);
                slots[1].gain.setDecibels (v[levelB]);
                const auto a = slots[0].conv != nullptr, b = slots[1].conv != nullptr;
                if (a && b)
                {
                    std::copy (x, x + n, mixed.data());
                    slots[0].conv->process (x, n);
                    slots[1].conv->process (mixed.data(), n);
                    slots[0].gain.process (x, n);
                    slots[1].gain.process (mixed.data(), n);
                    for (int i = 0; i < n; ++i)
                        x[i] += mixed[(size_t) i];
                }
                else if (a || b)
                {
                    auto& s = slots[a ? 0 : 1];
                    s.conv->process (x, n);
                    s.gain.process (x, n);
                }
            }
        }
        std::copy (x, x + n, right);
    }

private:
    struct Slot
    {
        std::vector<float> irSamples;
        double irRate = 48000.0;
        std::unique_ptr<dsp::Convolver> conv;
        dsp::Gain gain;
    };

    // The impulse at the current rate, normalised: 0.125 / sqrt (energy), as juce::dsp::Convolution does
    void rebuild (int slot)
    {
        auto& s = slots[(size_t) slot];
        std::vector<float> ir;
        {
            const std::scoped_lock l (irLock);
            if (s.irSamples.empty())
                return;
            ir = dsp::resample (s.irSamples, s.irRate, sampleRate);
        }
        double energy = 0.0;
        for (auto x : ir) energy += (double) x * x;
        if (energy >= 1.0e-8)
        {
            const auto k = (float) (0.125 / std::sqrt (energy));
            for (auto& x : ir) x *= k;
        }
        int partition = 64;
        while (partition < blockSize) partition *= 2;
        auto fresh = std::make_unique<dsp::Convolver>();
        fresh->setImpulse (ir, partition);
        const std::scoped_lock l (convLock);
        std::swap (s.conv, fresh);
    }

    std::mutex irLock, convLock;
    Slot slots[maxFiles];
    std::vector<float> mixed;
};
