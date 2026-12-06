#pragma once

#include <algorithm>
#include <cmath>

namespace daw
{
constexpr int numFadeShapes = 7;

// The gain of a fade at x = 0 (silent end) .. 1 (full level end). Shape 0 is linear; a fade that is half of an automatic
// crossfade uses an equal-power curve while its shape is 0. The others bend the curve: fast start (1, 2), slow start (3, 4),
// and two S curves (5, 6).
inline float fadeGain (int shape, float x, bool crossfade = false)
{
    x = std::clamp (x, 0.0f, 1.0f);
    switch (shape)
    {
        case 1: return 1.0f - (1.0f - x) * (1.0f - x);
        case 2: return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x);
        case 3: return x * x;
        case 4: return x * x * x;
        case 5: return x * x * (3.0f - 2.0f * x);
        case 6: return x * x * x * (x * (6.0f * x - 15.0f) + 10.0f);
        default: return crossfade ? std::sin (x * 1.5707963f) : x;
    }
}

// A "low pass fade" also closes a low-pass filter as the level drops: x = 1 is open, x = 0 is nearly closed
inline float lowPassCutoffHz (float x, float sampleRate)
{
    return std::min (0.45f * sampleRate, 150.0f * std::pow (133.3f, std::clamp (x, 0.0f, 1.0f)));
}
}
