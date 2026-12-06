#pragma once

#include "Common.h"

// The tuner's pitch detector, used by the Tuner plugin: a ring of the latest samples
// (the audio thread writes) and the pitch found in it (YIN, on the message thread by a timer — nothing heavy on the
// audio thread).
class PitchRing
{
public:
    void push (const float* in, int n)
    {
        auto pos = writePos.load();
        for (int i = 0; i < n; ++i)
            ring[(size_t) ((pos + i) & ((int) ring.size() - 1))] = in[i];
        writePos.store ((pos + n) & ((int) ring.size() - 1));
    }

    // The fundamental in Hz from the latest samples, 0 = silence or nothing found
    float detect (double sampleRate)
    {
        if (sampleRate <= 0.0)
            return 0.0f;

        // Periods from 1500 Hz down to 35 Hz (below the bass's low E); the comparison window is one longest period
        const auto tauMin = (int) (sampleRate / 1500.0);
        const auto tauMax = (int) (sampleRate / 35.0);
        const auto size = 2 * tauMax + 2;
        if (size > (int) ring.size())
            return 0.0f;

        window.resize ((size_t) size);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        const auto end = writePos.load();
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = ring[(size_t) ((end - size + i) & ((int) ring.size() - 1))];

        // Too quiet (about -50 dBFS): don't guess
        const auto w = tauMax;
        float energy = 0.0f;
        for (int j = 0; j < w; ++j)
            energy += window[(size_t) j] * window[(size_t) j];
        if (std::sqrt (energy / (float) w) < 0.003f)
            return 0.0f;

        // YIN: the difference function normalised by its running mean
        float sum = 0.0f;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < w; ++j)
            {
                const auto delta = window[(size_t) j] - window[(size_t) (j + tau)];
                d += delta * delta;
            }
            sum += d;
            diff[(size_t) tau] = sum > 0.0f ? d * (float) tau / sum : 1.0f;
        }

        // The first dip below the threshold, then down to its bottom
        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 <= tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        if (best < 0)
            return 0.0f;

        // Parabolic interpolation between neighbours: needed for cent accuracy
        const auto a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const auto denom = a - 2.0f * b + c;
        const auto shift = denom != 0.0f ? 0.5f * (a - c) / denom : 0.0f;
        return (float) sampleRate / ((float) best + shift);
    }

private:
    std::array<float, 16384> ring {};
    std::atomic<int> writePos { 0 };
    std::vector<float> window, diff;
};

// Guitar tunings for the tuner: MIDI note of each of the 6 strings, low to high (69 = A4 = 440 Hz).
struct GuitarTuning
{
    const char* name;
    int notes[6];
};
static constexpr GuitarTuning guitarTunings[] {
    { "Standard", { 40, 45, 50, 55, 59, 64 } },         // E A D G B E
    { "Drop D", { 38, 45, 50, 55, 59, 64 } },           // D A D G B E
    { "Drop C", { 36, 43, 48, 53, 57, 62 } },           // C G C F A D
    { "Half Step Down", { 39, 44, 49, 54, 58, 63 } },   // Eb Ab Db Gb Bb Eb
    { "Open G", { 38, 43, 50, 55, 59, 62 } },           // D G D G B D
    { "Open D", { 38, 45, 50, 54, 57, 62 } },           // D A D F# A D
    { "Open E", { 40, 47, 52, 56, 59, 64 } },           // E B E G# B E
    { "Open A", { 40, 45, 52, 57, 61, 64 } },           // E A E A C# E
    { "DADGAD", { 38, 45, 50, 55, 57, 62 } },           // D A D G A D
};
