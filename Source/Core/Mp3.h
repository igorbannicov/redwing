#pragma once

#include <juce_core/juce_core.h>

namespace daw
{
// MP3 export goes through ffmpeg (libmp3lame), which is looked up on PATH and in the WinGet links folder.
// Returns an empty file when ffmpeg is not installed.
juce::File findFfmpeg();

// Encodes a WAV file to a 320 kbps MP3; returns an error text, empty on success.
juce::String encodeMp3 (const juce::File& wav, const juce::File& mp3, int kbps = 320);
}
