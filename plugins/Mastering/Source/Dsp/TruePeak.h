#pragma once
// 8x oversampled peak detector (Hann-windowed sinc, polyphase FIR; flat to within 0.1 dB up to 0.45 fs), as BS.1770 asks for a true-peak meter.
// push() takes one sample and returns the largest |value| among the 8 interpolated points around it.
#include <array>
#include <cmath>

namespace mst
{
class TruePeak
{
public:
    static constexpr int half = 32;              // input samples either side of the interpolated point
    static constexpr int delay = half;           // group delay in input samples
    static constexpr int taps = 2 * half;
    static constexpr int os = 8;                 // 4x can miss a peak by up to 0.7 dB; 8x leaves about 0.1 dB

    TruePeak() { buildTable(); }

    void reset() { hist.fill(0.f); pos = 0; }

    float push(float x)
    {
        pos = (pos + 1) & mask;
        hist[(size_t) pos] = x;
        // taps outside, phases inside: the 8 sums are independent, so the compiler can run them side by side (SIMD)
        float acc[os] = {};
        for (int j = 0; j <= taps; ++j)
        {
            const float h = hist[(size_t) ((pos - j) & mask)];
            const float* c = coef[(size_t) j].data();
            for (int p = 0; p < os; ++p)
                acc[p] += c[p] * h;
        }
        float peak = 0.f;
        for (int p = 0; p < os; ++p)
            peak = std::max(peak, std::abs(acc[p]));
        return peak;
    }

private:
    static constexpr int mask = 127;

    static const std::array<std::array<float, taps + 1>, os>& table()
    {
        static const auto t = []
        {
            constexpr double pi = 3.14159265358979323846;
            const int n = os * taps + 1, centre = os * half;
            std::array<std::array<float, taps + 1>, os> c {};
            for (int p = 0; p < os; ++p)
            {
                double sum = 0;
                std::array<double, taps + 1> v {};
                for (int j = 0; j <= taps; ++j)
                {
                    const int m = os * j + p;
                    if (m >= n) continue;
                    const double x = (double) (m - centre) / os;
                    const double s = std::abs(x) < 1e-12 ? 1.0 : std::sin(pi * x) / (pi * x);
                    const double w = 0.5 - 0.5 * std::cos(2 * pi * m / (n - 1));
                    v[(size_t) j] = s * w;
                    sum += v[(size_t) j];
                }
                for (int j = 0; j <= taps; ++j)
                    c[(size_t) p][(size_t) j] = (float) (v[(size_t) j] / sum);   // unity gain at DC in every phase
            }
            return c;
        }();
        return t;
    }

    void buildTable()
    {
        for (int p = 0; p < os; ++p)
            for (int j = 0; j <= taps; ++j)
                coef[(size_t) j][(size_t) p] = table()[(size_t) p][(size_t) j];
    }

    std::array<std::array<float, os>, taps + 1> coef {};   // [tap][phase]
    std::array<float, 128> hist {};
    int pos = 0;
};
}
