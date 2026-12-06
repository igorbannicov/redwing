#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <functional>
#include <vector>

namespace daw
{
// Stem separation with Demucs v4 (HTDemucs) through ONNX Runtime, on the graphics card through DirectML when there is one.
// The ONNX graphs are from github.com/HRSadeghi/demucs-onnx (MIT; the weights are Meta's, see the Demucs licence).
struct StemModel
{
    juce::String id, label;
    std::vector<juce::String> stems;
    juce::int64 approxBytes = 0;

    juce::File file() const;       // the models folder beside the exe: the installer puts it there
    bool installed() const;
};

const StemModel& stemModel (bool sixStems);

struct Stems
{
    std::vector<juce::String> names;
    std::vector<juce::AudioBuffer<float>> audio;   // stereo, one per name, 44100 Hz, as long as the input
    static constexpr double rate = 44100.0;
};

// Separates numSamples of source from startSample. Returns an error text, empty when it worked. progress gets 0..1 and returns
// false to stop.
juce::String separateStems (const StemModel&, const juce::AudioBuffer<float>& source, int startSample, int numSamples, double sampleRate,
                            Stems& out, const std::function<bool (float)>& progress = {});
}
