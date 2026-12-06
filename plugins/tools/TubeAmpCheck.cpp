// Offline check of the Tube Amp: the tone stack against its own analog response, the stages' idle points, and the amp as a
// whole (level, harmonics, DC, no NaN, speed). Exit code 1 on a failed check; `TubeAmpCheck --report` prints the numbers.

#include "../TubeAmp/TubeAmp.h"
#include <iostream>

std::unique_ptr<Effect> createEffect() { return nullptr; }   // the plugins define it; unused here

namespace
{
    constexpr double rate = 48000.0;
    int failures = 0;
    bool report = false;

    void expect (bool ok, const std::string& what)
    {
        if (! ok) ++failures;
        if (! ok || report) std::cout << (ok ? "ok    " : "FAIL  ") << what << "\n";
    }

    // Level of one harmonic of `hz` in x (peak), over whole cycles
    double harmonic (const std::vector<float>& x, double hz, int k, int from, int cycles)
    {
        const auto length = (int) std::round (cycles * rate / hz);
        double re = 0, im = 0;
        for (int i = 0; i < length; ++i)
        {
            const auto phase = 2.0 * cx::pi * k * hz * (double) i / rate;
            re += x[(size_t) (from + i)] * std::cos (phase);
            im += x[(size_t) (from + i)] * std::sin (phase);
        }
        return 2.0 * std::hypot (re, im) / length;
    }

    // The tone stack is a passive network of resistors and capacitors: stable (real negative poles), no gain at DC, never
    // a gain above 1, and the digital filter follows the analog response
    void checkToneStack (int amp)
    {
        const std::string tag = std::string (" (") + TubeAmpFx::voicing (amp).name + ")";
        auto ts = TubeAmpFx::voicing (amp).tone;
        bool passive = true, matches = true;
        double worstDb = 0.0;
        int settings = 0;
        for (double l : { 0.002, 0.1, 0.5, 1.0 })
            for (double m : { 0.002, 0.25, 1.0 })
                for (double t : { 0.0, 0.1, 0.5, 1.0 })
                {
                    ++settings;
                    ts.set (192000.0, l, m, t);
                    for (double hz : { 20.0, 60.0, 100.0, 250.0, 500.0, 1000.0, 2500.0, 5000.0, 10000.0, 20000.0 })
                    {
                        const auto h = ts.response (l, m, t, hz);
                        passive = passive && std::abs (h) <= 1.0 + 1.0e-9;
                    }
                    // Digital response from an impulse: a sine at each frequency
                    for (double hz : { 100.0, 1000.0, 5000.0 })
                    {
                        ts.reset();
                        double peak = 0.0;
                        const auto total = (int) (192000.0 * 0.5);
                        for (int i = 0; i < total; ++i)
                        {
                            const auto y = ts.process (std::sin (2.0 * cx::pi * hz * i / 192000.0));
                            if (i > total / 2) peak = std::max (peak, std::abs (y));
                        }
                        const auto want = std::abs (ts.response (l, m, t, hz));
                        const auto db = 20.0 * std::log10 (std::max (peak, 1.0e-9) / std::max (want, 1.0e-9));
                        worstDb = std::max (worstDb, std::abs (db));
                    }
                }
        matches = worstDb < 0.5;
        expect (passive, "tone stack is passive (|H| <= 1) over " + std::to_string (settings) + " settings" + tag);
        expect (matches, "digital tone stack matches the analog response, worst " + cx::fixed (worstDb, 3) + " dB" + tag);

        // Known shape of the Marshall stack: middle all the way down scoops the mids, up it does not
        const auto db = [&] (double l, double m, double t, double hz) { return 20.0 * std::log10 (std::abs (ts.response (l, m, t, hz))); };
        if (report)
            for (double m : { 0.002, 0.5, 1.0 })
            {
                std::cout << "      " << TubeAmpFx::voicing (amp).name << " mid " << m << ":";
                for (double hz : { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0 })
                    std::cout << " " << cx::fixed (db (tube::audioTaper (0.5), m, tube::audioTaper (0.5), hz), 1);
                std::cout << "  dB at 50..6400 Hz\n";
            }
        expect (db (0.1, 0.002, 0.1, 1600.0) < db (0.1, 1.0, 0.1, 1600.0) - 6.0, "middle control scoops 1.6 kHz" + tag);
        expect (db (1.0, 0.5, 0.1, 80.0) > db (0.002, 0.5, 0.1, 80.0) + 6.0, "bass control lifts 80 Hz" + tag);
        expect (db (0.1, 0.5, 1.0, 4000.0) > db (0.1, 0.5, 0.0, 4000.0) + 6.0, "treble control lifts 4 kHz" + tag);
    }

