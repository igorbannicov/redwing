// Offline checks of the effects (DSP only, no plugin framework).
//   FxRender                       every effect switched on at its defaults: a plucked note (2 s) and 2 s of tail;
//                                  prints peak / RMS / last 0.25 s / non-finite count; exit code 1 on NaN or peak >= 4
//   FxRender --wav <dir>           also writes <dir>/<effect>.wav
//   FxRender --nam <model.nam>     Amp Sim with this model;  --ir <file>  Cab Sim with this impulse response

#include "../NoiseGate/NoiseGate.h"
#include "../Compressor/Compressor.h"
#include "../Overdrive/Overdrive.h"
#include "../AmpSim/AmpSim.h"
#include "../TubeAmp/TubeAmp.h"
#include "../CabSim/CabSim.h"
#include "../Filter/Filter.h"
#include "../GraphicEQ/GraphicEQ.h"
#include "../Harmonizer/Harmonizer.h"
#include "../Delay/Delay.h"
#include "../Reverb/Reverb.h"
#include "../Shimmer/Shimmer.h"
#include "../Tuner/Tuner.h"
#include "../BitCrusher/BitCrusher.h"
#include "../Fuzz/Fuzz.h"
#include "../ParametricEQ/ParametricEQ.h"
#include "../MidSideEQ/MidSideEQ.h"
#include "../Modulation/ModDelay.h"
#include "../Phaser/Phaser.h"
#include "../Doubler/Doubler.h"
#include "../AutoWah/AutoWah.h"
#include "../Tremolo/Tremolo.h"
#include "../RingMod/RingMod.h"
#include "../Limiter/Limiter.h"
#include "../Denoiser/Denoiser.h"
#include "../DeEsser/DeEsser.h"
#include "../Leveler/Leveler.h"
#include "../Saturator/Saturator.h"
#include "../Clipper/Clipper.h"
#include "../VocalRider/VocalRider.h"
#include "../Imager/Imager.h"
#include "../Utility/Utility.h"
#include "../Meter/Meter.h"
#include "../PitchCorrection/PitchCorrection.h"
#include "../Multiband/Multiband.h"
#include "../SpectraEQ/SpectraEQ.h"
#include <iostream>

std::unique_ptr<Effect> createEffect() { return nullptr; }   // the plugins define it; unused here

namespace
{
    constexpr double rate = 48000.0;
    constexpr int block = 256;

    // A plucked low A: a saw with a fast attack and an exponential decay, plus a little noise
    std::vector<float> pluck (int length)
    {
        std::vector<float> x ((size_t) length, 0.0f);
        cx::Random random (7);
        double phase = 0.0;
        for (int i = 0; i < (int) (2.0 * rate) && i < length; ++i)
        {
            phase += 110.0 / rate;
            phase -= std::floor (phase);
            const auto env = std::exp (-(double) i / (0.6 * rate)) * std::min (1.0, i / 48.0);
            x[(size_t) i] = (float) (0.4 * env * (2.0 * phase - 1.0)) + 0.002f * (random.nextFloat() - 0.5f);
        }
        return x;
    }


    // Spectra EQ: the response the editor draws must match what the audio does. A sine through a few band setups, the
    // measured gain against SpectraEqFx::responseDb; also a dynamic band that must cut when loud and not when quiet.
    int checkSpectra()
    {
        using Fx = SpectraEqFx;
        struct Case { const char* name; int type, slope; float freq, gain, q; };
        const Case cases[] { { "bell +9 dB 1 kHz", Fx::bell, 1, 1000.0f, 9.0f, 1.0f }, { "bell -12 dB 200 Hz Q4", Fx::bell, 1, 200.0f, -12.0f, 4.0f },
                             { "low shelf +6 dB", Fx::lowShelf, 1, 300.0f, 6.0f, 0.71f }, { "high shelf -8 dB", Fx::highShelf, 1, 4000.0f, -8.0f, 0.71f },
                             { "low cut 24 dB/oct", Fx::lowCut, 3, 150.0f, 0.0f, 0.71f }, { "high cut 18 dB/oct", Fx::highCut, 2, 3000.0f, 0.0f, 1.5f },
                             { "low cut 96 dB/oct", Fx::lowCut, 7, 80.0f, 0.0f, 0.71f }, { "notch", Fx::notch, 1, 1000.0f, 0.0f, 4.0f },
                             { "band pass", Fx::bandPass, 1, 1000.0f, 0.0f, 2.0f }, { "tilt +6 dB", Fx::tilt, 1, 1000.0f, 6.0f, 0.71f } };
        int failures = 0;
        for (auto& c : cases)
        {
            double worst = 0.0;
            for (auto hz : { 60.0, 120.0, 250.0, 500.0, 900.0, 1000.0, 1100.0, 2000.0, 4000.0, 8000.0 })
            {
                Fx fx;
                fx.prepare (rate, block);
                std::vector<float> v;
                for (auto& p : fx.params)
                    v.push_back (p.id == "power" ? 1.0f : p.def);
                v[(size_t) Fx::at (0, Fx::on)] = 1.0f;
                v[(size_t) Fx::at (0, Fx::type)] = (float) c.type;
                v[(size_t) Fx::at (0, Fx::slope)] = (float) c.slope;
                v[(size_t) Fx::at (0, Fx::freq)] = c.freq;
                v[(size_t) Fx::at (0, Fx::gain)] = c.gain;
                v[(size_t) Fx::at (0, Fx::q)] = c.q;
                const int length = (int) rate;
                std::vector<float> left ((size_t) length), right ((size_t) length);
                for (int i = 0; i < length; ++i)
                    left[(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * hz * i / rate);
                for (int pos = 0; pos < length; pos += block)
                    fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
                double in = 0.0, out = 0.0;
                for (int i = length / 2; i < length; ++i)
                {
                    in += 0.1 * 0.1 * std::pow (std::sin (2.0 * cx::pi * hz * i / rate), 2.0);
                    out += (double) left[(size_t) i] * left[(size_t) i];
                }
                const auto measured = 10.0 * std::log10 (std::max (out, 1.0e-20) / in);
                Fx::Settings s;
                s.type = c.type; s.slope = c.slope; s.freq = c.freq; s.gain = c.gain; s.q = c.q;
                const auto expected = Fx::responseDb (s, rate, hz);
                if (expected > -60.0)   // deep in a stop band the 32-bit filters' noise floor decides
                    worst = std::max (worst, std::abs (measured - expected));
            }
            const auto ok = worst < 0.5;
            failures += ok ? 0 : 1;
            std::cout << (ok ? "ok    " : "FAIL  ") << "Spectra EQ " << c.name << ": curve vs audio, worst " << cx::fixed ((float) worst, 2) << " dB\n";
        }

        // Dynamic: a 1 kHz bell of -12 dB that engages above -30 dB
        auto level = [&] (float amplitude, bool dynamic)
        {
            Fx fx;
            fx.prepare (rate, block);
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.id == "power" ? 1.0f : p.def);
            v[(size_t) Fx::at (0, Fx::on)] = 1.0f;
            v[(size_t) Fx::at (0, Fx::gain)] = -12.0f;
            v[(size_t) Fx::at (0, Fx::dyn)] = dynamic ? 1.0f : 0.0f;
            const int length = (int) (2.0 * rate);
            std::vector<float> left ((size_t) length), right ((size_t) length);
            for (int i = 0; i < length; ++i)
                left[(size_t) i] = amplitude * (float) std::sin (2.0 * cx::pi * 1000.0 * i / rate);
            for (int pos = 0; pos < length; pos += block)
                fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
            double out = 0.0;
            for (int i = length * 3 / 4; i < length; ++i)
                out += (double) left[(size_t) i] * left[(size_t) i];
            return 10.0 * std::log10 (out / (length / 4) / (0.5 * amplitude * amplitude));
        };
        const auto quiet = level (0.001f, true), loud = level (0.5f, true), staticCut = level (0.5f, false);
        const auto dynOk = quiet > -1.0 && loud < -9.0 && std::abs (staticCut + 12.0) < 0.5;
        failures += dynOk ? 0 : 1;
        std::cout << (dynOk ? "ok    " : "FAIL  ") << "Spectra EQ dynamic band: quiet " << cx::fixed ((float) quiet, 1) << " dB, loud " << cx::fixed ((float) loud, 1)
                  << " dB, static " << cx::fixed ((float) staticCut, 1) << " dB\n";
        return failures;
    }


