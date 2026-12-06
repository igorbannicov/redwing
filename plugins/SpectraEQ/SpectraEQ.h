#pragma once

#include "../Shared/Effect.h"
#include <complex>

// Spectra EQ: a parametric EQ of up to 24 bands, edited on a curve. Each band is a bell, a low or high shelf, a low or high
// cut (6-96 dB/oct), a notch, a band pass or a tilt, with gain, frequency and Q, and can be dynamic: its gain follows the
// level the band's own frequency has in the input (threshold, range, attack, release). Minimum phase, no latency.
// Mono or stereo in: both channels get the same bands, and the dynamics listen to the two together (or to the
// sidechain). No mid/side bands.
class SpectraEqFx final : public Effect
{
public:
    static constexpr int bands = 24;
    enum Type { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt, numTypes };
    enum Setting { on, type, freq, gain, q, slope, dyn, threshold, range, attack, release, perBand };
    static constexpr int slopes[] { 6, 12, 18, 24, 36, 48, 72, 96 };   // dB/oct of a cut, 6 per filter order
    static constexpr int numSlopes = 8, maxStages = 8;
    static constexpr int output = bands * perBand, power = output + 1, sidechainSwitch = output + 2;   // then the ducking
    static constexpr int at (int band, int setting) { return band * perBand + setting; }

