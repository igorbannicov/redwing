// Offline checks of the DSP and the whole chain. Usage: MasteringCheck [editor.png]
// Prints one line per check and ends with "ALL OK" (exit code 0) or "FAILED" (exit code 1).
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <functional>
#include <random>
#include "Dsp/Assistant.h"
#include "Dsp/Eq.h"
#include "Dsp/Imager.h"
#include "Dsp/Saturator.h"
#include "Ui/Editor.h"
#include "PluginProcessor.h"

static int failures = 0;

static void check(bool ok, const juce::String& what, const juce::String& detail = {})
{
    std::printf("%s  %s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), detail.toRawUTF8());
    if (!ok) ++failures;
}

static double db(double lin) { return 20.0 * std::log10(std::max(lin, 1e-12)); }

// Independent true-peak estimate: 16x sinc interpolation, Blackman window, 64 taps each side.
static double truePeakDb(const std::vector<float>& x, int from)
{
    constexpr double pi = 3.14159265358979323846;
    constexpr int os = 16, span = 64;
    std::vector<double> h((size_t) (2 * span * os + 1));
    for (int i = 0; i < (int) h.size(); ++i)
    {
        const double t = (double) (i - span * os) / os;
        const double s = std::abs(t) < 1e-12 ? 1.0 : std::sin(pi * t) / (pi * t);
        const double w = 0.42 - 0.5 * std::cos(pi * i / (span * os)) + 0.08 * std::cos(2 * pi * i / (span * os));
        h[(size_t) i] = s * w;
    }
    double peak = 0;
    for (int n = from + span; n < (int) x.size() - span; ++n)
        for (int k = 0; k < os; ++k)
        {
            double acc = 0;
            for (int m = -span + 1; m <= span; ++m)
                acc += x[(size_t) (n + m)] * h[(size_t) ((m * os - k) + span * os)];
            peak = std::max(peak, std::abs(acc));
        }
    return db(peak);
}

static void testLoudness(double fs)
{
    mst::LoudnessMeter m;
    m.prepare(fs);
    const int n = (int) (fs * 20);
    std::vector<float> s((size_t) n);
    for (int i = 0; i < n; ++i)
        s[(size_t) i] = 0.1f * (float) std::sin(2 * 3.14159265358979 * 997.0 * i / fs);   // -20 dBFS
    m.process(s.data(), s.data(), n);
    check(std::abs(m.integrated() + 20.0f) < 0.1f, "loudness 997 Hz -20 dBFS stereo = -20.0 LUFS @" + juce::String(fs),
          "got " + juce::String(m.integrated(), 2));
    check(std::abs(m.momentary() + 20.0f) < 0.1f && std::abs(m.shortTermLufs() + 20.0f) < 0.1f, "momentary and short-term agree",
          juce::String(m.momentary(), 2) + " / " + juce::String(m.shortTermLufs(), 2));

    // gating: 10 s of -20, then 10 s of -60 (below the relative gate): integrated stays at -20.7
    mst::LoudnessMeter g;
    g.prepare(fs);
    g.process(s.data(), s.data(), n / 2);
    std::vector<float> quiet((size_t) n / 2);
    for (size_t i = 0; i < quiet.size(); ++i) quiet[i] = s[i] * 0.01f;
    g.process(quiet.data(), quiet.data(), n / 2);
    check(std::abs(g.integrated() + 20.0f) < 0.15f, "relative gate ignores the quiet half", "got " + juce::String(g.integrated(), 2));
}

static void testTruePeak()
{
    mst::TruePeak tp;
    float peak = 0;
    const double fs = 48000;
    for (int i = 0; i < 4800; ++i)   // fs/4 sine at 45 degrees: every sample is +-0.707, the real peak is 1.0
        peak = std::max(peak, tp.push((float) std::sin(2 * 3.14159265358979 * (fs / 4) * i / fs + 0.785398)));
    check(peak > 0.98f && peak < 1.02f, "true peak of fs/4 sine at 45 deg is 1.0", "got " + juce::String(peak, 3));
}

static void testCrossover(double fs)
{
    mst::Multiband mb;
    mb.prepare(fs, 512);
    mb.setCrossovers(120.f, 1000.f, 6000.f);
    std::array<mst::BandParams, 4> bp;
    for (auto& b : bp) { b.ratio = 1.f; b.gainDb = 0.f; }
    const std::array<bool, 4> solo {};
    double worst = 0;
    for (double f : { 40.0, 100.0, 120.0, 300.0, 1000.0, 2500.0, 6000.0, 12000.0 })
    {
        mb.reset();
        std::vector<float> l((size_t) fs), r;
        for (size_t i = 0; i < l.size(); ++i) l[i] = 0.3f * (float) std::sin(2 * 3.14159265358979 * f * (double) i / fs);
        r = l;
        const auto in = l;
        for (size_t i = 0; i < l.size(); i += 512)
            mb.process(l.data() + i, r.data() + i, (int) std::min<size_t>(512, l.size() - i), bp, solo);
        double a = 0, b = 0;
        for (size_t i = l.size() / 2; i < l.size(); ++i) { a += in[i] * in[i]; b += l[i] * l[i]; }
        worst = std::max(worst, std::abs(db(std::sqrt(b / a))));
    }
    check(worst < 0.1, "bands sum flat (ratio 1) @" + juce::String(fs), "worst deviation " + juce::String(worst, 3) + " dB");
}

static void testCompressor()
{
    const double fs = 48000;
    mst::Multiband mb;
    mb.prepare(fs, 512);
    mb.setCrossovers(120.f, 1000.f, 6000.f);
    std::array<mst::BandParams, 4> bp;
    for (auto& b : bp) b.ratio = 1.f;
    bp[2].thresholdDb = -30.f;
    bp[2].ratio = 4.f;
    bp[2].attackMs = 5.f;
    const std::array<bool, 4> solo {};
    std::vector<float> l((size_t) fs * 2), r;
    for (size_t i = 0; i < l.size(); ++i) l[i] = 0.316f * (float) std::sin(2 * 3.14159265358979 * 2500.0 * (double) i / fs);   // -10 dBFS
    r = l;
    for (size_t i = 0; i < l.size(); i += 512)
        mb.process(l.data() + i, r.data() + i, (int) std::min<size_t>(512, l.size() - i), bp, solo);
    double b = 0;
    for (size_t i = l.size() - 4800; i < l.size(); ++i) b += l[i] * l[i];
    const double outDb = db(std::sqrt(b / 4800 * 2));   // peak level
    // -10 dB in, threshold -30, 4:1 -> 20 over -> 15 dB of reduction in the band (the rest of the sine leaks into the
    // neighbouring bands, which the 24 dB/oct crossovers allow, so the output falls by less than 15 dB)
    const float gr = mb.takeReduction(2);
    check(std::abs(gr - 15.f) < 1.f, "compressor 4:1, 20 dB over threshold gives 15 dB reduction", "meter " + juce::String(gr, 2) + " dB");
    check(outDb < -20.0 && outDb > -26.0, "the output follows", "out " + juce::String(outDb, 2) + " dBFS");
}

static void testLimiter(double fs)
{
    mst::Limiter lim;
    lim.prepare(fs);
    lim.setParams(-1.f, 100.f);

    // below the ceiling: a pure delay, bit exact
    {
        std::vector<float> l(24000), r(24000);
        std::mt19937 rng(1);
        std::uniform_real_distribution<float> d(-0.3f, 0.3f);
        for (auto& v : l) v = d(rng);
        r = l;
        const auto in = l;
        lim.process(l.data(), r.data(), (int) l.size());
        bool exact = true;
        for (size_t i = (size_t) lim.latency(); i < l.size(); ++i) exact = exact && l[i] == in[i - (size_t) lim.latency()];
        check(exact, "limiter below ceiling is a bit-exact delay @" + juce::String(fs), "latency " + juce::String(lim.latency()));
    }

    // hot signal: noise at +14 dB over the ceiling plus fs/4 sines at awkward phases
    lim.reset();
    const int n = (int) fs * 3;
    std::vector<float> l((size_t) n), r((size_t) n);
    std::mt19937 rng(2);
    std::normal_distribution<float> nd(0.f, 0.5f);
    for (int i = 0; i < n; ++i)
    {
        const float burst = (i / 24000) % 2 ? 1.f : 0.f;
        l[(size_t) i] = 2.f * nd(rng) * 0.4f + burst * 2.f * (float) std::sin(2 * 3.14159265358979 * (fs / 4) * i / fs + 0.7);
        r[(size_t) i] = 2.f * nd(rng) * 0.4f + burst * 1.5f * (float) std::sin(2 * 3.14159265358979 * 8000.0 * i / fs + 0.3);
    }
    for (int i = 0; i < n; i += 512)
        lim.process(l.data() + i, r.data() + i, std::min(512, n - i));
    const double ceiling = -1.0;
    const double tpL = truePeakDb(l, lim.latency() * 2), tpR = truePeakDb(r, lim.latency() * 2);
    check(tpL < ceiling + 0.05 && tpR < ceiling + 0.05, "limiter keeps true peak under -1 dBTP @" + juce::String(fs),
          "L " + juce::String(tpL, 2) + "  R " + juce::String(tpR, 2));
    double rms = 0;
    for (int i = n / 2; i < n; ++i) rms += l[(size_t) i] * l[(size_t) i];
    check(db(std::sqrt(rms / (n / 2))) > -12.0, "limiter does not flatten everything", "rms " + juce::String(db(std::sqrt(rms / (n / 2))), 1) + " dBFS");
}

static double sineGainDb(mst::Eq& eq, const std::array<mst::EqBandParams, mst::eqBands>& bp, double f, float lAmp, float rAmp, double fs, int channel)
{
    eq.reset();
    std::vector<float> l((size_t) fs), r((size_t) fs);
    for (size_t i = 0; i < l.size(); ++i)
    {
        const float v = (float) std::sin(2 * 3.14159265358979 * f * (double) i / fs);
        l[i] = lAmp * v;
        r[i] = rAmp * v;
    }
    const auto in = channel == 0 ? l : r;
    for (size_t i = 0; i < l.size(); i += 512)
        eq.process(l.data() + i, r.data() + i, (int) std::min<size_t>(512, l.size() - i), bp);
    const auto& out = channel == 0 ? l : r;
    double a = 0, b = 0;
    for (size_t i = l.size() / 2; i < l.size(); ++i) { a += in[i] * in[i]; b += out[i] * out[i]; }
    return a > 0 ? db(std::sqrt(b / a)) : -200.0;
}

static void testEq(double fs)
{
    mst::Eq eq;
    eq.prepare(fs);
    std::array<mst::EqBandParams, mst::eqBands> bp;
    for (int b = 0; b < mst::eqBands; ++b) bp[(size_t) b].freq = 60.f * std::pow(3.f, (float) b);

    check(std::abs(sineGainDb(eq, bp, 1000, 0.3f, 0.3f, fs, 0)) < 0.001, "EQ with all gains at 0 is transparent @" + juce::String(fs));

    bp[3] = { 0, true, 1000.f, 6.f, 1.f, 0 };   // bell +6 dB at 1 kHz
    const double atCentre = sineGainDb(eq, bp, 1000, 0.3f, 0.3f, fs, 0), far = sineGainDb(eq, bp, 60, 0.3f, 0.3f, fs, 0);
    check(std::abs(atCentre - 6.0) < 0.05 && std::abs(far) < 0.3, "bell +6 dB: 6 dB at its centre, flat far away @" + juce::String(fs),
          juce::String(atCentre, 3) + " / " + juce::String(far, 3));

    // the drawn curve (magnitudeDb) and the real signal agree
    const auto c = mst::makeEqBiquad(mst::EqType::bell, fs, 1000, 6, 1);
    check(std::abs(c.magnitudeDb(1500, fs) - sineGainDb(eq, bp, 1500, 0.3f, 0.3f, fs, 0)) < 0.05, "curve matches the signal at 1.5 kHz");

    bp[3].gainDb = 0.f;
    bp[0] = { 0, true, 100.f, 6.f, 0.71f, 0 };
    bp[5] = { 0, true, 8000.f, -6.f, 0.71f, 0 };
    const double lo = sineGainDb(eq, bp, 20, 0.3f, 0.3f, fs, 0), hi = sineGainDb(eq, bp, 18000, 0.3f, 0.3f, fs, 0);
    check(std::abs(lo - 6.0) < 0.5 && std::abs(hi + 6.0) < 0.5, "shelves reach their gain at the extremes @" + juce::String(fs), juce::String(lo, 2) + " / " + juce::String(hi, 2));

    // cuts: first band as a high-pass, last as a low-pass
    for (int cut : { 1, 2 })
    {
        for (auto& b : bp) b.gainDb = 0.f;
        bp[0] = { cut, true, 100.f, 0.f, 0.71f, 0 };
        bp[5] = { cut, true, 4000.f, 0.f, 0.71f, 0 };
        const double atFc = sineGainDb(eq, bp, 100, 0.3f, 0.3f, fs, 0), below = sineGainDb(eq, bp, 25, 0.3f, 0.3f, fs, 0), pass = sineGainDb(eq, bp, 1000, 0.3f, 0.3f, fs, 0);
        const double lpFc = sineGainDb(eq, bp, 4000, 0.3f, 0.3f, fs, 0), lpAbove = sineGainDb(eq, bp, 16000, 0.3f, 0.3f, fs, 0);
        const double wantBelow = cut == 1 ? -20.0 : -40.0;
        check(std::abs(atFc + 3.0 * cut) < 0.6 && below < wantBelow && std::abs(pass) < 0.1,
              "high-pass " + juce::String(cut * 12) + " dB/oct: -3 dB per section at fc, steep below, flat above @" + juce::String(fs),
              juce::String(atFc, 2) + " / " + juce::String(below, 1) + " / " + juce::String(pass, 2));
        check(std::abs(lpFc + 3.0 * cut) < 0.6 && lpAbove < wantBelow,
              "low-pass " + juce::String(cut * 12) + " dB/oct @" + juce::String(fs), juce::String(lpFc, 2) + " / " + juce::String(lpAbove, 1));
    }
    bp[0] = {};
    bp[5] = {};

    // mid/side: a side band must not touch a mono signal, but acts on a side-only one
    bp[0].gainDb = 0.f;
    bp[5].gainDb = 0.f;
    bp[3] = { 0, true, 1000.f, 6.f, 1.f, 2 };
    const double mono = sineGainDb(eq, bp, 1000, 0.3f, 0.3f, fs, 0), side = sineGainDb(eq, bp, 1000, 0.3f, -0.3f, fs, 0);
    check(std::abs(mono) < 0.01 && std::abs(side - 6.0) < 0.1, "side-only band: mono untouched, side +6 dB @" + juce::String(fs), juce::String(mono, 3) + " / " + juce::String(side, 3));
    bp[3].place = 1;
    const double mono2 = sineGainDb(eq, bp, 1000, 0.3f, 0.3f, fs, 0), side2 = sineGainDb(eq, bp, 1000, 0.3f, -0.3f, fs, 0);
    check(std::abs(mono2 - 6.0) < 0.1 && std::abs(side2) < 0.01, "mid-only band: mid +6 dB, side untouched @" + juce::String(fs), juce::String(mono2, 3) + " / " + juce::String(side2, 3));
}

static double rmsOf(const std::vector<float>& x, size_t from) { double a = 0; for (size_t i = from; i < x.size(); ++i) a += x[i] * x[i]; return std::sqrt(a / (double) (x.size() - from)); }

static void testImager(double fs)
{
    auto run = [&](double f, float lAmp, float rAmp, std::array<float, 3> w, std::vector<float>& l, std::vector<float>& r)
    {
        mst::Imager im;
        im.prepare(fs, 512);
        l.assign((size_t) fs, 0.f);
        r = l;
        for (size_t i = 0; i < l.size(); ++i)
        {
            const float v = (float) std::sin(2 * 3.14159265358979 * f * (double) i / fs);
            l[i] = lAmp * v;
            r[i] = rAmp * v;
        }
        for (size_t i = 0; i < l.size(); i += 512)
            im.process(l.data() + i, r.data() + i, (int) std::min<size_t>(512, l.size() - i), 150.f, 4000.f, w);
    };
    std::vector<float> l, r;
    run(1000, 0.3f, -0.3f, { 100.f, 100.f, 100.f }, l, r);   // pure side
    check(std::abs(db(rmsOf(l, l.size() / 2) / (0.3 / std::sqrt(2.0)))) < 0.1, "imager at 100 % is transparent @" + juce::String(fs));
    run(1000, 0.3f, -0.3f, { 100.f, 0.f, 100.f }, l, r);
    check(rmsOf(l, l.size() / 2) < 0.001, "mid band at 0 % removes a pure side signal there @" + juce::String(fs));
    run(1000, 0.3f, -0.3f, { 100.f, 200.f, 100.f }, l, r);
    check(std::abs(db(rmsOf(l, l.size() / 2) / (0.6 / std::sqrt(2.0)))) < 0.2, "mid band at 200 % doubles the side @" + juce::String(fs));
    run(1000, 0.3f, 0.3f, { 0.f, 0.f, 200.f }, l, r);
    check(std::abs(db(rmsOf(l, l.size() / 2) / (0.3 / std::sqrt(2.0)))) < 0.1, "mono signal is not changed by any width @" + juce::String(fs));
    run(60, 0.3f, -0.3f, { 0.f, 100.f, 100.f }, l, r);
    check(rmsOf(l, l.size() / 2) < 0.01, "low band at 0 % makes the bass mono @" + juce::String(fs), juce::String(rmsOf(l, l.size() / 2), 4));
}

static double bin(const std::vector<float>& x, double f, double fs)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < x.size(); ++i) { const double a = 2 * 3.14159265358979 * f * (double) i / fs; re += x[i] * std::cos(a); im += x[i] * std::sin(a); }
    return 2.0 * std::sqrt(re * re + im * im) / (double) x.size();
}

