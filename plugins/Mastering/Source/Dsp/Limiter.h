#pragma once
// Look-ahead true-peak limiter. The audio is delayed by `latency()` samples; the gain curve is built so that
// every peak (including the 4x oversampled ones) is under the ceiling by the time it leaves the delay line:
//   required gain -> sliding minimum over the look-ahead window (2 samples wider than the average, so the neighbours of
// a peak, which share its inter-sample points, are covered too) -> moving average (smooth attack) -> release follower.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include "TruePeak.h"

namespace mst
{
class Limiter
{
public:
    static constexpr double lookaheadSec = 0.003;
    static constexpr float guardDb = 0.1f;

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        win = std::max(2, (int) std::lround(lookaheadSec * fs));
        delaySamples = win + TruePeak::delay;
        for (auto& d : dl) d.assign((size_t) delaySamples, 0.f);
        cap = win + 4;
        dqVal.assign((size_t) cap, 1.f);
        dqIdx.assign((size_t) cap, 0);
        bx.assign((size_t) win, 1.f);
        setParams(-1.f, 100.f);
        reset();
    }

    int latency() const { return delaySamples; }

    void reset()
    {
        for (auto& d : dl) std::fill(d.begin(), d.end(), 0.f);
        dlPos = 0;
        dqHead = 0;
        dqCount = 0;
        t = 0;
        std::fill(bx.begin(), bx.end(), 1.f);
        bxPos = 0;
        bxSum = win;
        env = 1.f;
        tp[0].reset();
        tp[1].reset();
    }

    void setParams(float ceilingDb, float releaseMs)
    {
        ceiling = std::pow(10.f, (ceilingDb - guardDb) / 20.f);   // the guard covers what the detector's filter cannot see near Nyquist
        relCoef = std::exp(-1.f / (std::max(releaseMs, 1.f) * 0.001f * (float) fs));
    }

    void setEnabled(bool on) { enabled = on; }

    void process(float* l, float* r, int n)
    {
        float minEnv = 1.f;
        for (int i = 0; i < n; ++i)
        {
            const float xl = l[i], xr = r[i];
            const float peak = std::max(tp[0].push(xl), tp[1].push(xr));
            const float need = peak > ceiling ? ceiling / peak : 1.f;

            while (dqCount > 0 && dqVal[(size_t) ((dqHead + dqCount - 1) % cap)] >= need)
                --dqCount;
            const int back = (dqHead + dqCount) % cap;
            dqVal[(size_t) back] = need;
            dqIdx[(size_t) back] = t;
            ++dqCount;
            while (dqIdx[(size_t) dqHead] <= t - win - 2)
            {
                dqHead = (dqHead + 1) % cap;
                --dqCount;
            }
            const float gmin = dqVal[(size_t) dqHead];

            bxSum += (double) gmin - bx[(size_t) bxPos];
            bx[(size_t) bxPos] = gmin;
            if (++bxPos == win) bxPos = 0;
            const float smooth = (float) (bxSum / win);

            env = smooth < env ? smooth : smooth + (env - smooth) * relCoef;

            const float ol = dl[0][(size_t) dlPos], orr = dl[1][(size_t) dlPos];
            dl[0][(size_t) dlPos] = xl;
            dl[1][(size_t) dlPos] = xr;
            if (++dlPos == delaySamples) dlPos = 0;

            const float g = enabled ? env : 1.f;
            l[i] = ol * g;
            r[i] = orr * g;
            minEnv = std::min(minEnv, g);
            ++t;
        }
        const float red = -20.f * std::log10(std::max(minEnv, 1e-6f));
        peakReduction = std::max(peakReduction.load(), red);
    }

    // largest reduction (positive dB) since the last call; for the UI
    float takeReduction() { return peakReduction.exchange(0.f); }

private:
    double fs = 48000;
    int win = 144, delaySamples = 152, cap = 146;
    TruePeak tp[2];
    std::vector<float> dl[2];
    int dlPos = 0;
    std::vector<float> dqVal, bx;
    std::vector<int64_t> dqIdx;
    int dqHead = 0, dqCount = 0, bxPos = 0;
    int64_t t = 0;
    double bxSum = 0;
    float env = 1.f, ceiling = 0.891f, relCoef = 0.999f;
    bool enabled = true;
    std::atomic<float> peakReduction { 0.f };
};
}
