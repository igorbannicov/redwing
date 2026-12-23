#pragma once

#include "Common.h"
#include <complex>
#include <xmmintrin.h>

// DSP building blocks for the effect plugins, written to behave like the JUCE classes the plugins used before
// (same formulas and smoothing), without any framework.
namespace dsp
{
    // While it lives, numbers too small to matter count as zero (like juce::ScopedNoDenormals): decaying filters and
    // tails otherwise reach denormals, which the CPU handles very slowly
    struct NoDenormals
    {
        NoDenormals() : saved (_mm_getcsr()) { _mm_setcsr (saved | 0x8040); }   // flush-to-zero, denormals-are-zero
        ~NoDenormals() { _mm_setcsr (saved); }
        NoDenormals (const NoDenormals&) = delete;
        NoDenormals& operator= (const NoDenormals&) = delete;

    private:
        unsigned saved;
    };

    // Linear ramp to a new value over a set time (like juce::SmoothedValue): getNext() steps first, then returns
    struct Smoothed
    {
        void reset (double sampleRate, double rampSeconds) { steps = std::max (0, (int) std::floor (rampSeconds * sampleRate)); countdown = 0; current = target; }
        void setCurrentAndTarget (float v) { current = target = v; countdown = 0; }
        void setTarget (float v)
        {
            if (v == target)
                return;
            if (steps <= 0) { setCurrentAndTarget (v); return; }
            target = v;
            countdown = steps;
            step = (target - current) / (float) countdown;
        }
        float getNext()
        {
            if (countdown <= 0)
                return target;
            --countdown;
            current = countdown == 0 ? target : current + step;
            return current;
        }
        bool isSmoothing() const { return countdown > 0; }
        float getCurrent() const { return current; }

    private:
        float current = 0.0f, target = 0.0f, step = 0.0f;
        int steps = 0, countdown = 0;
    };

    // Ramp in the log domain (like juce::SmoothedValue<..., Multiplicative>), for frequencies
    struct SmoothedMultiplicative
    {
        void reset (double sampleRate, double rampSeconds) { steps = std::max (0, (int) std::floor (rampSeconds * sampleRate)); countdown = 0; current = target; }
        void setCurrentAndTarget (float v) { current = target = v; countdown = 0; }
        void setTarget (float v)
        {
            if (v == target)
                return;
            if (steps <= 0 || current <= 0.0f || v <= 0.0f) { setCurrentAndTarget (v); return; }
            target = v;
            countdown = steps;
            step = std::exp ((std::log (std::abs (target)) - std::log (std::abs (current))) / (float) countdown);
        }
        float getNext()
        {
            if (countdown <= 0)
                return target;
            --countdown;
            current = countdown == 0 ? target : current * step;
            return current;
        }
        bool isSmoothing() const { return countdown > 0; }
        float getCurrent() const { return current; }

    private:
        float current = 1.0f, target = 1.0f, step = 1.0f;
        int steps = 0, countdown = 0;
    };

    // Gain in dB with a ramp (like juce::dsp::Gain)
    struct Gain
    {
        void prepare (double sampleRate, double rampSeconds) { gain.reset (sampleRate, rampSeconds); }
        void setDecibels (float db) { gain.setTarget (cx::dbToGain (db)); }
        void setDecibelsNow (float db) { gain.setCurrentAndTarget (cx::dbToGain (db)); }
        void process (float* x, int n) { for (int i = 0; i < n; ++i) x[i] *= gain.getNext(); }

    private:
        Smoothed gain;
    };

    // The ring `line`, whose next write is at `writePos`, `delaySamples` back, between two samples
    inline float tapBetween (const std::vector<float>& line, int writePos, float delaySamples)
    {
        const auto size = (int) line.size();
        const auto d = cx::clamp (1.0f, (float) size - 3.0f, delaySamples);
        const auto whole = (int) d;
        const auto frac = d - (float) whole;
        auto read = [&] (int back) { return line[(size_t) ((writePos - back + 2 * size) % size)]; };
        return read (whole) * (1.0f - frac) + read (whole + 1) * frac;
    }

    // Biquad in transposed direct form II with the JUCE (RBJ cookbook) coefficient recipes
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;