static void testSaturator(double fs)
{
    const int n = (int) fs;
    auto make = [&](double f, float amp) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = amp * (float) std::sin(2 * 3.14159265358979 * f * i / fs); return v; };
    auto run = [&](std::vector<float> l, bool on, float drive, float mix, int& latency)
    {
        mst::Saturator s;
        s.prepare(fs, 512);
        latency = s.latency();
        auto r = l;
        for (int i = 0; i < n; i += 512) s.process(l.data() + i, r.data() + i, std::min(512, n - i), on, drive, mix);
        return l;
    };
    int lat = 0;
    const auto in = make(1000, 0.5f);
    auto off = run(in, false, 12.f, 100.f, lat);
    bool exact = true;
    for (size_t i = (size_t) lat; i < off.size(); ++i) exact = exact && std::abs(off[i] - in[i - (size_t) lat]) < 1e-7f;
    check(exact, "saturator off is a pure delay @" + juce::String(fs), "latency " + juce::String(lat));

    auto sat = run(in, true, 12.f, 100.f, lat);
    std::vector<float> tail(sat.begin() + n / 2, sat.end());
    const double fund = bin(tail, 1000, fs), third = bin(tail, 3000, fs);
    check(third / fund > 0.02 && third / fund < 0.5, "saturator makes odd harmonics @" + juce::String(fs), "3rd/1st " + juce::String(db(third / fund), 1) + " dB");
    check(*std::max_element(tail.begin(), tail.end()) <= 1.0f, "saturator never goes over full scale");

    // 15 kHz driven: its 3rd harmonic (45 kHz) would fold to 3 kHz without oversampling (a square-ish wave still folds a little)
    if (fs == 48000)
    {
        const auto hi = make(15000, 0.5f);
        auto hs = run(hi, true, 6.f, 100.f, lat);
        std::vector<float> ht(hs.begin() + n / 2, hs.end());
        const double alias = bin(ht, 3000.0, fs), fundHi = bin(ht, 15000, fs);
        check(db(alias / fundHi) < -60.0, "no aliasing from a driven 15 kHz tone @48000", juce::String(db(alias / fundHi), 1) + " dB");
    }
}

