#pragma once

#include "AppState.h"

namespace daw
{
// The options dialog: audio and MIDI devices, plugin folders and scanning, general settings
class OptionsWindow
{
public:
    enum class Page { audio, plugins, shortcuts, general };

    // Opens the dialog (or brings the open one forward) on the given page
    static void show (AppState&, Page);
};
}
