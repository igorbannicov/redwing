#pragma once

#include "../Shared/Effect.h"
#include <array>
#include <complex>

// What the amp is made of. Every part is a circuit element with its own equation, solved sample by sample at 4x the
// sample rate; there is no model trained on a recording.
namespace tube
{
    // A pot's resistance (0..1 of its total) at a knob position 0..1. Audio taper: 10 % at the middle of the travel.
    inline double audioTaper (double x)
    {
        x = cx::clamp (0.0, 1.0, x);
        return x < 0.5 ? 0.2 * x : 0.1 + 1.8 * (x - 0.5);
    }

    // A 12AX7 (ECC83) after Dempwolf and Zoelzer, "A physically-motivated triode model for circuit simulations" (DAFx-11):
    // plate current from grid and plate voltage (the Koren-style softplus) and the grid current once the grid goes positive.
    struct Triode
    {
        static constexpr double mu = 100.0, plateG = 2.242e-3, plateC = 2.40, plateGamma = 1.26;
        static constexpr double gridG = 6.177e-4, gridC = 9.901, gridXi = 1.314;

        static double softplus (double x) { return x > 30.0 ? x : std::log1p (std::exp (x)); }
        static double sigmoid (double x) { return 1.0 / (1.0 + std::exp (-x)); }

        // Plate current (A) and its slope against the plate voltage
        static double plate (double vgk, double vpk, double& slope)
        {
            const auto a = plateC * (std::max (vpk, 0.0) / mu + vgk);
            const auto l = softplus (a) / plateC;
            const auto lg = std::pow (std::max (l, 1.0e-12), plateGamma - 1.0);
            slope = plateG * plateGamma * lg * sigmoid (a) / mu;
            return plateG * lg * l;
        }

        // Grid current (A) and its slope against the grid voltage
        static double grid (double vgk, double& slope)
        {
            const auto l = softplus (gridC * vgk) / gridC;
            const auto lg = std::pow (std::max (l, 1.0e-12), gridXi - 1.0);
            slope = gridG * gridXi * lg * sigmoid (gridC * vgk);
            return gridG * lg * l;
        }
    };

    // One common-cathode gain stage: the coupling capacitor into the grid network (series resistor, grid leak, a grid stopper,
    // Miller capacitance, grid current when the grid goes positive: that is where the blocking distortion comes from), the
    // triode, the plate load (with a capacitor across it if the amp has one) and the cathode resistor, bypassed or not.
    struct Stage
    {
        double supply = 300.0, plateR = 100e3, plateC = 0.0, cathodeR = 2.7e3, cathodeC = 0.68e-6;   // cathodeC 0: not bypassed
        double couplingC = 22e-9, seriesR = 470e3, leakR = 1e6, stopR = 0.0, millerC = 100e-12;

        // Idle point: the cathode and plate voltages with the grid at 0 V
        void bias (double& vkOut, double& vpOut)
        {
            auto lo = 0.0, hi = supply / (plateR + cathodeR);
            for (int i = 0; i < 80; ++i)
            {
                const auto ia = 0.5 * (lo + hi);
                double slope = 0.0;
                (Triode::plate (-ia * cathodeR, supply - ia * (plateR + cathodeR), slope) > ia ? lo : hi) = ia;
            }
            const auto ia = 0.5 * (lo + hi);
            vkOut = ia * cathodeR;
            vpOut = supply - ia * plateR;
            idleCurrent = ia;
        }

        // sourceDc: the DC level of the signal coming in (0 when it comes through a coupling capacitor that was charged at 0)
        void prepare (double sampleRate, double sourceDc)
        {
            step = 1.0 / sampleRate;
            bias (vk, vp);
            plateI = idleCurrent;
            capV = sourceDc;
            grid = 0.0;
        }