    void checkStages (int amp)
    {
        const auto& v = TubeAmpFx::voicing (amp);
        for (int i = 0; i < v.stages; ++i)
        {
            auto stage = v.stage[(size_t) i];
            const std::string name = std::string (v.name) + " stage " + std::to_string (i + 1);
            double vk = 0, vp = 0;
            stage.bias (vk, vp);
            expect (vk > 0.3 && vk < 25.0 && vp > 100.0 && vp < stage.supply, name + " idle point: cathode " + cx::fixed (vk, 2) + " V, plate " + cx::fixed (vp, 0) + " V");

            // Gain at 1 kHz, 20 mV straight on the grid (no coupling network in front)
            stage.seriesR = 1.0; stage.stopR = 0.0; stage.leakR = 100e6; stage.millerC = 0.0;
            stage.prepare (192000.0, 0.0);
            double lo = 1e9, hi = -1e9;
            for (int n = 0; n < 192000 / 4; ++n)
            {
                const auto y = stage.process (0.02 * std::sin (2.0 * cx::pi * 1000.0 * n / 192000.0));
                if (n > 192000 / 8) { lo = std::min (lo, y); hi = std::max (hi, y); }
            }
            const auto gain = (hi - lo) / 0.04;
            expect (gain > 1.5 && gain < 100.0, name + " gain " + cx::fixed (gain, 1));
        }
    }

    // The guitar is processed in place: `out` is what the amp made of the sine
    struct Run { std::vector<float> out; double ms = 0; };

    Run play (TubeAmpFx& fx, const std::vector<float>& values, double hz, double peak, double seconds, int block = 256)
    {
        fx.prepare (rate, block);
        const auto total = (int) (seconds * rate);
        std::vector<float> in ((size_t) total), right ((size_t) total);
        for (int i = 0; i < total; ++i)
            in[(size_t) i] = (float) (peak * std::sin (2.0 * cx::pi * hz * i / rate));
        const auto t0 = cx::millisHiRes();
        for (int pos = 0; pos < total; pos += block)
        {
            const auto n = std::min (block, total - pos);
            fx.process (in.data() + pos, right.data() + pos, n, values.data());
        }
        return { in, cx::millisHiRes() - t0 };
    }

    std::vector<float> defaults (TubeAmpFx& fx)
    {
        std::vector<float> v;
        for (auto& p : fx.params) v.push_back (p.def);
        return v;
    }

    void checkAmp (int amp)
    {
        TubeAmpFx fx;
        const std::string tag = std::string (" (") + TubeAmpFx::voicing (amp).name + ")";
        const auto defaults = [&] (TubeAmpFx& f) { auto d = ::defaults (f); d[(size_t) TubeAmpFx::model] = (float) amp; return d; };
        auto v = defaults (fx);
                const double hz = 220.0;
        const auto fromSample = (int) (0.5 * rate);
        const auto cycles = 40;

        // Level and harmonics as the guitar gets louder
        double lastOut = 0.0;
        for (double peakDb : { -40.0, -30.0, -20.0, -12.0, -6.0 })
        {
            auto r = play (fx, v, hz, std::pow (10.0, peakDb / 20.0), 1.0);
            const auto& x = r.out;
            const auto f1 = harmonic (x, hz, 1, fromSample, cycles);
            double rest = 0.0, even = 0.0;
            for (int k = 2; k <= 9; ++k)
            {
                const auto h = harmonic (x, hz, k, fromSample, cycles);
                rest += h * h;
                if (k % 2 == 0) even += h * h;
            }
            double dc = 0.0;
            for (int i = fromSample; i < fromSample + 4800; ++i) dc += x[(size_t) i];
            dc /= 4800.0;
            if (report)
                std::cout << "      in " << cx::fixed (peakDb, 0) << " dBFS: out fundamental " << cx::fixed (20 * std::log10 (std::max (f1, 1e-9)), 1)
                          << " dBFS, harmonics 2..9 " << cx::fixed (20 * std::log10 (std::sqrt (rest) / std::max (f1, 1e-9) + 1e-9), 1)
                          << " dB re fundamental, even " << cx::fixed (20 * std::log10 (std::sqrt (even) / std::max (f1, 1e-9) + 1e-9), 1) << " dB, DC " << cx::fixed (dc, 4) << "\n";
            expect (std::isfinite (f1) && std::abs (dc) < 0.05, "amp at " + cx::fixed (peakDb, 0) + " dBFS in: finite and DC-free" + tag);
            lastOut = f1;
        }
        expect (lastOut < 1.0, "amp output stays below full scale with the guitar at -6 dBFS" + tag);

        // With the gain low the amp follows how hard the guitar is played; it is not a limiter
        {
            auto low = defaults (fx);
            low[(size_t) TubeAmpFx::gain] = 0.3f;
            low[(size_t) TubeAmpFx::master] = 4.0f;
            double level[2] {};
            int k = 0;
            for (double peakDb : { -50.0, -40.0 })
            {
                auto r = play (fx, low, hz, std::pow (10.0, peakDb / 20.0), 1.0);
                level[k++] = 20.0 * std::log10 (std::max (harmonic (r.out, hz, 1, fromSample, cycles), 1e-9));
            }
            expect (level[1] - level[0] > 3.0, "gain 0.3: 10 dB more guitar gives " + cx::fixed (level[1] - level[0], 1) + " dB more output (> 3)" + tag);
        }

        // Every knob at both ends, a loud signal: no NaN, no blow-up
        bool finite = true;
        double biggest = 0.0;
        for (int p : { (int) TubeAmpFx::gain, (int) TubeAmpFx::bass, (int) TubeAmpFx::middle, (int) TubeAmpFx::treble, (int) TubeAmpFx::presence, (int) TubeAmpFx::master })
            for (float end : { 0.0f, 10.0f })
            {
                auto w = defaults (fx);
                w[(size_t) p] = end;
                w[(size_t) TubeAmpFx::master] = std::max (w[(size_t) TubeAmpFx::master], 8.0f);
                fx.prepare (rate, 256);
                std::vector<float> x ((size_t) rate / 2), right (x.size());
                for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.9 * std::sin (2.0 * cx::pi * 110.0 * (double) i / rate));
                for (size_t pos = 0; pos < x.size(); pos += 256)
                    fx.process (x.data() + pos, right.data() + pos, (int) std::min<size_t> (256, x.size() - pos), w.data());
                for (auto s : x) { finite = finite && std::isfinite (s); biggest = std::max (biggest, (double) std::abs (s)); }
            }
        expect (finite && biggest < 2.0, "all knobs at both ends with a hot signal: finite, peak " + cx::fixed (biggest, 2) + tag);