// a made-up piece of music: sines every 1/6 octave shaped by `shape` (dB per 1/3 octave), a beat, a little decorrelated side
static void makeMusic(std::vector<float>& l, std::vector<float>& r, double fs, double seconds, const std::function<double(double)>& shape, const std::function<double(double)>& sideShape)
{
    const size_t n = (size_t) (seconds * fs);
    l.assign(n, 0.f);
    r.assign(n, 0.f);
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> ph(0, 6.283185307);
    for (double f = 28.0; f < 18000.0; f *= std::pow(2.0, 1.0 / 6.0))
    {
        const double amp = std::sqrt(2.0 * std::pow(10.0, shape(f) / 10.0) / 2.0), sideAmp = std::sqrt(2.0 * std::pow(10.0, sideShape(f) / 10.0) / 2.0);
        const double p1 = ph(rng), p2 = ph(rng), w = 2 * 3.14159265358979 * f / fs;
        for (size_t i = 0; i < n; ++i)
        {
            const double c = amp * std::sin(w * (double) i + p1), s = sideAmp * std::sin(w * (double) i + p2);
            l[i] += (float) (c + s);
            r[i] += (float) (c - s);
        }
    }
    double e = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / fs, env = 0.5 + 0.5 * std::pow(std::abs(std::sin(3.14159265358979 * 2.0 * t)), 3.0);
        l[i] *= (float) env;
        r[i] *= (float) env;
        e += (double) l[i] * l[i];
    }
    const float g = (float) (std::pow(10.0, -20.0 / 20.0) / std::sqrt(e / (double) n));   // about -20 dBFS rms
    for (size_t i = 0; i < n; ++i) { l[i] *= g; r[i] *= g; }
}

