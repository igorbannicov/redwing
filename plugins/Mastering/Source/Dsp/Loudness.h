#pragma once
// ITU-R BS.1770-4 / EBU R128 loudness: momentary (400 ms), short-term (3 s), integrated (gated).
// Everything is allocation-free, so it can run on the audio thread; results are read from any thread.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include "Biquad.h"

namespace mst
{
constexpr float lufsFloor = -200.f;   // "no signal yet"

// K-weighting: a high shelf (head) followed by a 38 Hz high-pass (RLB), computed for any sample rate.
struct KWeighting
{
    Biquad shelf, hp;

    void prepare(double fs)
    {
        constexpr double pi = 3.14159265358979323846;
        {
            const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan(pi * f0 / fs), vh = std::pow(10.0, g / 20.0), vb = std::pow(vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            shelf.b0 = (vh + vb * k / q + k * k) / a0;
            shelf.b1 = 2.0 * (k * k - vh) / a0;
            shelf.b2 = (vh - vb * k / q + k * k) / a0;
            shelf.a1 = 2.0 * (k * k - 1.0) / a0;
            shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan(pi * f0 / fs);
            const double a0 = 1.0 + k / q + k * k;
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
            hp.a1 = 2.0 * (k * k - 1.0) / a0;
            hp.a2 = (1.0 - k / q + k * k) / a0;
        }
        reset();
    }
    void reset() { shelf.reset(); hp.reset(); }
    double process(double x) { return hp.process(shelf.process(x)); }
};

class LoudnessMeter
{
public:
    void prepare(double fs)
    {
        blockLen = (int) std::lround(fs * 0.1);
        kw[0].prepare(fs);
        kw[1].prepare(fs);
        reset();
    }

    void reset()
    {
        kw[0].reset();
        kw[1].reset();
        acc = 0;
        accN = 0;
        blocks = 0;
        ring.fill(0.0);
        hist.fill(0);
        mom = shortTerm = integ = lufsFloor;
    }

    void process(const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = kw[0].process(l[i]), b = kw[1].process(r[i]);
            acc += a * a + b * b;
            if (++accN >= blockLen)
                endBlock();
        }
    }

    float momentary() const { return mom.load(std::memory_order_relaxed); }
    float shortTermLufs() const { return shortTerm.load(std::memory_order_relaxed); }
    float integrated() const { return integ.load(std::memory_order_relaxed); }

private:
    static constexpr int bins = 800;                 // 0.1 LU bins from -70 to +10 LUFS
    static constexpr double binStep = 0.1, binLo = -70.0;

    static double toLufs(double e) { return e > 1e-12 ? -0.691 + 10.0 * std::log10(e) : (double) lufsFloor; }
    static double binLufs(int i) { return binLo + (i + 0.5) * binStep; }

    void endBlock()
    {
        ring[blocks % 30] = acc / accN;
        ++blocks;
        acc = 0;
        accN = 0;

        if (blocks >= 4)
        {
            double e = 0;
            for (uint64_t k = 1; k <= 4; ++k)
                e += ring[(blocks - k) % 30];
            const double l = toLufs(e / 4);
            mom = (float) l;
            if (l >= binLo)
                ++hist[(size_t) std::clamp((int) ((l - binLo) / binStep), 0, bins - 1)];
            updateIntegrated();
        }
        if (blocks >= 30)
        {
            double e = 0;
            for (double v : ring) e += v;
            shortTerm = (float) toLufs(e / 30);
        }
    }

    void updateIntegrated()
    {
        double sum = 0;
        uint64_t cnt = 0;
        for (int i = 0; i < bins; ++i)
        {
            sum += hist[(size_t) i] * std::pow(10.0, (binLufs(i) + 0.691) / 10.0);
            cnt += hist[(size_t) i];
        }
        if (cnt == 0) { integ = lufsFloor; return; }

        const double rel = toLufs(sum / (double) cnt) - 10.0;
        const int from = std::clamp((int) std::ceil((rel - binLo) / binStep - 0.5), 0, bins - 1);
        sum = 0;
        cnt = 0;
        for (int i = from; i < bins; ++i)
        {
            sum += hist[(size_t) i] * std::pow(10.0, (binLufs(i) + 0.691) / 10.0);
            cnt += hist[(size_t) i];
        }
        integ = cnt ? (float) toLufs(sum / (double) cnt) : lufsFloor;
    }

    KWeighting kw[2];
    int blockLen = 4800, accN = 0;
    double acc = 0;
    uint64_t blocks = 0;
    std::array<double, 30> ring {};
    std::array<uint32_t, bins> hist {};
    std::atomic<float> mom { lufsFloor }, shortTerm { lufsFloor }, integ { lufsFloor };
};
}