    static bool isCut (int t)   { return t == lowCut || t == highCut; }
    static bool hasGain (int t) { return t == bell || t == lowShelf || t == highShelf || t == tilt; }
    static float defaultQ (int t)
    {
        return t == bell ? 1.0f : t == notch ? 3.0f : t == bandPass ? 1.0f : 0.71f;
    }
    static const char* typeName (int t)
    {
        static const char* names[] { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
        return names[cx::clamp (0, (int) numTypes - 1, t)];
    }

    // What one band does at a moment (the gain already scaled by the dynamics)
    struct Settings
    {
        int type = bell, slope = 1;
        float freq = 1000.0f, gain = 0.0f, q = 1.0f;
        bool operator== (const Settings& o) const { return type == o.type && slope == o.slope && freq == o.freq && gain == o.gain && q == o.q; }
    };

    SpectraEqFx()
    {
        const std::vector<std::string> typeLabels { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
        for (int b = 0; b < bands; ++b)
        {
            const auto id = "b" + std::to_string (b + 1), name = "Band " + std::to_string (b + 1) + " ";
            params.push_back (ParamDef::toggle (id + "on", name + "On", false));
            params.push_back (ParamDef::choice (id + "type", name + "Type", typeLabels, bell));
            params.push_back (ParamDef::make (id + "freq", name + "Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, "Hz", 1000.0f));
            params.push_back (ParamDef::make (id + "gain", name + "Gain", -30.0f, 30.0f, 0.1f, 0.0f, "dB"));
            params.push_back (ParamDef::make (id + "q", name + "Q", 0.1f, 30.0f, 0.01f, 1.0f, {}, 1.0f));
            params.push_back (ParamDef::choice (id + "slope", name + "Slope", { "6", "12", "18", "24", "36", "48", "72", "96" }, 1));
            params.back().unit = "dB/oct";
            params.push_back (ParamDef::toggle (id + "dyn", name + "Dynamic", false));
            params.push_back (ParamDef::make (id + "thr", name + "Threshold", -60.0f, 0.0f, 0.1f, -30.0f, "dB"));
            params.push_back (ParamDef::make (id + "range", name + "Range", 1.0f, 30.0f, 0.1f, 12.0f, "dB"));
            params.push_back (ParamDef::make (id + "att", name + "Attack", 1.0f, 500.0f, 1.0f, 20.0f, "ms", 40.0f));
            params.push_back (ParamDef::make (id + "rel", name + "Release", 10.0f, 2000.0f, 1.0f, 200.0f, "ms", 200.0f));
        }
        params.push_back (ParamDef::make ("output", "Output", -24.0f, 24.0f, 0.1f, 0.0f, "dB"));
        params.push_back (ParamDef::toggle ("power", "Power", true));
        params.push_back (ParamDef::toggle ("sidechain", "Band Sidechain", false));   // the dynamic bands listen to the sidechain input
        addDuckParams();
    }

    // The last `size` output samples for the editor's spectrum (message thread; a torn read only shakes the picture)
    void copyRecentOutput (float* dest, int size) const
    {
        const auto end = writePos.load();
        for (int i = 0; i < size; ++i)
            dest[i] = ring[(size_t) ((end - size + i) & ((int) ring.size() - 1))];
    }

    // The 2-pole stage Q of a Butterworth cut of `order` (k = 0 the steepest); the cut's Q scales the steepest stage,
    // so at 0.707 the cut is flat
    static float cutStageQ (int order, int k, float resonance)
    {
        const auto butterworth = 0.5f / (float) std::sin ((2.0 * k + 1.0) * cx::pi / (2.0 * order));
        return k == 0 ? butterworth * cx::clamp (0.3f, 20.0f, resonance) / 0.70710678f : butterworth;
    }

    // The biquads of a band that isn't a cut (a tilt is two); returns how many
    static int design (const Settings& s, double sr, std::array<dsp::Biquad, 2>& bq)
    {
        const auto f = std::min ((double) s.freq, sr * 0.45);
        const auto q = (double) std::max (s.q, 0.1f);
        const auto omega = 2.0 * cx::pi * f / sr, alpha = std::sin (omega) / (2.0 * q), c2 = -2.0 * std::cos (omega);
        switch (s.type)
        {
            case bell:      bq[0].makePeak (sr, f, q, cx::dbToGain (s.gain)); return 1;
            case lowShelf:  bq[0].makeLowShelf (sr, f, q, cx::dbToGain (s.gain)); return 1;
            case highShelf: bq[0].makeHighShelf (sr, f, q, cx::dbToGain (s.gain)); return 1;
            case tilt:      bq[0].makeLowShelf (sr, f, 0.6, cx::dbToGain (-s.gain * 0.5f)); bq[1].makeHighShelf (sr, f, 0.6, cx::dbToGain (s.gain * 0.5f)); return 2;
            case notch:     bq[0].set (1.0, c2, 1.0, 1.0 + alpha, c2, 1.0 - alpha); return 1;
            case bandPass:  bq[0].set (alpha, 0.0, -alpha, 1.0 + alpha, c2, 1.0 - alpha); return 1;
            default:        return 0;
        }
    }

    // The band's response in dB at `hz` (the editor's curve; the same filters as the audio)
    static double responseDb (const Settings& s, double sr, double hz)
    {
        std::complex<double> h (1.0);
        if (isCut (s.type))
        {
            const auto f = std::min ((double) s.freq, sr * 0.45);
            const auto order = slopes[cx::clamp (0, numSlopes - 1, s.slope)] / 6;
            const std::complex<double> j (0.0, std::tan (cx::pi * hz / sr) / std::tan (cx::pi * f / sr));   // relative to the cutoff
            const auto high = s.type == lowCut;
            if (order % 2 == 1)
                h *= high ? j / (j + 1.0) : 1.0 / (j + 1.0);
            for (int k = 0; k < order / 2; ++k)
                h *= (high ? j * j : std::complex<double> (1.0)) / (j * j + j / (double) cutStageQ (order, k, s.q) + 1.0);
        }
        else
        {
            std::array<dsp::Biquad, 2> bq;
            const auto n = design (s, sr, bq);
            const auto w = 2.0 * cx::pi * hz / sr;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
            for (int i = 0; i < n; ++i)
                h *= ((double) bq[(size_t) i].b0 + (double) bq[(size_t) i].b1 * z1 + (double) bq[(size_t) i].b2 * z2)
                     / (1.0 + (double) bq[(size_t) i].a1 * z1 + (double) bq[(size_t) i].a2 * z2);
        }
        return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-6));
    }

    bool supportsStereo() const override { return true; }

protected:
    void prepareDsp() override
    {
        for (auto& b : state)
        {
            b = Band();
            for (auto& channel : b.cut)
                for (auto& s : channel)
                    s.prepare (sampleRate);
            for (auto& p : b.pole)
                p.prepare (sampleRate);
            b.detector.prepare (sampleRate);
            b.detector.type = dsp::Svf::bandpass;
            b.env.prepare (sampleRate);
            b.env.rms = true;
        }
        inputCopy.assign ((size_t) blockSize, 0.0f);
        sidechainParam = indexOf ("sidechain");
        for (auto& g : outGain)
            g.prepare (sampleRate, 0.05);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] >= 0.5f)
        {
            // The dynamic bands listen to the input of the EQ (both channels together), or to the sidechain if there is one
            // and they are set to it
            for (int i = 0; i < n; ++i)
                inputCopy[(size_t) i] = stereo() ? 0.5f * (x[i] + right[i]) : x[i];
            const auto* detect = v[sidechainParam] >= 0.5f && sidechainIn() != nullptr ? sidechainIn() : inputCopy.data();
            for (int off = 0; off < n; off += subBlock)
            {
                const auto m = std::min (subBlock, n - off);
                for (int i = 0; i < bands; ++i)
                    processBand (state[(size_t) i], v + at (i, 0), x + off, stereo() ? right + off : nullptr, detect + off, m);
            }
            for (auto& g : outGain)
                g.setDecibels (v[output]);
            outGain[0].process (x, n);
            if (stereo())
                outGain[1].process (right, n);
        }

        auto pos = writePos.load();
        for (int i = 0; i < n; ++i)
            ring[(size_t) ((pos + i) & ((int) ring.size() - 1))] = stereo() ? 0.5f * (x[i] + right[i]) : x[i];
        writePos.store ((pos + n) & ((int) ring.size() - 1));
        if (! stereo())
            std::copy (x, x + n, right);
    }

private:
    static constexpr int subBlock = 64;   // the dynamics move the gain this often