static float planValue(const mst::AssistantPlan& p, const juce::String& id)
{
    for (auto& v : p.values) if (v.first == id) return v.second;
    return -1000.f;
}

static void testAssistant()
{
    const double fs = 48000;
    const std::atomic<bool> noCancel { false };
    auto progress = [](float) {};
    std::vector<float> l, r;
    mst::AssistantSettings st;   // balanced, -14 LUFS
    auto side = [](double) { return -200.0; };
    auto flat = [](double f) { return -1.5 * std::log2(f / 1000.0); };   // exactly the "balanced" target in the middle of the range

    makeMusic(l, r, fs, 12, [&](double f) { return flat(f) + (f < 160 ? 9.0 : 0.0); }, side);
    auto t0 = juce::Time::getMillisecondCounter();
    auto plan = mst::runAssistant(l, r, fs, st, progress, noCancel);
    const auto ms = juce::Time::getMillisecondCounter() - t0;
    check(plan.ok, "assistant runs on 12 s of music", juce::String((int) ms) + " ms");
    check(planValue(plan, mst::eqId(0, "Gain")) < -1.5f || planValue(plan, mst::eqId(0, "Type")) > 0.5f, "bass-heavy track: the low end is cut", "low shelf " + juce::String(planValue(plan, mst::eqId(0, "Gain")), 1) + " dB");
    check(std::abs(plan.outputLufs - st.targetLufs) < 0.5f, "the loudness target is met", juce::String(plan.outputLufs, 2) + " LUFS");
    check(plan.truePeakDb < -0.9f, "true peak stays under the ceiling", juce::String(plan.truePeakDb, 2) + " dBTP");
    std::printf("%s\n", plan.report.toRawUTF8());

    makeMusic(l, r, fs, 8, [&](double f) { return flat(f) - (f > 4000 ? 9.0 : 0.0); }, side);
    plan = mst::runAssistant(l, r, fs, st, progress, noCancel);
    check(planValue(plan, mst::eqId(5, "Gain")) > 1.5f, "dull track: the highs are lifted", "high shelf " + juce::String(planValue(plan, mst::eqId(5, "Gain")), 1) + " dB");

    makeMusic(l, r, fs, 8, flat, side);
    plan = mst::runAssistant(l, r, fs, st, progress, noCancel);
    float worst = 0;
    for (int b = 0; b < 6; ++b) worst = std::max(worst, std::abs(planValue(plan, mst::eqId(b, "Gain"))));
    check(worst <= 1.6f, "track already on target: the EQ stays nearly flat", "largest gain " + juce::String(worst, 1) + " dB");

    makeMusic(l, r, fs, 8, flat, [&](double f) { return f < 150 ? flat(f) - 2.0 : flat(f) - 30.0; });   // wide bass
    plan = mst::runAssistant(l, r, fs, st, progress, noCancel);
    check(planValue(plan, mst::id::imgW1) == 0.f, "side energy in the bass: the bass goes mono");

    st.targetLufs = -9.f;
    makeMusic(l, r, fs, 8, flat, side);
    plan = mst::runAssistant(l, r, fs, st, progress, noCancel);
    check(std::abs(plan.outputLufs + 9.f) < 0.6f && plan.truePeakDb < -0.9f, "a louder target (-9 LUFS) is met too", juce::String(plan.outputLufs, 2) + " LUFS, " + juce::String(plan.truePeakDb, 2) + " dBTP");
}

