#pragma once

#include "Engine.h"

namespace daw
{
// Joins pieces of one recording that were split and still touch (same file, contiguous on the timeline and in the file, same
// gain) back into a single clip without rendering anything. Returns the number of joins made.
int healSplits (Project&, const std::vector<juce::Uuid>& clipIds);

struct GlueResult
{
    std::vector<juce::Uuid> newClips;   // the clips that replaced the selection
    int glued = 0;                      // how many clips went into them
    juce::String error;
};

// Renders the selected audio clips of each track (with their gain, fades and crossfades, without the track's volume or
// plugins) into one new audio file and replaces them with a clip of it; the selected MIDI clips of a track are merged into one
// MIDI clip. Undoable as one step.
GlueResult glueClips (Project&, Engine&, const std::vector<juce::Uuid>& clipIds);
}
