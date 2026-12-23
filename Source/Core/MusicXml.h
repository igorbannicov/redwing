#pragma once

#include "Notation.h"

namespace daw::musicxml
{
// Scores as MusicXML (partwise, 4.0): one part per clip, two staves each (treble, bass), as Core/Notation.h writes them.
struct PartScore
{
    juce::String name;
    notation::Score score;
};

juce::String write (const juce::String& title, const std::vector<PartScore>&);

// What a file holds, with times in quarter notes from its start
struct ImportedNote
{
    double start = 0.0, length = 0.0;
    int note = 60;
};

struct ImportedPart
{
    juce::String name;
    std::vector<ImportedNote> notes;
};

struct Imported
{
    juce::String title;
    std::vector<ImportedPart> parts;
    double bpm = 0.0;     // the first tempo mark (0: none)
    int num = 0, den = 0; // the first time signature (0: none)
};

// Reads .musicxml, .xml or a compressed .mxl. Returns an error text, empty when it worked.
juce::String read (const juce::File&, Imported&);
}