static void testAssistantReference()
{
    const double fs = 48000;
    const std::atomic<bool> noCancel { false };
    auto flat = [](double f) { return -1.5 * std::log2(f / 1000.0); };
    std::vector<float> l, r;
    mst::AssistantSettings st;
    makeMusic(l, r, fs, 8, flat, [&](double f) { return flat(f) - 18.0; });
    makeMusic(st.refL, st.refR, fs, 8, [&](double f) { return flat(f) + (f < 160 ? 6.0 : 0.0) + (f > 3000 ? 5.0 : 0.0) - (f > 400 && f < 900 ? 3.0 : 0.0); },
              [&](double f) { return flat(f) - 12.0; });
    for (auto* v : { &st.refL, &st.refR })
        for (auto& x : *v) x = std::clamp(x * 2.5f, -0.9f, 0.9f);   // a louder, finished track
    mst::LoudnessMeter lm;
    lm.prepare(fs);
    lm.process(st.refL.data(), st.refR.data(), (int) st.refL.size());

    auto plan = mst::runAssistant(l, r, fs, st, [](float) {}, noCancel);
    std::printf("%s\n", plan.report.toRawUTF8());
    check(plan.ok && plan.toneAfterDb < 0.5f * plan.toneBeforeDb, "reference: the tone gets close",
          juce::String(plan.toneBeforeDb, 2) + " -> " + juce::String(plan.toneAfterDb, 2) + " dB");
    check(std::abs(plan.outputLufs - lm.integrated()) < 0.6f, "reference: the loudness is the reference's",
          juce::String(plan.outputLufs, 2) + " vs " + juce::String(lm.integrated(), 2) + " LUFS");
    check(planValue(plan, mst::id::imgW2) > 130.f, "reference: wider like the reference", juce::String(planValue(plan, mst::id::imgW2), 0) + " %");

    st.refL = l;
    st.refR = r;
    plan = mst::runAssistant(l, r, fs, st, [](float) {}, noCancel);
    float worst = 0;
    for (int b = 0; b < 6; ++b) worst = std::max(worst, std::abs(planValue(plan, mst::eqId(b, "Gain"))));
    check(worst < 0.8f && std::abs(planValue(plan, mst::id::imgW2) - 100.f) < 3.f, "reference equal to the track: nothing to change",
          "largest EQ gain " + juce::String(worst, 1) + " dB");
}

