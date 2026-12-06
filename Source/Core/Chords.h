#pragma once

#include "AudioToMidi.h"
#include "Model.h"

namespace daw
{
// Chord names from notes (Basic Pitch's for audio): one chord per beat, neighbours with the same name are one
struct Chord
{
    double start = 0.0, end = 0.0;
    juce::String name;   // "C", "Am", "E5", "G7", "C/E"...
};

// The notes and the beat boundaries (rising) are in the same time base; so are the chords
std::vector<Chord> chordsFromNotes (const std::vector<DetectedNote>& notes, const std::vector<double>& beats);
// The project's beats around from..to, in seconds of the project
std::vector<double> beatsBetween (const Project&, double from, double to);
// The chords to show on a clip, in seconds after its start: the stored ones of the take that plays; a MIDI clip that was not
// edited by hand reads them from its notes now
std::vector<Chord> clipChords (const Project&, const Clip&);
// An edit by hand, pos in seconds after the clip's start: the chord that starts there is renamed (an empty name removes it),
// otherwise a new one starts there and lasts to where the one it cuts ended, or to the next one. No checkpoint.
void setChord (const Project&, Clip&, double pos, const juce::String& name);
}
