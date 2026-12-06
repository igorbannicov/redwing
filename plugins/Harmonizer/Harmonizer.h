#pragma once

#include "../Shared/Effect.h"

// Harmonizer: a copy of the guitar shifted by -12..+12 semitones (phase vocoder with peak-locked regions) mixed with
// the dry guitar
class HarmonizerFx final : public Effect
{
public:
    enum { shift, level, dry, power };

    HarmonizerFx()
    {
        // Off until switched on
        params = { ParamDef::whole ("shift", "Shift", -12, 12, 12, "st"),
                   ParamDef::make ("level", "Level", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   ParamDef::make ("dry", "Dry", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::toggle ("power", "Power", false) };
    }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

protected:
    static constexpr int order = 11, frameSize = 1 << order, overlap = 4, hop = frameSize / overlap;
    using Complex = dsp::Fft::Complex;

    void prepareDsp() override
    {
        constexpr int bins = frameSize / 2 + 1;
        window.resize (frameSize);
        for (int k = 0; k < frameSize; ++k)
            window[(size_t) k] = 0.5f - 0.5f * std::cos (cx::twoPi * (float) k / (float) frameSize);

        for (auto* v : { &inFifo, &outFifo })
            v->assign (frameSize, 0.0f);
        outputAccum.assign (2 * frameSize, 0.0f);
        for (auto* v : { &lastPhase, &sumPhase, &anaFreq, &anaMagn, &synMagn, &synPhase, &loudest })
            v->assign (bins, 0.0f);
        peaks.reserve (bins);
        spectrum.assign (frameSize, {});
        timeData.assign (frameSize, {});

        rover = frameSize - hop;
        binHz = (float) sampleRate / (float) frameSize;
        levelSmooth.reset (sampleRate, 0.05);
        drySmooth.reset (sampleRate, 0.05);
        first = true;
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (first)
        {
            levelSmooth.setCurrentAndTarget (v[level] / 100.0f);
            drySmooth.setCurrentAndTarget (v[dry] / 100.0f);
            first = false;
        }
        if (v[power] >= 0.5f)
        {
            const auto ratio = std::pow (2.0f, v[shift] / 12.0f);
            levelSmooth.setTarget (v[level] / 100.0f);
            drySmooth.setTarget (v[dry] / 100.0f);

            for (int i = 0; i < n; ++i)
            {
                inFifo[(size_t) rover] = x[i];
                x[i] = drySmooth.getNext() * x[i] + levelSmooth.getNext() * outFifo[(size_t) (rover - (frameSize - hop))];
                if (++rover >= frameSize)
                {
                    rover = frameSize - hop;
                    processFrame (ratio);
                }
            }
        }
        std::copy (x, x + n, right);
    }

private:
    void processFrame (float ratio)
    {
        constexpr int half = frameSize / 2;
        const float twoPi = cx::twoPi;
        const float expected = twoPi * (float) hop / (float) frameSize;   // phase advance per hop of one bin

        for (int k = 0; k < frameSize; ++k)
            timeData[(size_t) k] = { inFifo[(size_t) k] * window[(size_t) k], 0.0f };
        fft.perform (timeData.data(), spectrum.data(), false);

        // Analysis: the exact frequency in every bin from the phase difference between windows
        for (int k = 0; k <= half; ++k)
        {
            const auto phase = std::arg (spectrum[(size_t) k]);
            auto delta = phase - lastPhase[(size_t) k] - (float) k * expected;
            lastPhase[(size_t) k] = phase;
            delta -= twoPi * std::round (delta / twoPi);
            anaMagn[(size_t) k] = 2.0f * std::abs (spectrum[(size_t) k]);
            anaFreq[(size_t) k] = ((float) k + delta * (float) overlap / twoPi) * binHz;
        }

        // Spectral peaks (harmonics; noise 80 dB below the loudest peak doesn't count); a peak's region reaches
        // half way to the neighbouring peaks
        const auto floor = *std::max_element (anaMagn.begin(), anaMagn.end()) * 1.0e-4f;
        peaks.clear();
        for (int k = 2; k <= half - 2; ++k)
            if (anaMagn[(size_t) k] > floor && anaMagn[(size_t) k] > anaMagn[(size_t) k - 1] && anaMagn[(size_t) k] >= anaMagn[(size_t) k + 1]
                && anaMagn[(size_t) k] > anaMagn[(size_t) k - 2] && anaMagn[(size_t) k] >= anaMagn[(size_t) k + 2])
                peaks.push_back (k);

        // Each region moves as a whole by its peak's shift; the peak's phase advances at the new frequency, the
        // other bins keep their phase difference to the peak (sumPhase: phases of the last synthesis frame).
        // Where several regions land in one bin the phase comes from the loudest, or a quiet region throws off the
        // phases of a loud harmonic and it starts to "float" in volume.
        std::fill (synMagn.begin(), synMagn.end(), 0.0f);
        std::fill (loudest.begin(), loudest.end(), 0.0f);
        std::copy (sumPhase.begin(), sumPhase.end(), synPhase.begin());
        for (size_t i = 0; i < peaks.size(); ++i)
        {
            const auto p = peaks[i];
            const auto from = i == 0 ? 0 : (peaks[i - 1] + p) / 2 + 1;
            const auto to = i + 1 == peaks.size() ? half : (p + peaks[i + 1]) / 2;
            const auto newBin = anaFreq[(size_t) p] * ratio / binHz;
            const auto shiftBins = cx::roundInt (newBin - anaFreq[(size_t) p] / binHz);   // by the exact frequency, not the bin number
            if (p + shiftBins < 0 || p + shiftBins > half)
                continue;

            const auto peakPhase = sumPhase[(size_t) (p + shiftBins)] + twoPi * newBin * (float) hop / (float) frameSize;
            for (int k = from; k <= to; ++k)
                if (const auto t = k + shiftBins; t >= 0 && t <= half)
                {
                    synMagn[(size_t) t] += anaMagn[(size_t) k];
                    if (anaMagn[(size_t) k] > loudest[(size_t) t])
                    {
                        loudest[(size_t) t] = anaMagn[(size_t) k];
                        synPhase[(size_t) t] = peakPhase + lastPhase[(size_t) k] - lastPhase[(size_t) p];
                    }
                }
        }

        // Synthesis: inverse transform, overlap-add with the window
        for (int k = 0; k <= half; ++k)
        {
            sumPhase[(size_t) k] = std::remainder (synPhase[(size_t) k], twoPi);
            spectrum[(size_t) k] = std::polar (synMagn[(size_t) k], sumPhase[(size_t) k]);
        }
        for (int k = half + 1; k < frameSize; ++k)
            spectrum[(size_t) k] = {};
        fft.perform (spectrum.data(), timeData.data(), true);

        // The Hann window twice (analysis and synthesis) at overlap 4 sums to 1.5: divide it back out
        for (int k = 0; k < frameSize; ++k)
            outputAccum[(size_t) k] += window[(size_t) k] * timeData[(size_t) k].real() / 1.5f;

        std::copy_n (outputAccum.begin(), hop, outFifo.begin());
        std::copy (outputAccum.begin() + hop, outputAccum.end(), outputAccum.begin());
        std::fill (outputAccum.end() - hop, outputAccum.end(), 0.0f);
        std::copy (inFifo.begin() + hop, inFifo.end(), inFifo.begin());
    }

    dsp::Fft fft { order };
    std::vector<float> window, inFifo, outFifo, outputAccum, lastPhase, sumPhase, anaFreq, anaMagn, synMagn, synPhase, loudest;
    std::vector<int> peaks;
    std::vector<Complex> spectrum, timeData;
    int rover = 0;
    float binHz = 0.0f;
    dsp::Smoothed levelSmooth, drySmooth;
    bool first = true;
};