// the real path: record in the processor, analyse, apply the values to the parameters, play again and measure the output
static void testAssistantOnProcessor()
{
    const double fs = 48000;
    std::vector<float> l, r;
    makeMusic(l, r, fs, 10, [](double f) { return -1.5 * std::log2(f / 1000.0) + (f < 160 ? 7.0 : 0.0); }, [](double) { return -200.0; });

    MasteringProcessor p;
    p.setPlayConfigDetails(2, 2, fs, 512);
    auto play = [&]
    {
        p.prepareToPlay(fs, 512);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (size_t i = 0; i + 512 <= l.size(); i += 512)
        {
            std::copy(l.begin() + (long) i, l.begin() + (long) i + 512, buf.getWritePointer(0));
            std::copy(r.begin() + (long) i, r.begin() + (long) i + 512, buf.getWritePointer(1));
            p.processBlock(buf, midi);
        }
    };
    p.prepareToPlay(fs, 512);
    p.startCapture();
    {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (size_t i = 0; i + 512 <= l.size(); i += 512)
        {
            std::copy(l.begin() + (long) i, l.begin() + (long) i + 512, buf.getWritePointer(0));
            std::copy(r.begin() + (long) i, r.begin() + (long) i + 512, buf.getWritePointer(1));
            p.processBlock(buf, midi);
        }
    }
    p.stopCapture();
    std::vector<float> cl, cr;
    p.copyCapture(cl, cr);
    check(cl.size() == l.size() / 512 * 512 && std::abs(cl[1000] - l[1000]) < 1e-6f, "the processor recorded what it was given", juce::String((int) cl.size()) + " samples");

    const std::atomic<bool> noCancel { false };
    mst::AssistantSettings st;
    const auto plan = mst::runAssistant(cl, cr, fs, st, [](float) {}, noCancel);
    for (auto& v : plan.values)
        if (auto* prm = p.apvts.getParameter(v.first))
            prm->setValueNotifyingHost(prm->convertTo0to1(v.second));

    play();
    check(std::abs(p.outLoud.integrated() + 14.f) < 0.8f, "assistant settings on the real processor reach the target", juce::String(p.outLoud.integrated(), 2) + " LUFS");
    float tp = std::max(p.tpCur[0].load(), p.tpCur[1].load());
    check(juce::Decibels::gainToDecibels(tp) < -0.9f, "and the true peak is under the ceiling", juce::String(juce::Decibels::gainToDecibels(tp), 2) + " dBTP");
}

