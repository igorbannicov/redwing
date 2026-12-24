#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "Model.h"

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

namespace daw
{
// The notes as editable notes of a clip, none of them changed yet
std::vector<NoteEdit> editsOf (const std::vector<PitchNote>&);

// The median pitch of the voiced frames between two times (fractional MIDI note), or fallback when there are none
float medianPitch (const std::vector<PitchFrame>&, double from, double to, float fallback);

// Cuts note i of the list in two at a time (seconds in the file); both halves keep the edits of the note. False when a half would be
// shorter than 30 ms.
bool splitEdit (std::vector<NoteEdit>&, size_t i, double at, const std::vector<PitchFrame>&);

// Makes the notes first..last (inclusive) one note, with the edits of the first
void joinEdits (std::vector<NoteEdit>&, size_t first, size_t last, const std::vector<PitchFrame>&);

// Moves the start and/or end of note i in the file (seconds). A note that touches its neighbour moves the neighbour's edge too;
// nothing overlaps and each note keeps at least 30 ms. Returns false when nothing changed.
bool setNoteBounds (std::vector<NoteEdit>&, size_t i, double start, double end, const std::vector<PitchFrame>&);

// Puts the note i of a clip at new clip times (seconds from the clip's start) with stretch markers on its two ends: the sound
// before and after is stretched to make room. Markers inside the note are removed. Returns false when there is no room (less than
// 20 ms for the neighbours, 30 ms for the note).
bool timeNote (Clip&, size_t i, double startPos, double endPos);
}
