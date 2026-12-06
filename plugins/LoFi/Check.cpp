// Offline checks of the Decay engine. Usage: LoFiCheck.exe <outdir>   (writes decay-demo.wav there; the last line must be ALL OK)
#include "Source/Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

namespace
{
int failures = 0;
void expect (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

constexpr double sr = 48000.0;

void setParam (LoFiProcessor& p, const char* id, float v)   // v in the parameter's own range
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

void zeroAll (LoFiProcessor& p)
{
    for (auto* id : { "vinyl", "crackle", "glitch", "wow", "warp" }) setParam (p, id, 0.0f);
    setParam (p, "tone", 1.0f); setParam (p, "mix", 1.0f); setParam (p, "level", 0.0f); setParam (p, "chaos", 0.5f);
    setParam (p, "seed", 7.0f); setParam (p, "sync", 0.0f);
    for (auto* id : { "stutter", "reverse", "crush", "stop", "gate" }) setParam (p, id, 1.0f);
}

// a plucky chord that changes over time so that repeats and reversals are audible as changes
juce::AudioBuffer<float> makeInput (int seconds)
{
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, beat = std::fmod (t * 2.0, 1.0);
        const double env = std::exp (-beat * 4.0);
        const double f = 110.0 * std::pow (2.0, (int) (t * 2.0) % 5 / 12.0 * 3.0);
        const float v = (float) (0.25 * env * (std::sin (6.2831853 * f * t) + 0.5 * std::sin (6.2831853 * f * 1.5 * t) + 0.3 * std::sin (6.2831853 * f * 3.0 * t)));
        b.setSample (0, i, v);
        b.setSample (1, i, v * 0.9f);
    }
    return b;
}

juce::AudioBuffer<float> run (LoFiProcessor& p, const juce::AudioBuffer<float>& in, int block = 512)
{
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> out (in.getNumChannels(), in.getNumSamples());
    juce::MidiBuffer midi;
    for (int s = 0; s < in.getNumSamples(); s += block)
    {
        const int n = juce::jmin (block, in.getNumSamples() - s);
        juce::AudioBuffer<float> b (2, n);
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, s, n);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, b, c, 0, n);
    }
    return out;
}

bool finite (const juce::AudioBuffer<float>& b, float limit)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (c, i);
            if (! std::isfinite (v) || std::abs (v) > limit) return false;
        }
    return true;
}

double rms (const juce::AudioBuffer<float>& b, int from = 0)
{
    double s = 0; int n = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = from; i < b.getNumSamples(); ++i) { s += b.getSample (c, i) * b.getSample (c, i); ++n; }
    return std::sqrt (s / juce::jmax (1, n));
}

double maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int shiftB = 0)
{
    double m = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i + shiftB < a.getNumSamples(); ++i)
            if (i >= shiftB) m = juce::jmax (m, (double) std::abs (a.getSample (c, i) - b.getSample (c, i - shiftB)));
    return m;
}