// the saturator is the assistant's decision: on for a peaky mix pushed loud, off for a quiet target and for a dense mix
static void testAssistantSaturator()
{
    const double fs = 48000;
    const std::atomic<bool> noCancel { false };
    std::vector<float> l, r;
    makeMusic(l, r, fs, 8, [](double f) { return -1.5 * std::log2(f / 1000.0); }, [](double) { return -200.0; });
    for (size_t hit = 12000; hit + 1000 < l.size(); hit += 24000)   // sharp drum-like hits
        for (size_t i = 0; i < 1000; ++i)
        {
            const float v = 0.7f * std::exp(-(float) i / 150.f) * (float) std::sin(6.283185 * 1000.0 * (double) i / fs);
            l[hit + i] += v;
            r[hit + i] += v;
        }

    mst::AssistantSettings st;
    st.targetLufs = -8.f;
    auto t0 = juce::Time::getMillisecondCounter();
    auto plan = mst::runAssistant(l, r, fs, st, [](float) {}, noCancel);
    check(planValue(plan, mst::id::satOn) > 0.5f, "peaky mix pushed to -8 LUFS: saturator on", juce::String((int) (juce::Time::getMillisecondCounter() - t0)) + " ms");
    check(std::abs(plan.outputLufs + 8.f) < 0.6f && plan.truePeakDb < -0.9f, "and the target and ceiling still hold", juce::String(plan.outputLufs, 2) + " LUFS, " + juce::String(plan.truePeakDb, 2) + " dBTP");
    std::printf("%s\n", plan.report.toRawUTF8());

    // the same settings on the real processor must give the same loudness
    MasteringProcessor p;
    p.setPlayConfigDetails(2, 2, fs, 512);
    for (auto& v : plan.values)
        if (auto* prm = p.apvts.getParameter(v.first))
            prm->setValueNotifyingHost(prm->convertTo0to1(v.second));
    p.prepareToPlay(fs, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    for (size_t i = 0; i + 512 <= l.size(); i += 512)
    {
        std::copy(l.begin() + (long) i, l.begin() + (long) i + 512, buf.getWritePointer(0));
        std::copy(r.begin() + (long) i, r.begin() + (long) i + 512, buf.getWritePointer(1));
        p.processBlock(buf, midi);
    }
    check(std::abs(p.outLoud.integrated() - plan.outputLufs) < 0.3f, "processor with the saturator on matches the assistant's render",
          juce::String(p.outLoud.integrated(), 2) + " vs " + juce::String(plan.outputLufs, 2) + " LUFS");

    st.targetLufs = -16.f;
    plan = mst::runAssistant(l, r, fs, st, [](float) {}, noCancel);
    check(planValue(plan, mst::id::satOn) < 0.5f, "quiet target: saturator off");

    for (size_t i = 0; i < l.size(); ++i)   // squash the mix flat
    {
        l[i] = std::clamp(l[i] * 8.f, -0.2f, 0.2f);
        r[i] = std::clamp(r[i] * 8.f, -0.2f, 0.2f);
    }
    st.targetLufs = -6.f;
    plan = mst::runAssistant(l, r, fs, st, [](float) {}, noCancel);
    check(planValue(plan, mst::id::satOn) < 0.5f, "already dense mix: saturator off");
    std::printf("%s\n", plan.report.toRawUTF8());
}

static void testChain(const juce::String& pngPath)
{
    MasteringProcessor p;
    p.setPlayConfigDetails(2, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    check(p.getLatencySamples() == p.limiter.latency() + p.saturator.latency() && p.getLatencySamples() > 0, "latency is reported", juce::String(p.getLatencySamples()) + " samples");

    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    std::mt19937 rng(3);
    std::normal_distribution<float> nd(0.f, 0.25f);
    bool bad = false;
    float maxAbs = 0;
    p.apvts.getParameter(mst::id::limGain)->setValueNotifyingHost(p.apvts.getParameter(mst::id::limGain)->convertTo0to1(12.f));
    for (int blk = 0; blk < 800; ++blk)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                buf.setSample(c, i, nd(rng));
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const float v = buf.getSample(c, i);
                bad = bad || !std::isfinite(v);
                maxAbs = std::max(maxAbs, std::abs(v));
            }
    }
    check(!bad && maxAbs < 0.95f, "whole chain: finite output and under the ceiling", "max " + juce::String(db(maxAbs), 2) + " dBFS");
    check(p.outLoud.integrated() > -30.f && p.outLoud.integrated() < 0.f, "output loudness is measured", juce::String(p.outLoud.integrated(), 1) + " LUFS");

    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.setStateInformation(state.getData(), (int) state.getSize());
    check(state.getSize() > 100, "state saves and loads");

    if (pngPath.isNotEmpty())
    {
        juce::ScopedJuceInitialiser_GUI gui;
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setVisible(true);
        // a few blocks of music-like signal so the spectrum and meters have something to show
        for (int blk = 0; blk < 400; ++blk)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                {
                    const float t = (float) (blk * 512 + i) / 48000.f;
                    buf.setSample(c, i, 0.25f * std::sin(6.283f * 55.f * t) + 0.12f * std::sin(6.283f * 440.f * t) + nd(rng) * 0.2f);
                }
            p.processBlock(buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil(400);
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f);
        juce::File f(pngPath);
        f.deleteFile();
        juce::FileOutputStream out(f);
        juce::PNGImageFormat().writeImageToStream(img, out);
        check(f.getSize() > 1000, "editor picture written", pngPath);

        const float g[6] = { 3.f, -2.f, 4.f, -3.f, 5.f, 2.f };
        for (int b = 0; b < mst::eqBands; ++b)
            p.apvts.getParameter(mst::eqId(b, "Gain"))->setValueNotifyingHost(p.apvts.getParameter(mst::eqId(b, "Gain"))->convertTo0to1(g[b]));
        p.apvts.getParameter(mst::eqId(0, "Type"))->setValueNotifyingHost(0.5f);   // Cut 12 dB/oct
        p.apvts.getParameter(mst::eqId(0, "Freq"))->setValueNotifyingHost(p.apvts.getParameter(mst::eqId(0, "Freq"))->convertTo0to1(35.f));
        static_cast<MasteringEditor*>(ed.get())->setView(1);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        juce::File f2(pngPath.replace(".png", "-eq.png"));
        f2.deleteFile();
        juce::FileOutputStream out2(f2);
        juce::PNGImageFormat().writeImageToStream(ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f), out2);
        check(f2.getSize() > 1000, "EQ view picture written", f2.getFullPathName());
        p.apvts.getParameter(mst::id::satOn)->setValueNotifyingHost(1.f);
        for (int v : { 2, 3, 4 })
        {
            static_cast<MasteringEditor*>(ed.get())->setView(v);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
            juce::File f3(pngPath.replace(".png", "-v" + juce::String(v) + ".png"));
            f3.deleteFile();
            juce::FileOutputStream out3(f3);
            juce::PNGImageFormat().writeImageToStream(ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f), out3);
            check(f3.getSize() > 1000, "view " + juce::String(v) + " picture written", f3.getFullPathName());
        }
    }
}

static void setParam(MasteringProcessor& p, const juce::String& id, float value)
{
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(value));
}

// feeds noise through the processor; returns the last `keep` samples of the left input and output
static std::pair<std::vector<float>, std::vector<float>> runNoise(MasteringProcessor& p, float sigma, int blocks, int keep = 48000)
{
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    std::mt19937 rng(7);
    std::normal_distribution<float> nd(0.f, sigma);
    std::vector<float> in, out;
    for (int blk = 0; blk < blocks; ++blk)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float v = nd(rng);
            buf.setSample(0, i, v);
            buf.setSample(1, i, v);
            in.push_back(v);
        }
        p.processBlock(buf, midi);
        out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + 512);
    }
    in.erase(in.begin(), in.end() - keep);
    out.erase(out.begin(), out.end() - keep);
    return { in, out };
}

static double lufsOf(const std::vector<float>& x)
{
    mst::LoudnessMeter m;
    m.prepare(48000);
    m.process(x.data(), x.data(), (int) x.size());
    return m.integrated();
}

