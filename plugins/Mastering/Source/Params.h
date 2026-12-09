#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace mst
{
constexpr int numBands = 4;

namespace id
{
inline constexpr auto trim = "inTrim";
inline constexpr auto xo1 = "xo1";
inline constexpr auto xo2 = "xo2";
inline constexpr auto xo3 = "xo3";
inline constexpr auto mbOn = "mbOn";
inline constexpr auto eqOn = "eqOn";
inline constexpr auto imgOn = "imgOn";
inline constexpr auto imgX1 = "imgX1";
inline constexpr auto imgX2 = "imgX2";
inline constexpr auto imgW1 = "imgW1";
inline constexpr auto imgW2 = "imgW2";
inline constexpr auto imgW3 = "imgW3";
inline constexpr auto astStyle = "astStyle";
inline constexpr auto astTarget = "astTarget";
inline constexpr auto satOn = "satOn";
inline constexpr auto satDrive = "satDrive";
inline constexpr auto satMix = "satMix";
inline constexpr auto limOn = "limOn";
inline constexpr auto limGain = "limGain";
inline constexpr auto limCeil = "limCeil";
inline constexpr auto limRel = "limRel";
inline constexpr auto dither = "dither";
}

// per-band ids: b1Thr, b1Rat, b1Att, b1Rel, b1Gain, b1Solo, b1Byp
inline juce::String bandId(int band, const char* name) { return "b" + juce::String(band + 1) + name; }

// per-EQ-band ids: e1On, e1Freq, e1Gain, e1Q, e1Place; the first and the last band also have e1Type / e6Type (Shelf, Cut 12, Cut 24)
inline juce::String eqId(int band, const char* name) { return "e" + juce::String(band + 1) + name; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