    // Ducking: with a loud sidechain the +12 dB band must go away (output = the input); with a silent one it stays.
    int checkDuck()
    {
        auto level = [&] (float sideAmplitude)
        {
            ParametricEqFx fx;
            fx.prepare (rate, block);
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.id == "power" ? 1.0f : p.def);
            v[(size_t) ParametricEqFx::gainOf (1)] = 12.0f;
            v[(size_t) ParametricEqFx::freqOf (1)] = 1000.0f;
            v[(size_t) fx.indexOf ("duck")] = 100.0f;
            const int length = (int) (2.0 * rate);
            std::vector<float> left ((size_t) length), right ((size_t) length), side ((size_t) length);
            for (int i = 0; i < length; ++i)
            {
                left[(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * 1000.0 * i / rate);
                side[(size_t) i] = sideAmplitude * (float) std::sin (2.0 * cx::pi * 200.0 * i / rate);
            }
            for (int pos = 0; pos < length; pos += block)
            {
                fx.sidechain = side.data() + pos;
                fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
            }
            double out = 0.0;
            for (int i = length * 3 / 4; i < length; ++i)
                out += (double) left[(size_t) i] * left[(size_t) i];
            return 10.0 * std::log10 (out / (length / 4) / (0.5 * 0.1 * 0.1));
        };
        const auto quiet = level (0.0f), loud = level (0.5f);
        const auto ok = quiet > 10.0 && std::abs (loud) < 1.0;
        std::cout << (ok ? "ok    " : "FAIL  ") << "Ducking (Parametric EQ +12 dB band): silent sidechain " << cx::fixed ((float) quiet, 1)
                  << " dB, loud sidechain " << cx::fixed ((float) loud, 1) << " dB\n";
        return ok ? 0 : 1;
    }


    // Stereo in: a 1 kHz sine on one channel with a +9 dB bell at 1 kHz comes out +9 dB on that channel and silent on the other
    template <typename Fx>
    int checkStereo (const char* name, Fx& fx, std::vector<float> v)
    {
        int failures = 0;
        for (int side = 0; side < 2; ++side)
        {
            fx.prepare (rate, block);
            fx.stereoInput = true;
            const int length = (int) rate;
            std::vector<float> channels[2] { std::vector<float> ((size_t) length, 0.0f), std::vector<float> ((size_t) length, 0.0f) };
            for (int i = 0; i < length; ++i)
                channels[side][(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * 1000.0 * i / rate);
            for (int pos = 0; pos < length; pos += block)
                fx.process (channels[0].data() + pos, channels[1].data() + pos, std::min (block, length - pos), v.data());
            double lit = 0.0, dark = 0.0;
            for (int i = length / 2; i < length; ++i)
            {
                lit += (double) channels[side][(size_t) i] * channels[side][(size_t) i];
                dark += (double) channels[1 - side][(size_t) i] * channels[1 - side][(size_t) i];
            }
            const auto gain = 10.0 * std::log10 (lit / (length / 2) / (0.5 * 0.1 * 0.1));
            const auto ok = gain > 8.0 && gain < 10.0 && dark == 0.0;
            failures += ok ? 0 : 1;
            std::cout << (ok ? "ok    " : "FAIL  ") << name << " stereo, " << (side == 0 ? "left" : "right") << " only: " << cx::fixed ((float) gain, 1)
                      << " dB, other channel " << (dark == 0.0 ? "silent" : "NOT silent") << "\n";
        }
        return failures;
    }

    // Saturator: at full drive every type keeps the level of a -12 dB sine, and a 5 kHz one aliases little
    // (its 7th harmonic, 35 kHz, would fold back to 13 kHz)
    int checkSaturator()
    {
        int failures = 0;
        const char* names[] { "Tube", "Tape", "Transistor" };
        for (int type = 0; type < 3; ++type)
        {
            SaturatorFx fx;
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.def);
            v[SaturatorFx::drive] = v[SaturatorFx::mix] = 100.0f;
            v[SaturatorFx::type] = (float) type;
            const int length = (int) rate;
            auto run = [&] (double hz)
            {
                fx.prepare (rate, block);
                std::vector<float> left ((size_t) length), right ((size_t) length);
                for (int i = 0; i < length; ++i)
                    left[(size_t) i] = 0.25f * (float) std::sin (2.0 * cx::pi * hz * i / rate);
                for (int pos = 0; pos < length; pos += block)
                    fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
                return left;
            };
            auto amplitude = [&] (const std::vector<float>& x, double hz)   // of one frequency, over the last half second
            {
                double re = 0.0, im = 0.0;
                for (int i = length / 2; i < length; ++i)
                {
                    re += x[(size_t) i] * std::cos (2.0 * cx::pi * hz * i / rate);
                    im += x[(size_t) i] * std::sin (2.0 * cx::pi * hz * i / rate);
                }
                return 4.0 * std::sqrt (re * re + im * im) / length;
            };
            const auto low = run (200.0);
            double out = 0.0;
            for (int i = length / 2; i < length; ++i)
                out += (double) low[(size_t) i] * low[(size_t) i];
            const auto gain = 10.0 * std::log10 (out / (length / 2) / (0.5 * 0.25 * 0.25));
            const auto high = run (5000.0);
            const auto alias = 20.0 * std::log10 (amplitude (high, 13000.0) / amplitude (high, 5000.0) + 1.0e-12);
            const auto ok = std::abs (gain) < 1.0 && alias < -45.0;
            failures += ok ? 0 : 1;
            std::cout << (ok ? "ok    " : "FAIL  ") << "Saturator " << names[type] << " at full drive: level " << cx::fixed ((float) gain, 1)
                      << " dB, alias " << cx::fixed ((float) alias, 1) << " dB\n";
        }
        return failures;
    }

    // A stereo sound through an effect at its defaults but for `settings`
    struct Pair { std::vector<float> left, right; };
    template <typename Fx>
    Pair playPair (std::initializer_list<std::pair<int, float>> settings, Pair sound, const std::vector<float>* key = nullptr, float* cut = nullptr)
    {
        Fx fx;
        std::vector<float> v;
        for (auto& p : fx.params)
            v.push_back (p.def);
        for (auto& [i, value] : settings)
            v[(size_t) i] = value;
        fx.prepare (rate, block);
        fx.settle (v.data());
        fx.stereoInput = fx.supportsStereo();
        const int length = (int) sound.left.size();
        for (int pos = 0; pos < length; pos += block)
        {
            fx.sidechain = key != nullptr ? key->data() + pos : nullptr;
            fx.process (sound.left.data() + pos, sound.right.data() + pos, std::min (block, length - pos), v.data());
        }
        if constexpr (std::is_same_v<Fx, ClipperFx>)
            if (cut != nullptr)
                *cut = fx.cut();
        return sound;
    }

    std::vector<float> tone (double hz, float amplitude, double seconds)
    {
        std::vector<float> x ((size_t) (seconds * rate));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amplitude * (float) std::sin (2.0 * cx::pi * hz * (double) i / rate);
        return x;
    }

    // RMS in dB between two times
    double levelDb (const std::vector<float>& x, double from, double to)
    {
        double sum = 0.0;
        const auto first = (size_t) (from * rate), last = (size_t) (to * rate);
        for (auto i = first; i < last; ++i)
            sum += (double) x[i] * x[i];
        return 10.0 * std::log10 (sum / (double) (last - first) + 1.0e-20);
    }

    // The amplitude of one frequency over the last half
    double amplitudeAt (const std::vector<float>& x, double hz)
    {
        double re = 0.0, im = 0.0;
        for (auto i = x.size() / 2; i < x.size(); ++i)
        {
            re += x[i] * std::cos (2.0 * cx::pi * hz * (double) i / rate);
            im += x[i] * std::sin (2.0 * cx::pi * hz * (double) i / rate);
        }
        return 4.0 * std::sqrt (re * re + im * im) / (double) x.size();
    }

    int report (bool ok, const std::string& what)
    {
        std::cout << (ok ? "ok    " : "FAIL  ") << what << "\n";
        return ok ? 0 : 1;
    }

    std::string decibels (double x) { return cx::fixed ((float) x, 1) + " dB"; }

