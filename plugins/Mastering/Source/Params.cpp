#include "Params.h"
#include "Dsp/Eq.h"

namespace mst
{
using Float = juce::AudioParameterFloat;
using Bool = juce::AudioParameterBool;
using Range = juce::NormalisableRange<float>;
using Attr = juce::AudioParameterFloatAttributes;

static juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }

static Range logRange(float lo, float hi, float centre)
{
    Range r(lo, hi);
    r.setSkewForCentre(centre);
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    l.add(std::make_unique<Float>(pid(id::trim), "Input Trim", Range(-12.f, 12.f, 0.1f), 0.f, Attr().withLabel("dB")));
    l.add(std::make_unique<Float>(pid(id::xo1), "Crossover 1", logRange(40.f, 400.f, 120.f), 120.f, Attr().withLabel("Hz")));
    l.add(std::make_unique<Float>(pid(id::xo2), "Crossover 2", logRange(300.f, 3000.f, 1000.f), 1000.f, Attr().withLabel("Hz")));
    l.add(std::make_unique<Float>(pid(id::xo3), "Crossover 3", logRange(2000.f, 14000.f, 5000.f), 6000.f, Attr().withLabel("Hz")));
    l.add(std::make_unique<Bool>(pid(id::mbOn), "Multiband", true));
    l.add(std::make_unique<Bool>(pid(id::eqOn), "EQ", true));

    static const float defFreq[eqBands] = { 60.f, 180.f, 600.f, 2000.f, 6000.f, 12000.f };
    static const char* const typeName[] = { "Low Shelf", "Bell", "High Shelf" };
    for (int b = 0; b < eqBands; ++b)
    {
        const auto n = "EQ " + juce::String(b + 1) + " " + typeName[(int) eqBandType(b)] + " ";
        l.add(std::make_unique<Bool>(pid(eqId(b, "On")), n + "On", true));
        l.add(std::make_unique<Float>(pid(eqId(b, "Freq")), n + "Frequency", logRange(20.f, 20000.f, 1000.f), defFreq[b], Attr().withLabel("Hz")));
        l.add(std::make_unique<Float>(pid(eqId(b, "Gain")), n + "Gain", Range(-12.f, 12.f, 0.1f), 0.f, Attr().withLabel("dB")));
        l.add(std::make_unique<Float>(pid(eqId(b, "Q")), n + "Q", logRange(0.2f, 10.f, 1.f), eqBandType(b) == EqType::bell ? 1.f : 0.71f));
        l.add(std::make_unique<juce::AudioParameterChoice>(pid(eqId(b, "Place")), n + "Placement", juce::StringArray { "Stereo", "Mid", "Side" }, 0));
        if (b == 0 || b == eqBands - 1)
            l.add(std::make_unique<juce::AudioParameterChoice>(pid(eqId(b, "Type")), n + "Type", juce::StringArray { "Shelf", "Cut 12 dB/oct", "Cut 24 dB/oct" }, 0));
    }

    static const float defThr[numBands] = { -18.f, -18.f, -18.f, -18.f };
    for (int b = 0; b < numBands; ++b)
    {
        const auto n = "Band " + juce::String(b + 1) + " ";
        l.add(std::make_unique<Float>(pid(bandId(b, "Thr")), n + "Threshold", Range(-60.f, 0.f, 0.1f), defThr[b], Attr().withLabel("dB")));
        l.add(std::make_unique<Float>(pid(bandId(b, "Rat")), n + "Ratio", logRange(1.f, 20.f, 3.f), 1.5f));
        l.add(std::make_unique<Float>(pid(bandId(b, "Att")), n + "Attack", logRange(1.f, 100.f, 15.f), 20.f, Attr().withLabel("ms")));
        l.add(std::make_unique<Float>(pid(bandId(b, "Rel")), n + "Release", logRange(20.f, 1000.f, 150.f), 200.f, Attr().withLabel("ms")));
        l.add(std::make_unique<Float>(pid(bandId(b, "Gain")), n + "Gain", Range(-12.f, 12.f, 0.1f), 0.f, Attr().withLabel("dB")));
        l.add(std::make_unique<Bool>(pid(bandId(b, "Solo")), n + "Solo", false));
        l.add(std::make_unique<Bool>(pid(bandId(b, "Byp")), n + "Bypass", false));
    }

    l.add(std::make_unique<Bool>(pid(id::imgOn), "Imager", true));
    l.add(std::make_unique<Float>(pid(id::imgX1), "Imager Crossover 1", logRange(40.f, 400.f, 150.f), 150.f, Attr().withLabel("Hz")));
    l.add(std::make_unique<Float>(pid(id::imgX2), "Imager Crossover 2", logRange(1000.f, 12000.f, 4000.f), 4000.f, Attr().withLabel("Hz")));
    for (auto* w : { id::imgW1, id::imgW2, id::imgW3 })
        l.add(std::make_unique<Float>(pid(w), juce::String("Imager Width ") + (w[6] == '1' ? "Low" : w[6] == '2' ? "Mid" : "High"),
                                      Range(0.f, 200.f, 1.f), 100.f, Attr().withLabel("%")));

    l.add(std::make_unique<juce::AudioParameterChoice>(pid(id::astStyle), "Assistant Style", juce::StringArray { "Balanced", "Warm", "Bright" }, 0));
    l.add(std::make_unique<juce::AudioParameterChoice>(pid(id::astTarget), "Assistant Loudness Target",
                                                       juce::StringArray { "Streaming (-14 LUFS)", "Loud (-11 LUFS)", "Club (-8 LUFS)" }, 0));

    l.add(std::make_unique<Bool>(pid(id::satOn), "Saturator", false));
    l.add(std::make_unique<Float>(pid(id::satDrive), "Saturator Drive", Range(0.f, 18.f, 0.1f), 6.f, Attr().withLabel("dB")));
    l.add(std::make_unique<Float>(pid(id::satMix), "Saturator Mix", Range(0.f, 100.f, 1.f), 50.f, Attr().withLabel("%")));

    l.add(std::make_unique<Bool>(pid(id::limOn), "Limiter", true));
    l.add(std::make_unique<Float>(pid(id::limGain), "Limiter Gain", Range(0.f, 24.f, 0.1f), 0.f, Attr().withLabel("dB")));
    l.add(std::make_unique<Float>(pid(id::limCeil), "Ceiling", Range(-6.f, 0.f, 0.1f), -1.f, Attr().withLabel("dBTP")));
    l.add(std::make_unique<Float>(pid(id::limRel), "Limiter Release", logRange(10.f, 1000.f, 100.f), 100.f, Attr().withLabel("ms")));
    l.add(std::make_unique<juce::AudioParameterChoice>(pid(id::dither), "Dither", juce::StringArray { "Off", "16 bit", "24 bit" }, 0));
    return l;
}
}
