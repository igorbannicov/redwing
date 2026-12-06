#pragma once

#include "../Shared/Effect.h"

// Graphic EQ like the GE-7: seven octave bands 100 Hz - 6.4 kHz, +-15 dB, and Level. Keeps the latest output for the
// editor's spectrum.
class GraphicEQFx final : public Effect
{
public:
    static constexpr int numBands = 7;
    static constexpr std::array<float, numBands> frequencies { 100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f };
    static constexpr float bandQ = 1.41f;   // one octave wide
    enum { level = numBands, power };

    GraphicEQFx()
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto f = frequencies[(size_t) b];
            params.push_back (ParamDef::make ("band" + std::to_string (b), f < 1000.0f ? std::to_string ((int) f) + " Hz" : cx::fixed (f / 1000.0f, 1) + " kHz",
                                              -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
        }
        params.push_back (ParamDef::make ("level", "Level", -15.0f, 15.0f, 0.1f, 0.0f, "dB"));
        params.push_back (ParamDef::toggle ("power", "Power", true));
        addDuckParams();
    }

    // The last `size` output samples (message thread; a torn read only shakes the picture)
    void copyRecentOutput (float* dest, int size) const
    {
        const auto end = writePos.load();
        for (int i = 0; i < size; ++i)
            dest[i] = ring[(size_t) ((end - size + i) & ((int) ring.size() - 1))];
    }

    bool supportsStereo() const override { return true; }

protected:
    void prepareDsp() override
    {
        for (auto& channel : filters)
            for (auto& f : channel)
            {
                f.reset();
                f.makePeak (sampleRate, 1000.0, bandQ, 1.0);
            }
        applied.fill (std::numeric_limits<float>::quiet_NaN());   // coefficients from the first block on
        for (auto& g : levelGain)
            g.prepare (sampleRate, 0.05);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] >= 0.5f)
        {
            // Coefficients only when a band moved
            for (int b = 0; b < numBands; ++b)
                if (v[b] != applied[(size_t) b])
                {
                    filters[0][(size_t) b].makePeak (sampleRate, frequencies[(size_t) b], bandQ, cx::dbToGain (v[b]));
                    filters[1][(size_t) b].copyCoefficients (filters[0][(size_t) b]);
                    applied[(size_t) b] = v[b];
                }
            for (auto& g : levelGain)
                g.setDecibels (v[level]);
            for (auto& f : filters[0])
                f.process (x, n);
            levelGain[0].process (x, n);
            if (stereo())
            {
                for (auto& f : filters[1])
                    f.process (right, n);
                levelGain[1].process (right, n);
            }
        }

        auto pos = writePos.load();
        for (int i = 0; i < n; ++i)
            ring[(size_t) ((pos + i) & ((int) ring.size() - 1))] = stereo() ? 0.5f * (x[i] + right[i]) : x[i];
        writePos.store ((pos + n) & ((int) ring.size() - 1));
        if (! stereo())
            std::copy (x, x + n, right);
    }

private:
    std::array<dsp::Biquad, numBands> filters[2];   // per channel
    std::array<float, numBands> applied {};
    dsp::Gain levelGain[2];
    std::array<float, 8192> ring {};
    std::atomic<int> writePos { 0 };
};