    // Clipper: hard and soft, no peak passes the ceiling, not even in white noise, what stays under the bend is untouched, a hot 5 kHz sine aliases little
    int checkClipper()
    {
        using Fx = ClipperFx;
        int failures = 0;
        // Hits: noise bursts, the hardest case (everything up to the highest frequencies at once)
        Pair hits { std::vector<float> ((size_t) rate), {} };
        cx::Random random (7);
        for (size_t i = 0; i < hits.left.size(); ++i)
            hits.left[i] = std::exp (-(float) (i % 12000) / 1500.0f) * (2.0f * (float) (random.next() / 4294967296.0) - 1.0f);
        hits.right = hits.left;
        for (const auto soft : { 0.0f, 50.0f, 100.0f })
        {
            const auto drums = playPair<Fx> ({ { Fx::drive, 6.0f }, { Fx::ceiling, -6.0f }, { Fx::softness, soft } }, hits).left;
            const auto over = 20.0 * std::log10 (*std::max_element (drums.begin(), drums.end())) + 6.0;
            const auto hot = playPair<Fx> ({ { Fx::drive, 12.0f }, { Fx::ceiling, -6.0f }, { Fx::softness, soft } }, { tone (200.0, 0.9f, 1.0), tone (200.0, 0.9f, 1.0) }).left;
            const auto peak = 20.0 * std::log10 (*std::max_element (hot.begin(), hot.end()));
            const auto high = playPair<Fx> ({ { Fx::drive, 12.0f }, { Fx::ceiling, -6.0f }, { Fx::softness, soft } }, { tone (5000.0, 0.5f, 1.0), tone (5000.0, 0.5f, 1.0) }).left;
            const auto alias = 20.0 * std::log10 (amplitudeAt (high, 13000.0) / amplitudeAt (high, 5000.0) + 1.0e-12);
            failures += report (peak < -5.99 && peak > -7.0 && alias < -50.0 && over < 0.01, "Clipper, softness " + std::to_string ((int) soft) + " %: ceiling -6 dB, peak " + decibels (peak) + ", over it on noise bursts " + decibels (over) + ", alias " + decibels (alias));
        }
        const auto driven = playPair<Fx> ({ { Fx::drive, 6.0f }, { Fx::ceiling, -6.0f }, { Fx::softness, 0.0f } }, hits).left;
        std::cout << "      Clipper: noise bursts, RMS " << decibels (levelDb (driven, 0.0, 1.0)) << "\n";
        float cut = 0.0f;
        const auto level = tone (200.0, 0.5f, 1.0);
        playPair<Fx> ({ { Fx::drive, 6.0f }, { Fx::ceiling, -6.0f }, { Fx::softness, 0.0f } }, { level, level }, nullptr, &cut);
        failures += report (std::abs (cut + 5.98f) < 0.1f, "Clipper: peaks 6 dB over the ceiling, the cut shows " + decibels (cut));
        const auto matched = playPair<Fx> ({ { Fx::drive, 6.0f }, { Fx::ceiling, 0.0f }, { Fx::matchLevel, 1.0f } }, { tone (200.0, 0.2f, 1.0), tone (200.0, 0.2f, 1.0) }).left;
        failures += report (std::abs (levelDb (matched, 0.5, 1.0) - levelDb (tone (200.0, 0.2f, 1.0), 0.5, 1.0)) < 0.05, "Clipper, Match Level: 6 dB of drive under the ceiling leave the loudness as it was");
        const auto quiet = playPair<Fx> ({ { Fx::ceiling, -6.0f }, { Fx::softness, 50.0f } }, { tone (200.0, 0.2f, 1.0), tone (200.0, 0.2f, 1.0) }).left;
        const auto change = levelDb (quiet, 0.5, 1.0) - levelDb (tone (200.0, 0.2f, 1.0), 0.5, 1.0);
        const auto third = 20.0 * std::log10 (amplitudeAt (quiet, 600.0) / amplitudeAt (quiet, 200.0) + 1.0e-12);
        return failures + report (std::abs (change) < 0.05 && third < -90.0, "Clipper, under the bend: level " + decibels (change) + ", third harmonic " + decibels (third));
    }

    // Vocal Rider: a quiet and a loud passage meet at the target, the range limits it, a pause holds the gain, the stereo picture stays
    int checkVocalRider()
    {
        using Fx = VocalRiderFx;
        auto passages = [] (float first, float second)   // 4 s each, the right channel 6 dB down
        {
            Pair s { tone (300.0, first, 4.0), {} };
            const auto rest = tone (300.0, second, 4.0);
            s.left.insert (s.left.end(), rest.begin(), rest.end());
            for (auto x : s.left)
                s.right.push_back (0.5f * x);
            return s;
        };
        auto gains = [] (const Pair& in, const Pair& out) { return std::pair { levelDb (out.left, 3.0, 4.0) - levelDb (in.left, 3.0, 4.0), levelDb (out.left, 7.0, 8.0) - levelDb (in.left, 7.0, 8.0) }; };

        const auto uneven = passages (0.1f, 0.4f);
        const auto evened = playPair<Fx> ({ { Fx::target, -20.0f }, { Fx::range, 12.0f } }, uneven);
        const auto before = levelDb (uneven.left, 7.0, 8.0) - levelDb (uneven.left, 3.0, 4.0), after = levelDb (evened.left, 7.0, 8.0) - levelDb (evened.left, 3.0, 4.0);
        int failures = report (std::abs (after) < 0.5, "Vocal Rider: passages " + decibels (before) + " apart come out " + decibels (after) + " apart");
        const auto sides = levelDb (evened.left, 3.0, 4.0) - levelDb (evened.right, 3.0, 4.0);
        failures += report (std::abs (sides - 6.02) < 0.01, "Vocal Rider: left and right stay " + decibels (sides) + " apart");

        const auto [up, down] = gains (uneven, playPair<Fx> ({ { Fx::target, -20.0f }, { Fx::range, 2.0f } }, uneven));
        failures += report (std::abs (up - 2.0) < 0.1 && std::abs (down + 2.0) < 0.1, "Vocal Rider, range 2 dB: " + decibels (up) + " and " + decibels (down));

        const auto paused = passages (0.4f, 0.001f);   // then room noise at about -65 dB
        const auto [sung, pause] = gains (paused, playPair<Fx> ({ { Fx::target, -20.0f }, { Fx::range, 12.0f } }, paused));
        failures += report (std::abs (pause - sung) < 2.0, "Vocal Rider: the voice gets " + decibels (sung) + ", the pause after it " + decibels (pause));

        // The music on the sidechain gets 12 dB louder, the voice does not: it follows, 3 dB above. Left on Fixed, or with no music, it stays
        const auto even = passages (0.2f, 0.2f);
        auto music = tone (500.0, 0.1f, 4.0);
        const auto chorus = tone (500.0, 0.4f, 4.0);
        music.insert (music.end(), chorus.begin(), chorus.end());
        auto change = [&] (float follow, const std::vector<float>* key)
        {
            const auto out = playPair<Fx> ({ { Fx::target, -20.0f }, { Fx::follow, follow }, { Fx::aboveMusic, 3.0f }, { Fx::range, 12.0f } }, even, key);
            const auto both = [&] (double from) { return 10.0 * std::log10 (0.5 * (std::pow (10.0, 0.1 * levelDb (out.left, from, from + 1.0)) + std::pow (10.0, 0.1 * levelDb (out.right, from, from + 1.0)))); };
            return std::pair { both (3.0) - levelDb (music, 3.0, 4.0), both (7.0) - levelDb (music, 7.0, 8.0) };
        };
        const auto [verse, louder] = change (1.0f, &music);
        failures += report (std::abs (verse - 3.0) < 0.5 && std::abs (louder - 3.0) < 0.5, "Vocal Rider, Music: the voice is " + decibels (verse) + " and " + decibels (louder) + " above a quiet and a loud part");
        const auto [a, b] = change (0.0f, &music);
        const auto [c, d] = change (1.0f, nullptr);
        const std::vector<float> silence (music.size(), 0.0f);
        const auto [e, f] = change (1.0f, &silence);
        failures += report (std::abs (a - b - 12.04) < 0.1 && std::abs (a - c) < 0.01 && std::abs (b - d) < 0.01 && std::abs (a - e) < 0.01 && std::abs (b - f) < 0.01, "Vocal Rider: Fixed ignores the sidechain, Music with none or a silent one holds the fixed target");

        // A pop: 40 Hz as loud as the voice itself. The gain is the 300 Hz tone's, out over in
        auto popped = passages (0.2f, 0.2f);
        const auto pop = tone (40.0, 0.2f, 0.1);
        for (size_t i = 0; i < pop.size(); ++i)
            for (auto* side : { &popped.left, &popped.right })
                (*side)[(size_t) (5.0 * rate) + i] += pop[i];
        const auto calm = playPair<Fx> ({ { Fx::range, 12.0f } }, even), shaken = playPair<Fx> ({ { Fx::range, 12.0f } }, popped);
        const auto dip = levelDb (shaken.left, 5.1, 5.2) - levelDb (calm.left, 5.1, 5.2);
        return failures + report (std::abs (dip) < 0.3, "Vocal Rider: a 40 Hz pop as loud as the voice moves it by " + decibels (dip));
    }

