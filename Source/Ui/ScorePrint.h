#pragma once

#include "AppState.h"

namespace daw
{
// The score of a MIDI clip on paper: A4 pages, black on white, lines of bars as wide as the page, in a PDF.
// Returns an error text, empty when it worked.
juce::String writeScorePdf (AppState&, const juce::Uuid& clip, const juce::File& pdf, bool asTab = false);

// The same PDF sent to the default printer (`lp`)
juce::String printScore (AppState&, const juce::Uuid& clip, bool asTab = false);
}
