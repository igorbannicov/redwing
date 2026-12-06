#pragma once

#include "../Shared/Dsp.h"

// The classic noise reduction: a spectral gate. The signal is cut into overlapping frames (1024 samples, hop 256, sqrt-Hann
// windows), every frequency bin gets a gain from how far its power stands above the noise floor, and the frames are added
// back. The floor is followed per bin by tracking the minimum of the smoothed power (it creeps up slowly, so changing noise
// is picked up), no noise sample needed. Works at any sample rate; the delay is fixed (latency()).
class SpectralDenoiser
{
public:
    static constexpr int order = 10, size = 1 << order, hop = size / 4, bins = size / 2 + 1;

    SpectralDenoiser() : fft (order)
    {
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (2.0 * cx::pi * i / size));
    }

    void prepare()
    {
        fifoIn.clear();
        queue.assign ((size_t) size, 0.0f);   // the padding: sample t can only leave once its last frame is in
        ola.fill (0.0f);
        fast.fill (0.0f);
        slow.fill (0.0f);
        noise.fill (0.0f);
        smoothGain.fill (1.0f);
        learned = false;
        for (auto* v : { &fifoIn, &queue })
            v->reserve (1 << 16);
    }

    int latency() const { return size; }

    void process (const float* in, float* out, int n)
    {
        fifoIn.insert (fifoIn.end(), in, in + n);
        size_t used = 0;
        while (fifoIn.size() - used >= (size_t) size)
        {
            frame (&fifoIn[used]);
            used += (size_t) hop;
        }
        fifoIn.erase (fifoIn.begin(), fifoIn.begin() + (long) used);

        const auto available = std::min ((size_t) n, queue.size());
        std::copy (queue.begin(), queue.begin() + (long) available, out);
        std::fill (out + available, out + n, 0.0f);
        queue.erase (queue.begin(), queue.begin() + (long) available);
    }

private:
    void frame (const float* x)
    {
        for (int i = 0; i < size; ++i)
            spectrum[(size_t) i] = { x[i] * window[(size_t) i], 0.0f };
        fft.perform (spectrum.data(), spectrum.data(), false);

        // Subtract 2.2x the noise floor, never cutting a bin by more than 18 dB
        constexpr float over = 2.2f, floorGain = 0.126f;
        for (int k = 0; k < bins; ++k)
        {
            const auto power = std::norm (spectrum[(size_t) k]) + 1.0e-14f;
            fast[(size_t) k] = learned ? 0.5f * fast[(size_t) k] + 0.5f * power : power;
            slow[(size_t) k] = learned ? 0.9f * slow[(size_t) k] + 0.1f * power : power;
            noise[(size_t) k] = ! learned || slow[(size_t) k] < noise[(size_t) k] ? slow[(size_t) k] : noise[(size_t) k] * 1.003f;
            const auto estimate = 2.0f * noise[(size_t) k];   // the minimum of a smoothed power sits below its mean
            gain[(size_t) k] = std::max (floorGain, 1.0f - over * estimate / fast[(size_t) k]);
        }
        learned = true;
        for (int k = 0; k < bins; ++k)
        {
            const auto neighbours = 0.25f * (gain[(size_t) std::max (0, k - 1)] + gain[(size_t) std::min (bins - 1, k + 1)]) + 0.5f * gain[(size_t) k];
            auto& s = smoothGain[(size_t) k];
            s = neighbours > s ? neighbours : 0.6f * s + 0.4f * neighbours;   // opens at once, closes over a few frames
        }
        for (int k = 0; k < size; ++k)
            spectrum[(size_t) k] *= smoothGain[(size_t) (k < bins ? k : size - k)];

        fft.perform (spectrum.data(), spectrum.data(), true);
        for (int i = 0; i < size; ++i)
            ola[(size_t) i] += spectrum[(size_t) i].real() * window[(size_t) i] * 0.5f;   // sqrt-Hann twice at 75 % overlap sums to 2
        queue.insert (queue.end(), ola.begin(), ola.begin() + hop);
        std::copy (ola.begin() + hop, ola.end(), ola.begin());
        std::fill (ola.end() - hop, ola.end(), 0.0f);
    }

    dsp::Fft fft;
    std::array<float, size> window {}, ola {};
    std::array<float, bins> fast {}, slow {}, noise {}, gain {}, smoothGain {};
    std::array<dsp::Fft::Complex, size> spectrum {};
    std::vector<float> fifoIn, queue;
    bool learned = false;
};
