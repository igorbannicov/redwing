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
    juce::int64 approxBytes = 0;   // the exact size of the file
    juce::String sha256;           // of the file, lower case

    juce::File downloadFile() const;   // where a download goes: Documents/Redwing/Models
    juce::File file() const;           // the download if there is one, else the models folder beside the exe (builds from source)
    bool installed() const;
};

// Fetches the model with the system's curl (it continues a stopped download), checks its SHA-256 and puts it in downloadFile().
// progress gets 0..1. Returns an error text, empty when the model is there. Blocks: call it from a worker thread.
juce::String downloadStemModel (const StemModel&, const std::function<void (float)>& progress);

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