        // vsrc: the voltage driving the coupling capacitor. Returns the plate voltage (DC included).
        double process (double vsrc)
        {
            // Grid network: source -> coupling capacitor and series resistor -> node (leak to ground) -> grid stopper -> grid
            // (Miller capacitance to ground, grid current to the cathode)
            const auto e = vsrc - capV;
            const auto a = 1.0 / (seriesR + step / couplingC), b = 1.0 / leakR, s = stopR > 0.0 ? 1.0 / stopR : 1.0e12;
            const auto d = a + b + s, k = s / d;
            const auto millerG = millerC / step;
            const auto gTotal = k * (a + b) + millerG;
            const auto current0 = k * a * e + millerG * grid;
            auto vg = current0 / gTotal;
            double gridI = 0.0, gridSlope = 0.0;
            if (vg - vk > -0.5)   // the grid conducts: its current takes voltage off the network (Newton, the current is monotonic)
                for (int i = 0; i < 8; ++i)
                {
                    gridI = Triode::grid (vg - vk, gridSlope);
                    const auto dv = (gTotal * vg - current0 + gridI) / (gTotal + gridSlope);
                    vg -= dv;
                    if (std::abs (dv) < 1.0e-7)
                        break;
                }
            const auto node = (a * e + s * vg) / d;
            capV += step / couplingC * a * (e - node);
            grid = vg;

            // Plate and cathode together, solved for the plate current: the load line (plate resistor with its capacitor) and
            // the cathode (resistor with its bypass capacitor, backward Euler) against the tube's curve
            const auto plateG = 1.0 / plateR + plateC / step;
            const auto plateSource = supply / plateR + plateC / step * vp;
            double alpha = 0.0, beta = cathodeR;
            if (cathodeC > 0.0)
            {
                const auto q = step / cathodeC;
                alpha = 1.0 / (1.0 + q / cathodeR);
                beta = q * alpha;
            }
            const auto base = alpha * vk;
            auto ip = plateI;
            for (int i = 0; i < 16; ++i)
            {
                const auto vkNew = base + beta * (ip + gridI);
                const auto vpk = (plateSource - ip) / plateG - vkNew;
                double slope = 0.0;
                const auto tube = Triode::plate (vg - vkNew, vpk, slope);
                const auto dv = (ip - tube) / (1.0 + beta * Triode::mu * slope + (1.0 / plateG + beta) * slope);
                ip = std::max (ip - dv, 0.0);
                if (std::abs (dv) < 1.0e-9)
                    break;
            }
            plateI = ip;
            vk = base + beta * (ip + gridI);
            vp = (plateSource - ip) / plateG;
            return vp;
        }

        double idleCurrent = 0.0;

    private:
        double step = 1.0 / 192000.0, vk = 0.0, vp = 0.0, plateI = 0.0, capV = 0.0, grid = 0.0;
    };

    // The treble-middle-bass tone stack of the Fender and Marshall amps (three capacitors, a slope resistor, the treble,
    // middle and bass pots) as the third-order transfer function Yeh and Smith worked out in "Discretization of the
    // '59 Fender Bassman tone stack" (DAFx-06): H(s) = (b1 s + b2 s^2 + b3 s^3) / (1 + a1 s + a2 s^2 + a3 s^3).
    // The arguments are the pots' resistances as fractions of their totals.
    struct ToneStack
    {
        double trebleR = 220e3, bassR = 1e6, middleR = 25e3, slopeR = 33e3;   // R1, R2, R3, R4
        double c1 = 470e-12, c2 = 22e-9, c3 = 22e-9;

        struct Analog { double b1, b2, b3, a1, a2, a3; };

