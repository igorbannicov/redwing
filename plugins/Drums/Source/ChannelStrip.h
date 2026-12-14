#pragma once

#include "../../Shared/Common.h"

// Mixer channel processing, as on a drum console: a 3-band EQ (low shelf 100 Hz, bell 800 Hz, high shelf 6 kHz,
// +-12 dB) and a one-knob compressor per mic, and the stereo "glue" compressor on the main output.
// No allocation, no locks: runs on the audio thread. Flat EQ and Comp at 0 cost nothing.
namespace Strip
{
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        float process (float x)
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void set (float n0, float n1, float n2, float d0, float d1, float d2)
        {
            b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
        }
    };

    class Eq
    {
    public:
        void prepare (double sr)
        {
            sampleRate = (float) sr;
            for (auto& b : bands)
                b = {};
            current = { 0.0f, 0.0f, 0.0f };
        }

        // Gains in dB glide to the knobs (~10 ms), so turning them doesn't click
        void process (float* data, int num, float lowDb, float midDb, float highDb)
        {
            const std::array<float, 3> target { lowDb, midDb, highDb };
            if (target == std::array<float, 3> {} && current == target)
                return;

            for (int start = 0; start < num; start += 32)
            {
                const auto len = std::min (32, num - start);
                for (int k = 0; k < 3; ++k)
                {
                    current[(size_t) k] += (target[(size_t) k] - current[(size_t) k]) * std::min (1.0f, (float) len / (0.01f * sampleRate));
                    if (std::abs (target[(size_t) k] - current[(size_t) k]) < 0.01f)
                        current[(size_t) k] = target[(size_t) k];
                }
                setCoefficients();

                auto* d = data + start;
                for (int i = 0; i < len; ++i)
                    d[i] = bands[2].process (bands[1].process (bands[0].process (d[i])));
            }
        }

    private:
        // RBJ cookbook: shelves with slope 1, the bell with Q 0.9
        void setCoefficients()
        {
            auto shelf = [this] (Biquad& b, float hz, float db, bool high)
            {
                const auto A = std::pow (10.0f, db / 40.0f), w = cx::twoPi * hz / sampleRate;
                const auto c = std::cos (w), sq = std::sqrt (A) * std::sin (w) * cx::sqrt2;
                const auto s = high ? -1.0f : 1.0f;
                b.set (A * ((A + 1) - s * (A - 1) * c + sq), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - sq),
                       (A + 1) + s * (A - 1) * c + sq, -s * 2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - sq);
            };
            shelf (bands[0], 100.0f, current[0], false);
            shelf (bands[2], 6000.0f, current[2], true);

            const auto A = std::pow (10.0f, current[1] / 40.0f), w = cx::twoPi * 800.0f / sampleRate;
            const auto al = std::sin (w) / (2.0f * 0.9f), c = std::cos (w);
            bands[1].set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        }

        Biquad bands[3];
        std::array<float, 3> current {};
        float sampleRate = 48000.0f;
    };

    // Feed-forward compressor driven by one Amount knob (0..1): more Amount = lower threshold, higher ratio, and a
    // quarter of the full reduction back as makeup gain, so turning it up thickens the sound without dropping the
    // level (more makeup would blow up the attack that slips through before the compressor grabs).
    class Compressor
    {
    public:
        Compressor (float attackMs, float releaseMs, float maxThresholdDb, float maxRatio)
            : attackTime (attackMs), releaseTime (releaseMs), thresholdRange (maxThresholdDb), ratioRange (maxRatio) {}

        void prepare (double sr)
        {
            attack = std::exp (-1.0f / (attackTime * 0.001f * (float) sr));
            release = std::exp (-1.0f / (releaseTime * 0.001f * (float) sr));
            envelope = 0.0f;
            gain = 1.0f;
        }

        // Mono, or stereo with one gain for both sides (right may be nullptr)
        void process (float* left, float* right, int num, float amount)
        {
            if (amount <= 0.0f && gain == 1.0f)
            {
                envelope = 0.0f;
                return;
            }

            const auto threshold = -thresholdRange * amount;                 // dB
            const auto slope = 1.0f - 1.0f / (1.0f + (ratioRange - 1.0f) * amount);
            const auto makeup = -threshold * slope * 0.25f;

            for (int i = 0; i < num; ++i)
            {
                const auto in = right != nullptr ? std::max (std::abs (left[i]), std::abs (right[i])) : std::abs (left[i]);
                envelope = in > envelope ? attack * envelope + (1.0f - attack) * in : release * envelope + (1.0f - release) * in;

                if ((i & 7) == 0)   // the gain curve every 8 samples is plenty
                {
                    const auto levelDb = cx::gainToDb (envelope, -100.0f);
                    const auto over = std::max (0.0f, levelDb - threshold);
                    gain = amount > 0.0f ? cx::dbToGain (makeup - over * slope) : 1.0f;
                }

                left[i] *= gain;
                if (right != nullptr)
                    right[i] *= gain;
            }
        }

    private:
        const float attackTime, releaseTime, thresholdRange, ratioRange;
        float attack = 0.0f, release = 0.0f, envelope = 0.0f, gain = 1.0f;
    };
}
