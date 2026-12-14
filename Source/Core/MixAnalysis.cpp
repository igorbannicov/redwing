#include "MixAnalysis.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace daw
{
namespace
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// The K-weighting of BS.1770: a high shelf, then a high pass
void kWeighting (double rate, Biquad& shelf, Biquad& highPass)
{
    const double pi = juce::MathConstants<double>::pi;
    {
        const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan (pi * f0 / rate), vh = std::pow (10.0, g / 20.0), vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        shelf.b0 = (vh + vb * k / q + k * k) / a0;
        shelf.b1 = 2.0 * (k * k - vh) / a0;
        shelf.b2 = (vh - vb * k / q + k * k) / a0;
        shelf.a1 = 2.0 * (k * k - 1.0) / a0;
        shelf.a2 = (1.0 - k / q + k * k) / a0;
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (pi * f0 / rate);
        const double a0 = 1.0 + k / q + k * k;
        highPass.b0 = 1.0;
        highPass.b1 = -2.0;
        highPass.b2 = 1.0;
        highPass.a1 = 2.0 * (k * k - 1.0) / a0;
        highPass.a2 = (1.0 - k / q + k * k) / a0;
    }
}

constexpr float bandEdges[SignalMetrics::numBands + 1] { 20.0f, 60.0f, 120.0f, 250.0f, 500.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };

float toDb (double power) { return power > 1.0e-12 ? (float) (10.0 * std::log10 (power)) : -120.0f; }
}

float fineCentre (int band)
{
    return 20.0f * std::pow (2.0f, ((float) juce::jlimit (0, SignalMetrics::numFine - 1, band) + 0.5f) / 3.0f);
}

float bandCentre (int band)
{
    band = juce::jlimit (0, SignalMetrics::numBands - 1, band);
    return std::sqrt (bandEdges[band] * bandEdges[band + 1]);
}

const char* bandName (int band)
{
    static const char* names[] { "20-60 Hz", "60-120 Hz", "120-250 Hz", "250-500 Hz", "500 Hz-2 kHz", "2-5 kHz", "5-10 kHz", "10-20 kHz" };
    return names[juce::jlimit (0, SignalMetrics::numBands - 1, band)];
}

