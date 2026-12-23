#pragma once

#include "Notation.h"

namespace daw::tab
{
constexpr int maxFret = 24;

struct Preset
{
    const char* name;
    std::vector<int> pitches;   // the open strings, lowest first
};

// The tunings the tab view offers; the first is the standard guitar
const std::vector<Preset>& presets();

// The open strings of a track, lowest first (a guitar in standard tuning when the track has none of its own)
std::vector<int> tuningOf (const Track&);

// Writes the string and fret into every head of the first staff of a score made with build (..., singleStaff = true).
// The hand moves as little as it can: a chord stays within a few frets, and the next note is near the last (found for the whole piece at once).
// A fingering that came with the notes is kept while it still gives the note's pitch. A note no string reaches gets string 0.
void finger (notation::Score&, const std::vector<int>& tuning);
}