        Analog analog (double bass, double middle, double treble) const
        {
            const auto R1 = trebleR, R2 = bassR, R3 = middleR, R4 = slopeR, C1 = c1, C2 = c2, C3 = c3;
            const auto l = bass, m = middle, t = treble;
            const auto c123 = C1 * C2 * C3, c13 = C1 * C3, c12 = C1 * C2, c23 = C2 * C3, c1p2 = C1 + C2;
            Analog h {};
            h.b1 = t * C1 * R1 + m * C3 * R3 + l * c1p2 * R2 + c1p2 * R3;
            h.b2 = t * (c12 + c13) * R1 * R4 - m * m * c1p2 * C3 * R3 * R3
                 + m * (c13 * R1 * R3 + c1p2 * C3 * R3 * R3) + l * (c12 * R1 * R2 + c12 * R2 * R4 + c13 * R2 * R4)
                 + l * m * c1p2 * C3 * R2 * R3 + c12 * R1 * R3 + c12 * R3 * R4 + c13 * R3 * R4;
            h.b3 = c123 * (l * m * R2 * R3 * (R1 + R4) - m * m * R3 * R3 * (R1 + R4) + m * R3 * R3 * (R1 + R4)
                           + t * R1 * R3 * R4 - t * m * R1 * R3 * R4 + t * l * R1 * R2 * R4);
            h.a1 = C1 * R1 + c1p2 * R3 + (C2 + C3) * R4 + m * C3 * R3 + l * c1p2 * R2;
            h.a2 = m * (c13 * R1 * R3 - c23 * R3 * R4 + c1p2 * C3 * R3 * R3) + l * m * c1p2 * C3 * R2 * R3
                 - m * m * c1p2 * C3 * R3 * R3 + l * (c12 * R1 * R2 + c12 * R2 * R4 + c13 * R2 * R4 + c23 * R2 * R4)
                 + (c12 + c13) * R1 * R4 + c12 * R3 * R4 + c12 * R1 * R3 + c13 * R3 * R4 + c23 * R3 * R4;
            h.a3 = c123 * (l * m * R2 * R3 * (R1 + R4) - m * m * R3 * R3 * (R1 + R4) + m * R3 * (R3 * (R1 + R4) - R1 * R4)
                           + l * R1 * R2 * R4 + R1 * R3 * R4);
            return h;
        }

        // The analog response, what the digital filter has to match
        std::complex<double> response (double bass, double middle, double treble, double hz) const
        {
            const auto h = analog (bass, middle, treble);
            const std::complex<double> s (0.0, 2.0 * cx::pi * hz);
            return (h.b1 * s + h.b2 * s * s + h.b3 * s * s * s) / (1.0 + h.a1 * s + h.a2 * s * s + h.a3 * s * s * s);
        }

        // Bilinear transform
        void set (double sampleRate, double bass, double middle, double treble)
        {
            const auto h = analog (bass, middle, treble);
            const auto k = 2.0 * sampleRate;
            // (z+1)^3, (z-1)(z+1)^2, (z-1)^2(z+1), (z-1)^3 as [z^3, z^2, z^1, z^0]
            static constexpr double p0[4] { 1, 3, 3, 1 }, p1[4] { 1, 1, -1, -1 }, p2[4] { 1, -1, -1, 1 }, p3[4] { 1, -3, 3, -1 };
            double num[4], den[4];
            for (int i = 0; i < 4; ++i)
            {
                num[i] = h.b1 * k * p1[i] + h.b2 * k * k * p2[i] + h.b3 * k * k * k * p3[i];
                den[i] = p0[i] + h.a1 * k * p1[i] + h.a2 * k * k * p2[i] + h.a3 * k * k * k * p3[i];
            }
            for (int i = 0; i < 4; ++i)
            {
                b[i] = num[i] / den[0];
                a[i] = den[i] / den[0];
            }
        }

        double process (double x)
        {
            const auto y = b[0] * x + s1;
            s1 = b[1] * x - a[1] * y + s2;
            s2 = b[2] * x - a[2] * y + s3;
            s3 = b[3] * x - a[3] * y;
            return y;
        }

        void reset() { s1 = s2 = s3 = 0.0; }

    private:
        double b[4] { 0, 0, 0, 0 }, a[4] { 1, 0, 0, 0 }, s1 = 0.0, s2 = 0.0, s3 = 0.0;
    };

    // The gain control between the first two stages, driven by the previous plate and left unloaded. On top, in series: a
    // resistor with the bright capacitor across it (fixed, and the pot's own upper part if that is the one the capacitor is
    // wired over), then resistors without it (fixed, and the pot's upper part if the pot is a divider); below, the pot's lower
    // part. H(s) = g (1 + s tau) / (1 + s tau k), a first-order filter that lets the highs through when the knob is low.
    struct VolumePot
    {
        double potR = 1e6, cappedFixed = 0.0, uncappedFixed = 0.0, brightC = 470e-12, sourceR = 40e3;
        bool potTopCapped = false;     // the pot's upper part is the resistor the capacitor is across
        bool potTopUncapped = false;   // the pot is a divider whose upper part is in the path without the capacitor (a variable resistor to ground: both false)

