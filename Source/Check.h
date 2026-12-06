#pragma once

#include <juce_core/juce_core.h>

namespace daw
{
// Offline self-test: builds small projects, bounces them and checks the audio. Run as `Redwing.exe --check`; the report is
// written to the log file, the exit code is 0 when everything passed.
int runChecks (const juce::File& logFile);
}
