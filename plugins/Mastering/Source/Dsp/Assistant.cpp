#include "Assistant.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include "../Params.h"
#include "Eq.h"
#include "Imager.h"
#include "Limiter.h"
#include "Loudness.h"
#include "Multiband.h"
#include "Saturator.h"
#include "TruePeak.h"

namespace mst
{
namespace
{
constexpr int fftOrder = 13, N = 1 << fftOrder, hop = N / 2;
constexpr int nb = 28;   // 1/3-octave bands, 31.25 Hz .. 16 kHz

double centreOf(int i) { return 1000.0 * std::pow(2.0, (i - 15) / 3.0); }
int bandOf(double f) { return f < 20.0 ? -1 : (int) std::lround(3.0 * std::log2(f / 1000.0)) + 15; }

double percentile(std::vector<float> v, double p)
{
    if (v.empty()) return -100.0;
    std::sort(v.begin(), v.end());
    return v[(size_t) std::lround(p * (double) (v.size() - 1))];
}

struct Analysis
{
    std::array<double, nb> bandDb {};                    // average energy per 1/3-octave band (dB, relative)
    std::array<std::vector<float>, 4> mbFrameDb;         // per frame, per multiband band: RMS level in dBFS
    std::array<double, 3> sideToMidDb {};                // per imager band
    double subVsBassDb = -100.0;                         // 20-35 Hz against 50-100 Hz
    int frames = 0;
};

// target shape of the average spectrum in 1/3-octave band energy (pink noise is flat there); slope in dB per octave
double targetDb(double f, double slope)
{
    double t = f >= 80.0 ? -slope * std::log2(f / 1000.0) : -slope * std::log2(80.0 / 1000.0) - 12.0 * std::log2(80.0 / f);
    if (f > 12000.0) t -= 3.0 * std::log2(f / 12000.0);
    return t;
}

Analysis analyse(const std::vector<float>& l, const std::vector<float>& r, double fs, const std::function<void(float)>& progress, const std::atomic<bool>& cancel)
{
    Analysis a;
    const size_t n = l.size();
    const int frames = (int) ((n - N) / hop) + 1;

    std::vector<double> frameMs((size_t) frames);
    double meanMs = 0;
    for (int f = 0; f < frames; ++f)
    {
        double e = 0;
        for (int i = 0; i < N; ++i) { const size_t k = (size_t) f * hop + (size_t) i; e += (double) l[k] * l[k] + (double) r[k] * r[k]; }
        frameMs[(size_t) f] = e / (2.0 * N);
        meanMs += frameMs[(size_t) f];
    }
    meanMs /= frames;
    const double gate = meanMs * 0.03;   // frames more than 15 dB under the average power are pauses, not music

    juce::dsp::FFT fft(fftOrder);
    juce::dsp::WindowingFunction<float> window((size_t) N, juce::dsp::WindowingFunction<float>::hann);
    std::vector<float> m((size_t) 2 * N), s((size_t) 2 * N);
    std::array<double, nb> energy {};
    std::array<double, 3> em {}, es {};
    double sub = 0, bass = 0;
    const double bin = fs / N;

    for (int f = 0; f < frames; ++f)
    {
        if (cancel.load()) return a;
        progress(0.4f * (float) f / (float) frames);
        if (frameMs[(size_t) f] < gate) continue;
        std::fill(m.begin(), m.end(), 0.f);
        std::fill(s.begin(), s.end(), 0.f);
        for (int i = 0; i < N; ++i)
        {
            const size_t k = (size_t) f * hop + (size_t) i;
            m[(size_t) i] = 0.5f * (l[k] + r[k]);
            s[(size_t) i] = 0.5f * (l[k] - r[k]);
        }
        window.multiplyWithWindowingTable(m.data(), (size_t) N);
        window.multiplyWithWindowingTable(s.data(), (size_t) N);
        fft.performFrequencyOnlyForwardTransform(m.data(), true);
        fft.performFrequencyOnlyForwardTransform(s.data(), true);

        std::array<double, 4> mb {};
        for (int k = 1; k <= N / 2; ++k)
        {
            const double freq = k * bin, pm = (double) m[(size_t) k] * m[(size_t) k], ps = (double) s[(size_t) k] * s[(size_t) k];
            const int b = bandOf(freq);
            if (b >= 0 && b < nb) energy[(size_t) b] += pm + ps;
            mb[freq < 120 ? 0u : freq < 1000 ? 1u : freq < 6000 ? 2u : 3u] += pm + ps;
            const size_t ib = freq < 150 ? 0u : freq < 4000 ? 1u : 2u;
            em[ib] += pm;
            es[ib] += ps;
            if (freq >= 20 && freq < 35) sub += pm + ps;
            if (freq >= 50 && freq < 100) bass += pm + ps;
        }
        for (size_t b = 0; b < 4; ++b)
            a.mbFrameDb[b].push_back((float) (10.0 * std::log10(std::max(16.0 * mb[b] / (3.0 * N * (double) N), 1e-12))));
        ++a.frames;
    }
    for (int b = 0; b < nb; ++b)
        a.bandDb[(size_t) b] = 10.0 * std::log10(std::max(energy[(size_t) b], 1e-20));
    for (size_t b = 0; b < 3; ++b)
        a.sideToMidDb[b] = 10.0 * std::log10(std::max(es[b], 1e-20) / std::max(em[b], 1e-20));
    a.subVsBassDb = 10.0 * std::log10(std::max(sub, 1e-20) / std::max(bass, 1e-20));
    return a;
}

struct Chain
{
    std::array<EqBandParams, eqBands> eq;
    std::array<BandParams, 4> mb;
    float xo[3] = { 120.f, 1000.f, 6000.f };
    float imgX[2] = { 150.f, 4000.f };
    std::array<float, 3> width { 100.f, 100.f, 100.f };
    float limGainDb = 0.f, ceilingDb = -1.f, releaseMs = 100.f;
};

void push(AssistantPlan& p, const juce::String& id, float v) { p.values.emplace_back(id, v); }

void exportChain(AssistantPlan& p, const Chain& c)
{
    push(p, id::eqOn, 1.f);
    for (int b = 0; b < eqBands; ++b)
    {
        const auto& e = c.eq[(size_t) b];
        push(p, eqId(b, "On"), 1.f);
        push(p, eqId(b, "Freq"), e.freq);
        push(p, eqId(b, "Gain"), e.gainDb);
        push(p, eqId(b, "Q"), e.q);
        push(p, eqId(b, "Place"), 0.f);
        if (b == 0 || b == eqBands - 1) push(p, eqId(b, "Type"), (float) e.cut);
    }
    push(p, id::mbOn, 1.f);
    push(p, id::xo1, c.xo[0]);
    push(p, id::xo2, c.xo[1]);
    push(p, id::xo3, c.xo[2]);
    for (int b = 0; b < 4; ++b)
    {
        const auto& m = c.mb[(size_t) b];
        push(p, bandId(b, "Thr"), m.thresholdDb);
        push(p, bandId(b, "Rat"), m.ratio);
        push(p, bandId(b, "Att"), m.attackMs);
        push(p, bandId(b, "Rel"), m.releaseMs);
        push(p, bandId(b, "Gain"), 0.f);
        push(p, bandId(b, "Solo"), 0.f);
        push(p, bandId(b, "Byp"), 0.f);
    }
    push(p, id::imgOn, 1.f);
    push(p, id::imgX1, c.imgX[0]);
    push(p, id::imgX2, c.imgX[1]);
    push(p, id::imgW1, c.width[0]);
    push(p, id::imgW2, c.width[1]);
    push(p, id::imgW3, c.width[2]);
    push(p, id::limOn, 1.f);
    push(p, id::limGain, c.limGainDb);
    push(p, id::limCeil, c.ceilingDb);
    push(p, id::limRel, c.releaseMs);
}

float round1(float v) { return std::round(v * 10.f) / 10.f; }

// ---- matching a reference ----------------------------------------------------------------------------------------
using Curve = std::array<double, nb>;

// which 1/3-octave bands are worth comparing: 40 Hz and up, where the reference is not practically empty
std::array<bool, nb> comparable(const Analysis& ref)
{
    const double top = *std::max_element(ref.bandDb.begin(), ref.bandDb.end());
    std::array<bool, nb> use {};
    for (int b = 0; b < nb; ++b)
        use[(size_t) b] = centreOf(b) >= 39.0 && ref.bandDb[(size_t) b] > top - 50.0;
    return use;
}

// what is missing to sound like the reference, per band, with the overall level taken out
Curve missing(const Analysis& have, const Analysis& ref)
{
    const auto use = comparable(ref);
    Curve d {};
    double mean = 0;
    int cnt = 0;
    for (size_t b = 0; b < nb; ++b)
        if (use[b]) { d[b] = ref.bandDb[b] - have.bandDb[b]; mean += d[b]; ++cnt; }
    for (size_t b = 0; b < nb; ++b)
        if (use[b]) d[b] -= mean / std::max(cnt, 1);
    return d;
}

double rms(const Curve& d)
{
    double e = 0;
    int cnt = 0;
    for (double v : d)
        if (v != 0.0) { e += v * v; ++cnt; }
    return std::sqrt(e / std::max(cnt, 1));
}

double responseDb(const Biquad& c, double f, double fs)
{
    const double w = 2.0 * 3.14159265358979323846 * f / fs;
    const auto z = std::polar(1.0, -w), z2 = z * z;
    return 20.0 * std::log10(std::max(std::abs((c.b0 + c.b1 * z + c.b2 * z2) / (1.0 + c.a1 * z + c.a2 * z2)), 1e-9));
}

// adds to the EQ gains what brings the curve closest (least squares, one band at a time, overlaps accounted for)
void fitEq(Chain& c, const Curve& want, const std::array<bool, nb>& use, double fs)
{
    std::array<Curve, eqBands> shape {};   // response of each band per dB of gain
    for (int k = 0; k < eqBands; ++k)
        if (c.eq[(size_t) k].cut == 0)
        {
            const auto bq = makeEqBiquad(eqBandType(k), fs, c.eq[(size_t) k].freq, 6.0, c.eq[(size_t) k].q);
            for (int b = 0; b < nb; ++b)
                shape[(size_t) k][(size_t) b] = responseDb(bq, std::min(centreOf(b), 0.45 * fs), fs) / 6.0;
        }

    std::array<double, eqBands> add {};
    for (int it = 0; it < 40; ++it)
        for (size_t k = 0; k < eqBands; ++k)
        {
            if (c.eq[k].cut != 0) continue;
            Curve left {};
            double mean = 0;
            int cnt = 0;
            for (size_t b = 0; b < nb; ++b)
                if (use[b])
                {
                    left[b] = want[b];
                    for (size_t j = 0; j < eqBands; ++j) left[b] -= add[j] * shape[j][b];
                    mean += left[b];
                    ++cnt;
                }
            mean /= std::max(cnt, 1);   // overall level is the limiter's job
            // the small pull towards zero keeps all bands from drifting the same way, which would only change the level
            constexpr double pull = 0.3;
            double num = -pull * (c.eq[k].gainDb + add[k]), den = pull;
            for (size_t b = 0; b < nb; ++b)
                if (use[b]) { num += (left[b] - mean) * shape[k][b]; den += shape[k][b] * shape[k][b]; }
            const double g = c.eq[k].gainDb;
            add[k] = std::clamp(g + add[k] + num / den, -12.0, 12.0) - g;
        }
    for (size_t k = 0; k < eqBands; ++k)
        c.eq[k].gainDb = round1((float) (c.eq[k].gainDb + add[k]));
}
}

AssistantPlan runAssistant(const std::vector<float>& l, const std::vector<float>& r, double fs, const AssistantSettings& st,
                           const std::function<void(float)>& progress, const std::atomic<bool>& cancel)
{
    AssistantPlan plan;
    if ((double) l.size() < assistantMinSeconds * fs)
    {
        plan.report = "Play at least 3 seconds of the loudest part of the track.";
        return plan;
    }

    const auto a = analyse(l, r, fs, progress, cancel);
    if (cancel.load()) return plan;
    if (a.frames < 4)
    {
        plan.report = "The signal is too quiet to analyse.";
        return plan;
    }

    const bool matching = (double) st.refL.size() >= assistantMinSeconds * fs;
    Analysis ref;
    float targetLufs = st.targetLufs;
    if (matching)
    {
        ref = analyse(st.refL, st.refR, fs, [](float) {}, cancel);
        if (cancel.load()) return plan;
        LoudnessMeter lm;
        lm.prepare(fs);
        lm.process(st.refL.data(), st.refR.data(), (int) st.refL.size());
        if (ref.frames < 4 || lm.integrated() < -60.f)
        {
            plan.report = "The reference is too quiet to analyse.";
            return plan;
        }
        targetLufs = lm.integrated();
    }

    Chain c;
    juce::String rep;
    static const float att[4] = { 30.f, 20.f, 10.f, 5.f }, rel[4] = { 250.f, 200.f, 120.f, 100.f };
    const std::array<bool, 4> solo {};
    const size_t n = l.size();
    std::vector<float> pl, pr;
    auto renderTone = [&]   // EQ, multiband and imager over the captured audio, into pl / pr
    {
        pl = l;
        pr = r;
        Eq eq;
        Multiband mb;
        Imager im;
        eq.prepare(fs);
        mb.prepare(fs, 512);
        im.prepare(fs, 512);
        mb.setCrossovers(c.xo[0], c.xo[1], c.xo[2]);
        for (size_t i = 0; i < n; i += 512)
        {
            if (cancel.load()) return;
            const int len = (int) std::min<size_t>(512, n - i);
            eq.process(pl.data() + i, pr.data() + i, len, c.eq);
            mb.process(pl.data() + i, pr.data() + i, len, c.mb, solo);
            im.process(pl.data() + i, pr.data() + i, len, c.imgX[0], c.imgX[1], c.width);
        }
    };

    if (!matching)
    {
    // ---- tonal balance -----------------------------------------------------------------------------------
    const double slope = st.style == 1 ? 2.3 : st.style == 2 ? 0.7 : 1.5;
    std::array<double, nb> dev {};
    double mean = 0;
    int cnt = 0;
    for (int b = 0; b < nb; ++b)
        if (centreOf(b) >= 125.0 && centreOf(b) <= 8000.0) { mean += a.bandDb[(size_t) b] - targetDb(centreOf(b), slope); ++cnt; }
    mean /= cnt;
    for (int b = 0; b < nb; ++b)
        dev[(size_t) b] = a.bandDb[(size_t) b] - targetDb(centreOf(b), slope) - mean;

    auto avg = [&](double lo, double hi)
    {
        double sum = 0;
        int n = 0;
        for (int b = 0; b < nb; ++b)
            if (centreOf(b) >= lo * 0.99 && centreOf(b) <= hi * 1.01) { sum += dev[(size_t) b]; ++n; }
        return n ? sum / n : 0.0;
    };
    constexpr double strength = 0.6;
    struct Region { float freq, q; double lo, hi, cap; };
    const Region regions[eqBands] = { { 90.f, 0.71f, 30, 125, 4 }, { 250.f, 0.8f, 160, 400, 5 }, { 600.f, 0.8f, 500, 1000, 5 },
                                      { 1800.f, 0.8f, 1250, 3150, 5 }, { 5000.f, 0.8f, 4000, 6300, 5 }, { 10000.f, 0.71f, 8000, 16000, 5 } };
    juce::String eqText;
    for (int b = 0; b < eqBands; ++b)
    {
        auto& e = c.eq[(size_t) b];
        e.freq = regions[b].freq;
        e.q = regions[b].q;
        float g = (float) std::clamp(-strength * avg(regions[b].lo, regions[b].hi), -regions[b].cap, regions[b].cap);
        g = round1(g);
        e.gainDb = std::abs(g) < 0.5f ? 0.f : g;
    }
    if (a.subVsBassDb > -12.0)   // rumble under 35 Hz: a high-pass is worth more than a shelf
    {
        c.eq[0] = { 1, true, 30.f, 0.f, 0.71f, 0 };
        eqText = "high-pass 30 Hz (sub-bass rumble), ";
    }
    for (int b = (c.eq[0].cut ? 1 : 0); b < eqBands; ++b)
    {
        const auto& e = c.eq[(size_t) b];
        if (e.gainDb != 0.f)
            eqText += (e.freq >= 1000.f ? juce::String(e.freq / 1000.f, 1) + " kHz" : juce::String((int) e.freq) + " Hz") + " " + (e.gainDb > 0 ? "+" : "") + juce::String(e.gainDb, 1) + " dB, ";
    }
    rep << "Tonal balance (" << (st.style == 1 ? "warm" : st.style == 2 ? "bright" : "balanced") << "): "
        << (eqText.isEmpty() ? juce::String("already close to the target, EQ left flat") : eqText.dropLastCharacters(2)) << "\n";

    // ---- compression ---------------------------------------------------------------------------------------
    juce::String mbText;
    for (size_t b = 0; b < 4; ++b)
    {
        const double p80 = percentile(a.mbFrameDb[b], 0.8), p25 = percentile(a.mbFrameDb[b], 0.25), spread = p80 - p25;
        auto& m = c.mb[b];
        m.thresholdDb = (float) std::clamp(p80 + 2.0, -50.0, -6.0);
        m.ratio = round1((float) std::clamp(1.3 + spread / 9.0, 1.3, 3.0));
        m.attackMs = att[b];
        m.releaseMs = rel[b];
        mbText += juce::String(m.ratio, 1) + ":1, ";
    }
    rep << "Compression ratios (low to high): " << mbText.dropLastCharacters(2) << ", thresholds just above each band's typical level\n";

    // ---- stereo ------------------------------------------------------------------------------------------------
    juce::String stText;
    if (a.sideToMidDb[0] > -25.0) { c.width[0] = 0.f; stText += "bass to mono, "; }
    if (a.sideToMidDb[2] < -40.0) stText += "the signal is practically mono, ";
    else if (a.sideToMidDb[2] < -15.0) { c.width[2] = 130.f; stText += "highs wider (" + juce::String(a.sideToMidDb[2], 0) + " dB side/mid), "; }
    else if (a.sideToMidDb[2] > -6.0) { c.width[2] = 90.f; stText += "highs narrower, "; }
    rep << "Stereo: " << (stText.isEmpty() ? juce::String("width is fine, left as it is") : stText.dropLastCharacters(2)) << "\n";

    renderTone();
    }
    else
    {
        const auto use = comparable(ref);
        const auto first = missing(a, ref);
        plan.toneBeforeDb = (float) rms(first);
        for (int b = 0; b < eqBands; ++b)
        {
            static const float freq[eqBands] = { 90.f, 250.f, 600.f, 1800.f, 5000.f, 10000.f };
            c.eq[(size_t) b] = { 0, true, freq[b], 0.f, b == 0 || b == eqBands - 1 ? 0.71f : 0.8f, 0 };
        }
        if (a.subVsBassDb > -18.0 && a.subVsBassDb > ref.subVsBassDb + 6.0)
            c.eq[0] = { 1, true, 30.f, 0.f, 0.71f, 0 };

        // stereo: scale each band's side signal to the reference's side/mid ratio
        for (size_t b = 0; b < 3; ++b)
            if (a.sideToMidDb[b] > -40.0)
                c.width[b] = (float) std::round(std::clamp(100.0 * std::pow(10.0, (ref.sideToMidDb[b] - a.sideToMidDb[b]) / 20.0), 0.0, 200.0));

        // tone: EQ first, then compressor thresholds from the equalised signal, then correct the EQ for what is left
        for (auto& m : c.mb) m.bypass = true;
        fitEq(c, first, use, fs);
        renderTone();
        if (cancel.load()) return plan;
        progress(0.45f);
        const auto eqd = analyse(pl, pr, fs, [](float) {}, cancel);
        if (cancel.load()) return plan;
        juce::String mbText;
        for (size_t b = 0; b < 4; ++b)
        {
            const double mine = percentile(eqd.mbFrameDb[b], 0.8) - percentile(eqd.mbFrameDb[b], 0.25);
            const double theirs = percentile(ref.mbFrameDb[b], 0.8) - percentile(ref.mbFrameDb[b], 0.25);
            auto& m = c.mb[b];
            m.bypass = false;
            m.ratio = mine > theirs + 1.0 ? round1((float) std::clamp(mine / std::max(theirs, 2.0), 1.2, 3.5)) : 1.f;
            m.thresholdDb = (float) std::clamp(percentile(eqd.mbFrameDb[b], 0.5), -50.0, -6.0);
            m.attackMs = att[b];
            m.releaseMs = rel[b];
            mbText += juce::String(m.ratio, 1) + ":1, ";
        }
        Curve left {};
        for (int pass = 0; pass < 3; ++pass)
        {
            renderTone();
            if (cancel.load()) return plan;
            const auto now = analyse(pl, pr, fs, [](float) {}, cancel);
            if (cancel.load()) return plan;
            left = missing(now, ref);
            progress(0.45f + 0.05f * (float) (pass + 1));
            if (pass < 2) fitEq(c, left, use, fs);
        }
        plan.toneAfterDb = (float) rms(left);

        juce::String eqText = c.eq[0].cut ? "high-pass 30 Hz, " : "";
        for (const auto& e : c.eq)
            if (e.cut == 0 && std::abs(e.gainDb) >= 0.5f)
                eqText += (e.freq >= 1000.f ? juce::String(e.freq / 1000.f, 1) + " kHz" : juce::String((int) e.freq) + " Hz") + " " + (e.gainDb > 0 ? "+" : "") + juce::String(e.gainDb, 1) + " dB, ";
        rep << "Tone vs reference: " << juce::String(plan.toneBeforeDb, 1) << " dB apart before, " << juce::String(plan.toneAfterDb, 1) << " dB after\n"
            << "EQ: " << (eqText.isEmpty() ? juce::String("flat") : eqText.dropLastCharacters(2)) << "\n"
            << "Compression ratios (low to high): " << mbText.dropLastCharacters(2) << "\n"
            << "Stereo width (low, mid, high): " << juce::String((int) c.width[0]) << " %, " << juce::String((int) c.width[1]) << " %, " << juce::String((int) c.width[2]) << " %\n";
    }

    // ---- loudness and saturation ----------------------------------------------------------------------------------
    // The limiter gain is adjusted until the measured loudness matches the target (gain -> saturator -> limiter, as in the
    // processor). If the limiter then has to work hard on a mix that still has sharp peaks, a mild saturator takes part of
    // that work: the mildest setting that is enough wins.
    c.releaseMs = targetLufs <= -13.f ? 150.f : targetLufs <= -10.f ? 100.f : 70.f;

    struct Result
    {
        float gain = 0.f, lufs = -200.f, hardRed = 0.f, maxRed = 0.f, tp = -200.f;
    };
    std::vector<float> ol(n), orr(n);
    auto render = [&](float gainDb, float satDrive, float satMix, bool wantPeak = false)
    {
        Saturator sat;
        sat.prepare(fs, 512);
        Limiter lim;
        lim.prepare(fs);
        lim.setParams(c.ceilingDb, c.releaseMs);
        LoudnessMeter lm;
        lm.prepare(fs);
        const float g = std::pow(10.f, gainDb / 20.f);
        std::vector<float> reductions;
        for (size_t i = 0; i < n; i += 512)
        {
            const int len = (int) std::min<size_t>(512, n - i);
            for (int k = 0; k < len; ++k) { ol[i + (size_t) k] = pl[i + (size_t) k] * g; orr[i + (size_t) k] = pr[i + (size_t) k] * g; }
            if (satMix > 0.f) sat.process(ol.data() + i, orr.data() + i, len, true, satDrive, satMix);
            lim.process(ol.data() + i, orr.data() + i, len);
            lm.process(ol.data() + i, orr.data() + i, len);
            reductions.push_back(lim.takeReduction());
        }
        Result res;
        res.gain = gainDb;
        res.lufs = lm.integrated();
        res.maxRed = *std::max_element(reductions.begin(), reductions.end());
        res.hardRed = (float) percentile(std::move(reductions), 0.95);   // what the limiter does on the loud moments
        if (wantPeak)
        {
            TruePeak tl, tr;
            float pk = 0.f;
            for (size_t i = 0; i < n; ++i) pk = std::max(pk, std::max(tl.push(ol[i]), tr.push(orr[i])));
            res.tp = 20.f * std::log10(std::max(pk, 1e-6f));
        }
        return res;
    };

    float inputLufs = -200.f;
    auto solve = [&](float satDrive, float satMix, float from, float to)
    {
        auto cur = render(0.f, satDrive, satMix), prev = cur;
        if (satMix <= 0.f) inputLufs = cur.lufs;
        for (int it = 0; it < 7 && std::abs(cur.lufs - targetLufs) > 0.15f && !cancel.load(); ++it)
        {
            progress(from + (to - from) * (float) it / 7.f);
            float step = targetLufs - cur.lufs;
            if (it > 0 && std::abs(cur.gain - prev.gain) > 0.01f)
                step /= std::clamp((cur.lufs - prev.lufs) / (cur.gain - prev.gain), 0.25f, 1.f);
            prev = cur;
            cur = render(std::clamp(cur.gain + step, 0.f, 24.f), satDrive, satMix);
            if (cur.gain >= 24.f && cur.lufs < targetLufs) break;
        }
        return render(round1(cur.gain), satDrive, satMix, true);
    };

    auto best = solve(0.f, 0.f, 0.6f, 0.7f);
    if (cancel.load()) return plan;

    double peak = 0, power = 0;
    for (size_t i = 0; i < n; ++i)
    {
        peak = std::max(peak, (double) std::max(std::abs(l[i]), std::abs(r[i])));
        power += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
    }
    const double crestDb = 20.0 * std::log10(std::max(peak, 1e-9)) - 10.0 * std::log10(std::max(power / (double) n, 1e-18));

    constexpr float tooMuchDb = 3.f, worthItDb = 0.5f;
    constexpr double denseCrestDb = 9.0;
    juce::String satText;
    float satDrive = 0.f, satMix = 0.f;
    if (best.hardRed <= tooMuchDb)
        satText = "off, the limiter has little to do (" + juce::String(best.hardRed, 1) + " dB on the loud moments)";
    else if (crestDb < denseCrestDb)
        satText = "off, the mix is already dense (peaks only " + juce::String(crestDb, 1) + " dB over the average), more distortion would hurt";
    else
    {
        const float without = best.hardRed;
        const float options[3][2] = { { 3.f, 25.f }, { 4.5f, 35.f }, { 6.f, 50.f } };
        for (int k = 0; k < 3; ++k)
        {
            const auto res = solve(options[k][0], options[k][1], 0.7f + 0.1f * (float) k, 0.8f + 0.1f * (float) k);
            if (cancel.load()) return plan;
            if (res.hardRed < best.hardRed - (satMix > 0.f ? 0.2f : worthItDb))
            {
                best = res;
                satDrive = options[k][0];
                satMix = options[k][1];
            }
            if (best.hardRed <= tooMuchDb) break;
        }
        if (satMix > 0.f)
            satText = "on, drive " + juce::String(satDrive, 1) + " dB, mix " + juce::String((int) satMix) + " %: it takes the limiting on the loud moments from "
                      + juce::String(without, 1) + " to " + juce::String(best.hardRed, 1) + " dB";
        else
            satText = "off, it would not ease the limiter on this material";
    }
    rep << "Saturator: " << satText << "\n";

    c.limGainDb = best.gain;
    const float got = best.lufs;
    plan.outputLufs = got;
    plan.truePeakDb = best.tp;

    rep << "Loudness: " << juce::String(inputLufs, 1) << " LUFS after tone and dynamics -> " << juce::String(got, 1) << " LUFS (target "
        << juce::String(targetLufs, 1) << "), limiter gain " << juce::String(c.limGainDb, 1) << " dB, up to " << juce::String(best.maxRed, 1)
        << " dB of limiting, true peak " << juce::String(best.tp, 1) << " dBTP";
    if (std::abs(got - targetLufs) > 0.5f)
        rep << "\nThe target could not be reached" << (got < targetLufs ? " within +24 dB of limiter gain." : ".");

    push(plan, id::satOn, satMix > 0.f ? 1.f : 0.f);
    if (satMix > 0.f)
    {
        push(plan, id::satDrive, satDrive);
        push(plan, id::satMix, satMix);
    }
    exportChain(plan, c);
    plan.report = rep;
    plan.ok = true;
    progress(1.f);
    return plan;
}
}