double peak (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();
    const auto input = makeInput (24);

    // 1. everything off: the input, delayed by the latency, exactly
    {
        LoFiProcessor p; zeroAll (p);
        auto out = run (p, input);
        expect (maxDiff (out, input, p.engine.latency()) < 1e-5, "all off: output is the input delayed by the latency (" + juce::String (p.engine.latency()) + " samples)");
    }
    // 2. noise bed only, on silence
    {
        juce::AudioBuffer<float> silence (2, (int) sr * 20); silence.clear();
        LoFiProcessor p; zeroAll (p);
        auto quiet = run (p, silence);
        expect (peak (quiet) == 0.0, "all off on silence: exact silence");
        for (float vv : { 0.25f, 0.5f, 1.0f })
        {
            LoFiProcessor d; zeroAll (d); setParam (d, "vinyl", vv);
            std::printf ("      vinyl %.2f -> rms %.1f dB\n", vv, 20.0 * std::log10 (rms (run (d, silence)) + 1e-12));
        }
        LoFiProcessor v; zeroAll (v); setParam (v, "vinyl", 1.0f);
        auto hiss = run (v, silence);
        const double r = rms (hiss), db = 20.0 * std::log10 (r + 1e-12);
        std::printf("      vinyl 1.0: rms %.1f dB, peak %.1f dB\n", db, 20.0 * std::log10 (peak (hiss) + 1e-12));
        expect (db > -62.0 && db < -35.0 && finite (hiss, 0.5f), "vinyl: hiss and rumble between -62 and -35 dB rms");
        LoFiProcessor k; zeroAll (k); setParam (k, "crackle", 1.0f);
        auto crack = run (k, silence);
        std::printf("      crackle 1.0: rms %.1f dB, peak %.1f dB\n", 20.0 * std::log10 (rms (crack) + 1e-12), 20.0 * std::log10 (peak (crack) + 1e-12));
        expect (peak (crack) > 0.05 && peak (crack) < 0.9 && rms (crack) < 0.05 && finite (crack, 1.0f), "crackle: ticks and pops, peaks between -26 dB and -1 dB");
        LoFiProcessor k2; zeroAll (k2); setParam (k2, "crackle", 0.2f);
        expect (rms (run (k2, silence)) < rms (crack), "crackle: less at 0.2 than at 1.0");
    }
    // 3. wow changes the signal but keeps its level
    {
        LoFiProcessor p; zeroAll (p); setParam (p, "wow", 1.0f);
        auto out = run (p, input);
        expect (maxDiff (out, input, p.engine.latency()) > 0.01 && finite (out, 1.0f) && std::abs (rms (out) - rms (input)) < 0.2 * rms (input), "wow: the signal wobbles, level stays");
    }
    // 4. tone 0 takes the highs away, tone 1 leaves them
    {
        juce::AudioBuffer<float> hf (2, (int) sr * 2);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < hf.getNumSamples(); ++i) hf.setSample (c, i, 0.3f * (float) std::sin (6.2831853 * 9000.0 * i / sr));
        LoFiProcessor p; zeroAll (p); setParam (p, "tone", 0.0f);
        const double dark = rms (run (p, hf), 4800);
        LoFiProcessor q; zeroAll (q);
        const double open = rms (run (q, hf), 4800);
        expect (dark < open * 0.4 && open > 0.2, "tone: 9 kHz is cut at 0 (" + juce::String (dark, 3) + ") and kept at 1 (" + juce::String (open, 3) + ")");
    }
    // 5. every glitch type, alone, at glitch 1 chaos 1: events happen, output finite and different
    for (int k = 0; k < decay::numTypes; ++k)
    {
        const char* ids[] = { "stutter", "reverse", "crush", "stop", "gate" };
        LoFiProcessor p; zeroAll (p); setParam (p, "glitch", 1.0f); setParam (p, "chaos", 1.0f);
        for (auto* id : ids) setParam (p, id, 0.0f);
        setParam (p, ids[k], 1.0f);
        auto out = run (p, input);
        const int count = p.engine.eventCount.load();
        expect (count >= 5 && finite (out, 2.0f) && maxDiff (out, input, p.engine.latency()) > 0.02,
                juce::String (decay::kindName (k + 1)) + ": " + juce::String (count) + " events in 24 s, output finite and changed");
    }
    // 5b. warp: clicks every 0.37 s come out displaced (late) during a slowdown and exactly on time otherwise
    {
        const int n = (int) (sr * 40);
        juce::AudioBuffer<float> clicks (2, n);
        clicks.clear();
        for (int t = 0; t * (int) (sr * 0.37) + 8 < n; ++t)
            for (int c = 0; c < 2; ++c) clicks.setSample (c, t * (int) (sr * 0.37), 0.9f);
        LoFiProcessor p; zeroAll (p); setParam (p, "warp", 1.0f);
        auto out = run (p, clicks);
        const int lat = p.engine.latency();
        int total = 0, exact = 0, late = 0, early = 0;
        double maxLateMs = 0;
        for (int t = 0; t * (int) (sr * 0.37) + 8 < n - 24000; ++t)
        {
            const int at = t * (int) (sr * 0.37) + lat;
            int found = -1;
            for (int i = at - 2000; i < at + 9000 && i < n; ++i)
                if (i >= 0 && std::abs (out.getSample (0, i)) > 0.2f) { found = i; break; }
            if (found < 0) continue;
            ++total;
            const int d = found - at;
            if (std::abs (d) <= 2) ++exact; else if (d > 0) { ++late; maxLateMs = juce::jmax (maxLateMs, d * 1000.0 / sr); } else ++early;
        }
        std::printf ("      warp 1.0: %d warps; of %d clicks %d on time, %d late (max %.0f ms), %d early\n", p.engine.warpCount.load(), total, exact, late, maxLateMs, early);
        expect (p.engine.warpCount.load() >= 3 && late >= 3 && exact > total / 4 && maxLateMs > 5.0 && maxLateMs < 200.0 && finite (out, 1.5f),
                "warp: slowdowns delay the music for a moment, then it is back on time");
        LoFiProcessor q; zeroAll (q);
        run (q, clicks);
        expect (q.engine.warpCount.load() == 0, "warp 0: no slowdowns");
    }
    // 5c. stress: two minutes of everything at full, no spike anywhere
    {
        LoFiProcessor p; zeroAll (p);
        for (auto* id : { "vinyl", "crackle", "glitch", "wow", "warp" }) setParam (p, id, 1.0f);
        setParam (p, "chaos", 1.0f); setParam (p, "tone", 0.3f);
        auto out = run (p, makeInput (120), 256);
        expect (finite (out, 1.5f), "stress: 120 s with everything at 1.0 stays finite and below 1.5 (peak " + juce::String (peak (out), 2) + ")");
    }
    // 6. glitch off: no events; mix 0: no change
    {
        LoFiProcessor p; zeroAll (p);
        auto out = run (p, input);
        expect (p.engine.eventCount.load() == 0, "glitch 0: no events");
        LoFiProcessor m; zeroAll (m); setParam (m, "glitch", 1.0f); setParam (m, "mix", 0.0f);
        auto o2 = run (m, input);
        expect (m.engine.eventCount.load() > 0 && maxDiff (o2, input, m.engine.latency()) < 1e-4, "mix 0: events run but the sound is untouched");
    }
    // 7. same seed, same glitches; other seed, other glitches; block size does not matter
    {
        auto go = [&] (int seed, int block)
        {
            LoFiProcessor p; zeroAll (p); setParam (p, "glitch", 0.8f); setParam (p, "chaos", 0.8f); setParam (p, "seed", (float) seed);
            setParam (p, "vinyl", 0.3f); setParam (p, "crackle", 0.3f);
            return run (p, input, block);
        };
        auto a = go (5, 512), b = go (5, 512), c = go (6, 512), d = go (5, 137);
        expect (maxDiff (a, b) == 0.0, "same seed: identical output");
        expect (maxDiff (a, c) > 0.05, "other seed: different glitches");
        expect (maxDiff (a, d) < 1e-4, "block size 137 vs 512: the same output");
    }
    // 8. glitch density grows with the knob
    {
        auto count = [&] (float g)
        {
            LoFiProcessor p; zeroAll (p); setParam (p, "glitch", g); run (p, input);
            return p.engine.eventCount.load();
        };
        const int lo = count (0.3f), hi = count (1.0f);
        expect (lo < hi && lo > 0, "glitch 0.3: " + juce::String (lo) + " events, glitch 1.0: " + juce::String (hi));
    }
    // 9. demo file
    {
        LoFiProcessor p; zeroAll (p);
        setParam (p, "vinyl", 0.45f); setParam (p, "crackle", 0.5f); setParam (p, "wow", 0.3f); setParam (p, "tone", 0.6f);
        setParam (p, "glitch", 0.5f); setParam (p, "chaos", 0.6f); setParam (p, "level", -3.0f);
        auto out = run (p, input);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream (outDir.getChildFile ("decay-demo.wav").createOutputStream());
        if (stream)
            if (auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
                w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        expect (finite (out, 1.5f), "demo rendered: " + outDir.getChildFile ("decay-demo.wav").getFullPathName());
    }

    std::printf ("%s\n", failures == 0 ? "ALL OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}