    // Imager: flat at 100 %; a band at 0 % loses its side and nothing else, at 200 % its side is doubled; the mono sum never changes
    int checkImager()
    {
        using Fx = ImagerFx;
        int failures = 0;
        const double centres[] { 40.0, 800.0, 14000.0 };
        const char* names[] { "low", "mid", "high" };
        auto change = [] (std::initializer_list<std::pair<int, float>> settings, double hz, bool opposite)
        {
            Pair in { tone (hz, 0.2f, 1.0), tone (hz, opposite ? -0.2f : 0.2f, 1.0) };
            const auto out = playPair<Fx> (settings, in);
            return levelDb (out.left, 0.5, 1.0) - levelDb (in.left, 0.5, 1.0);
        };
        double worst = 0.0;
        for (const auto hz : { 40.0, 150.0, 400.0, 1000.0, 4000.0, 6000.0, 14000.0 })
            for (const auto opposite : { false, true })
                worst = std::max (worst, std::abs (change ({}, hz, opposite)));
        failures += report (worst < 0.05, "Imager at 100 %: flat within " + cx::fixed ((float) worst, 3) + " dB");

        // One channel only: with no phase between mid and side the other one stays silent
        const auto oneSided = playPair<Fx> ({}, { tone (150.0, 0.2f, 1.0), std::vector<float> ((size_t) rate, 0.0f) });
        const auto leak = levelDb (oneSided.right, 0.5, 1.0) - levelDb (oneSided.left, 0.5, 1.0);
        failures += report (leak < -90.0, "Imager at 100 %: a sound on the left leaks " + decibels (leak) + " to the right");

        for (int b = 0; b < Fx::bands; ++b)
        {
            const auto none = change ({ { Fx::lowWidth + b, 0.0f } }, centres[b], true), twice = change ({ { Fx::lowWidth + b, 200.0f } }, centres[b], true);
            const auto mono = change ({ { Fx::lowWidth + b, 0.0f } }, centres[b], false);
            const auto other = change ({ { Fx::lowWidth + b, 0.0f } }, centres[(b + 1) % 3], true);
            failures += report (none < -24.0 && std::abs (twice - 6.02) < 0.5 && std::abs (mono) < 0.05 && std::abs (other) < 0.5, std::string ("Imager, ") + names[b] + " band: side at 0 % " + decibels (none)
                                + ", at 200 % " + decibels (twice) + ", mid " + decibels (mono) + ", next band " + decibels (other));
            const auto alone = change ({ { Fx::solo, (float) (b + 1) } }, centres[b], false), silenced = change ({ { Fx::solo, (float) (b + 1) } }, centres[(b + 1) % 3], false);
            failures += report (std::abs (alone) < 0.5 && silenced < -24.0, std::string ("Imager, solo ") + names[b] + ": the band " + decibels (alone) + ", the next one " + decibels (silenced));
        }
        return failures;
    }

    // Doubler: with no variation an impulse comes back at 0.8 and 1.2 times the delay, the first only on the left and the second only on the right
    int checkDoubler()
    {
        DoublerFx fx;
        std::vector<float> v;
        for (auto& p : fx.params)
            v.push_back (p.def);
        v[(size_t) DoublerFx::variation] = 0.0f;
        v[(size_t) DoublerFx::mix] = 100.0f;
        fx.prepare (rate, block);
        const int length = (int) (0.1 * rate);
        std::vector<float> left ((size_t) length, 0.0f), right ((size_t) length, 0.0f);
        left[0] = 1.0f;
        for (int pos = 0; pos < length; pos += block)
            fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
        const auto at = [&] (const std::vector<float>& s, double ms) { return std::abs (s[(size_t) std::lround (ms * rate / 1000.0)]); };
        const auto ok = at (left, 20.0) > 0.4 && at (right, 30.0) > 0.4 && at (left, 30.0) < 0.01 && at (right, 20.0) < 0.01;
        std::cout << (ok ? "ok    " : "FAIL  ") << "Doubler impulse: left at 20 ms " << cx::fixed (at (left, 20.0), 2) << ", right at 30 ms "
                  << cx::fixed (at (right, 30.0), 2) << ", left at 30 ms " << cx::fixed (at (left, 30.0), 2) << "\n";
        return ok ? 0 : 1;
    }

    // Auto-Wah: a 2 kHz sine comes through far stronger played loud (the filter opens up to it) than played soft
    int checkAutoWah()
    {
        AutoWahFx fx;
        std::vector<float> v;
        for (auto& p : fx.params)
            v.push_back (p.def);
        auto gain = [&] (float amplitude)
        {
            fx.prepare (rate, block);
            const int length = (int) rate;
            std::vector<float> left ((size_t) length), right ((size_t) length);
            for (int i = 0; i < length; ++i)
                left[(size_t) i] = amplitude * (float) std::sin (2.0 * cx::pi * 2000.0 * i / rate);
            for (int pos = 0; pos < length; pos += block)
                fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
            double out = 0.0;
            for (int i = length / 2; i < length; ++i)
                out += (double) left[(size_t) i] * left[(size_t) i];
            return 10.0 * std::log10 (out / (length / 2) / (0.5 * amplitude * amplitude));
        };
        const auto soft = gain (0.01f), loud = gain (0.5f);
        const auto ok = loud - soft > 12.0;
        std::cout << (ok ? "ok    " : "FAIL  ") << "Auto-Wah at 2 kHz: soft " << cx::fixed ((float) soft, 1) << " dB, loud "
                  << cx::fixed ((float) loud, 1) << " dB\n";
        return ok ? 0 : 1;
    }