SignalMetrics analyzeSignal (const juce::AudioBuffer<float>& audio, double rate)
{
    SignalMetrics m;
    const int n = audio.getNumSamples(), channels = juce::jmin (2, audio.getNumChannels());
    if (n == 0 || channels == 0 || rate <= 0.0)
        return m;
    m.stereo = channels == 2;

    // peak, DC, clipping, correlation, and the weighted power per sample for the loudness
    const float* ch[2] { audio.getReadPointer (0), audio.getReadPointer (channels - 1) };
    Biquad shelf[2], hp[2];
    for (int c = 0; c < 2; ++c)
        kWeighting (rate, shelf[c], hp[c]);
    std::vector<double> weighted ((size_t) n);
    double sum = 0.0, ll = 0.0, rr = 0.0, lr = 0.0;
    int run = 0;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        double p = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            const float x = ch[c][i];
            peak = juce::jmax (peak, std::abs (x));
            const double y = hp[c].process (shelf[c].process (x));
            p += y * y;
        }
        weighted[(size_t) i] = p;
        sum += ch[0][i];
        ll += (double) ch[0][i] * ch[0][i];
        rr += (double) ch[1][i] * ch[1][i];
        lr += (double) ch[0][i] * ch[1][i];
        if (std::abs (ch[0][i]) >= 0.999f || std::abs (ch[channels - 1][i]) >= 0.999f)   // NOSONAR: channels is 1 or 2 here, 0 returned above
        {
            if (++run == 3)
            {
                ++m.clippedRuns;
                if (m.clipTimes.size() < 200)
                    m.clipTimes.push_back ((float) ((i - 2) / rate));
            }
        }
        else
            run = 0;
    }
    m.peakDb = juce::Decibels::gainToDecibels (peak, -120.0f);
    m.silent = m.peakDb < -70.0f;
    m.dc = (float) (sum / n);
    m.correlation = m.stereo && ll > 1.0e-9 && rr > 1.0e-9 ? (float) (lr / std::sqrt (ll * rr)) : 1.0f;
    if (m.silent)
        return m;

    // Integrated loudness: 400 ms blocks every 100 ms, gated at -70 LUFS and then 10 LU under the average of what is left
    const int block = (int) (0.4 * rate), hop = juce::jmax (1, (int) (0.1 * rate));
    std::vector<double> powers;
    if (n >= block)
    {
        std::vector<double> prefix ((size_t) n + 1, 0.0);
        for (int i = 0; i < n; ++i)
            prefix[(size_t) i + 1] = prefix[(size_t) i] + weighted[(size_t) i];
        for (int s = 0; s + block <= n; s += hop)
            powers.push_back ((prefix[(size_t) (s + block)] - prefix[(size_t) s]) / block);
    }
    else
        powers.push_back (std::accumulate (weighted.begin(), weighted.end(), 0.0) / n);
    auto lufsOf = [] (double p) { return -0.691f + toDb (p); };
    auto average = [&] (double floorLufs)
    {
        double total = 0.0;
        int count = 0;
        for (auto p : powers)
            if (lufsOf (p) > floorLufs)
            {
                total += p;
                ++count;
            }
        return count > 0 ? total / count : 0.0;
    };
    const double absolute = average (-70.0);
    const double relative = absolute > 0.0 ? average (lufsOf (absolute) - 10.0f) : 0.0;
    m.lufs = relative > 0.0 ? lufsOf (relative) : -120.0f;
    m.crestDb = m.peakDb - lufsOf (*std::max_element (powers.begin(), powers.end()));

    // Where the energy is: the average spectrum of the mid signal
    constexpr int order = 14, size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> window (size);
    double windowSum = 0.0;
    for (int i = 0; i < size; ++i)
    {
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
        windowSum += window[(size_t) i];
    }
    std::vector<float> frame ((size_t) size * 2);
    double band[SignalMetrics::numBands] {}, fineBand[SignalMetrics::numFine] {};
    for (int s = 0; s + size <= n; s += size / 2)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);
        for (int i = 0; i < size; ++i)
            frame[(size_t) i] = 0.5f * (ch[0][s + i] + ch[1][s + i]) * window[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (frame.data());
        for (int k = 1; k < size / 2; ++k)
        {
            const double hz = (double) k * rate / size, amp = frame[(size_t) k] / (windowSum / 2.0);
            if (hz >= 20.0 && hz < 20480.0)
                fineBand[juce::jmin (SignalMetrics::numFine - 1, (int) (3.0 * std::log2 (hz / 20.0)))] += amp * amp;
            for (int b = 0; b < SignalMetrics::numBands; ++b)
                if (hz >= bandEdges[b] && hz < bandEdges[b + 1])
                {
                    band[b] += amp * amp;
                    break;
                }
        }
    }
    for (int b = 0; b < SignalMetrics::numFine; ++b)
        m.fine[b] = toDb (fineBand[b]);
    double total = 0.0;
    for (auto v : band)
        total += v;
    if (total > 0.0)
        for (int b = 0; b < SignalMetrics::numBands; ++b)
            m.share[b] = (float) (band[b] / total);
    return m;
}

