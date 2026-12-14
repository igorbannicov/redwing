#pragma once

#include "../../Shared/Common.h"
#include <complex>

// Radix-2 FFT for the wavetable builder and the spectrum display (not on the audio thread).
// Real transforms use the packed layout [re0, im0, re1, im1, ... re(N/2), im(N/2)] in a buffer of 2N floats;
// the inverse is scaled by 1/N, so forward + inverse gives the input back.
class Fft
{
public:
    explicit Fft (int order) : size (1 << order), work ((size_t) size)
    {
        twiddle.resize ((size_t) size / 2);
        for (int i = 0; i < size / 2; ++i)
            twiddle[(size_t) i] = std::polar (1.0, -2.0 * 3.14159265358979323846 * i / size);
    }

    int getSize() const { return size; }

    // data: N real samples in, N/2 + 1 complex bins out (2N floats of room)
    void realForward (float* data)
    {
        for (int i = 0; i < size; ++i)
            work[(size_t) i] = { data[i], 0.0 };
        transform (false);
        for (int k = 0; k <= size / 2; ++k)
        {
            data[2 * k] = (float) work[(size_t) k].real();
            data[2 * k + 1] = (float) work[(size_t) k].imag();
        }
    }

    // data: N/2 + 1 complex bins in (the rest of the spectrum is their mirror), N real samples out
    void realInverse (float* data)
    {
        for (int k = 0; k <= size / 2; ++k)
            work[(size_t) k] = { data[2 * k], data[2 * k + 1] };
        for (int k = size / 2 + 1; k < size; ++k)
            work[(size_t) k] = std::conj (work[(size_t) (size - k)]);
        transform (true);
        for (int i = 0; i < size; ++i)
            data[i] = (float) (work[(size_t) i].real() / size);
    }

    // data: N real samples in, the magnitude of bins 0..N/2 out
    void magnitudes (float* data)
    {
        realForward (data);
        for (int k = 0; k <= size / 2; ++k)
            data[k] = std::hypot (data[2 * k], data[2 * k + 1]);
    }

private:
    void transform (bool inverse)
    {
        // Bit-reversed order, then butterflies
        for (int i = 1, j = 0; i < size; ++i)
        {
            int bit = size >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (work[(size_t) i], work[(size_t) j]);
        }

        for (int len = 2; len <= size; len <<= 1)
        {
            const int step = size / len;
            for (int i = 0; i < size; i += len)
                for (int k = 0; k < len / 2; ++k)
                {
                    auto w = twiddle[(size_t) (k * step)];
                    if (inverse) w = std::conj (w);
                    const auto u = work[(size_t) (i + k)];
                    const auto v = work[(size_t) (i + k + len / 2)] * w;
                    work[(size_t) (i + k)] = u + v;
                    work[(size_t) (i + k + len / 2)] = u - v;
                }
        }
    }

    int size;
    std::vector<std::complex<double>> work, twiddle;
};