static void testMonitor()
{
    MasteringProcessor p;
    p.setPlayConfigDetails(2, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    const auto lat = (size_t) p.getLatencySamples();
    for (int b = 0; b < mst::numBands; ++b)
        setParam(p, mst::bandId(b, "Byp"), 1.f);

    p.monDelta = true;
    auto io = runNoise(p, 0.05f, 200);
    check(db(rmsOf(io.second, 0)) < -90, "delta of neutral settings is silent", juce::String(db(rmsOf(io.second, 0)), 1) + " dB");

    setParam(p, mst::id::limGain, 18.f);
    io = runNoise(p, 0.1f, 200);
    check(db(rmsOf(io.second, 0)) > -50, "delta hears what the limiter takes", juce::String(db(rmsOf(io.second, 0)), 1) + " dB");
    p.monDelta = false;

    p.monBypass = true;
    io = runNoise(p, 0.1f, 200);
    bool same = true;
    for (size_t i = lat; i < io.first.size(); ++i)
        same = same && io.second[i] == io.first[i - lat];
    check(same, "bypass is the input, delayed by the latency");

    p.setNonRealtime(true);
    io = runNoise(p, 0.1f, 200);
    check(lufsOf(io.second) > lufsOf(io.first) + 6, "offline export ignores bypass");
    p.setNonRealtime(false);
    p.monBypass = false;

    p.monMatch = true;
    io = runNoise(p, 0.1f, 1200);
    check(std::abs(lufsOf(io.second) - lufsOf(io.first)) < 0.5, "match: master as loud as the input",
          juce::String(lufsOf(io.second), 1) + " / " + juce::String(lufsOf(io.first), 1) + " LUFS");

    // reference: a 1 kHz tone in a 44.1 kHz file
    const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("mastering-ref-test.wav");
    file.deleteFile();
    {
        juce::AudioBuffer<float> tone(2, 44100);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 44100; ++i)
                tone.setSample(c, i, 0.5f * std::sin(6.2831853f * 1000.f * (float) i / 44100.f));
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        auto writer = juce::WavAudioFormat().createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(44100).withNumChannels(2).withBitsPerSample(24));
        writer->writeFromAudioSampleBuffer(tone, 0, 44100);
    }
    check(p.loadReference(file), "reference loads");
    p.monRef = true;
    io = runNoise(p, 0.1f, 400);
    check(std::abs(lufsOf(io.second) - lufsOf(io.first)) < 0.5, "reference plays at the matched loudness", juce::String(lufsOf(io.second), 1) + " LUFS");
    int crossings = 0;
    bool low = false;   // with hysteresis: samples that land on zero must not count twice
    for (float v : io.second)
    {
        if (v < -0.02f) low = true;
        else if (low && v > 0.02f) { ++crossings; low = false; }
    }
    check(std::abs(crossings - 1000) < 5, "reference is resampled to the host rate", juce::String(crossings) + " Hz");
    p.monRef = p.monMatch = false;

    setParam(p, mst::id::dither, 1.f);
    io = runNoise(p, 0.001f, 100);
    bool quantised = true;
    for (float v : io.second)
        quantised = quantised && v * 32768.f == std::floor(v * 32768.f);
    check(quantised, "16 bit dither: every sample is a 16 bit value");
    setParam(p, mst::id::dither, 0.f);

    auto value = [&p](const char* id) { return p.apvts.getRawParameterValue(id)->load(); };
    p.newUndoStep();
    setParam(p, mst::id::limGain, 6.f);
    p.newUndoStep();
    setParam(p, mst::id::limGain, 9.f);
    p.undo();
    check(std::abs(value(mst::id::limGain) - 6.f) < 0.05f, "undo takes back one step", juce::String(value(mst::id::limGain), 2));
    p.redo();
    check(std::abs(value(mst::id::limGain) - 9.f) < 0.05f, "redo brings it back");

    p.assistantValues = { { "e2Gain", -6.f }, { "b1Rat", 3.f }, { "imgW2", 160.f }, { mst::id::limGain, 4.f } };
    p.setAssistantAmount(0.5f);
    check(std::abs(value("e2Gain") + 3.f) < 0.05f && std::abs(value("b1Rat") - 2.f) < 0.05f && std::abs(value("imgW2") - 130.f) < 0.6f
              && std::abs(value(mst::id::limGain) - 9.f) < 0.05f, "assistant amount 50 %: half the tone and width, loudness untouched");

    p.switchSlot(1);
    setParam(p, mst::id::limGain, 3.f);
    p.switchSlot(0);
    check(std::abs(value(mst::id::limGain) - 9.f) < 0.05f, "slot A keeps its settings");
    juce::MemoryBlock state;
    p.getStateInformation(state);
    MasteringProcessor q;
    q.prepareToPlay(48000, 512);
    q.setStateInformation(state.getData(), (int) state.getSize());
    q.switchSlot(1);
    check(std::abs(q.apvts.getRawParameterValue(mst::id::limGain)->load() - 3.f) < 0.05f && q.reference.loaded(), "slot B and the reference are saved");
    file.deleteFile();
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    testLoudness(48000);
    testLoudness(44100);
    testTruePeak();
    testCrossover(48000);
    testCrossover(44100);
    testEq(48000);
    testEq(44100);
    testImager(48000);
    testImager(44100);
    testSaturator(48000);
    testSaturator(44100);
    testAssistant();
    testAssistantOnProcessor();
    testAssistantSaturator();
    testAssistantReference();
    testMonitor();
    testCompressor();
    testLimiter(48000);
    testLimiter(44100);
    testChain(argc > 1 ? juce::String(argv[1]) : juce::String());
    std::printf(failures ? "FAILED (%d)\n" : "ALL OK\n", failures);
    return failures ? 1 : 0;
}
