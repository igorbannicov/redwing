#pragma once

#include "Model.h"

namespace daw
{
// Renders the audio of a clip with its stretch markers applied (the pitch is kept, or moved by clip.pitch with the length kept: Rubber Band, offline, one
// pass over the whole clip). The result has clip.length seconds at the sample rate of the source and starts at the clip start.
juce::AudioBuffer<float> stretchRender (const juce::AudioBuffer<float>& source, double rate, const Clip& clip);

// A start of a sound in a file
struct Onset
{
    double time = 0.0;      // seconds in the file
    float strength = 0.0f;  // relative: the strongest one is about 1
};

// Finds where sounds begin (drum hits, plucks) between two times of a file: a flux of the level in three bands, peaks above a
// moving threshold, taken back to the start of the rise
std::vector<Onset> detectOnsets (const juce::AudioBuffer<float>& source, double rate, double from, double to);

// The markers that put the onsets of the clip as it plays now (its markers included) on the grid of the project (tempo changes
// included), for the part of the clip from..to (seconds after its start). The grid (quarter notes, eighths, sixteenths,
// triplets...) is the coarsest one that most of the onsets already sit near; an onset only moves to the nearest line of it,
// never far, and no section is stretched by more than two. The markers of the clip outside from..to bound the result; the ones
// inside are meant to be replaced. Empty when nothing sensible was found.
std::vector<StretchMarker> autoStretchMarkers (const Project&, const Clip&, const std::vector<Onset>&, double from, double to);
}