    // Mid-Side EQ: a +9 dB peak on the mid at 1 kHz lifts a 1 kHz sine that is the same in both channels by 9 dB and leaves
    // one that is opposite in the two channels alone (and the other way round for the side); flat, the sound comes through unchanged
    int checkMidSide()
    {
        int failures = 0;
        for (int path = 0; path < 2; ++path)
            for (int opposite = 0; opposite < 2; ++opposite)
            {
                MidSideEqFx fx;
                std::vector<float> v;
                for (auto& p : fx.params)
                    v.push_back (p.def);
                v[(size_t) MidSideEqFx::power] = 1.0f;
                v[(size_t) MidSideEqFx::at (path, MidSideEqFx::midGain)] = 9.0f;
                fx.prepare (rate, block);
                fx.stereoInput = true;
                const int length = (int) rate;
                std::vector<float> left ((size_t) length), right ((size_t) length);
                for (int i = 0; i < length; ++i)
                {
                    left[(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * 1000.0 * i / rate);
                    right[(size_t) i] = opposite ? -left[(size_t) i] : left[(size_t) i];
                }
                for (int pos = 0; pos < length; pos += block)
                    fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
                double out = 0.0;
                for (int i = length / 2; i < length; ++i)
                    out += (double) left[(size_t) i] * left[(size_t) i];
                const auto gain = 10.0 * std::log10 (out / (length / 2) / (0.5 * 0.1 * 0.1));
                const auto boosted = path == opposite;   // the mid path (0) acts on the same-in-both signal (0), the side path (1) on the opposite one (1)
                const auto ok = boosted ? gain > 8.0 && gain < 10.0 : std::abs (gain) < 0.1;
                failures += ok ? 0 : 1;
                std::cout << (ok ? "ok    " : "FAIL  ") << "Mid-Side EQ, +9 dB on the " << (path == 0 ? "mid" : "side") << ", " << (opposite ? "opposite" : "same")
                          << " in both channels: " << cx::fixed ((float) gain, 1) << " dB\n";
            }

        // Mono Below at 200 Hz takes a 50 Hz tone that is opposite in the channels out of the side (and nothing else: a 1 kHz opposite one and a 50 Hz one that is the same in both stay)
        auto monoBelow = [&] (double hz, bool opposite)
        {
            MidSideEqFx fx;
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.def);
            v[(size_t) MidSideEqFx::monoBelow] = 200.0f;
            fx.prepare (rate, block);
            fx.stereoInput = true;
            const int length = (int) rate;
            std::vector<float> left ((size_t) length), right ((size_t) length);
            for (int i = 0; i < length; ++i)
            {
                left[(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * hz * i / rate);
                right[(size_t) i] = opposite ? -left[(size_t) i] : left[(size_t) i];
            }
            for (int pos = 0; pos < length; pos += block)
                fx.process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
            double out = 0.0;
            for (int i = length / 2; i < length; ++i)
                out += (double) left[(size_t) i] * left[(size_t) i];
            return 10.0 * std::log10 (out / (length / 2) / (0.5 * 0.1 * 0.1));
        };
        const auto lowSide = monoBelow (50.0, true), highSide = monoBelow (1000.0, true), lowMid = monoBelow (50.0, false);
        const auto ok = lowSide < -24.0 && std::abs (highSide) < 0.5 && std::abs (lowMid) < 0.5;
        failures += ok ? 0 : 1;
        std::cout << (ok ? "ok    " : "FAIL  ") << "Mid-Side EQ, mono below 200 Hz: 50 Hz opposite " << cx::fixed ((float) lowSide, 1) << " dB, 1 kHz opposite "
                  << cx::fixed ((float) highSide, 1) << " dB, 50 Hz same " << cx::fixed ((float) lowMid, 1) << " dB\n";
        return failures;
    }

    int checkStereoEffects()
    {
        int failures = 0;
        {
            SpectraEqFx fx;
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.id == "power" ? 1.0f : p.def);
            v[(size_t) SpectraEqFx::at (0, SpectraEqFx::on)] = 1.0f;
            v[(size_t) SpectraEqFx::at (0, SpectraEqFx::gain)] = 9.0f;
            failures += checkStereo ("Spectra EQ", fx, v);
        }
        {
            ParametricEqFx fx;
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.id == "power" ? 1.0f : p.def);
            v[(size_t) ParametricEqFx::gainOf (1)] = 9.0f;
            v[(size_t) ParametricEqFx::freqOf (1)] = 1000.0f;
            failures += checkStereo ("Parametric EQ", fx, v);
        }
        return failures;
    }


    // A stereo input to a mono effect that dualMono(): each channel must come out exactly as it does through the effect alone
    template <typename Make>
    int checkDual (const char* name, Make make)
    {
        auto reference = [&] (float hz)
        {
            auto fx = make();
            fx->prepare (rate, block);
            std::vector<float> v;
            for (auto& p : fx->params)
                v.push_back (p.name == "Power" || p.id == "power" ? 1.0f : p.def);
            const int length = (int) rate;
            std::vector<float> left ((size_t) length), right ((size_t) length);
            for (int i = 0; i < length; ++i)
                left[(size_t) i] = 0.2f * (float) std::sin (2.0 * cx::pi * hz * i / rate);
            for (int pos = 0; pos < length; pos += block)
                fx->process (left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
            return left;
        };
        auto fx = make();
        if (! fx->dualMono())
            return 0;
        fx->prepare (rate, block);
        DualMono dual;
        dual.prepare (make(), rate, block);
        std::vector<float> v;
        for (auto& p : fx->params)
            v.push_back (p.name == "Power" || p.id == "power" ? 1.0f : p.def);
        const int length = (int) rate;
        std::vector<float> left ((size_t) length), right ((size_t) length);
        for (int i = 0; i < length; ++i)
        {
            left[(size_t) i] = 0.2f * (float) std::sin (2.0 * cx::pi * 220.0 * i / rate);
            right[(size_t) i] = 0.2f * (float) std::sin (2.0 * cx::pi * 330.0 * i / rate);
        }
        for (int pos = 0; pos < length; pos += block)
            dual.process (*fx, left.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
        const auto wantLeft = reference (220.0), wantRight = reference (330.0);
        float worst = 0.0f;
        for (int i = 0; i < length; ++i)
            worst = std::max ({ worst, std::abs (left[(size_t) i] - wantLeft[(size_t) i]), std::abs (right[(size_t) i] - wantRight[(size_t) i]) });
        const auto ok = worst < 1.0e-6f;
        std::cout << (ok ? "ok    " : "FAIL  ") << name << " stereo (an instance per channel): worst difference " << worst << "\n";
        return ok ? 0 : 1;
    }

    // The compressor: Simple keeps its channels apart; Full by the numbers, and a bass ducked by a kick on the sidechain
    int checkCompressor()
    {
        using Fx = CompressorFx;
        int failures = 0;
        auto expect = [&failures] (bool ok, const std::string& what) { std::cout << (ok ? "ok    " : "FAIL  ") << "Compressor: " << what << "\n"; failures += ok ? 0 : 1; };
        using Settings = std::vector<std::pair<int, float>>;
        struct Sound { std::vector<float> left, right; };
        const int length = (int) (2.0 * rate);
        auto sine = [&] (float hz, float amplitude)
        {
            std::vector<float> x ((size_t) length);
            for (int i = 0; i < length; ++i)
                x[(size_t) i] = amplitude * (float) std::sin (2.0 * cx::pi * hz * i / rate);
            return x;
        };
        auto play = [&] (const Settings& settings, Sound s, const std::vector<float>* key = nullptr, bool stereo = true)
        {
            Fx fx;
            fx.prepare (rate, block);
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.def);
            v[Fx::power] = 1.0f;
            for (auto& [i, value] : settings)
                v[(size_t) i] = value;
            fx.stereoInput = stereo;
            for (int pos = 0; pos < length; pos += block)
            {
                fx.sidechain = key != nullptr ? key->data() + pos : nullptr;
                fx.process (s.left.data() + pos, s.right.data() + pos, std::min (block, length - pos), v.data());
            }
            return s;
        };
        // The level change (dB) between two sounds from `from` to `to` seconds
        auto change = [&] (const std::vector<float>& out, const std::vector<float>& in, double from, double to)
        {
            double a = 0.0, b = 0.0;
            for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
            {
                a += out[(size_t) i] * out[(size_t) i];
                b += in[(size_t) i] * in[(size_t) i];
            }
            return (float) (10.0 * std::log10 ((a + 1.0e-20) / (b + 1.0e-20)));
        };
        auto difference = [&] (const std::vector<float>& a, const std::vector<float>& b)
        {
            float worst = 0.0f;
            for (int i = 0; i < length; ++i)
                worst = std::max (worst, std::abs (a[(size_t) i] - b[(size_t) i]));
            return worst;
        };
        auto db = [] (float x) { return cx::fixed (x, 1) + " dB"; };

        const Sound two { sine (220.0f, 0.2f), sine (330.0f, 0.05f) };
        const auto simple = play ({}, two);
        const auto apart = std::max (difference (simple.left, play ({}, { two.left, two.left }, nullptr, false).left),
                                     difference (simple.right, play ({}, { two.right, two.right }, nullptr, false).left));
        expect (apart == 0.0f, "Simple plays each channel on its own");

        // -12 dBFS, 12 dB over the threshold at 4:1: 9 dB less
        const Sound tone { sine (1000.0f, 0.2512f), sine (1000.0f, 0.02512f) };
        const Settings plain { { Fx::mode, 1.0f }, { Fx::threshold, -24.0f }, { Fx::ratio, 4.0f }, { Fx::knee, 0.0f } };
        auto with = [] (Settings s, const Settings& more) { s.insert (s.end(), more.begin(), more.end()); return s; };
        const auto linked = play (plain, tone), separate = play (with (plain, { { Fx::link, 0.0f } }), tone);
        const auto l = change (linked.left, tone.left, 1.0, 2.0), r = change (linked.right, tone.right, 1.0, 2.0), alone = change (separate.right, tone.right, 1.0, 2.0);
        expect (std::abs (l + 9.0f) < 0.3f, "12 dB over at 4:1 takes " + db (l));
        expect (std::abs (r - l) < 0.01f && std::abs (alone) < 0.01f, "linked, the quiet channel goes along (" + db (r) + "), on its own it stays (" + db (alone) + ")");
        const auto wall = change (play (with (plain, { { Fx::ratio, Fx::infiniteRatio } }), tone).left, tone.left, 1.0, 2.0);
        expect (std::abs (wall + 12.0f) < 0.3f, "at infinity to one the level stops at the threshold (" + db (wall) + ")");
        const auto rms = change (play (with (plain, { { Fx::detector, 1.0f } }), tone).left, tone.left, 1.0, 2.0);
        expect (std::abs (rms - l - 2.26f) < 0.3f, "RMS reads a sine 3 dB lower (" + db (rms) + ")");
        const auto dry = play (with (plain, { { Fx::mix, 0.0f } }), tone);
        expect (difference (dry.left, tone.left) < 1.0e-6f, "Mix at 0 is the dry sound");

        // Auto release: a 30 ms burst comes back fast, a second of the same level slowly; a fixed Release of 1 s stays down
        auto burst = [&] (double from, double to)
        {
            auto x = sine (1000.0f, 1.0f);
            for (int i = 0; i < length; ++i)
                x[(size_t) i] *= i >= (int) (from * rate) && i < (int) (to * rate) ? 0.2512f : 0.001f;
            return x;
        };
        const auto shortBurst = burst (0.5, 0.53), longBurst = burst (0.2, 1.2);
        const auto autoSettings = with (plain, { { Fx::autoRelease, 1.0f } }), fixedSettings = with (plain, { { Fx::release, 1000.0f } });
        const auto shortAuto = change (play (autoSettings, { shortBurst, shortBurst }).left, shortBurst, 0.73, 0.83);
        const auto shortFixed = change (play (fixedSettings, { shortBurst, shortBurst }).left, shortBurst, 0.73, 0.83);
        const auto longAuto = change (play (autoSettings, { longBurst, longBurst }).left, longBurst, 1.4, 1.5);
        expect (shortAuto > -1.0f && shortFixed < -4.0f && longAuto < -4.0f,
                "auto release: a short burst is gone 0.2 s later (" + db (shortAuto) + ", fixed 1 s: " + db (shortFixed) + "), a long one is still there (" + db (longAuto) + ")");

        // Lookahead: the sound comes out 5 ms late, on both channels, in step with the dry sound of the power switch; the
        // reduction is there before the burst, where the same attack without lookahead lets the first cycles through
        {
            Fx fx;
            fx.prepare (rate, block);
            std::vector<float> v;
            for (auto& p : fx.params)
                v.push_back (p.def);
            v[Fx::mode] = 1.0f;
            fx.settle (v.data());
            const auto off = fx.latency();
            v[Fx::lookahead] = 5.0f;
            fx.settle (v.data());
            const auto late = (int) std::lround (0.005 * rate);
            expect (off == 0 && fx.latency() == late, "Lookahead is off without latency (" + std::to_string (off) + ") and 5 ms is " + std::to_string (fx.latency()) + " samples");

            const auto ahead = with (plain, { { Fx::lookahead, 5.0f } });
            const auto late2 = [&] (const std::vector<float>& out, const std::vector<float>& in)
            {
                float worst = 0.0f;
                for (int i = late; i < length; ++i)
                    worst = std::max (worst, std::abs (out[(size_t) i] - in[(size_t) (i - late)]));
                return worst;
            };
            const auto quiet = play (ahead, { sine (220.0f, 0.01f), sine (330.0f, 0.02f) });
            expect (late2 (quiet.left, sine (220.0f, 0.01f)) < 1.0e-6f && late2 (quiet.right, sine (330.0f, 0.02f)) < 1.0e-6f,
                    "below the threshold both channels come out " + std::to_string (late) + " samples late and unchanged");
            const auto bypassed = play (with (ahead, { { Fx::power, 0.0f } }), two);
            expect (late2 (bypassed.left, two.left) < 1.0e-6f && late2 (bypassed.right, two.right) < 1.0e-6f,
                    "switched off, the dry sound of both channels is as late as the compressed one");

            const auto onset = [&] (const Sound& s, int shift, float from)   // the largest sample in the 3 ms the burst starts
            {
                float top = 0.0f;
                for (int i = (int) (from * rate) + shift; i < (int) ((from + 0.003) * rate) + shift; ++i)
                    top = std::max (top, std::abs (s.left[(size_t) i]));
                return top;
            };
            auto stepIn = sine (1000.0f, 1.0f);
            for (int i = 0; i < length; ++i)
                stepIn[(size_t) i] *= i >= (int) (0.5 * rate) ? 0.2512f : 0.001f;
            const auto fast = with (plain, { { Fx::ratio, Fx::infiniteRatio }, { Fx::fullAttack, 1.0f } });
            const auto without = onset (play (fast, { stepIn, stepIn }), 0, 0.5f);
            const auto with5 = onset (play (with (fast, { { Fx::lookahead, 5.0f } }), { stepIn, stepIn }), late, 0.5f);
            expect (without > 0.12f && with5 < 0.08f, "a loud sound starting: the first 3 ms peak at " + cx::fixed (without, 3) + " without lookahead, at " + cx::fixed (with5, 3)
                                                          + " with 5 ms (the threshold is 0.063)");
        }

        // A bass with a 60 Hz kick (100 ms, twice a second) on the sidechain
        const Sound bass { sine (110.0f, 0.2f), sine (110.0f, 0.2f) };
        auto gated = [&] (std::vector<float> x)
        {
            for (int i = 0; i < length; ++i)
                if (i % (int) (0.5 * rate) >= (int) (0.1 * rate))
                    x[(size_t) i] = 0.0f;
            return x;
        };
        const auto kick = gated (sine (60.0f, 0.8f)), hiss = gated (sine (8000.0f, 0.8f));
        const auto duck = with (plain, { { Fx::sidechainOn, 1.0f }, { Fx::release, 60.0f } });
        const auto ducked = play (duck, bass, &kick);
        const auto hit = change (ducked.left, bass.left, 1.03, 1.1), between = change (ducked.left, bass.left, 1.44, 1.5);
        expect (hit < -10.0f && std::abs (between) < 0.5f && difference (ducked.left, ducked.right) == 0.0f,
                "a kick on the sidechain ducks both sides of a bass: " + db (hit) + " under the kick, " + db (between) + " between");
        const auto limited = change (play (with (duck, { { Fx::range, 6.0f } }), bass, &kick).left, bass.left, 1.03, 1.1);
        expect (std::abs (limited + 6.0f) < 0.3f, "Range 6 dB stops it at " + db (limited));
        const auto held = change (play (with (duck, { { Fx::hold, 300.0f } }), bass, &kick).left, bass.left, 1.3, 1.38);
        expect (held < -10.0f, "Hold 300 ms keeps it down after the kick (" + db (held) + ")");
        const auto cut = change (play (with (duck, { { Fx::highPass, 600.0f } }), bass, &kick).left, bass.left, 1.03, 1.1);
        expect (cut > -1.0f, "the high pass at 600 Hz takes the kick out of the detector (" + db (cut) + ")");
        const auto lowOn = change (play (with (duck, { { Fx::lowPass, 1000.0f } }), bass, &hiss).left, bass.left, 1.03, 1.1);
        const auto lowOff = change (play (duck, bass, &hiss).left, bass.left, 1.03, 1.1);
        const auto lowKick = change (play (with (duck, { { Fx::lowPass, 1000.0f } }), bass, &kick).left, bass.left, 1.03, 1.1);
        expect (lowOff < -10.0f && lowOn > -1.0f && lowKick < -10.0f,
                "the low pass at 1 kHz takes an 8 kHz key out of the detector (" + db (lowOff) + " -> " + db (lowOn) + ") and leaves the kick (" + db (lowKick) + ")");
        expect (difference (play (with (duck, { { Fx::autoMakeup, 1.0f } }), bass).left, bass.left) < 1.0e-6f, "External with nothing on the sidechain leaves the sound alone");
        const auto heard = play (with (duck, { { Fx::listen, 1.0f } }), bass, &kick);
        expect (difference (heard.left, kick) < 1.0e-6f && difference (heard.right, kick) < 1.0e-6f, "Listen plays the sidechain");
        return failures;
    }

    int checkDualEffects()
    {
        return checkDual ("Noise Gate", [] { return std::make_unique<NoiseGateFx>(); })
             + checkDual ("Overdrive", [] { return std::make_unique<OverdriveFx>(); }) + checkDual ("Fuzz", [] { return std::make_unique<FuzzFx>(); }) + checkDual ("Tube Amp", [] { return std::make_unique<TubeAmpFx>(); })
             + checkDual ("Bit Crusher", [] { return std::make_unique<BitCrusherFx>(); }) + checkDual ("Limiter", [] { return std::make_unique<LimiterFx>(); })
             + checkDual ("Tremolo", [] { return std::make_unique<TremoloFx>(); }) + checkDual ("Ring Mod", [] { return std::make_unique<RingModFx>(); })
             + checkDual ("Multiband Comp", [] { return std::make_unique<MultibandFx>(); }) + checkDual ("Harmonizer", [] { return std::make_unique<HarmonizerFx>(); })
             + checkDual ("Denoiser", [] { return std::make_unique<DenoiserFx>(); }) + checkDual ("De-Esser", [] { return std::make_unique<DeEsserFx>(); })
             + checkDual ("Leveler", [] { return std::make_unique<LevelerFx>(); }) + checkDual ("Saturator", [] { return std::make_unique<SaturatorFx>(); });
    }

    // Utility's switches and knobs on a stereo pair; the Meter passes it untouched and reads a -23 dBFS sine as -23 LUFS
    int checkUtilityAndMeter()
    {
        int failures = 0;
        auto expect = [&failures] (bool ok, const std::string& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << "\n"; failures += ok ? 0 : 1; };
        const int length = (int) rate;
        std::vector<float> inL ((size_t) length), inR ((size_t) length);
        for (int i = 0; i < length; ++i)
        {
            inL[(size_t) i] = 0.2f * (float) std::sin (2.0 * cx::pi * 220.0 * i / rate);
            inR[(size_t) i] = 0.1f * (float) std::sin (2.0 * cx::pi * 330.0 * i / rate);
        }
        auto run2 = [&] (Effect& fx, std::vector<float> l, std::vector<float> r, const std::vector<float>& v, bool stereo)
        {
            fx.stereoInput = stereo;
            fx.prepare (rate, block);
            for (int pos = 0; pos < (int) l.size(); pos += block)
                fx.process (l.data() + pos, r.data() + pos, std::min (block, (int) l.size() - pos), v.data());
            return std::pair { l, r };
        };
        auto utility = [&] (float gain, float width, float balance, float mono, float invL, float invR, auto want, const std::string& what)
        {
            UtilityFx fx;
            const auto [l, r] = run2 (fx, inL, inR, { gain, width, balance, mono, invL, invR, 1.0f }, true);
            float worst = 0.0f;
            for (int i = 0; i < length; ++i)
            {
                const auto [wl, wr] = want (inL[(size_t) i], inR[(size_t) i]);
                worst = std::max ({ worst, std::abs (l[(size_t) i] - wl), std::abs (r[(size_t) i] - wr) });
            }
            expect (worst < 1.0e-6f, "Utility " + what);
        };
        using Pair = std::pair<float, float>;
        utility (0, 100, 0, 0, 0, 0, [] (float l, float r) { return Pair { l, r }; }, "defaults pass the sound");
        utility (6, 100, 0, 0, 0, 0, [] (float l, float r) { return Pair { l * cx::dbToGain (6.0f), r * cx::dbToGain (6.0f) }; }, "gain");
        utility (0, 100, 0, 1, 0, 0, [] (float l, float r) { return Pair { 0.5f * (l + r), 0.5f * (l + r) }; }, "mono");
        utility (0, 0, 0, 0, 0, 0, [] (float l, float r) { return Pair { 0.5f * (l + r), 0.5f * (l + r) }; }, "width 0 %");
        utility (0, 100, 100, 0, 0, 0, [] (float, float r) { return Pair { 0.0f, r }; }, "balance right");
        utility (0, 100, 0, 1, 0, 1, [] (float l, float r) { return Pair { 0.5f * (l - r), 0.5f * (l - r) }; }, "invert right, then mono");

        MeterFx meter;
        std::vector<float> sine ((size_t) (4 * length));
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = cx::dbToGain (-23.0f) * (float) std::sin (2.0 * cx::pi * 1000.0 * (double) i / rate);
        const auto [l, r] = run2 (meter, sine, sine, { 1.0f }, true);
        expect (l == sine && r == sine, "Meter passes the sound untouched");
        expect (std::abs (meter.integrated() + 23.0f) < 0.2f && std::abs (meter.momentary() + 23.0f) < 0.2f && std::abs (meter.shortTerm() + 23.0f) < 0.2f,
                "Meter: a -23 dBFS stereo sine is " + cx::fixed (meter.integrated(), 2) + " LUFS");
        expect (std::abs (meter.truePeakDb() + 23.0f) < 0.2f, "Meter: true peak " + cx::fixed (meter.truePeakDb(), 2) + " dBTP");
        return failures;
    }

    // Pitch Correction on a voice-like tone (ten harmonics): the note comes out in tune and clean; what needs no moving
    // comes out as it went in, only late
    int checkPitchCorrection()
    {
        int failures = 0;
        auto expect = [&failures] (bool ok, const std::string& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << "\n"; failures += ok ? 0 : 1; };
        for (const auto sr : { 44100.0, 48000.0, 96000.0 })
        {
            const int length = (int) (2.0 * sr);
            auto voice = [&] (double hz, double vibratoCents)
            {
                std::vector<float> x ((size_t) length);
                double phase = 0.0;
                for (int i = 0; i < length; ++i)
                {
                    phase += hz * std::pow (2.0, vibratoCents / 1200.0 * std::sin (2.0 * cx::pi * 5.0 * i / sr)) / sr;
                    double v = 0.0;
                    for (int h = 1; h <= 10; ++h)
                        v += std::sin (2.0 * cx::pi * h * phase) / h;
                    x[(size_t) i] = (float) (0.2 * v);
                }
                return x;
            };
            int latency = 0;
            auto render = [&] (std::vector<float> x, int key, int scale, float speed, float amount, int voice = 0)
            {
                PitchCorrectionFx fx;
                fx.prepare (sr, block);
                const std::vector<float> v { (float) key, (float) scale, speed, amount, (float) voice, 1.0f };
                fx.settle (v.data());
                latency = fx.latency();
                std::vector<float> right (x.size());
                for (int pos = 0; pos < length; pos += block)
                    fx.process (x.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
                return x;
            };
            // The share of the energy at the harmonics of `hz`
            auto clean = [&] (const std::vector<float>& x, double hz)
            {
                const int from = length / 2, count = length / 4;
                double total = 0.0, harmonic = 0.0;
                for (int i = 0; i < count; ++i) total += (double) x[(size_t) (from + i)] * x[(size_t) (from + i)];
                for (int h = 1; h <= 10; ++h)
                {
                    double re = 0.0, im = 0.0, window = 0.0;
                    for (int i = 0; i < count; ++i)
                    {
                        const auto w = 0.5 - 0.5 * std::cos (2.0 * cx::pi * i / count), a = 2.0 * cx::pi * h * hz * i / sr;
                        re += w * x[(size_t) (from + i)] * std::cos (a);
                        im += w * x[(size_t) (from + i)] * std::sin (a);
                        window += w;
                    }
                    harmonic += 2.0 * (re * re + im * im) / (window * window) * count;
                }
                return harmonic / total;
            };
            const auto at = " at " + cx::fixed ((float) (sr / 1000.0), 1) + " kHz";
            for (auto [from, to, key, scale] : { std::tuple { 430.0, 440.0, 0, 0 }, std::tuple { 113.0, 110.0, 0, 0 }, std::tuple { 272.0, 261.63, 0, 1 },
                                                 std::tuple { 710.0, 698.46, 0, 1 } })
            {
                const auto y = render (voice (from, 0.0), key, scale, 0.0f, 100.0f);
                // the frequency near `to` at which the harmonics hold the most
                auto got = to * 0.99;
                for (auto f = got; f <= to * 1.01; f += to * 0.0001)
                    if (clean (y, f) > clean (y, got)) got = f;
                const auto cents = 1200.0 * std::log2 (got / to);
                expect (std::abs (cents) < 3.0 && clean (y, got) > 0.99, "Pitch Correction" + at + ": " + cx::fixed ((float) from, 0) + " -> " + cx::fixed ((float) got, 2)
                            + " Hz (" + cx::fixed ((float) cents, 1) + " cents off), clean " + cx::fixed ((float) (100.0 * clean (y, got)), 1) + " %");
            }
            const auto wobbly = voice (440.0, 40.0);
            const auto steady = render (wobbly, 0, 0, 0.0f, 100.0f);
            expect (clean (steady, 440.0) > 0.9 && clean (wobbly, 440.0) < 0.5, "Pitch Correction" + at + ": a 40 cent vibrato is flattened ("
                        + cx::fixed ((float) (100.0 * clean (wobbly, 440.0)), 0) + " % -> " + cx::fixed ((float) (100.0 * clean (steady, 440.0)), 0) + " % on the note)");

            cx::Random random (5);
            std::vector<float> noise ((size_t) length);
            for (auto& s : noise) s = 0.3f * (random.nextFloat() - 0.5f);
            // Every Voice: its delay, the untouched sound exactly that late, and a note in its range brought in tune
            for (auto [chosen, from, to] : { std::tuple { 0, 113.0, 110.0 }, std::tuple { 1, 113.0, 110.0 }, std::tuple { 2, 144.0, 146.83 },
                                            std::tuple { 3, 272.0, 277.18 }, std::tuple { 4, 430.0, 440.0 } })
            {
                for (auto [name, x, amount] : { std::tuple { "noise", noise, 100.0f }, std::tuple { "amount 0", voice (to * 0.985, 30.0), 0.0f } })
                {
                    const auto y = render (x, 0, 0, 40.0f, amount, chosen);
                    float worst = 0.0f;
                    for (int i = latency; i < length; ++i)
                        worst = std::max (worst, std::abs (y[(size_t) i] - x[(size_t) (i - latency)]));
                    expect (worst < 1.0e-5f, "Pitch Correction" + at + ", voice " + std::to_string (chosen) + ": " + name + " comes out as it went in, "
                                                 + cx::fixed ((float) (1000.0 * latency / sr), 1) + " ms late");
                }
                const auto y = render (voice (from, 0.0), 0, 0, 0.0f, 100.0f, chosen);
                expect (clean (y, to) > 0.99, "Pitch Correction" + at + ", voice " + std::to_string (chosen) + ": " + cx::fixed ((float) from, 0) + " -> "
                                                  + cx::fixed ((float) to, 2) + " Hz, clean " + cx::fixed ((float) (100.0 * clean (y, to)), 1) + " %");
            }
            // The Voice changed while playing: the new delay, and nothing wild
            {
                PitchCorrectionFx fx;
                fx.prepare (sr, block);
                auto x = voice (300.0, 20.0);
                std::vector<float> right (x.size());
                float top = 0.0f;
                for (int pos = 0; pos < length; pos += block)
                {
                    const std::vector<float> v { 0.0f, 0.0f, 40.0f, 100.0f, (float) (pos * 5 / length), 1.0f };
                    fx.process (x.data() + pos, right.data() + pos, std::min (block, length - pos), v.data());
                }
                for (auto s : x) top = std::max (top, std::isfinite (s) ? std::abs (s) : 100.0f);
                expect (top < 1.0f && fx.latency() < (int) (0.01 * sr), "Pitch Correction" + at + ": the Voice switched while playing, peak " + cx::fixed (top, 2));
            }
        }
        return failures;
    }

    struct Result { float peak = 0, rms = 0, tail = 0; int bad = 0; };

    Result run (Effect& fx, const std::string& name, const fs::path& wavDir)
    {
        std::vector<float> v;
        for (auto& p : fx.params)
            v.push_back (p.name == "Power" || p.id == "power" ? 1.0f : p.def);
        if (name == "Tuner")
            v[0] = 0.0f;   // its switch mutes
        fx.prepare (rate, block);

        const int length = (int) (4.0 * rate);
        auto left = pluck (length);
        std::vector<float> right ((size_t) length, 0.0f);
        for (int pos = 0; pos < length; pos += block)
        {
            const auto n = std::min (block, length - pos);
            fx.process (left.data() + pos, right.data() + pos, n, v.data());
        }

        Result r;
        double sum = 0.0, tail = 0.0;
        const auto tailStart = length - (int) (0.25 * rate);
        for (int i = 0; i < length; ++i)
            for (auto s : { left[(size_t) i], right[(size_t) i] })
            {
                if (! std::isfinite (s)) { ++r.bad; continue; }
                r.peak = std::max (r.peak, std::abs (s));
                sum += (double) s * s;
                if (i >= tailStart) tail += (double) s * s;
            }
        r.rms = (float) std::sqrt (sum / (2.0 * length));
        r.tail = (float) std::sqrt (tail / (2.0 * (length - tailStart)));
        if (! wavDir.empty())
            Wav::write (wavDir / cx::toPath (name + ".wav"), { left, right }, rate);
        return r;
    }
}

int main (int argc, char* argv[])
{
    std::vector<std::string> args (argv + 1, argv + argc);
    auto arg = [&args] (const std::string& key) -> std::string
    {
        for (size_t i = 0; i + 1 < args.size(); ++i)
            if (args[i] == key) return args[i + 1];
        return {};
    };
    const auto wavDir = cx::toPath (arg ("--wav"));
    if (! wavDir.empty())
        fs::create_directories (wavDir);

    std::vector<std::pair<std::string, std::unique_ptr<Effect>>> effects;
    effects.emplace_back ("Tuner", std::make_unique<TunerFx>());
    effects.emplace_back ("Noise Gate", std::make_unique<NoiseGateFx>());
    effects.emplace_back ("Compressor", std::make_unique<CompressorFx>());
    effects.emplace_back ("Harmonizer", std::make_unique<HarmonizerFx>());
    effects.emplace_back ("Overdrive", std::make_unique<OverdriveFx>());
    effects.emplace_back ("Amp Sim", std::make_unique<AmpSimFx>());
    effects.emplace_back ("Tube Amp", std::make_unique<TubeAmpFx>());
    effects.emplace_back ("Cab Sim", std::make_unique<CabSimFx>());
    effects.emplace_back ("High Pass", std::make_unique<FilterFx> (0));
    effects.emplace_back ("Low Pass", std::make_unique<FilterFx> (1));
    effects.emplace_back ("Band Pass", std::make_unique<FilterFx> (2));
    effects.emplace_back ("Graphic EQ", std::make_unique<GraphicEQFx>());
    effects.emplace_back ("Delay", std::make_unique<DelayFx>());
    effects.emplace_back ("Reverb", std::make_unique<ReverbFx>());
    effects.emplace_back ("Shimmer", std::make_unique<ShimmerFx>());
    effects.emplace_back ("Bit Crusher", std::make_unique<BitCrusherFx>());
    effects.emplace_back ("Fuzz", std::make_unique<FuzzFx>());
    effects.emplace_back ("Parametric EQ", std::make_unique<ParametricEqFx>());
    effects.emplace_back ("Mid-Side EQ", std::make_unique<MidSideEqFx>());
    effects.emplace_back ("Chorus", std::make_unique<ModDelayFx> (0));
    effects.emplace_back ("Flanger", std::make_unique<ModDelayFx> (1));
    effects.emplace_back ("Phaser", std::make_unique<PhaserFx>());
    effects.emplace_back ("Doubler", std::make_unique<DoublerFx>());
    effects.emplace_back ("Auto-Wah", std::make_unique<AutoWahFx>());
    effects.emplace_back ("Tremolo", std::make_unique<TremoloFx>());
    effects.emplace_back ("Ring Mod", std::make_unique<RingModFx>());
    effects.emplace_back ("Limiter", std::make_unique<LimiterFx>());
    effects.emplace_back ("Multiband Comp", std::make_unique<MultibandFx>());
    effects.emplace_back ("Spectra EQ", std::make_unique<SpectraEqFx>());
    effects.emplace_back ("Denoiser", std::make_unique<DenoiserFx>());
    effects.emplace_back ("De-Esser", std::make_unique<DeEsserFx>());
    effects.emplace_back ("Leveler", std::make_unique<LevelerFx>());
    effects.emplace_back ("Saturator", std::make_unique<SaturatorFx>());
    effects.emplace_back ("Clipper", std::make_unique<ClipperFx>());
    effects.emplace_back ("Vocal Rider", std::make_unique<VocalRiderFx>());
    effects.emplace_back ("Imager", std::make_unique<ImagerFx>());
    effects.emplace_back ("Utility", std::make_unique<UtilityFx>());
    effects.emplace_back ("Meter", std::make_unique<MeterFx>());
    effects.emplace_back ("Pitch Correction", std::make_unique<PitchCorrectionFx>());

    int failures = 0;
    for (auto& [name, fx] : effects)
    {
        fx->prepare (rate, block);
        std::string note;
        if (name == "Amp Sim" && ! arg ("--nam").empty())
            note = fx->loadFile (cx::toPath (arg ("--nam")));
        if (name == "Cab Sim" && ! arg ("--ir").empty())
            note = fx->loadFile (cx::toPath (arg ("--ir")));
        if (name == "Cab Sim" && ! arg ("--ir2").empty())
            note += fx->loadFile (cx::toPath (arg ("--ir2")), 1);
        const auto t0 = cx::millisHiRes();
        const auto r = run (*fx, name, wavDir);
        const auto ms = cx::millisHiRes() - t0;
        const auto ok = r.bad == 0 && r.peak < 4.0f;
        failures += ok ? 0 : 1;
        std::cout << (ok ? "ok    " : "FAIL  ") << name << ": peak " << cx::fixed (cx::gainToDb (r.peak, -120.0f), 1) << " dB, RMS "
                  << cx::fixed (cx::gainToDb (r.rms, -120.0f), 1) << " dB, last 0.25 s " << cx::fixed (cx::gainToDb (r.tail, -120.0f), 1)
                  << " dB, non-finite " << r.bad << ", latency " << fx->latency() << ", " << cx::fixed (ms, 0) << " ms"
                  << (note.empty() ? "" : "  (" + note + ")") << "\n";
    }
    failures += checkSpectra();
    failures += checkDuck();
    failures += checkMidSide();
    failures += checkSaturator();
    failures += checkClipper();
    failures += checkVocalRider();
    failures += checkImager();
    failures += checkDoubler();
    failures += checkAutoWah();
    failures += checkStereoEffects();
    failures += checkDualEffects();
    failures += checkCompressor();
    failures += checkUtilityAndMeter();
    failures += checkPitchCorrection();
    return failures == 0 ? 0 : 1;
}
