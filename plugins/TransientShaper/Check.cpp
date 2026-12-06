// Offline checks of the TransientShaper engine. Usage: TransientShaperCheck <outdir>   (writes ares-ui.png there; the last line must be ALL OK)
#include "Source/Processor.h"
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

void setParam (TransientShaperProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// drum-like hits twice a second: 1 ms rise, exponential decay
juce::AudioBuffer<float> hits (float level)
{
    juce::AudioBuffer<float> b (2, (int) (sr * 3));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = std::fmod (i / sr, 0.5);
        const float v = (float) (level * std::min (1.0, t / 0.001) * std::exp (-t / 0.08) * std::sin (6.2831853 * 200.0 * t));
        b.setSample (0, i, v);
        b.setSample (1, i, v);
    }
    return b;
}

juce::AudioBuffer<float> run (TransientShaperProcessor& p, const juce::AudioBuffer<float>& in, int block = 512)
{
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> out;
    out.makeCopyOf (in);
    juce::MidiBuffer midi;
    for (int s = 0; s < out.getNumSamples(); s += block)
    {
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, s, juce::jmin (block, out.getNumSamples() - s));
        p.processBlock (view, midi);
    }
    return out;
}

// gain in dB over [from, to) ms after the third hit
double gainDb (const juce::AudioBuffer<float>& in, const juce::AudioBuffer<float>& out, double from, double to)
{
    const int s = (int) (sr * (1.0 + from / 1000.0)), n = (int) (sr * (to - from) / 1000.0);
    return 20.0 * std::log10 (out.getRMSLevel (0, s, n) / in.getRMSLevel (0, s, n));
}

float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float d = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            d = std::max (d, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return d;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    TransientShaperProcessor p;
    const auto in = hits (0.5f);

    expect (maxDiff (in, run (p, in)) == 0.0f, "knobs at zero: bit-exact");

    for (int speed = 0; speed < 3; ++speed)
    {
        setParam (p, "speed", (float) speed);
        const auto name = juce::String ("speed ") + juce::String (speed) + ": ";
        for (float amount : { 12.0f, -12.0f })
        {
            setParam (p, "attack", amount); setParam (p, "sustain", 0.0f);
            auto out = run (p, in);
            double a = gainDb (in, out, 1.0, 8.0), t = gainDb (in, out, 150.0, 300.0);
            expect (a * amount > 0 && std::abs (a) > 4.0 && std::abs (t) < 0.5, name + "attack " + juce::String (amount) + " -> onset " + juce::String (a, 1) + " dB, tail " + juce::String (t, 1) + " dB");

            setParam (p, "attack", 0.0f); setParam (p, "sustain", amount);
            out = run (p, in);
            a = gainDb (in, out, 1.0, 8.0); t = gainDb (in, out, 150.0, 300.0);
            expect (t * amount > 0 && std::abs (t) > 4.0 && std::abs (a) < 1.0, name + "sustain " + juce::String (amount) + " -> onset " + juce::String (a, 1) + " dB, tail " + juce::String (t, 1) + " dB");
        }
    }

    setParam (p, "speed", 1.0f); setParam (p, "attack", 12.0f); setParam (p, "sustain", -9.0f);
    const auto loud = run (p, in);
    const auto quietIn = hits (0.05f);
    const auto quiet = run (p, quietIn);
    expect (std::abs (gainDb (in, loud, 1.0, 8.0) - gainDb (quietIn, quiet, 1.0, 8.0)) < 1.0, "20 dB quieter: the same onset gain");
    expect (maxDiff (loud, run (p, in, 37)) < 1.0e-6f, "block size does not matter");

    juce::AudioBuffer<float> sine (2, (int) (sr * 2));
    for (int i = 0; i < sine.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c)
            sine.setSample (c, i, (float) (0.5 * std::sin (6.2831853 * 55.0 * i / sr)));
    const auto steady = run (p, sine);
    expect (std::abs (20.0 * std::log10 (steady.getRMSLevel (0, (int) sr, (int) sr) / sine.getRMSLevel (0, (int) sr, (int) sr))) < 0.2, "steady 55 Hz note is left alone " + juce::String (20.0 * std::log10 (steady.getRMSLevel (0, (int) sr, (int) sr) / sine.getRMSLevel (0, (int) sr, (int) sr)), 2));

    setParam (p, "mix", 0.0f);
    expect (maxDiff (in, run (p, in)) < 1.0e-6f, "mix 0 is dry");
    setParam (p, "mix", 1.0f); setParam (p, "output", 18.0f); setParam (p, "clip", 1.0f);
    expect (run (p, in).getMagnitude (0, in.getNumSamples()) <= 1.0f, "soft clip keeps peaks under 0 dBFS");

    if (argc > 1)
    {
        setParam (p, "output", 0.0f); setParam (p, "clip", 0.0f);
        juce::AudioBuffer<float> longIn (2, (int) (sr * 6));
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 2; ++s) longIn.copyFrom (c, s * in.getNumSamples(), in, c, 0, in.getNumSamples());
        run (p, longIn);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getChildFile ("transient-shaper-ui.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), stream);
    }

    std::printf ("%s\n", failures == 0 ? "ALL OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}
