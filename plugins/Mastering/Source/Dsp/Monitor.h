#pragma once
// Listening aids that never reach an offline export: bypass, loudness match and delta.
//
// Two delayed copies of the input are kept next to the chain. `dry` is the untouched input. `twin` has also been through
// the multiband and imager crossovers with every control neutral, so it has the same phase as the processed signal and
// subtracting the two leaves only what the settings change.
//
// The match gain is the ratio of the K-weighted energy of dry and processed, averaged over about 3 seconds, so it follows
// the settings as they are turned. Silence does not move it.
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "Imager.h"
#include "Loudness.h"
#include "Multiband.h"

namespace mst
{
class Monitor
{
public:
    void prepare(double sampleRate, int maxBlock, int latencySamples)
    {
        fs = sampleRate;
        for (auto* v : { &dry[0], &dry[1], &twin[0], &twin[1] })
            v->assign((size_t) maxBlock, 0.f);
        for (auto* v : { &dryLine[0], &dryLine[1], &twinLine[0], &twinLine[1] })
            v->assign((size_t) latencySamples, 0.f);
        linePos = 0;
        multiband.prepare(sampleRate, maxBlock);
        imager.prepare(sampleRate, maxBlock);
        for (auto* k : { &kwDry[0], &kwDry[1], &kwWet[0], &kwWet[1] })
            k->prepare(sampleRate);
        eDry = eWet = 0;
        dryLufs = wetLufs = lufsFloor;
        lastGain = 1.f;
    }

    // before the chain, with the signal as it goes into it
    void feed(const float* l, const float* r, int n, bool mbOn, float f1, float f2, float f3, bool imgOn, float x1, float x2)
    {
        std::copy(l, l + n, dry[0].begin());
        std::copy(r, r + n, dry[1].begin());
        std::copy(l, l + n, twin[0].begin());
        std::copy(r, r + n, twin[1].begin());
        if (mbOn)
        {
            std::array<BandParams, Multiband::bands> neutral;
            for (auto& b : neutral) b.bypass = true;
            multiband.setCrossovers(f1, f2, f3);
            multiband.process(twin[0].data(), twin[1].data(), n, neutral, {});
        }
        if (imgOn)
            imager.process(twin[0].data(), twin[1].data(), n, x1, x2, { 100.f, 100.f, 100.f });

        const int len = (int) dryLine[0].size();
        for (int i = 0; i < n && len > 0; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                std::swap(dry[c][(size_t) i], dryLine[c][(size_t) linePos]);
                std::swap(twin[c][(size_t) i], twinLine[c][(size_t) linePos]);
            }
            if (++linePos == len) linePos = 0;
        }
    }

    // after the chain, with the finished master
    void measure(const float* l, const float* r, int n)
    {
        double d = 0, w = 0;
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double a = kwDry[c].process(dry[c][(size_t) i]), b = kwWet[c].process((c == 0 ? l : r)[i]);
                d += a * a;
                w += b * b;
            }
        }
        if (n == 0 || d / n < 1e-6 || w / n < 1e-9)
            return;
        const double k = std::exp(-n / (3.0 * fs));
        eDry = eDry * k + (d / n) * (1 - k);
        eWet = eWet * k + (w / n) * (1 - k);
        dryLufs = (float) (-0.691 + 10 * std::log10(eDry));
        wetLufs = (float) (-0.691 + 10 * std::log10(eWet));
        matchDb = dryLufs - wetLufs;
    }

    // linear gain that brings the master to the loudness of the input
    float matchGain() const { return std::pow(10.f, matchDb.load() / 20.f); }
    float matchDecibels() const { return matchDb.load(); }
    float inputLufs() const { return dryLufs; }
    float masterLufs() const { return wetLufs; }

    void bypass(float* l, float* r, int n) const
    {
        std::copy(dry[0].begin(), dry[0].begin() + n, l);
        std::copy(dry[1].begin(), dry[1].begin() + n, r);
    }

    void match(float* l, float* r, int n)
    {
        const float target = matchGain(), step = (target - lastGain) / (float) std::max(n, 1);
        for (int i = 0; i < n; ++i)
        {
            lastGain += step;
            l[i] *= lastGain;
            r[i] *= lastGain;
        }
    }

    // what the chain changed; `makeup` (the limiter's Gain) is taken out first, or it would drown everything else
    void delta(float* l, float* r, int n, float makeup) const
    {
        const float inv = 1.f / makeup;
        for (int i = 0; i < n; ++i)
        {
            l[i] = l[i] * inv - twin[0][(size_t) i];
            r[i] = r[i] * inv - twin[1][(size_t) i];
        }
    }

private:
    double fs = 48000, eDry = 0, eWet = 0;
    std::vector<float> dry[2], twin[2], dryLine[2], twinLine[2];
    int linePos = 0;
    Multiband multiband;
    Imager imager;
    KWeighting kwDry[2], kwWet[2];
    std::atomic<float> matchDb { 0.f }, dryLufs { lufsFloor }, wetLufs { lufsFloor };
    float lastGain = 1.f;
};
}