    struct Band
    {
        std::array<std::array<dsp::Biquad, 2>, 2> bq;   // [channel][stage]
        int biquads = 0, order = 0;
        dsp::Svf cut[2][maxStages];
        dsp::OnePole pole[2];
        Settings applied;
        bool active = false;
        dsp::Svf detector;
        dsp::Ballistics env;
        float attackMs = -1.0f, releaseMs = -1.0f, detFreq = -1.0f, detQ = -1.0f;
    };

    // x: the left (or only) channel, xr: the right channel or none; in: what the dynamics listen to
    void processBand (Band& b, const float* v, float* x, float* xr, const float* in, int m)
    {
        if (v[on] < 0.5f)
        {
            b.active = false;
            return;
        }
        Settings s;
        s.type = cx::clamp (0, (int) numTypes - 1, cx::roundInt (v[type]));
        s.slope = cx::clamp (0, numSlopes - 1, cx::roundInt (v[slope]));
        s.freq = v[freq];
        s.gain = v[gain];
        s.q = v[q];

        // Dynamic: the gain follows the level of the input around the band's frequency
        if (v[dyn] >= 0.5f && hasGain (s.type))
        {
            const auto f = std::min (s.freq, (float) sampleRate * 0.45f);
            const auto dq = cx::clamp (0.5f, 8.0f, s.q);
            if (f != b.detFreq || dq != b.detQ)
            {
                b.detector.setCutoff (f);
                b.detector.setResonance (dq);
                b.detFreq = f;
                b.detQ = dq;
            }
            if (v[attack] != b.attackMs) { b.env.setAttack (v[attack]); b.attackMs = v[attack]; }
            if (v[release] != b.releaseMs) { b.env.setRelease (v[release]); b.releaseMs = v[release]; }
            float level = 0.0f;
            for (int i = 0; i < m; ++i)
                level = b.env.process (b.detector.process (in[i]) / dq);   // the band pass peaks at Q: divide it out
            const auto engage = cx::clamp (0.0f, 1.0f, (cx::gainToDb (level, -120.0f) - v[threshold]) / std::max (v[range], 1.0f));
            s.gain *= engage;
        }

        if (! b.active || s.type != b.applied.type || s.slope != b.applied.slope)
        {
            for (auto& channel : b.cut)
                for (auto& st : channel)
                    st.reset();
            for (auto& channel : b.bq)
                for (auto& f : channel)
                    f.reset();
            for (auto& p : b.pole)
                p.reset();
            b.applied = Settings();
            b.applied.type = -1;
            b.active = true;
        }
        if (! (s == b.applied))
        {
            configure (b, s);
            b.applied = s;
        }

        for (int channel = 0; channel < (xr != nullptr ? 2 : 1); ++channel)
        {
            auto* data = channel == 0 ? x : xr;
            if (b.order > 0)
                for (int i = 0; i < m; ++i)
                {
                    auto y = data[i];
                    if (b.order % 2 == 1)
                        y = b.pole[channel].process (y);
                    for (int k = 0; k < b.order / 2; ++k)
                        y = b.cut[channel][k].process (y);
                    data[i] = y;
                }
            else
                for (int k = 0; k < b.biquads; ++k)
                    b.bq[(size_t) channel][(size_t) k].process (data, m);
        }
    }

    void configure (Band& b, const Settings& s)
    {
        if (isCut (s.type))
        {
            const auto f = std::min (s.freq, (float) sampleRate * 0.45f);
            b.order = slopes[s.slope] / 6;
            b.biquads = 0;
            for (int channel = 0; channel < 2; ++channel)
            {
                for (int k = 0; k < b.order / 2; ++k)
                {
                    b.cut[channel][k].type = s.type == lowCut ? dsp::Svf::highpass : dsp::Svf::lowpass;
                    b.cut[channel][k].setCutoff (f);
                    b.cut[channel][k].setResonance (cutStageQ (b.order, k, s.q));
                }
                b.pole[channel].highPass = s.type == lowCut;
                b.pole[channel].setCutoff (f);
            }
        }
        else
        {
            b.order = 0;
            b.biquads = design (s, sampleRate, b.bq[0]);
            for (size_t k = 0; k < 2; ++k)
                b.bq[1][k].copyCoefficients (b.bq[0][k]);
        }
    }

    std::array<Band, bands> state;
    std::vector<float> inputCopy;
    int sidechainParam = -1;
    dsp::Gain outGain[2];
    std::array<float, 8192> ring {};
    std::atomic<int> writePos { 0 };
};