        // Turning knobs while playing must not click: the largest sample-to-sample step with the gain and treble thrown
        // between two settings every block, against the same signal with the knobs still
        const auto largestStep = [&] (bool sweep)
        {
            auto w = defaults (fx);
            fx.prepare (rate, 256);
            std::vector<float> x ((size_t) rate), right (x.size());
            for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.1 * std::sin (2.0 * cx::pi * 110.0 * (double) i / rate));
            double jump = 0.0, prev = 0.0;
            for (size_t pos = 0; pos < x.size(); pos += 256)
            {
                if (sweep)
                {
                    w[(size_t) TubeAmpFx::gain] = (pos / 256) % 2 ? 2.0f : 9.0f;
                    w[(size_t) TubeAmpFx::treble] = (pos / 256) % 2 ? 9.0f : 1.0f;
                }
                const auto count = std::min<size_t> (256, x.size() - pos);
                fx.process (x.data() + pos, right.data() + pos, (int) count, w.data());
                if (pos > 4096)
                    for (size_t i = 0; i < count; ++i) { jump = std::max (jump, std::abs ((double) x[pos + i] - prev)); prev = x[pos + i]; }
            }
            return jump;
        };
        const auto still = largestStep (false), swept = largestStep (true);
        expect (swept < 1.5 * still + 0.02, "knob jumps between blocks do not click: largest step " + cx::fixed (swept, 3) + ", knobs still " + cx::fixed (still, 3) + tag);

        // Speed: 4 s of audio
        auto r = play (fx, defaults (fx), 220.0, 0.1, 4.0);
        const auto load = r.ms / 4000.0 * 100.0;
        expect (load < 25.0, "CPU: " + cx::fixed (load, 1) + " % of one core at 48 kHz" + tag);
    }

    // Switching the model while playing: every amp in turn, no NaN, no runaway
    // The output stage: the digital load follows its analog response (the speaker's impedance peak included); with the
    // feedback closed the presence control lifts the highs and the loop stays stable at its extremes
    void checkPowerAmp (int amp)
    {
        const std::string tag = std::string (" (") + TubeAmpFx::voicing (amp).name + ")";
        const auto osRate = 4.0 * rate;
        const auto& v = TubeAmpFx::voicing (amp);

        // Gain of the loop made like the amp's sample(): a small sine in, the speaker voltage out
        const auto closedGain = [&] (double presence, double hz, double level)
        {
            tube::PowerAmp pa;
            pa.loopGain = v.loopGain; pa.outputR = v.outputR;
            pa.prepare (osRate);
            pa.setPresence (presence);
            const auto length = (int) std::round (20.0 * osRate / hz);
            double re = 0, im = 0, peak = 0;
            for (int i = 0; i < 2 * length; ++i)
            {
                const auto in = level * std::sin (2.0 * cx::pi * hz * i / osRate);
                const auto u = (1.0 + pa.loopGain) * in - pa.loopGain * pa.feedback;
                const auto out = pa.process (u / std::cbrt (1.0 + std::abs (u * u * u)));
                peak = std::max (peak, std::abs (out));
                if (i >= length)
                {
                    re += out * std::cos (2.0 * cx::pi * hz * i / osRate);
                    im += out * std::sin (2.0 * cx::pi * hz * i / osRate);
                }
            }
            return std::pair { 2.0 * std::hypot (re, im) / length / level, peak };
        };

        // Open loop, the transformer out of the way (a tiny signal): the load's response
        double worst = 0.0;
        for (const auto hz : { 60.0, 110.0, 250.0, 1000.0, 4000.0, 8000.0 })
        {
            tube::PowerAmp pa;
            pa.loopGain = 0.0; pa.outputR = v.outputR;
            pa.prepare (osRate);
            const auto length = (int) std::round (30.0 * osRate / hz);
            double re = 0, im = 0;
            for (int i = 0; i < 2 * length; ++i)
            {
                const auto out = pa.process (1e-3 * std::sin (2.0 * cx::pi * hz * i / osRate));
                if (i >= length)
                {
                    re += out * std::cos (2.0 * cx::pi * hz * i / osRate);
                    im += out * std::sin (2.0 * cx::pi * hz * i / osRate);
                }
            }
            const auto digital = 2.0 * std::hypot (re, im) / length / 1e-3;
            // The analog load alone, times the leakage low-pass and the core's high-pass (both first order)
            const std::complex<double> s (0.0, hz / pa.leakageHz), h (0.0, hz / pa.coreHz);
            const auto analog = std::abs (pa.response (hz) / (1.0 + s) * (h / (1.0 + h)));
            worst = std::max (worst, (double) std::abs (cx::gainToDb (digital) - cx::gainToDb (analog)));
        }
        expect (worst < 1.0, "output stage: digital load within 1 dB of the analog one, worst " + cx::fixed (worst, 2) + " dB" + tag);

        const auto lo = closedGain (0.0, 4000.0, 0.01).first, hi = closedGain (10.0, 4000.0, 0.01).first;
        expect (cx::gainToDb (hi / lo) > 1.5, "output stage: presence lifts 4 kHz by " + cx::fixed (cx::gainToDb (hi / lo), 1) + " dB (> 1.5)" + tag);
        bool stable = true;
        double biggest = 0.0;
        for (const auto presence : { 0.0, 10.0 })
            for (const auto hz : { 80.0, 1000.0, 9000.0, 20000.0 })
            {
                const auto [g, peak] = closedGain (presence, hz, 3.0);
                stable = stable && std::isfinite (g) && peak < 20.0;
                biggest = std::max (biggest, peak);
            }
        expect (stable, "output stage: loop stable with a hot signal at both presence extremes, peak " + cx::fixed (biggest, 2) + tag);
    }

    void checkSwitching()
    {
        TubeAmpFx fx;
        auto v = defaults (fx);
        fx.prepare (rate, 256);
        std::vector<float> x (256), right (256);
        bool finite = true;
        double biggest = 0.0;
        for (int block = 0; block < 400; ++block)
        {
            v[(size_t) TubeAmpFx::model] = (float) ((block / 40) % TubeAmpFx::voicingCount());
            for (int i = 0; i < 256; ++i)
                x[(size_t) i] = (float) (0.3 * std::sin (2.0 * cx::pi * 196.0 * (block * 256 + i) / rate));
            fx.process (x.data(), right.data(), 256, v.data());
            for (auto y : x) { finite = finite && std::isfinite (y); biggest = std::max (biggest, (double) std::abs (y)); }
        }
        expect (finite && biggest < 2.0, "switching the model while playing: finite, peak " + cx::fixed (biggest, 2));
    }
}

int main (int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
        report = report || std::string (argv[i]) == "--report";
    for (int amp = 0; amp < TubeAmpFx::voicingCount(); ++amp)
    {
        checkToneStack (amp);
        checkStages (amp);
        checkAmp (amp);
        checkPowerAmp (amp);
    }
    checkSwitching();
    std::cout << (failures == 0 ? "ALL OK\n" : "FAILED\n");
    return failures == 0 ? 0 : 1;
}
