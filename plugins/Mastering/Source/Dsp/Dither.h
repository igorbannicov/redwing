#pragma once
// TPDF dither: rounds to the target word length with triangular noise of +-1 LSB, so the rounding error becomes a steady
// faint hiss instead of distortion that follows the signal. It has to be the very last thing done to the audio.
#include <cmath>
#include <cstdint>

namespace mst
{
class Dither
{
public:
    void process(float* l, float* r, int n, int bits)
    {
        const float scale = (float) (1 << (bits - 1)), step = 1.f / scale;
        for (float* x : { l, r })
            for (int i = 0; i < n; ++i)
            {
                const float noise = next() - next();
                x[i] = std::floor(x[i] * scale + noise + 0.5f) * step;
            }
    }

private:
    float next()   // 0..1, xorshift
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float) (s >> 8) * (1.f / 16777216.f);
    }

    uint32_t s = 0x9e3779b9u;
};
}
