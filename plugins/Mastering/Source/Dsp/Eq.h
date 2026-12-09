#pragma once
// Six-band parametric EQ: low shelf, four bells, high shelf (RBJ biquads). The first band can be turned into a high-pass
// and the last into a low-pass (12 or 24 dB/oct). Each band can sit on the stereo pair, on the mid or on the side signal.
#include <array>
#include <cmath>
#include <vector>
#include "Biquad.h"

namespace mst
{
constexpr int eqBands = 6;
enum class EqType { lowShelf, bell, highShelf, highPass, lowPass };
constexpr EqType eqBandType(int band) { return band == 0 ? EqType::lowShelf : band == eqBands - 1 ? EqType::highShelf : EqType::bell; }

// what a band really is: only the first and the last can be cuts (cut: 0 = shelf, 1 = 12 dB/oct, 2 = 24 dB/oct)
constexpr EqType eqActiveType(int band, int cut) { return cut == 0 ? eqBandType(band) : band == 0 ? EqType::highPass : EqType::lowPass; }

struct EqBandParams
{
    int cut = 0;
    bool on = true;
    float freq = 1000.f, gainDb = 0.f, q = 1.f;
    int place = 0;   // 0 stereo, 1 mid, 2 side
};

inline Biquad makeEqBiquad(EqType type, double fs, double f, double gainDb, double q)
{
    const double a = std::pow(10.0, gainDb / 40.0), w0 = 2.0 * 3.14159265358979323846 * f / fs;
    const double cs = std::cos(w0), alpha = std::sin(w0) / (2.0 * q), sa = 2.0 * std::sqrt(a) * alpha;
    double b0, b1, b2, a0, a1, a2;
    switch (type)
    {
        case EqType::lowShelf:
            b0 = a * ((a + 1) - (a - 1) * cs + sa);
            b1 = 2 * a * ((a - 1) - (a + 1) * cs);
            b2 = a * ((a + 1) - (a - 1) * cs - sa);
            a0 = (a + 1) + (a - 1) * cs + sa;
            a1 = -2 * ((a - 1) + (a + 1) * cs);
            a2 = (a + 1) + (a - 1) * cs - sa;
            break;
        case EqType::highShelf:
            b0 = a * ((a + 1) + (a - 1) * cs + sa);
            b1 = -2 * a * ((a - 1) + (a + 1) * cs);
            b2 = a * ((a + 1) + (a - 1) * cs - sa);
            a0 = (a + 1) - (a - 1) * cs + sa;
            a1 = 2 * ((a - 1) - (a + 1) * cs);
            a2 = (a + 1) - (a - 1) * cs - sa;
            break;
        case EqType::highPass:
            b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = (1 + cs) / 2;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha;
            break;
        case EqType::lowPass:
            b0 = (1 - cs) / 2; b1 = 1 - cs; b2 = (1 - cs) / 2;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha;
            break;
        default:
            b0 = 1 + alpha * a;
            b1 = -2 * cs;
            b2 = 1 - alpha * a;
            a0 = 1 + alpha / a;
            a1 = -2 * cs;
            a2 = 1 - alpha / a;
            break;
    }
    Biquad c;
    c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0;
    return c;
}

class Eq
{
public:
    void prepare(double sampleRate) { fs = sampleRate; reset(); }

    void reset()
    {
        for (auto& s : stages) { s.resetState(); s.active = false; }
    }

    void process(float* l, float* r, int n, const std::array<EqBandParams, eqBands>& bp)
    {
        bool anyMs = false;
        for (int b = 0; b < eqBands; ++b)
        {
            auto& s = stages[(size_t) b];
            const auto& p = bp[(size_t) b];
            const bool active = p.on && (p.cut != 0 || std::abs(p.gainDb) > 0.005f);
            if (!active) { s.active = false; continue; }
            if (!s.active || p.place != s.last.place || p.cut != s.last.cut) s.resetState();
            if (!s.active || p.freq != s.last.freq || p.gainDb != s.last.gainDb || p.q != s.last.q || p.cut != s.last.cut)
            {
                const auto c = makeEqBiquad(eqActiveType(b, p.cut), fs, p.freq, p.gainDb, p.q);
                for (auto& chain : s.bq)
                    for (auto& f : chain)
                        f.setCoefficients(c);
            }
            s.active = true;
            s.last = p;
            anyMs = anyMs || p.place != 0;
        }

        for (int b = 0; b < eqBands; ++b)
            if (stages[(size_t) b].active && stages[(size_t) b].last.place == 0)
                run(stages[(size_t) b], l, r, n);

        if (anyMs)
        {
            for (int i = 0; i < n; ++i)   // l holds mid, r holds side
            {
                const float m = 0.5f * (l[i] + r[i]), sd = 0.5f * (l[i] - r[i]);
                l[i] = m;
                r[i] = sd;
            }
            for (int b = 0; b < eqBands; ++b)
            {
                auto& s = stages[(size_t) b];
                if (!s.active || s.last.place == 0) continue;
                float* x = s.last.place == 1 ? l : r;
                for (int k = 0; k < s.sections(); ++k)
                    for (int i = 0; i < n; ++i)
                        x[i] = (float) s.bq[k][0].process(x[i]);
            }
            for (int i = 0; i < n; ++i)
            {
                const float m = l[i], sd = r[i];
                l[i] = m + sd;
                r[i] = m - sd;
            }
        }
    }

private:
    struct Stage
    {
        Biquad bq[2][2];   // [section][channel]; the second section is used by the 24 dB/oct cut
        EqBandParams last;
        bool active = false;

        int sections() const { return last.cut == 2 ? 2 : 1; }
        void resetState() { for (auto& c : bq) for (auto& f : c) f.reset(); }
    };

    static void run(Stage& s, float* l, float* r, int n)
    {
        for (int k = 0; k < s.sections(); ++k)
            for (int i = 0; i < n; ++i)
            {
                l[i] = (float) s.bq[k][0].process(l[i]);
                r[i] = (float) s.bq[k][1].process(r[i]);
            }
    }

    double fs = 48000;
    std::array<Stage, eqBands> stages;
};
}
