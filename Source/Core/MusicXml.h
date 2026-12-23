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
    int string = 0, fret = 0;   // from a tab file
    NoteFx fx;                  // and how it is played
};

struct ImportedPart
{
    juce::String name;
    std::vector<ImportedNote> notes;
    std::vector<int> tuning;   // from a tab file: the open strings, lowest first
    bool drums = false;        // a drum track: the notes are General MIDI drum notes, as our Drums plugin plays them
};

struct Imported
{
    juce::String title;
    std::vector<ImportedPart> parts;
    double bpm = 0.0;     // the first tempo mark (0: none)
    int num = 0, den = 0; // the first time signature (0: none)
};

// The text of one entry of a zip file, empty when it is missing or larger than 64 MB (a small file may unpack to gigabytes)
juce::String zipEntryText (juce::ZipFile&, const juce::String& name);

// Reads .musicxml, .xml or a compressed .mxl. Returns an error text, empty when it worked.
juce::String read (const juce::File&, Imported&);
}
