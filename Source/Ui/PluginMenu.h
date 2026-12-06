#pragma once

#include "AppState.h"

namespace daw::pluginmenu
{
// A plugin dragged from a chain: "plugin:<track>:<slot>". Dropping moves it, with Ctrl held it copies.
juce::String dragText (const juce::Uuid& trackId, const juce::Uuid& slotId);
juce::String chainDragText (const juce::Uuid& trackId);   // the FX button: the whole chain
bool isDrag (const juce::var& description);
void drop (AppState&, const juce::var& description, const juce::Uuid& trackId, int index = -1);

// "Add plugin" menu: the scanned plugins by manufacturer (instruments first on MIDI tracks)
void showAddMenu (AppState&, const juce::Uuid& trackId, juce::Component* target);

// The menu of one plugin slot
void showSlotMenu (AppState&, const juce::Uuid& trackId, const juce::Uuid& slotId, juce::Component* target);
}