        double capped (double a) const { return cappedFixed + (potTopCapped ? (1.0 - a) * potR : 0.0); }
        double uncapped (double a) const { return uncappedFixed + (potTopUncapped ? (1.0 - a) * potR : 0.0); }
        double bottom (double a) const { return a * potR; }
        // What the next stage's grid network sees behind the divider
        double thevenin (double a) const
        {
            const auto top = capped (a) + uncapped (a);
            return top * bottom (a) / (top + bottom (a) + 1.0e-9);
        }

        void set (double sampleRate, double a)
        {
            const auto rc = capped (a), rb = bottom (a), through = sourceR + rb + uncapped (a), total = through + rc;
            const auto g = rb / total, tau = rc * brightC, k = through / total;
            const auto n = tau * 2.0 * sampleRate, d = n * k;
            b0 = g * (1.0 + n) / (1.0 + d);
            b1 = g * (1.0 - n) / (1.0 + d);
            a1 = (1.0 - d) / (1.0 + d);
        }

        double process (double x)
        {
            const auto y = b0 * x + s;
            s = b1 * x - a1 * y;
            return y;
        }

        void reset() { s = 0.0; }

    private:
        double b0 = 0.0, b1 = 0.0, a1 = 0.0, s = 0.0;
    };

    // What follows the power tubes: the output transformer (leakage inductance as a low-pass, the core saturating at low
    // frequencies), the speaker as a load (its resistance, voice-coil inductance and the impedance peak at its resonance)
    // driven through the amp's output resistance, and the negative feedback from the speaker terminals back to the phase
    // inverter's input. The presence control shunts the feedback's highs, so they are amplified more. Levels are relative to
    // the speaker's resistance, the load's gain at low frequencies is 1.
    struct PowerAmp
    {
        double loopGain = 2.0;   // the feedback loop's gain in the mid band (0 = no feedback)
        double outputR = 0.9;    // the amp's output resistance over the speaker's DC resistance

        static constexpr double resonanceHz = 110.0, resonanceQ = 3.0, motionalR = 5.0, coilL = 1.5e-4;   // coil L in seconds (L / R)
        static constexpr double leakageHz = 14000.0, coreHz = 35.0, coreKnee = 0.7, feedbackHz = 2500.0;

        // The load's transfer function (source voltage to speaker terminals) as an analog 3rd-order, [s^0..s^3]
        void analog (double (&num)[4], double (&den)[4]) const
        {
            const auto w = 2.0 * cx::pi * resonanceHz, q = resonanceQ;
            const double z[4] { w * w, w / q + coilL * w * w + motionalR * w / q, 1.0 + coilL * w / q, coilL };   // impedance numerator
            const double d[3] { w * w, w / q, 1.0 };                                                               // resonance denominator
            for (int i = 0; i < 4; ++i)
            {
                num[i] = z[i] * (1.0 + outputR);
                den[i] = z[i] + (i < 3 ? outputR * d[i] : 0.0);
            }
        }

        std::complex<double> response (double hz) const
        {
            double n[4], d[4];
            analog (n, d);
            const std::complex<double> s (0.0, 2.0 * cx::pi * hz);
            return (n[0] + s * (n[1] + s * (n[2] + s * n[3]))) / (d[0] + s * (d[1] + s * (d[2] + s * d[3])));
        }

        void prepare (double sampleRate)
        {
            double n[4], d[4];
            analog (n, d);
            const auto k = 2.0 * sampleRate;
            // (z+1)^3, (z-1)(z+1)^2, (z-1)^2(z+1), (z-1)^3 as [z^3, z^2, z^1, z^0]
            static constexpr double p[4][4] { { 1, 3, 3, 1 }, { 1, 1, -1, -1 }, { 1, -1, -1, 1 }, { 1, -3, 3, -1 } };
            double num[4] {}, den[4] {};
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j)
                {
                    const auto kj = std::pow (k, j);
                    num[i] += n[j] * kj * p[j][i];
                    den[i] += d[j] * kj * p[j][i];
                }
            for (int i = 0; i < 4; ++i)
            {
                b[i] = num[i] / den[0];
                a[i] = den[i] / den[0];
            }
            leakage = 1.0 - std::exp (-2.0 * cx::pi * leakageHz / sampleRate);
            core = 1.0 - std::exp (-2.0 * cx::pi * coreHz / sampleRate);
            feedbackPole = 1.0 - std::exp (-2.0 * cx::pi * feedbackHz / sampleRate);
            reset();
        }

