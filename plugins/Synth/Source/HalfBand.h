#pragma once

#include "../../Shared/Common.h"
#include <vector>

// 2x up/down sampling with a half-band FIR (Kaiser-windowed sinc); two of them in a row make 4x
class HalfBand
{
public:
    explicit HalfBand (int taps = 47)
    {
        const auto n = taps | 1, mid = n / 2;
        const double beta = 8.0;
        auto i0 = [] (double x)   // modified Bessel function of the first kind, order 0
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 32; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };

        coeffs.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const auto t = i - mid;
            const auto sinc = t == 0 ? 0.5 : std::sin (3.14159265358979323846 * t * 0.5) / (3.14159265358979323846 * t);
            const auto r = (double) t / mid;
            coeffs[(size_t) i] = (float) (sinc * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta));
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            upHistory[ch].assign ((size_t) n, 0.0f);
            downHistory[ch].assign ((size_t) n, 0.0f);
        }
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill (upHistory[ch].begin(), upHistory[ch].end(), 0.0f);
            std::fill (downHistory[ch].begin(), downHistory[ch].end(), 0.0f);
            upPos[ch] = downPos[ch] = 0;
        }
    }

    // in: num samples, out: 2 * num samples
    void up (int ch, const float* in, float* out, int num)
    {
        for (int i = 0; i < num; ++i)
        {
            out[2 * i]     = push (upHistory[ch], upPos[ch], in[i] * 2.0f);
            out[2 * i + 1] = push (upHistory[ch], upPos[ch], 0.0f);
        }
    }

    // in: 2 * num samples, out: num samples
    void down (int ch, const float* in, float* out, int num)
    {
        for (int i = 0; i < num; ++i)
        {
            out[i] = push (downHistory[ch], downPos[ch], in[2 * i]);
            push (downHistory[ch], downPos[ch], in[2 * i + 1]);
        }
    }

private:
    // Writes x into the ring and returns the filter output (half the taps are zero and skipped)
    float push (std::vector<float>& h, int& pos, float x)
    {
        const auto n = (int) h.size();
        h[(size_t) pos] = x;
        float y = 0.0f;
        int idx = pos;
        for (int k = 0; k < n; ++k)
        {
            const auto c = coeffs[(size_t) k];
            if (c != 0.0f)
                y += c * h[(size_t) idx];
            if (--idx < 0) idx = n - 1;
        }
        if (++pos >= n) pos = 0;
        return y;
    }

    std::vector<float> coeffs;
    std::vector<float> upHistory[2], downHistory[2];
    int upPos[2] {}, downPos[2] {};
};
