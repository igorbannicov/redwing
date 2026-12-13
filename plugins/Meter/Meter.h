#pragma once

#include "../Shared/Effect.h"
#include "../Mastering/Source/Dsp/Loudness.h"
#include "../Mastering/Source/Dsp/TruePeak.h"

// Meter: the sound passes untouched; loudness (LUFS, BS.1770), the true peak since the last reset and, for the editor's
// spectrum, the recent samples. Power off changes nothing: it keeps measuring.
class MeterFx final : public Effect
{
public:
    enum { power };

    MeterFx() { params = { ParamDef::toggle ("power", "Power", true) }; }

    bool supportsStereo() const override { return true; }

    void reset() { resetWanted = true; }   // any thread
    float momentary() const { return loudness.momentary(); }
    float shortTerm() const { return loudness.shortTermLufs(); }
    float integrated() const { return loudness.integrated(); }
    float truePeakDb() const { return cx::gainToDb (peak.load(), -120.0f); }

    // The last `size` samples (mid) for the spectrum (message thread; a torn read only shakes the picture)
    void copyRecent (float* dest, int size) const
    {
        const auto end = writePos.load();
        for (int i = 0; i < size; ++i)
            dest[i] = ring[(size_t) ((end - size + i) & ((int) ring.size() - 1))];
    }

protected:
    void prepareDsp() override
    {
        loudness.prepare (sampleRate);
        for (auto& t : detector) t.reset();
        peak = 0.0f;
    }

    void processDsp (float* left, float* right, int n, const float*) override
    {
        if (! stereo())
            std::copy (left, left + n, right);
        if (resetWanted.exchange (false))
        {
            loudness.reset();
            peak = 0.0f;
        }
        loudness.process (left, right, n);
        auto top = peak.load();
        auto pos = writePos.load();
        for (int i = 0; i < n; ++i)
        {
            top = std::max ({ top, detector[0].push (left[i]), detector[1].push (right[i]) });
            ring[(size_t) ((pos + i) & ((int) ring.size() - 1))] = 0.5f * (left[i] + right[i]);
        }
        peak = top;
        writePos = (pos + n) & ((int) ring.size() - 1);
    }

private:
    mst::LoudnessMeter loudness;
    mst::TruePeak detector[2];
    std::atomic<float> peak { 0.0f };
    std::atomic<bool> resetWanted { false };
    std::array<float, 8192> ring {};
    std::atomic<int> writePos { 0 };
};