        void reset() { s1 = s2 = s3 = leak = flux = low = feedback = 0.0; }

        // 0..10: how much of the feedback's highs the control shunts away
        void setPresence (double knob) { highShare = 1.0 - 0.8 * knob / 10.0; }

        // The power tubes' output in, the speaker terminals' voltage out; the feedback it leaves is used on the next sample
        double process (double tubes)
        {
            leak += leakage * (tubes - leak);
            flux += core * (1.0 + (flux * flux) / (coreKnee * coreKnee)) * (leak - flux);
            const auto x = leak - flux;
            const auto y = b[0] * x + s1;
            s1 = b[1] * x - a[1] * y + s2;
            s2 = b[2] * x - a[2] * y + s3;
            s3 = b[3] * x - a[3] * y;
            low += feedbackPole * (y - low);
            feedback = low + highShare * (y - low);
            return y;
        }

        double feedback = 0.0;

    private:
        double b[4] { 1, 0, 0, 0 }, a[4] { 1, 0, 0, 0 }, s1 = 0.0, s2 = 0.0, s3 = 0.0;
        double leakage = 0.0, core = 0.0, feedbackPole = 0.0, leak = 0.0, flux = 0.0, low = 0.0, highShare = 0.6;
    };

    // One amp: the values of its parts as the schematics give them (the 12AX7 stages in signal order with the gain control
    // after the first, the tone stack) and the power stage's character
    struct Voicing
    {
        static constexpr int maxStages = 5;

        const char* name = "";
        int stages = 0;
        std::array<Stage, maxStages> stage {};
        VolumePot volume;
        ToneStack tone;
        bool linearTreble = false;   // a linear treble pot (the others are audio taper)
        double powerDrive = 0.15;    // power stage input per volt of tone stack output at full master: phase inverter gain over the knee
        double sagDepth = 0.2;       // how far the supply sags at full output
        double loopGain = 2.0;       // the output stage's feedback loop gain
        double outputR = 0.9;        // the output resistance over the speaker's resistance (lower with more feedback)
    };
}

// Tube amp: the circuit of a master-volume high-gain head, solved stage by stage: the 12AX7 stages (cascaded, one of them
// cold-biased so it clips on one side first), the gain control with its bright capacitor, the treble/middle/bass tone
// stack, the master volume, then a phase inverter and a push-pull power amp as a soft saturation with supply sag, and the
// presence control. Four voicings (Model): the values come from published schematics of a British master-volume lead head
// (three stages), a cascaded American lead head (four), a rectifier-powered American head (four) and a German
// high-gain head (four). Its output is the speaker voltage scaled to a plugin level, so it wants a cabinet after it (Cab Sim).
class TubeAmpFx final : public Effect
{
public:
    enum { model, input, gain, bass, middle, treble, presence, master, output, power };

