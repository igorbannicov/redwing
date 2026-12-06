#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <vector>

namespace daw
{
// Audio to MIDI with Spotify's Basic Pitch (Apache 2.0) through ONNX Runtime: finds the notes of a polyphonic recording
struct DetectedNote
{
    double start = 0.0, length = 0.0;   // seconds from the start of the audio
    int note = 60, velocity = 100;
};

// The audio is numSamples of source from startSample, at any sample rate. progress gets 0..1 and returns false to stop.
// error is set when the notes cannot be found (empty result).
std::vector<DetectedNote> audioToMidi (const juce::AudioBuffer<float>& source, int startSample, int numSamples, double sampleRate,
                                       juce::String& error, const std::function<bool (float)>& progress = {});
}