        void reset() { s1 = s2 = 0; }
        void copyCoefficients (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
        float process (float x)
        {
            const auto y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            return y;
        }
        void process (float* x, int n) { for (int i = 0; i < n; ++i) x[i] = process (x[i]); }

        void set (double n0, double n1, double n2, double d0, double d1, double d2)
        {
            b0 = (float) (n0 / d0); b1 = (float) (n1 / d0); b2 = (float) (n2 / d0); a1 = (float) (d1 / d0); a2 = (float) (d2 / d0);
        }

        void makePeak (double sr, double f, double q, double gainFactor)
        {
            const auto A = std::sqrt (std::max (0.0, gainFactor));
            const auto omega = 2.0 * cx::pi * std::max (f, 2.0) / sr;
            const auto alpha = std::sin (omega) / (q * 2.0), c2 = -2.0 * std::cos (omega);
            set (1.0 + alpha * A, c2, 1.0 - alpha * A, 1.0 + alpha / A, c2, 1.0 - alpha / A);
        }

        void makeLowPass (double sr, double f, double q)
        {
            const auto omega = 2.0 * cx::pi * std::max (f, 2.0) / sr, c = std::cos (omega);
            const auto alpha = std::sin (omega) / (q * 2.0);
            set ((1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
        }

        void makeHighPass (double sr, double f, double q)
        {
            const auto omega = 2.0 * cx::pi * std::max (f, 2.0) / sr, c = std::cos (omega);
            const auto alpha = std::sin (omega) / (q * 2.0);
            set ((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
        }

        void makeLowShelf (double sr, double f, double q, double gainFactor)
        {
            const auto A = std::sqrt (std::max (0.0, gainFactor)), am = A - 1.0, ap = A + 1.0;
            const auto omega = 2.0 * cx::pi * std::max (f, 2.0) / sr, c = std::cos (omega);
            const auto beta = std::sin (omega) * std::sqrt (A) / q, amc = am * c;
            set (A * (ap - amc + beta), A * 2.0 * (am - ap * c), A * (ap - amc - beta), ap + amc + beta, -2.0 * (am + ap * c), ap + amc - beta);
        }

        void makeHighShelf (double sr, double f, double q, double gainFactor)
        {
            const auto A = std::sqrt (std::max (0.0, gainFactor)), am = A - 1.0, ap = A + 1.0;
            const auto omega = 2.0 * cx::pi * std::max (f, 2.0) / sr, c = std::cos (omega);
            const auto beta = std::sin (omega) * std::sqrt (A) / q, amc = am * c;
            set (A * (ap + amc + beta), A * -2.0 * (am + ap * c), A * (ap + amc - beta), ap - amc + beta, 2.0 * (am - ap * c), ap - amc - beta);
        }
    };

    // One-pole TPT filter (like juce::dsp::FirstOrderTPTFilter)
    struct OnePole
    {
        bool highPass = false;
        void prepare (double sr) { sampleRate = sr; s = 0; setCutoff (cutoff); }
        void reset() { s = 0; }
        void setCutoff (float hz)
        {
            cutoff = hz;
            const auto g = (float) std::tan (cx::pi * hz / sampleRate);
            G = g / (1.0f + g);
        }
        float process (float x)
        {
            const auto v = G * (x - s);
            const auto y = v + s;
            s = y + v;
            return highPass ? x - y : y;
        }

    private:
        double sampleRate = 44100.0;
        float cutoff = 1000.0f, G = 0.0f, s = 0.0f;
    };

    // State variable TPT filter (like juce::dsp::StateVariableTPTFilter), 12 dB/oct
    struct Svf
    {
        enum Type { lowpass, bandpass, highpass };
        Type type = lowpass;

        void prepare (double sr) { sampleRate = sr; reset(); update(); }
        void reset() { s1 = s2 = 0; }
        void setCutoff (float hz) { cutoff = hz; update(); }
        void setResonance (float q) { resonance = q; update(); }
        float process (float x)
        {
            const auto yHP = h * (x - s1 * (g + R2) - s2);
            const auto yBP = yHP * g + s1;
            s1 = yHP * g + yBP;
            const auto yLP = yBP * g + s2;
            s2 = yBP * g + yLP;
            return type == lowpass ? yLP : type == bandpass ? yBP : yHP;
        }

    private:
        void update()
        {
            g = (float) std::tan (cx::pi * cutoff / sampleRate);
            R2 = 1.0f / resonance;
            h = 1.0f / (1.0f + R2 * g + g * g);
        }

        double sampleRate = 44100.0;
        float cutoff = 1000.0f, resonance = 0.707f, g = 0, R2 = 0, h = 0, s1 = 0, s2 = 0;
    };

    // A delay of up to `maxDelay` samples for one channel; nothing is allocated after prepare(). A delay of 0 passes the sound
    // through. A new length empties the line, unless `clear` is false: then what is in it stays and the sound jumps.
    // For lookahead (delay the sound, look at its future in the undelayed copy) and for lining the dry sound up with a latency.
    struct DelayLine
    {
        void prepare (int maxDelay) { buffer.assign ((size_t) maxDelay + 1, 0.0f); samples = write = 0; }
        int length() const { return samples; }
        void setLength (int length, bool clear = true)
        {
            samples = cx::clamp (0, (int) buffer.size() - 1, length);
            if (clear)
            {
                std::fill (buffer.begin(), buffer.end(), 0.0f);
                write = 0;
            }
        }
        float process (float x)
        {
            if (samples == 0)
                return x;
            const auto size = (int) buffer.size();
            buffer[(size_t) write] = x;
            const auto read = write >= samples ? write - samples : write - samples + size;
            write = write + 1 < size ? write + 1 : 0;
            return buffer[(size_t) read];
        }
        void process (float* x, int n) { for (int i = 0; i < n; ++i) x[i] = process (x[i]); }

    private:
        std::vector<float> buffer;
        int samples = 0, write = 0;
    };

    // The largest of the last `window` values (the current one too), one value in, one out, constant time per value
    // (a queue that keeps only the values that can still become the largest). Nothing is allocated after prepare().
    struct SlidingMax
    {
        void prepare (int maxWindow)
        {
            values.assign ((size_t) maxWindow + 2, 0.0f);
            times.assign (values.size(), 0);
            window = 1;
            reset();
        }
        void setWindow (int samples) { window = cx::clamp (1, (int) values.size() - 2, samples); }
        void reset() { front = count = 0; now = 0; }
        float process (float x)
        {
            const auto size = (int) values.size();
            while (count > 0 && values[(size_t) ((front + count - 1) % size)] <= x)
                --count;
            const auto slot = (size_t) ((front + count) % size);
            values[slot] = x;
            times[slot] = now;
            ++count;
            while (times[(size_t) front] <= now - window)
            {
                front = (front + 1) % size;
                --count;
            }
            ++now;
            return values[(size_t) front];
        }

    private:
        std::vector<float> values;
        std::vector<std::int64_t> times;
        int window = 1, front = 0, count = 0;
        std::int64_t now = 0;
    };

    // Envelope follower with attack and release (like juce::dsp::BallisticsFilter), peak or RMS
    struct Ballistics
    {
        bool rms = false;
        void prepare (double sr) { expFactor = -2.0 * cx::pi * 1000.0 / sr; reset(); setAttack (attackMs); setRelease (releaseMs); }
        void reset() { y = 0; }
        void setAttack (float ms)  { attackMs = ms; cteAT = cte (ms); }
        void setRelease (float ms) { releaseMs = ms; cteRL = cte (ms); }
        float process (float x)
        {
            x = rms ? x * x : std::abs (x);
            const auto c = x > y ? cteAT : cteRL;
            y = x + c * (y - x);
            return rms ? std::sqrt (y) : y;
        }

    private:
        float cte (float ms) const { return ms < 1.0e-3f ? 0.0f : (float) std::exp (expFactor / ms); }
        double expFactor = 0.0;
        float attackMs = 1.0f, releaseMs = 100.0f, cteAT = 0, cteRL = 0, y = 0;
    };

    // Noise gate (like juce::dsp::NoiseGate): an RMS detector then an attack/release envelope; below the threshold the
    // gain follows (envelope / threshold) ^ (ratio - 1)
    struct NoiseGate
    {
        void prepare (double sr)
        {
            rmsDetector.rms = true;
            rmsDetector.prepare (sr);
            rmsDetector.setAttack (0.0f);
            rmsDetector.setRelease (50.0f);
            envelope.prepare (sr);
        }
        void set (float thresholdDb, float ratioIn, float attackMs, float releaseMs)
        {
            threshold = cx::dbToGain (thresholdDb);
            thresholdInverse = 1.0f / threshold;
            ratio = ratioIn;
            envelope.setAttack (attackMs);
            envelope.setRelease (releaseMs);
        }
        float process (float x)
        {
            auto env = rmsDetector.process (x);
            env = envelope.process (env);
            const auto gain = env > threshold ? 1.0f : std::pow (env * thresholdInverse, ratio - 1.0f);
            return gain * x;
        }

    private:
        Ballistics rmsDetector, envelope;
        float threshold = 1.0f, thresholdInverse = 1.0f, ratio = 10.0f;
    };

    // Complex radix-2 FFT (like juce::dsp::FFT::perform): the inverse is scaled by 1/N
    class Fft
    {
    public:
        using Complex = std::complex<float>;

        explicit Fft (int order) : size (1 << order)
        {
            twiddle.resize ((size_t) size / 2);
            for (int i = 0; i < size / 2; ++i)
                twiddle[(size_t) i] = std::polar (1.0, -2.0 * 3.14159265358979323846 * i / size);
            rev.resize ((size_t) size);
            for (int i = 0, j = 0; i < size; ++i)
            {
                rev[(size_t) i] = j;
                int bit = size >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
            }
            work.resize ((size_t) size);
        }

        int getSize() const { return size; }

        void perform (const Complex* in, Complex* out, bool inverse)
        {
            for (int i = 0; i < size; ++i)
                work[(size_t) rev[(size_t) i]] = { in[i].real(), in[i].imag() };
            for (int len = 2; len <= size; len <<= 1)
            {
                const auto stride = size / len;
                for (int i = 0; i < size; i += len)
                    for (int k = 0; k < len / 2; ++k)
                    {
                        auto w = twiddle[(size_t) (k * stride)];
                        if (inverse) w = std::conj (w);
                        const auto u = work[(size_t) (i + k)], v = work[(size_t) (i + k + len / 2)] * w;
                        work[(size_t) (i + k)] = u + v;
                        work[(size_t) (i + k + len / 2)] = u - v;
                    }
            }
            const auto scale = inverse ? 1.0 / size : 1.0;
            for (int i = 0; i < size; ++i)
                out[i] = { (float) (work[(size_t) i].real() * scale), (float) (work[(size_t) i].imag() * scale) };
        }

    private:
        int size;
        std::vector<std::complex<double>> twiddle, work;
        std::vector<int> rev;
    };

    // Half-band FIR (Kaiser-windowed sinc) for 2x up/down sampling
    class HalfBand
    {
    public:
        explicit HalfBand (int taps)
        {
            const auto n = taps | 1, mid = n / 2;
            const double beta = 8.0;
            auto i0 = [] (double x)
            {
                double sum = 1.0, term = 1.0;
                for (int k = 1; k < 32; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
                return sum;
            };
            // The taps an even distance from the middle are zero, all but the middle one (0.5): each output needs only
            // the even-numbered taps, or just the middle one (polyphase)
            centre = mid;
            for (int i = 0; i < n; i += 2)
            {
                const auto t = i - mid;
                const auto sinc = std::sin (cx::pi * t * 0.5) / (cx::pi * t);
                const auto r = (double) t / mid;
                even.push_back ((float) (sinc * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta)));
            }
            reset();
        }

        int delay() const { return centre; }   // in samples of the high rate
        void reset()
        {
            upPast.assign (even.size() - 1, 0.0f);
            downEvenPast.assign (even.size() - 1, 0.0f);
            downOddPast.assign ((size_t) (centre + 1) / 2, 0.0f);
        }
        void prepare (int maxIn)   // room for the blocks, so the audio thread doesn't allocate
        {
            upWork.reserve (even.size() + (size_t) maxIn);
            evenWork.reserve (even.size() + (size_t) maxIn);
            oddWork.reserve ((size_t) (centre + 1) / 2 + (size_t) maxIn);
        }

        // The input with zeros between the samples, filtered (gain 2 keeps the level)
        void up (const float* in, float* out, int num)
        {
            const auto taps = (int) even.size(), lag = (centre - 1) / 2;
            const auto* x = append (upWork, upPast, in, 1, num) + upPast.size();
            for (int i = 0; i < num; ++i)
            {
                float y = 0.0f;
                for (int l = 0; l < taps; ++l)
                    y += even[(size_t) l] * x[i - l];
                out[2 * i] = 2.0f * y;
                out[2 * i + 1] = x[i - lag];   // 2 x the middle tap (0.5)
            }
            keepTail (upWork, upPast);
        }

        // Filtered, every other sample kept
        void down (const float* in, float* out, int num)
        {
            const auto taps = (int) even.size();
            const auto* e = append (evenWork, downEvenPast, in, 2, num) + downEvenPast.size();
            const auto* o = append (oddWork, downOddPast, in + 1, 2, num);
            for (int i = 0; i < num; ++i)
            {
                float y = 0.0f;
                for (int l = 0; l < taps; ++l)
                    y += even[(size_t) l] * e[i - l];
                out[i] = y + 0.5f * o[i];
            }
            keepTail (evenWork, downEvenPast);
            keepTail (oddWork, downOddPast);
        }

    private:
        // past samples, then every `stride`-th of the new ones
        static const float* append (std::vector<float>& work, const std::vector<float>& past, const float* in, int stride, int num)
        {
            work.assign (past.begin(), past.end());
            for (int i = 0; i < num; ++i)
                work.push_back (in[i * stride]);
            return work.data();
        }
        static void keepTail (const std::vector<float>& work, std::vector<float>& past)
        {
            std::copy (work.end() - (long) past.size(), work.end(), past.begin());
        }

        std::vector<float> even, upPast, downEvenPast, downOddPast, upWork, evenWork, oddWork;
        int centre = 0;
    };

    // 4x oversampling in two half-band stages; latency in samples of the base rate
    class Oversampler4x
    {
    public:
        void prepare (int maxBlock)
        {
            stage1Buf.assign ((size_t) maxBlock * 2, 0.0f);
            stage2Buf.assign ((size_t) maxBlock * 4, 0.0f);
            first.reset();
            second.reset();
            first.prepare (maxBlock);
            second.prepare (maxBlock * 2);
        }
        float latency() const { return 2.0f * ((float) first.delay() / 2.0f + (float) second.delay() / 4.0f); }

        float* up (const float* in, int n)
        {
            if ((int) stage2Buf.size() < 4 * n) prepare (n);
            first.up (in, stage1Buf.data(), n);
            second.up (stage1Buf.data(), stage2Buf.data(), 2 * n);
            return stage2Buf.data();
        }
        void down (float* out, int n)
        {
            second.down (stage2Buf.data(), stage1Buf.data(), 2 * n);
            first.down (stage1Buf.data(), out, n);
        }

    private:
        HalfBand first { 63 }, second { 31 };
        std::vector<float> stage1Buf, stage2Buf;
    };

    // Freeverb (Jezar's public-domain design) with the parameter mapping and smoothing of juce::Reverb
    class Reverb
    {
    public:
        struct Parameters { float roomSize = 0.5f, damping = 0.5f, wetLevel = 0.33f, dryLevel = 0.4f, width = 1.0f; };

        void setSampleRate (double sr)
        {
            static const short combTunings[] { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
            static const short allPassTunings[] { 556, 441, 341, 225 };
            const int stereoSpread = 23;
            const auto intSampleRate = (int) sr;
            for (int i = 0; i < numCombs; ++i)
            {
                combs[0][i].setSize ((intSampleRate * combTunings[i]) / 44100);
                combs[1][i].setSize ((intSampleRate * (combTunings[i] + stereoSpread)) / 44100);
            }
            for (int i = 0; i < numAllPasses; ++i)
            {
                allPasses[0][i].setSize ((intSampleRate * allPassTunings[i]) / 44100);
                allPasses[1][i].setSize ((intSampleRate * (allPassTunings[i] + stereoSpread)) / 44100);
            }
            const double smoothTime = 0.01;
            damping.reset (sr, smoothTime);
            feedback.reset (sr, smoothTime);
            dryGain.reset (sr, smoothTime);
            wetGain1.reset (sr, smoothTime);
            wetGain2.reset (sr, smoothTime);
        }

        void reset()
        {
            for (int j = 0; j < 2; ++j)
            {
                for (auto& c : combs[j]) c.clear();
                for (auto& a : allPasses[j]) a.clear();
            }
        }

        void setParameters (const Parameters& p)
        {
            const float wetScaleFactor = 3.0f, dryScaleFactor = 2.0f;
            const auto wet = p.wetLevel * wetScaleFactor;
            dryGain.setTarget (p.dryLevel * dryScaleFactor);
            wetGain1.setTarget (0.5f * wet * (1.0f + p.width));
            wetGain2.setTarget (0.5f * wet * (1.0f - p.width));
            gain = 0.015f;
            damping.setTarget (p.damping * 0.4f);
            feedback.setTarget (p.roomSize * 0.28f + 0.7f);
        }

        void processStereo (float* left, float* right, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                const auto input = (left[i] + right[i]) * gain;
                float outL = 0, outR = 0;
                const auto damp = damping.getNext(), fb = feedback.getNext();
                for (int j = 0; j < numCombs; ++j)
                {
                    outL += combs[0][j].process (input, damp, fb);
                    outR += combs[1][j].process (input, damp, fb);
                }
                for (int j = 0; j < numAllPasses; ++j)
                {
                    outL = allPasses[0][j].process (outL);
                    outR = allPasses[1][j].process (outR);
                }
                const auto dry = dryGain.getNext(), wet1 = wetGain1.getNext(), wet2 = wetGain2.getNext();
                left[i]  = outL * wet1 + outR * wet2 + left[i] * dry;
                right[i] = outR * wet1 + outL * wet2 + right[i] * dry;
            }
        }

    private:
        static float snap (float v) { return std::abs (v) < 1.0e-8f ? 0.0f : v; }

        struct Comb
        {
            void setSize (int s) { buffer.assign ((size_t) std::max (1, s), 0.0f); index = 0; }
            void clear() { last = 0; std::fill (buffer.begin(), buffer.end(), 0.0f); }
            float process (float input, float damp, float fb)
            {
                const auto output = buffer[(size_t) index];
                last = snap (output * (1.0f - damp) + last * damp);
                buffer[(size_t) index] = snap (input + last * fb);
                if (++index >= (int) buffer.size()) index = 0;
                return output;
            }
            std::vector<float> buffer;
            int index = 0;
            float last = 0;
        };

        struct AllPass
        {
            void setSize (int s) { buffer.assign ((size_t) std::max (1, s), 0.0f); index = 0; }
            void clear() { std::fill (buffer.begin(), buffer.end(), 0.0f); }
            float process (float input)
            {
                const auto bufferedValue = buffer[(size_t) index];
                buffer[(size_t) index] = snap (input + bufferedValue * 0.5f);
                if (++index >= (int) buffer.size()) index = 0;
                return bufferedValue - input;
            }
            std::vector<float> buffer;
            int index = 0;
        };

        static constexpr int numCombs = 8, numAllPasses = 4;
        Comb combs[2][numCombs];
        AllPass allPasses[2][numAllPasses];
        Smoothed damping, feedback, dryGain, wetGain1, wetGain2;
        float gain = 0.015f;
    };

    // Uniformly partitioned FFT convolution without latency (the block being filled is convolved as it arrives,
    // like juce::dsp::Convolution with no latency). One channel. A new impulse response is swapped in under the
    // caller's lock.
    class Convolver
    {
    public:
        // Prepare for an impulse response; partition = power of two
        void setImpulse (const std::vector<float>& ir, int partition)
        {
            blockSize = partition;
            fftSize = 2 * partition;
            int order = 0;
            while ((1 << order) < fftSize) ++order;
            fft = std::make_unique<Fft> (order);
            numParts = std::max (1, ((int) ir.size() + blockSize - 1) / blockSize);
            irParts.assign ((size_t) numParts, std::vector<Fft::Complex> ((size_t) fftSize));
            std::vector<Fft::Complex> tmp ((size_t) fftSize);
            for (int p = 0; p < numParts; ++p)
            {
                std::fill (tmp.begin(), tmp.end(), Fft::Complex {});
                for (int i = 0; i < blockSize && p * blockSize + i < (int) ir.size(); ++i)
                    tmp[(size_t) i] = ir[(size_t) (p * blockSize + i)];
                fft->perform (tmp.data(), irParts[(size_t) p].data(), false);
            }
            inputParts.assign ((size_t) numParts, std::vector<Fft::Complex> ((size_t) fftSize));
            inputBuffer.assign ((size_t) fftSize, 0.0f);
            accum.assign ((size_t) fftSize, {});
            timeBuf.assign ((size_t) fftSize, {});
            outBuf.assign ((size_t) fftSize, {});
            pos = 0;
            current = 0;
        }

        bool ready() const { return fft != nullptr; }
        int size() const { return numParts * blockSize; }

        void reset()
        {
            for (auto& p : inputParts) std::fill (p.begin(), p.end(), Fft::Complex {});
            std::fill (inputBuffer.begin(), inputBuffer.end(), 0.0f);
            pos = 0;
        }

        void process (float* x, int n)
        {
            for (int done = 0; done < n;)
            {
                const auto chunk = std::min (n - done, blockSize - pos);
                // The current input block (zero-padded) through all partitions: older blocks' spectra are kept
                // Overlap-save: the window is [previous block | current block so far, zeros]
                std::copy (x + done, x + done + chunk, inputBuffer.begin() + blockSize + pos);
                for (int i = 0; i < fftSize; ++i)
                    timeBuf[(size_t) i] = inputBuffer[(size_t) i];
                fft->perform (timeBuf.data(), inputParts[(size_t) current].data(), false);

                std::fill (accum.begin(), accum.end(), Fft::Complex {});
                for (int p = 0; p < numParts; ++p)
                {
                    const auto& in = inputParts[(size_t) ((current - p + numParts) % numParts)];
                    const auto& h = irParts[(size_t) p];
                    for (int k = 0; k < fftSize; ++k)
                        accum[(size_t) k] += in[(size_t) k] * h[(size_t) k];
                }
                fft->perform (accum.data(), outBuf.data(), true);
                for (int i = 0; i < chunk; ++i)
                    x[done + i] = outBuf[(size_t) (blockSize + pos + i)].real();

                pos += chunk;
                done += chunk;
                if (pos == blockSize)
                {
                    // Block complete: it becomes the previous block, its spectrum stays in the delay line
                    std::copy (inputBuffer.begin() + blockSize, inputBuffer.end(), inputBuffer.begin());
                    std::fill (inputBuffer.begin() + blockSize, inputBuffer.end(), 0.0f);
                    current = (current + 1) % numParts;
                    pos = 0;
                }
            }
        }

    private:
        std::unique_ptr<Fft> fft;
        int blockSize = 0, fftSize = 0, numParts = 0, pos = 0, current = 0;
        std::vector<std::vector<Fft::Complex>> irParts, inputParts;
        std::vector<float> inputBuffer;
        std::vector<Fft::Complex> accum, timeBuf, outBuf;
    };

    // Windowed-sinc resampling (for impulse responses recorded at another rate)
    inline std::vector<float> resample (const std::vector<float>& in, double fromRate, double toRate)
    {
        if (fromRate <= 0.0 || std::abs (fromRate - toRate) < 0.5 || in.empty())
            return in;
        const auto ratio = toRate / fromRate;
        const auto cutoff = std::min (1.0, ratio);   // below the lower Nyquist
        const int halfTaps = 16;
        std::vector<float> out ((size_t) std::ceil ((double) in.size() * ratio));
        for (size_t i = 0; i < out.size(); ++i)
        {
            const auto t = (double) i / ratio;
            const auto centre = (int) std::floor (t);
            double sum = 0.0;
            const auto span = (int) std::ceil (halfTaps / cutoff);
            for (int k = centre - span; k <= centre + span; ++k)
            {
                if (k < 0 || k >= (int) in.size()) continue;
                const auto x = (t - k) * cutoff;
                const auto sinc = std::abs (x) < 1.0e-9 ? 1.0 : std::sin (cx::pi * x) / (cx::pi * x);
                const auto w = std::abs (x) >= halfTaps ? 0.0 : 0.5 + 0.5 * std::cos (cx::pi * x / halfTaps);
                sum += in[(size_t) k] * sinc * w * cutoff;
            }
            out[i] = (float) sum;
        }
        return out;
    }
}