std::vector<Finding> diagnoseMix (const std::vector<NamedSignal>& tracks, const SignalMetrics& master)
{
    std::vector<Finding> out;
    auto add = [&] (Finding::Severity sev, int track, const juce::String& text)
    {
        Finding f;
        f.severity = sev;
        f.track = track;
        f.text = text;
        out.push_back (f);
        return &out.back();
    };
    using S = Finding::Severity;

    // the master
    if (master.silent)
        add (S::warning, -1, TRANS ("The mix is silent."));
    else
    {
        if (master.peakDb > -0.1f || master.clippedRuns > 0)
        {
            auto* f = add (S::warning, -1, TRANS ("The master reaches full scale (") + juce::String (master.peakDb, 1) + TRANS (" dB peak, ") + juce::String (master.clippedRuns)
                                               + TRANS (" clipped places). Lower the master fader, or the loudest tracks."));
            f->fix = Finding::Fix::masterGain;
            f->fixValue = -juce::jlimit (0.5f, 24.0f, master.peakDb + 1.0f);
            f->fixText = TRANS ("Master: ") + juce::String (f->fixValue, 1) + TRANS (" dB");
        }
        if (master.lufs > -9.0f)
            add (S::info, -1, TRANS ("Very loud: ") + juce::String (master.lufs, 1) + TRANS (" LUFS. Streaming services turn it down, and it leaves no dynamics."));
        else if (master.lufs < -22.0f)
            add (S::info, -1, TRANS ("Quiet: ") + juce::String (master.lufs, 1) + TRANS (" LUFS. Raise the track levels (streaming targets about -14 LUFS)."));
        if (master.stereo && master.correlation < -0.2f)
            add (S::warning, -1, TRANS ("The left and right channels work against each other (correlation ") + juce::String (master.correlation, 2)
                                     + TRANS ("). The mix loses its body in mono: look for a flipped phase or a stereo effect that is too wide."));
        if (master.share[0] + master.share[1] > 0.7f)
            add (S::info, -1, TRANS ("Most of the energy sits below 120 Hz (") + juce::String ((int) std::round ((master.share[0] + master.share[1]) * 100.0f))
                                  + TRANS ("%): the mix is boomy."));
        if (master.share[3] > 0.4f)
            add (S::info, -1, TRANS ("A lot of energy at 250-500 Hz (") + juce::String ((int) std::round (master.share[3] * 100.0f)) + TRANS ("%): the mix may sound muddy."));
    }

    // loudness of each track as it sits in the mix, and the typical one
    std::vector<float> levels;
    for (auto& t : tracks)
        if (! t.metrics.silent)
            levels.push_back (t.metrics.lufs + t.faderDb);
    float median = 0.0f;
    if (! levels.empty())
    {
        std::sort (levels.begin(), levels.end());
        median = levels[levels.size() / 2];
    }

    for (int i = 0; i < (int) tracks.size(); ++i)
    {
        auto& t = tracks[(size_t) i];
        auto& m = t.metrics;
        if (m.silent)
        {
            add (S::info, i, t.name + TRANS (" is silent."));
            continue;
        }
        if (m.clippedRuns > 0)
        {
            auto* f = add (S::warning, i, t.name + TRANS (" clips (") + juce::String (m.clippedRuns) + TRANS (" places at full scale). The fader comes after the clipping, so lower the level at the source or in its first plugin. The button marks the places on the ruler."));
            f->fix = Finding::Fix::markers;
            f->times = m.clipTimes;
            f->markerName = TRANS ("Clip: ") + t.name;
            f->fixText = TRANS ("Mark ") + juce::String ((int) m.clipTimes.size()) + TRANS (" places on the ruler");
        }
        if (std::abs (m.dc) > 0.01f)
            add (S::warning, i, t.name + TRANS (" has a DC offset (") + juce::String (m.dc, 3) + TRANS ("). It eats headroom: put a high-pass filter on it."));
        if (m.stereo && m.correlation < -0.2f)
            add (S::warning, i, t.name + TRANS (" has its left and right channels in opposite phase (") + juce::String (m.correlation, 2) + TRANS ("). It disappears in mono."));

        const float level = m.lufs + t.faderDb;
        if (tracks.size() >= 3)
        {
            if (level < median - 12.0f)
            {
                auto* f = add (S::info, i, t.name + TRANS (" is far quieter than the rest (") + juce::String (level, 1) + TRANS (" LUFS against ") + juce::String (median, 1) + TRANS (" typical)."));
                f->fix = Finding::Fix::gain;
                f->fixValue = juce::jlimit (0.0f, 12.0f, median - 8.0f - level);
                f->fixText = t.name + ": +" + juce::String (f->fixValue, 1) + TRANS (" dB");
            }
            else if (level > median + 6.0f)
            {
                auto* f = add (S::info, i, t.name + TRANS (" sticks out: ") + juce::String (level, 1) + TRANS (" LUFS against ") + juce::String (median, 1) + TRANS (" typical."));
                f->fix = Finding::Fix::gain;
                f->fixValue = -juce::jlimit (0.0f, 12.0f, level - median - 3.0f);
                f->fixText = t.name + ": " + juce::String (f->fixValue, 1) + TRANS (" dB");
            }
        }
    }

    // two tracks of similar loudness that both live in the same band
    for (int a = 0; a < (int) tracks.size(); ++a)
        for (int b = a + 1; b < (int) tracks.size(); ++b)
        {
            auto& ma = tracks[(size_t) a].metrics;
            auto& mb = tracks[(size_t) b].metrics;
            if (ma.silent || mb.silent)
                continue;
            const float la = ma.lufs + tracks[(size_t) a].faderDb, lb = mb.lufs + tracks[(size_t) b].faderDb;
            if (std::abs (la - lb) > 8.0f)
                continue;
            for (int band = 0; band < SignalMetrics::numBands; ++band)
                if (ma.share[band] > 0.4f && mb.share[band] > 0.4f)
                {
                    // cut the one that is less committed to the band
                    const int victim = ma.share[band] < mb.share[band] ? a : b;
                    auto* f = add (S::info, a, tracks[(size_t) a].name + TRANS (" and ") + tracks[(size_t) b].name + TRANS (" both sit mostly at ") + bandName (band)
                                                   + TRANS (" and are about equally loud, so they mask each other. Cut that band on ")
                                                   + tracks[(size_t) victim].name + TRANS (" with an EQ, or pan them apart."));
                    f->fix = Finding::Fix::eqCut;
                    f->fixTrack = victim;
                    f->fixFreq = bandCentre (band);
                    f->fixQ = 1.0f;
                    f->fixValue = -3.0f;
                    f->fixText = tracks[(size_t) victim].name + TRANS (": -3 dB at ") + juce::String ((int) std::round (f->fixFreq)) + TRANS (" Hz");
                    break;
                }
        }

    std::stable_sort (out.begin(), out.end(), [] (const Finding& x, const Finding& y) { return x.severity > y.severity; });
    return out;
}

