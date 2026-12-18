#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace daw
{
// "Trouble Spot": what sticks out in one short piece of the mix, and which tracks it comes from
namespace troubleSpot
{
constexpr int numBands = 44;   // sixth-octave bands from 60 Hz to about 10 kHz
float centre (int band);       // Hz

using Spectrum = std::vector<double>;   // mean power in each band

// The spectrum of `num` samples from `start` (all channels, their power averaged)
Spectrum spectrum (const juce::AudioBuffer<float>& audio, double sampleRate, int start, int num);

struct Peak
{
    int band = 0;
    float excessDb = 0.0f;   // how far it sticks out
};

// What sticks out between from and to (seconds) of the whole mix: against the neighbouring bands, and against what the same
// band usually does in pieces of this length elsewhere in the song. At most 3, the worst first.
std::vector<Peak> find (const juce::AudioBuffer<float>& mix, double sampleRate, double from, double to);

// The part (0..1) of each track in a peak: the power within one band either side of it
std::vector<float> shares (const std::vector<Spectrum>& tracks, int band);

// Only the third of an octave around hz, to listen to it alone
juce::AudioBuffer<float> bandOnly (const juce::AudioBuffer<float>& audio, double sampleRate, float hz);
}
}
