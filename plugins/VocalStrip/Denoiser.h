#pragma once

#include "../Shared/Common.h"
#include "rnnoise.h"

// RNNoise (Xiph, BSD-3) speaks 48 kHz in frames of 480 samples. Denoiser takes audio at the plugin's sample rate in
// blocks of any size, resamples to 48 kHz when it has to, runs the network and gives audio back at the plugin rate.
// The delay is fixed (latency()), so the plugin can line the dry signal up with it.

// Streaming windowed-sinc resampler with a fixed delay of `half` input samples
class Resampler
{
public:
    static constexpr int half = 24, phases = 256;

    void prepare (double inRate, double outRate)
    {
        step = inRate / outRate;
        const auto fc = std::min (1.0, outRate / inRate) * 0.95;   // the cutoff as a fraction of the input's Nyquist
        table.assign ((size_t) (phases + 1) * 2 * half, 0.0f);
        for (int p = 0; p <= phases; ++p)
            for (int k = 0; k < 2 * half; ++k)
            {
                const auto d = (double) (k - half + 1) - (double) p / phases;
                const auto x = d / half;
                const auto window = 0.42 + 0.5 * std::cos (cx::pi * x) + 0.08 * std::cos (2.0 * cx::pi * x);
                const auto arg = cx::pi * fc * d;
                const auto sinc = std::abs (arg) < 1.0e-9 ? 1.0 : std::sin (arg) / arg;
                table[(size_t) p * 2 * half + (size_t) k] = (float) (fc * sinc * window);
            }
        reset();
    }

    void reset()
    {
        buf.assign ((size_t) 2 * half, 0.0f);
        centre = half;
    }

    // Appends the output for `n` input samples to `out`
    void process (const float* in, int n, std::vector<float>& out)
    {
        buf.insert (buf.end(), in, in + n);
        for (;;)
        {
            const auto i0 = (int) centre;
            if (i0 + half >= (int) buf.size())
                break;
            const auto pos = (centre - i0) * phases;
            const auto p0 = (int) pos;
            const auto w = (float) (pos - p0);
            const auto* a = &table[(size_t) p0 * 2 * half];
            const auto* b = a + 2 * half;
            const auto* x = &buf[(size_t) (i0 - half + 1)];
            float sum = 0.0f;
            for (int k = 0; k < 2 * half; ++k)
                sum += x[k] * (a[k] + w * (b[k] - a[k]));
            out.push_back (sum);
            centre += step;
        }
        const auto drop = std::max (0, (int) centre - half + 1);
        buf.erase (buf.begin(), buf.begin() + drop);
        centre -= drop;
    }

private:
    double step = 1.0, centre = half;
    std::vector<float> buf, table;
};

class Denoiser
{
public:
    static constexpr int frame = 480;
    bool bypassModel = false;   // for the offline checks: the network skipped, its two frames of delay kept

    Denoiser() = default;
    Denoiser (const Denoiser&) = delete;
    Denoiser& operator= (const Denoiser&) = delete;
    ~Denoiser() { if (state != nullptr) rnnoise_destroy (state); }

    void prepare (double sr)
    {
        if (state != nullptr)
            rnnoise_destroy (state);
        state = rnnoise_create (nullptr);
        rate = sr;
        resample = std::abs (sr - 48000.0) > 0.5;
        if (resample)
        {
            up.prepare (sr, 48000.0);
            down.prepare (48000.0, sr);
        }
        fifoIn.clear();
        fifoOut48.clear();
        pad = (int) std::ceil (frame * sr / 48000.0) + 2;
        queue.assign ((size_t) pad, 0.0f);
        vad = 0.0f;
        std::fill (&previous[0][0], &previous[0][0] + 2 * frame, 0.0f);
        for (auto* v : { &fifoIn, &fifoOut48, &queue, &scratch })   // no allocation on the audio thread
            v->reserve (1 << 17);
    }

    // Samples the output lags behind the input: the network's own two frames (its overlap and its delayed spectrum), the padding that makes any block size work,
    // and the two resamplers
    int latency() const
    {
        const auto resamplers = resample ? Resampler::half + Resampler::half * rate / 48000.0 : 0.0;
        return cx::roundInt (pad + 2.0 * frame * rate / 48000.0 + resamplers);
    }

    float voiceProbability() const { return vad; }

    void process (const float* in, float* out, int n)
    {
        scratch.clear();
        if (resample)
            up.process (in, n, scratch);
        else
            scratch.assign (in, in + n);
        fifoIn.insert (fifoIn.end(), scratch.begin(), scratch.end());

        size_t used = 0;
        while (fifoIn.size() - used >= (size_t) frame)
        {
            float x[frame], y[frame];
            for (int i = 0; i < frame; ++i)
                x[i] = fifoIn[used + (size_t) i] * 32768.0f;   // the network expects the 16-bit range
            if (bypassModel)
            {
                std::copy (previous[1], previous[1] + frame, y);
                std::copy (previous[0], previous[0] + frame, previous[1]);
                std::copy (x, x + frame, previous[0]);
            }
            else
                vad = rnnoise_process_frame (state, y, x);
            for (int i = 0; i < frame; ++i)
                fifoOut48.push_back (y[(size_t) i] * (1.0f / 32768.0f));
            used += (size_t) frame;
        }
        fifoIn.erase (fifoIn.begin(), fifoIn.begin() + (long) used);

        if (resample)
            down.process (fifoOut48.data(), (int) fifoOut48.size(), queue);
        else
            queue.insert (queue.end(), fifoOut48.begin(), fifoOut48.end());
        fifoOut48.clear();

        const auto available = std::min ((size_t) n, queue.size());
        std::copy (queue.begin(), queue.begin() + (long) available, out);
        std::fill (out + available, out + n, 0.0f);
        queue.erase (queue.begin(), queue.begin() + (long) available);
    }

private:
    DenoiseState* state = nullptr;
    double rate = 48000.0;
    bool resample = false;
    int pad = 0;
    float vad = 0.0f, previous[2][frame] {};
    Resampler up, down;
    std::vector<float> fifoIn, fifoOut48, queue, scratch;
};
