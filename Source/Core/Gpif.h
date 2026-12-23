#pragma once

#include "MusicXml.h"
#include "Tab.h"

namespace daw::gpif
{
// Tabs as a Guitar Pro 7/8 file (.gp: a zip with Content/score.gpif): one track for each part, the first staff of its score
// (build with singleStaff, then tab::finger), the strings and frets, rhythm, ties, triplets, key, time signatures and tempo.
struct TabPart
{
    juce::String name;
    notation::Score score;
    std::vector<int> tuning;
};

// Returns an error text, empty when it worked
juce::String write (const juce::File& dest, const juce::String& title, const std::vector<TabPart>&);

// The General MIDI drum note that plays a Guitar Pro drum sound (-1: nothing in our kits)
int drumNote (int guitarProSound);

// The order the bars are played in, repeats and alternative endings unrolled. A bar can open a repeat, close one (`closes`: how many more times
// the section is played, 0 when it closes none) and begin some endings (`endings`: bit n is ending n + 1, 0 for none; they hold until a repeat closes).
struct RepeatBar
{
    bool opens = false;
    int closes = 0;
    unsigned endings = 0;
};
std::vector<size_t> playOrder (const std::vector<RepeatBar>&);

// The older binary formats: Guitar Pro 3, 4 and 5 (.gp3, .gp4, .gp5, and .gtp of those versions)
juce::String readBinary (const juce::File&, musicxml::Imported&);

// Any of them, found by what the file starts with (.gp7/8 zip, .gp3-5 binary)
juce::String readAny (const juce::File&, musicxml::Imported&);

// Reads a .gp file (7 or 8) or a .gpx (Guitar Pro 6). The notes come as in musicxml::read, with their strings and frets and the tuning of each track.
juce::String read (const juce::File&, musicxml::Imported&);
}