    TubeAmpFx()
    {
        params = { ParamDef::choice ("model", "Model", { "Brit Lead", "Cascade", "Rectified", "Euro Lead" }, 0),
                   ParamDef::make ("input", "Input", -20.0f, 20.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("gain", "Gain", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("bass", "Bass", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("middle", "Middle", 0.0f, 10.0f, 0.1f, 6.0f),
                   ParamDef::make ("treble", "Treble", 0.0f, 10.0f, 0.1f, 6.0f),
                   ParamDef::make ("presence", "Presence", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("master", "Master", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("output", "Output", -40.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("power", "Power", true) };
    }

    int latency() const override { return (int) std::round (oversampling.latency()); }

    bool dualMono() const override { return true; }   // a stereo input: one instance per channel

    // The circuit, as the checks read it
    static constexpr double guitarVolts = 1.0;       // a full-scale input sample is this many volts at the first grid
    static constexpr double outputScale = 0.32;      // the power stage's knee as a plugin level

    static int voicingCount() { return (int) voicings().size(); }
    static const tube::Voicing& voicing (int i) { return voicings()[(size_t) cx::clamp (0, voicingCount() - 1, i)]; }   // NOSONAR: the index is clamped to the voicings

protected:
    static constexpr int chunk = 64;   // oversampled samples between control updates

    void prepareDsp() override
    {
        oversampling.prepare (blockSize);
        osRate = sampleRate * 4.0;

        highPass.highPass = true;
        highPass.prepare (osRate);
        highPass.setCutoff (20.0f);
        for (auto* s : { &gainKnob, &bassKnob, &middleKnob, &trebleKnob, &presenceKnob, &masterKnob })
            s->reset (osRate / chunk, 0.05);
        inputGain.reset (sampleRate, 0.05);
        outputGain.reset (sampleRate, 0.05);
        controlsStale = true;
        activeModel = -1;
        applyModel (0);
    }

    void processDsp (float* x, float* right, int n, const float* v) override
    {
        if (v[power] < 0.5f)
        {
            std::copy (x, x + n, right);
            return;
        }
        if (cx::roundInt (v[model]) != activeModel)
            applyModel (cx::roundInt (v[model]));
        if (controlsStale)
        {
            gainKnob.setCurrentAndTarget (v[gain]);
            bassKnob.setCurrentAndTarget (v[bass]);
            middleKnob.setCurrentAndTarget (v[middle]);
            trebleKnob.setCurrentAndTarget (v[treble]);
            presenceKnob.setCurrentAndTarget (v[presence]);
            masterKnob.setCurrentAndTarget (v[master]);
            inputGain.setCurrentAndTarget (cx::dbToGain (v[input]));
            outputGain.setCurrentAndTarget (cx::dbToGain (v[output]));
            controlsStale = false;
        }
        gainKnob.setTarget (v[gain]);
        bassKnob.setTarget (v[bass]);
        middleKnob.setTarget (v[middle]);
        trebleKnob.setTarget (v[treble]);
        presenceKnob.setTarget (v[presence]);
        masterKnob.setTarget (v[master]);
        inputGain.setTarget (cx::dbToGain (v[input]));
        outputGain.setTarget (cx::dbToGain (v[output]));

        for (int i = 0; i < n; ++i)
            x[i] *= inputGain.getNext();

        auto* up = oversampling.up (x, n);
        const auto total = 4 * n;
        for (int start = 0; start < total; start += chunk)
        {
            updateControls();
            const auto end = std::min (start + chunk, total);
            for (int i = start; i < end; ++i)
                up[i] = (float) sample ((double) up[i] * guitarVolts);
        }
        oversampling.down (x, n);

        for (int i = 0; i < n; ++i)
            x[i] *= outputGain.getNext();
        std::copy (x, x + n, right);
    }

    // One sample through the whole amp (oversampled rate). Volts in, a plugin level out.
    double sample (double guitar)
    {
        auto v = circuit[0].process (guitar);
        v = circuit[1].process (volume.process (v - idle[0]));
        for (int i = 2; i < stageCount; ++i)
            v = circuit[(size_t) i].process (v);
        const auto stack = tone.process (v - idle[(size_t) stageCount - 1]);

        // Master volume, phase inverter and the power stage inside its feedback loop: the loop gain makes the small-signal
        // gain 1, the supply sags as the output draws on it.
        const auto drive = stack * masterGain * powerDrive;
        const auto loop = powerAmp.loopGain;
        const auto u = ((1.0 + loop) * drive - loop * powerAmp.feedback) / (1.0 - sagDepth * sag);
        const auto y = u / std::cbrt (1.0 + std::abs (u * u * u));
        sag += ((std::abs (y) > sag ? sagAttack : sagRelease) * (std::abs (y) - sag));
        const auto speaker = powerAmp.process (y);
        return highPass.process ((float) (speaker * (1.0 - sagDepth * sag) * outputScale));
    }

    void updateControls()
    {
        const auto a = tube::audioTaper (gainKnob.getNext() / 10.0);
        volume.set (osRate, a);
        circuit[1].seriesR = volume.thevenin (a) + 1.0;

        const auto treble = trebleKnob.getNext() / 10.0;
        tone.set (osRate, tube::audioTaper (bassKnob.getNext() / 10.0), std::max (0.002, (double) middleKnob.getNext() / 10.0),
                  linearTreble ? treble : tube::audioTaper (treble));

        powerAmp.setPresence (presenceKnob.getNext());
        masterGain = tube::audioTaper (masterKnob.getNext() / 10.0);
    }

    // Loads an amp's values: the circuit starts from its idle point
    void applyModel (int index)
    {
        const auto& amp = voicing (index);
        activeModel = cx::clamp (0, voicingCount() - 1, index);
        stageCount = amp.stages;
        circuit = amp.stage;
        volume = amp.volume;
        tone = amp.tone;
        linearTreble = amp.linearTreble;
        powerDrive = amp.powerDrive;
        sagDepth = amp.sagDepth;
        powerAmp.loopGain = amp.loopGain;
        powerAmp.outputR = amp.outputR;
        powerAmp.prepare (osRate);

        for (int i = 0; i < stageCount; ++i)
        {
            double vk = 0.0;
            circuit[(size_t) i].bias (vk, idle[(size_t) i]);
            circuit[(size_t) i].prepare (osRate, i < 2 ? 0.0 : idle[(size_t) i - 1]);
        }
        volume.reset();
        tone.reset();
        highPass.reset();
        sag = 0.0;
        sagAttack = (1.0 - std::exp (-1.0 / (0.005 * osRate)));
        sagRelease = (1.0 - std::exp (-1.0 / (0.15 * osRate)));
        updateControls();
    }

private:
    using Stage = tube::Stage;

    // The amps. The stages are listed in signal order; the gain control sits between the first two. Values are what the
    // schematics and their analyses give; where a part could not be read the usual value of that stage is used.
    static const std::array<tube::Voicing, 4>& voicings()
    {
        static const auto all = []
        {
            const auto stage = [] (double supply, double plateR, double cathodeR, double cathodeC, double couplingC, double seriesR,
                                   double leakR, double millerC, double stopR = 0.0, double plateC = 0.0)
            {
                Stage s;
                s.supply = supply; s.plateR = plateR; s.cathodeR = cathodeR; s.cathodeC = cathodeC; s.couplingC = couplingC;
                s.seriesR = seriesR; s.leakR = leakR; s.millerC = millerC; s.stopR = stopR; s.plateC = plateC;
                return s;
            };
            const auto stack = [] (double r1, double r2, double r3, double r4, double c1, double c2, double c3)
            {
                tube::ToneStack t;
                t.trebleR = r1; t.bassR = r2; t.middleR = r3; t.slopeR = r4; t.c1 = c1; t.c2 = c2; t.c3 = c3;
                return t;
            };
            std::array<tube::Voicing, 4> v;

            // Brit Lead: a 100 W master-volume lead head (2203). First stage 2.7k cathode, the cold clipper with its 10k
            // cathode unbypassed, a 820 R third stage; Marshall tone stack with the 33k slope resistor.
            {
                auto& a = v[0];
                a.name = "Brit Lead";
                a.stages = 3;
                a.stage[0] = stage (300, 100e3, 2.7e3, 0.68e-6, 1e-6, 100e3, 1e6, 100e-12);
                a.stage[1] = stage (300, 100e3, 10e3, 0.0, 22e-9, 0.0, 5e6, 75e-12, 470e3);
                a.stage[2] = stage (300, 100e3, 820.0, 0.68e-6, 22e-9, 510e3, 1e6, 120e-12);
                a.volume.potR = 1e6; a.volume.potTopCapped = true; a.volume.brightC = 470e-12; a.volume.sourceR = 40e3;
                a.tone = stack (220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9);
                a.powerDrive = 0.15; a.sagDepth = 0.2; a.loopGain = 2.0; a.outputR = 0.9;
            }
            // Cascade: a cascaded lead head (SLO). 220k plate loads, 1.8k cathodes with 1 uF bypass, 470k attenuators and grid
            // stoppers, a 39k unbypassed cold clipper with 1 nF across its plate load, the same stack as the Marshall with a 47k
            // slope resistor. The power amp is meant to stay clean.
            {
                auto& a = v[1];
                a.name = "Cascade";
                a.stages = 4;
                a.stage[0] = stage (360, 220e3, 1.8e3, 1e-6, 1e-6, 100e3, 1e6, 100e-12);
                a.stage[1] = stage (360, 100e3, 1.8e3, 1e-6, 22e-9, 0.0, 5e6, 100e-12, 470e3);
                a.stage[2] = stage (360, 100e3, 39e3, 0.0, 22e-9, 470e3 + 40e3, 1e6, 70e-12, 0.0, 1e-9);
                a.stage[3] = stage (360, 220e3, 1.8e3, 1e-6, 22e-9, 100e3, 287e3, 100e-12, 220e3);
                a.volume.potR = 500e3; a.volume.cappedFixed = 470e3; a.volume.brightC = 2e-9; a.volume.sourceR = 47e3;
                a.tone = stack (220e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9);
                a.powerDrive = 0.05; a.sagDepth = 0.12; a.loopGain = 3.0; a.outputR = 0.6;
            }
            // Rectified: a three-channel rectifier head (preamp RF-1F, the red channel). 220k first stage, a 680k attenuator with a
            // 2 nF bright capacitor, 470k grid stoppers, a 39k cold clipper, a fourth stage with a 220k stopper and 330k leak;
            // Fender-style stack with a 47k slope resistor and 680 pF treble capacitor.
            {
                auto& a = v[2];
                a.name = "Rectified";
                a.stages = 4;
                a.stage[0] = stage (400, 220e3, 1.8e3, 1e-6, 1e-6, 100e3, 1e6, 100e-12);
                a.stage[1] = stage (400, 100e3, 1.8e3, 1e-6, 22e-9, 0.0, 5e6, 110e-12, 470e3);
                a.stage[2] = stage (400, 100e3, 39e3, 0.0, 22e-9, 470e3, 1e6, 75e-12, 0.0, 1e-9);
                a.stage[3] = stage (400, 220e3, 1.8e3, 1e-6, 22e-9, 100e3, 330e3, 100e-12, 220e3);
                a.volume.potR = 1e6; a.volume.cappedFixed = 680e3; a.volume.potTopUncapped = true;
                a.volume.brightC = 2e-9; a.volume.sourceR = 47e3;
                a.tone = stack (250e3, 1e6, 25e3, 47e3, 680e-12, 20e-9, 20e-9);
                a.powerDrive = 0.15; a.sagDepth = 0.25; a.loopGain = 0.7; a.outputR = 1.4;
            }
            // Euro Lead: a German high-gain head (the lead channel). 100k plate loads with 1k to 1.5k cathodes and 22 uF bypasses,
            // a 330k third stage with a 3.3k cathode and 1 uF, 47 nF coupling; a stack with a 100k slope resistor, a 220 nF bass
            // capacitor and a 20k middle pot, the treble pot linear.
            {
                auto& a = v[3];
                a.name = "Euro Lead";
                a.stages = 4;
                a.stage[0] = stage (350, 100e3, 1e3, 22e-6, 1e-6, 100e3, 1e6, 100e-12);
                a.stage[1] = stage (350, 100e3, 1.5e3, 22e-6, 47e-9, 0.0, 1e6, 100e-12);
                a.stage[2] = stage (350, 330e3, 3.3e3, 1e-6, 47e-9, 470e3, 200e3, 75e-12);
                a.stage[3] = stage (350, 100e3, 1.5e3, 22e-6, 47e-9, 220e3, 1e6, 100e-12);
                a.volume.potR = 1e6; a.volume.uncappedFixed = 100e3; a.volume.potTopUncapped = true;
                a.volume.brightC = 0.0; a.volume.sourceR = 40e3;
                a.tone = stack (250e3, 1e6, 20e3, 100e3, 470e-12, 220e-9, 22e-9);
                a.linearTreble = true;
                a.powerDrive = 0.2; a.sagDepth = 0.15; a.loopGain = 2.5; a.outputR = 0.7;
            }
            return v;
        }();
        return all;
    }

    dsp::Oversampler4x oversampling;
    double osRate = 192000.0;

    int activeModel = -1, stageCount = 3;
    std::array<Stage, tube::Voicing::maxStages> circuit {};
    std::array<double, tube::Voicing::maxStages> idle {};   // each stage's idle plate voltage
    tube::VolumePot volume;
    tube::ToneStack tone;
    bool linearTreble = false;
    double powerDrive = 0.15, sagDepth = 0.2;
    tube::PowerAmp powerAmp;
    dsp::OnePole highPass;

    dsp::Smoothed gainKnob, bassKnob, middleKnob, trebleKnob, presenceKnob, masterKnob, inputGain, outputGain;
    double masterGain = 0.0;
    double sag = 0.0, sagAttack = 0.0, sagRelease = 0.0;
    bool controlsStale = true;
};
