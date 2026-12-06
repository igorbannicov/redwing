#pragma once

#include <juce_core/juce_core.h>

namespace daw::language
{
// The interface language, shared with our plugins: "language=xx" in <appData>/Redwing/plugins.ini, without it the system's.
// Strings in the code are English and go through TRANS; translations are plugins/Resources/lang/<code>.txt
juce::StringArray codes();
juce::StringArray names();   // each in its own language, in the order of codes()
juce::String chosen();       // empty: follow the system
void choose (const juce::String& code);
void load();                 // call before any UI is built; takes effect after a restart
}