std::vector<float> autoBalance (const std::vector<NamedSignal>& tracks)
{
    std::vector<float> faders;
    std::vector<float> offsets (tracks.size(), 0.0f);
    double power = 0.0;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        auto& m = tracks[i].metrics;
        faders.push_back (tracks[i].faderDb);
        if (m.silent)
            continue;
        const float low = m.share[0] + m.share[1] + m.share[2], high = m.share[5] + m.share[6] + m.share[7];
        offsets[i] = low > 0.6f ? 0.0f : high > 0.5f ? -4.0f : 1.5f;
        power += std::pow (10.0, offsets[i] / 10.0);
    }
    if (power <= 0.0)
        return faders;
    const float shift = -14.0f - (float) (10.0 * std::log10 (power));   // the sum of the tracks lands at -14 LUFS (they are mostly unrelated)
    for (size_t i = 0; i < tracks.size(); ++i)
        if (! tracks[i].metrics.silent)
            faders[i] = juce::jlimit (-40.0f, 6.0f, offsets[i] + shift - tracks[i].metrics.lufs);
    return faders;
}

std::vector<Finding> compareWithReference (const SignalMetrics& master, const SignalMetrics& ref)
{
    std::vector<Finding> out;
    if (master.silent || ref.silent)
        return out;

    // loudness: as the reference, but not into clipping
    const float want = ref.lufs - master.lufs, room = -1.0f - master.peakDb;
    if (std::abs (want) > 1.0f)
    {
        Finding f;
        f.text = TRANS ("Reference: ") + juce::String (ref.lufs, 1) + TRANS (" LUFS, your mix ") + juce::String (master.lufs, 1) + TRANS (" LUFS.");
        f.fix = Finding::Fix::masterGain;
        f.fixValue = juce::jlimit (-24.0f, 12.0f, juce::jmin (want, room));
        if (want > room)
            f.text += TRANS (" The peaks leave only ") + juce::String (juce::jmax (0.0f, room), 1) + TRANS (" dB, so a limiter is needed to get any louder.");
        f.fixText = TRANS ("Master: ") + juce::String (f.fixValue, 1) + TRANS (" dB");
        out.push_back (f);
    }

    // the tilt of the spectrum: the three bands that differ most
    struct Diff { int band; float db; };
    std::vector<Diff> diffs;
    for (int b = 0; b < SignalMetrics::numBands; ++b)
    {
        const float db = 10.0f * std::log10 ((master.share[b] + 1.0e-6f) / (ref.share[b] + 1.0e-6f));
        if (std::abs (db) >= 3.0f)
            diffs.push_back ({ b, db });
    }
    std::sort (diffs.begin(), diffs.end(), [] (auto& x, auto& y) { return std::abs (x.db) > std::abs (y.db); });
    if (diffs.size() > 3)
        diffs.resize (3);
    for (auto& d : diffs)
    {
        Finding f;
        f.text = juce::String (TRANS ("Reference: your mix has ")) + juce::String (std::abs (d.db), 1) + TRANS (" dB ") + (d.db > 0.0f ? "more" : "less") + TRANS (" energy at ")
                 + bandName (d.band) + TRANS (" than the reference.");
        f.fix = Finding::Fix::masterEq;
        f.fixFreq = bandCentre (d.band);
        f.fixQ = 0.8f;
        f.fixValue = -juce::jlimit (-6.0f, 6.0f, d.db * 0.6f);
        f.fixText = TRANS ("Master: ") + juce::String (f.fixValue, 1) + TRANS (" dB at ") + juce::String ((int) std::round (f.fixFreq)) + TRANS (" Hz");
        out.push_back (f);
    }
    return out;
}

