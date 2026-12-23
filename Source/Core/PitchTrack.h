#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace daw
{
// The pitch of one moment of a recording
struct PitchFrame
{
    double time = 0.0;   // seconds in the file
    float midi = 0.0f;   // pitch as a (fractional) MIDI note, 69 = 440 Hz; meaningless when not voiced
    bool voiced = false;
};

// A stretch of steady pitch: one sung or played note
struct PitchNote
{
    double start = 0.0, end = 0.0;   // seconds in the file
    float midi = 0.0f;               // the median pitch of the note (fractional MIDI note)
};

// The pitch of a single voice or instrument (one note at a time) every 10 ms between two times of a file: YIN on a 16 kHz copy,
// with a parabola through the minimum for a fraction of a sample. Frames without a clear pitch (silence, noise, chords) are not voiced.
std::vector<PitchFrame> trackPitch (const juce::AudioBuffer<float>& source, double rate, double from, double to);

// Cuts the voiced frames into notes: a note ends where the sound stops or the pitch moves more than 70 cents from the note's median
// for 30 ms; notes shorter than 60 ms are dropped
std::vector<PitchNote> splitNotes (const std::vector<PitchFrame>&);
}
