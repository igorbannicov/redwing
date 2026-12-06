#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace daw
{
// Smart Tempo: finds the tempo of a piece of audio and where its beats fall
struct TempoResult
{
    bool ok = false;
    double bpm = 0.0;                // the tempo over the whole piece
    double confidence = 0.0;         // 0..1, how clearly the onsets sit on a beat grid
    std::vector<double> beats;       // seconds in the file, one per beat; they follow tempo changes of the performance
};

// Looks for the tempo (60..200 bpm, as a quarter note) of source between two times (seconds in the file). Needs a sound with
// clear hits (drums, plucks, strums); ok is false when there are too few or no steady pulse.
TempoResult detectTempo (const juce::AudioBuffer<float>& source, double rate, double from, double to);
}
