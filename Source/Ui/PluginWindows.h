#pragma once

#include "AppState.h"

namespace daw
{
// The FX window of a track, like REAPER's: the chain on the left, the editor of the picked plugin on the right.
// A double click on a name in the chain moves that editor into a window of its own
class PluginWindows
{
public:
    explicit PluginWindows (AppState& a);
    ~PluginWindows();

    void show (const juce::Uuid& trackId, const juce::Uuid& slotId);   // a null slot: keep the pick (the first plugin to begin with)
    void closeFor (const juce::Uuid& trackId);   // a null id closes all
    void release (const juce::Uuid& slotId);   // drops every editor of this plugin
    void closeAll();
    void themeChanged();   // the windows are not children of the main window, so they get the new palette from here

private:
    class Panel;
    class Window;
    class Float;

    bool heldElsewhere (const juce::Uuid& slotId) const;   // the plugin's one editor is already in a window of its own

    void openFloat (const juce::Uuid& trackId, const juce::Uuid& slotId);
    Float* findFloat (const juce::Uuid& slotId) const;

    AppState& app;
    std::vector<std::unique_ptr<Window>> windows;
    std::vector<std::unique_ptr<Float>> floats;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