namespace
{
constexpr int fitLow = 3, fitHigh = 28;   // third-octave bands 40 Hz .. about 14 kHz

// The response of a bell (the analogue prototype) at a frequency, in dB
float bellDb (float centre, float gainDb, float q, float f)
{
    const float a = std::pow (10.0f, gainDb / 40.0f), x = f / centre, d = 1.0f - x * x;
    const float num = d * d + (x * a / q) * (x * a / q), den = d * d + (x / (a * q)) * (x / (a * q));
    return 10.0f * std::log10 (num / den);
}
}

std::vector<float> spectrumCurve (const SignalMetrics& m)
{
    std::vector<float> curve (SignalMetrics::numFine, 0.0f);
    float mean = 0.0f;
    for (int i = fitLow; i <= fitHigh; ++i)
        mean += m.fine[i];
    mean /= (float) (fitHigh - fitLow + 1);
    for (int i = 0; i < SignalMetrics::numFine; ++i)
        curve[(size_t) i] = juce::jlimit (-40.0f, 40.0f, m.fine[i] - mean);
    return curve;
}

EqFit fitEq (const SignalMetrics& mix, const SignalMetrics& ref)
{
    EqFit fit;
    if (mix.silent || ref.silent)
        return fit;
    const auto a = spectrumCurve (mix), b = spectrumCurve (ref);
    std::vector<float> gap (SignalMetrics::numFine, 0.0f), r (SignalMetrics::numFine, 0.0f);
    for (int i = fitLow; i <= fitHigh; ++i)
        gap[(size_t) i] = b[(size_t) i] - a[(size_t) i];
    for (int i = fitLow; i <= fitHigh; ++i)   // a light smoothing: single bands of a song jump about, and the EQ is broad anyway
        r[(size_t) i] = (gap[(size_t) juce::jmax (fitLow, i - 1)] + 2.0f * gap[(size_t) i] + gap[(size_t) juce::jmin (fitHigh, i + 1)]) / 4.0f;

    auto rms = [&]
    {
        float sum = 0.0f;
        for (int i = fitLow; i <= fitHigh; ++i)
            sum += r[(size_t) i] * r[(size_t) i];
        return std::sqrt (sum / (float) (fitHigh - fitLow + 1));
    };
    fit.rmsBefore = rms();
    for (int n = 0; n < 4; ++n)
    {
        int worst = fitLow;
        for (int i = fitLow; i <= fitHigh; ++i)
            if (std::abs (r[(size_t) i]) > std::abs (r[(size_t) worst]))
                worst = i;
        if (std::abs (r[(size_t) worst]) < 1.5f)
            break;
        EqBand band;
        band.freq = fineCentre (worst);
        band.q = 1.0f;
        band.gainDb = juce::jlimit (-6.0f, 6.0f, r[(size_t) worst] * 0.85f);
        fit.bands.push_back (band);
        for (int i = fitLow; i <= fitHigh; ++i)
            r[(size_t) i] -= bellDb (band.freq, band.gainDb, band.q, fineCentre (i));
    }
    fit.rmsAfter = rms();
    return fit;
}
}
