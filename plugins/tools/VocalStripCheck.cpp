// Offline checks of VocalStrip (DSP only, no plugin framework).
//   VocalStripCheck              latency of the denoiser and of the whole plugin, every preset on a synthetic voice with noise
//                           (finite, not clipping, CPU load); exit code 1 on a failure
//   VocalStripCheck --wav <dir>  also writes <dir>/<preset>.wav (the output) to listen to

#include "../VocalStrip/VocalStrip.h"
#include "../Shared/Wav.h"
#include <iostream>

std::unique_ptr<Effect> createEffect() { return nullptr; }   // the plugin defines it; unused here

namespace
{
    int failures = 0;

    void expect (bool ok, const std::string& what)
    {
        std::cout << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
        if (! ok) ++failures;
    }

    // A voice-like signal: a 130 Hz "vowel" (harmonics, vibrato) in syllables, a sibilant burst after each, and fan noise
    std::vector<float> voice (double rate, double seconds, float noiseDb)
    {
        std::vector<float> x ((size_t) (rate * seconds), 0.0f);
        cx::Random random (11);
        const auto noise = cx::dbToGain (noiseDb);
        double phase = 0.0;
        float previous = 0.0f;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const auto t = (double) i / rate;
            const auto syllable = std::fmod (t, 0.5);
            const auto env = syllable < 0.3 ? std::sin (cx::pi * syllable / 0.3) : 0.0;
            phase += (130.0 + 15.0 * std::sin (2.0 * cx::pi * 5.0 * t)) / rate;
            double v = 0.0;
            for (int h = 1; h <= 20; ++h)
                v += std::sin (2.0 * cx::pi * h * phase) / (double) h;
            const auto white = random.nextFloat() * 2.0f - 1.0f;
            const auto sibilant = syllable >= 0.3 && syllable < 0.4 ? 0.25 * (white - previous) : 0.0;
            previous = white;
            x[i] = (float) (0.25 * env * v + sibilant) + noise * white;
        }
        return x;
    }

    std::vector<float> defaults (const VocalStripFx& fx)
    {
        std::vector<float> v;
        for (auto& p : fx.params)
            v.push_back (p.def);
        return v;
    }

    struct Result { std::vector<float> left, right; double seconds = 0.0; };

    Result run (VocalStripFx& fx, const std::vector<float>& in, int block, std::vector<float> v)
    {
        Result r;
        r.left = in;
        r.right.assign (in.size(), 0.0f);
        const auto start = cx::millisHiRes();
        for (size_t i = 0; i < in.size(); i += (size_t) block)
        {
            const auto n = (int) std::min<size_t> ((size_t) block, in.size() - i);
            fx.process (r.left.data() + i, r.right.data() + i, n, v.data());
        }
        r.seconds = (cx::millisHiRes() - start) / 1000.0;
        return r;
    }

    // The gaps between syllables (0.42-0.5 s of every half second, after the latency, last 3 s) hold only the fan noise
    double gapNoise (const std::vector<float>& x, double rate, int shift)
    {
        double gap = 0.0;
        size_t count = 0;
        for (size_t i = (size_t) (rate * 3); i < x.size(); ++i)
        {
            const auto t = std::fmod ((double) ((int) i - shift) / rate, 0.5);
            if (t >= 0.42 && t < 0.5) { gap += (double) x[i] * x[i]; ++count; }
        }
        return std::sqrt (gap / (double) std::max<size_t> (1, count));
    }

    double lastRms (const std::vector<float>& x, double rate)
    {
        double sum = 0.0;
        for (size_t i = (size_t) (rate * 3); i < x.size(); ++i)
            sum += (double) x[i] * x[i];
        return std::sqrt (sum / (rate * 3));
    }

    int peakAt (const std::vector<float>& x)
    {
        int best = 0;
        for (size_t i = 0; i < x.size(); ++i)
            if (std::abs (x[i]) > std::abs (x[(size_t) best])) best = (int) i;
        return best;
    }

    // The network skipped: a click must come out exactly latency() samples later, whatever the block size and rate
    void checkDenoiserLatency()
    {
        std::cout << "Denoiser latency\n";
        for (auto rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
            for (auto block : { 64, 441, 480, 1000, 2048 })
            {
                Denoiser d;
                d.bypassModel = true;
                d.prepare (rate);
                std::vector<float> x ((size_t) (rate * 0.5), 0.0f), y (x.size(), 0.0f);
                const auto click = 6000;
                x[(size_t) click] = 1.0f;
                for (size_t i = 0; i < x.size(); i += (size_t) block)
                {
                    const auto n = (int) std::min<size_t> ((size_t) block, x.size() - i);
                    d.process (x.data() + i, y.data() + i, n);
                }
                const auto at = peakAt (y) - click;
                expect (std::abs (at - d.latency()) <= 1, "rate " + std::to_string ((int) rate) + ", block " + std::to_string (block)
                                                           + ": delay " + std::to_string (at) + ", reported " + std::to_string (d.latency()));
            }
    }

    // The real network: the output lines up with the input at the reported delay (cross-correlation on a voice, no noise)
    void checkNetworkLatency()
    {
        std::cout << "Network latency (correlation)\n";
        for (auto rate : { 44100.0, 48000.0 })
        {
            Denoiser d;
            d.prepare (rate);
            const auto x = voice (rate, 3.0, -90.0f);
            std::vector<float> y (x.size(), 0.0f);
            for (size_t i = 0; i < x.size(); i += 256)
                d.process (x.data() + i, y.data() + i, (int) std::min<size_t> (256, x.size() - i));
            int best = 0;
            double bestScore = -1.0e30;
            for (int lag = 0; lag < 3000; ++lag)
            {
                double score = 0.0;
                for (size_t i = (size_t) rate; i + (size_t) lag < x.size(); i += 3)
                    score += (double) x[i] * y[i + (size_t) lag];
                if (score > bestScore) { bestScore = score; best = lag; }
            }
            expect (std::abs (best - d.latency()) <= 2, "rate " + std::to_string ((int) rate) + ": best lag " + std::to_string (best) + ", reported " + std::to_string (d.latency()));
        }
    }

    // The classic spectral gate: lines up at its latency, takes the fan noise down, leaves the voice
    void checkClassic()
    {
        std::cout << "Classic denoiser\n";
        for (auto rate : { 44100.0, 48000.0 })
        {
            SpectralDenoiser d;
            d.prepare();
            const auto x = voice (rate, 3.0, -90.0f);
            std::vector<float> y (x.size(), 0.0f);
            for (size_t i = 0; i < x.size(); i += 256)
                d.process (x.data() + i, y.data() + i, (int) std::min<size_t> (256, x.size() - i));
            int best = 0;
            double bestScore = -1.0e30;
            for (int lag = 0; lag < 3000; ++lag)
            {
                double score = 0.0;
                for (size_t i = (size_t) rate; i + (size_t) lag < x.size(); i += 3)
                    score += (double) x[i] * y[i + (size_t) lag];
                if (score > bestScore) { bestScore = score; best = lag; }
            }
            expect (std::abs (best - d.latency()) <= 2, "rate " + std::to_string ((int) rate) + ": best lag " + std::to_string (best) + ", reported " + std::to_string (d.latency()));
        }

        constexpr double rate = 48000.0;
        const auto input = voice (rate, 6.0, -45.0f);
        auto render = [&] (float mode, float on)
        {
            VocalStripFx fx;
            fx.prepare (rate, 256);
            auto v = defaults (fx);
            v[(size_t) fx.indexOf ("dnMode")] = mode;
            v[(size_t) fx.indexOf ("dnOn")] = on;
            v[(size_t) fx.indexOf ("dnAmt")] = 100.0f;
            for (auto id : { "dsOn", "cpOn", "eqOn", "lcOn" })
                v[(size_t) fx.indexOf (id)] = 0.0f;
            return std::pair { run (fx, input, 256, v), fx.latency() };
        };
        const auto [off, offLatency] = render (1.0f, 0.0f);
        const auto [ai, aiLatency] = render (0.0f, 1.0f);
        const auto [classic, classicLatency] = render (1.0f, 1.0f);
        expect (offLatency == aiLatency && aiLatency == classicLatency, "the plugin's latency is the same in every mode");
        const auto gapOff = gapNoise (off.left, rate, offLatency), gapAi = gapNoise (ai.left, rate, aiLatency), gapClassic = gapNoise (classic.left, rate, classicLatency);
        std::cout << "    noise in the gaps: off " << cx::fixed (cx::gainToDb ((float) gapOff), 1) << " dB, AI " << cx::fixed (cx::gainToDb ((float) gapAi), 1)
                  << " dB, classic " << cx::fixed (cx::gainToDb ((float) gapClassic), 1) << " dB\n";
        const auto loss = cx::gainToDb ((float) (lastRms (classic.left, rate) / lastRms (off.left, rate)));
        std::cout << "    voice level classic vs off: " << cx::fixed (loss, 1) << " dB\n";
        expect (gapClassic < gapOff * 0.5, "classic takes the noise down by at least 6 dB");
        expect (loss > -3.0f, "classic keeps the voice (loses less than 3 dB)");
    }

    // Everything that colours the sound off, the denoiser at 0 %: the click comes out latency() later
    void checkPluginLatency()
    {
        std::cout << "Plugin latency\n";
        for (auto rate : { 44100.0, 48000.0 })
        {
            VocalStripFx fx;
            fx.prepare (rate, 512);
            auto v = defaults (fx);
            for (auto id : { "lcOn", "dsOn", "eqOn", "cpOn" })
                v[(size_t) fx.indexOf (id)] = 0.0f;
            v[(size_t) fx.indexOf ("dnAmt")] = 0.0f;
            v[(size_t) fx.indexOf ("limCeil")] = 0.0f;
            std::vector<float> x ((size_t) (rate * 0.5), 0.0f);
            x[6000] = 0.5f;
            const auto r = run (fx, x, 512, v);
            const auto at = peakAt (r.left) - 6000;
            expect (std::abs (at - fx.latency()) <= 1, "rate " + std::to_string ((int) rate) + ": delay " + std::to_string (at) + ", reported " + std::to_string (fx.latency()));
            expect (std::abs (peakAt (r.right) - 6000 - fx.latency()) <= 1, "the right channel lines up too");
        }
    }

    // The channel pickers: the output side carries the sum, the other is silent; the input pick maps In 1 / In 2 / sum
    void checkChannelPickers()
    {
        std::cout << "Channel pickers\n";
        VocalStripFx fx;
        fx.prepare (48000.0, 256);
        auto v = defaults (fx);
        const auto input = voice (48000.0, 2.0, -45.0f);
        const auto energy = [] (const std::vector<float>& x) { double e = 0.0; for (auto s : x) e += (double) s * s; return e; };
        for (int side = 0; side < 3; ++side)
        {
            VocalStripFx f;
            f.prepare (48000.0, 256);
            v[(size_t) f.indexOf ("outCh")] = (float) side;
            const auto r = run (f, input, 256, v);
            const auto l = energy (r.left), rr = energy (r.right);
            expect (side == 0 ? l > 0.0 && rr > 0.0 : side == 1 ? l > 0.0 && rr == 0.0 : l == 0.0 && rr > 0.0,
                    std::string ("output ") + (side == 0 ? "Stereo" : side == 1 ? "Left" : "Right"));
        }
        for (int c = 0; c < 3; ++c)
        {
            v[(size_t) fx.indexOf ("inCh")] = (float) c;
            expect (fx.inputPick (v.data()) == (c == 2 ? -1 : c), "input pick " + std::to_string (c));
        }
    }

    void checkPresets (const fs::path* wavFolder)
    {
        std::cout << "Presets (voice + fan noise at -45 dB, 6 s, 48 kHz, blocks of 256)\n";
        constexpr double rate = 48000.0;
        const auto input = voice (rate, 6.0, -45.0f);
        for (auto& preset : VocalStripFx::presets())
        {
            VocalStripFx fx;
            fx.prepare (rate, 256);
            auto v = defaults (fx);
            for (auto& [id, value] : preset.values)
            {
                const auto i = fx.indexOf (id);
                if (i < 0) { expect (false, std::string ("unknown parameter ") + id); continue; }
                v[(size_t) i] = value;
            }
            const auto r = run (fx, input, 256, v);

            float peak = 0.0f;
            double sum = 0.0;
            bool finite = true;
            for (size_t i = 0; i < r.left.size(); ++i)
            {
                finite = finite && std::isfinite (r.left[i]) && std::isfinite (r.right[i]);
                peak = std::max ({ peak, std::abs (r.left[i]), std::abs (r.right[i]) });
                if (i >= (size_t) (rate * 3)) sum += (double) r.left[i] * r.left[i];
            }
            const auto rms = std::sqrt (sum / (rate * 3));
            std::cout << "    noise in the gaps: input " << cx::fixed (cx::gainToDb ((float) gapNoise (input, rate, 0)), 1) << " dB, output "
                      << cx::fixed (cx::gainToDb ((float) gapNoise (r.left, rate, fx.latency())), 1) << " dB\n";
            const auto load = 100.0 * r.seconds / 6.0;
            std::cout << "  " << preset.name << ": peak " << cx::fixed (cx::gainToDb (peak), 1) << " dB, RMS (last 3 s) "
                      << cx::fixed (cx::gainToDb ((float) rms), 1) << " dB, CPU " << cx::fixed (load, 1) << " %\n";
            expect (finite, std::string (preset.name) + ": finite");
            expect (peak <= 1.0f, std::string (preset.name) + ": does not clip");
            expect (load < 25.0, std::string (preset.name) + ": CPU under 25 %");
            if (wavFolder != nullptr)
            {
                std::error_code ec;
                fs::create_directories (*wavFolder, ec);
                Wav::write (*wavFolder / (cx::legalFileName (preset.name) + ".wav"), { r.left, r.right }, rate);
            }
        }
    }
}

int main (int argc, char** argv)
{
    std::optional<fs::path> wavFolder;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string (argv[i]) == "--wav")
            wavFolder = cx::toPath (argv[i + 1]);

    checkDenoiserLatency();
    checkNetworkLatency();
    checkClassic();
    checkPluginLatency();
    checkChannelPickers();
    checkPresets (wavFolder ? &*wavFolder : nullptr);

    std::cout << (failures == 0 ? "ALL OK" : "FAILURES: " + std::to_string (failures)) << "\n";
    return failures == 0 ? 0 : 1;
}
