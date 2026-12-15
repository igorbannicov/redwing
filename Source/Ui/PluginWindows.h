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

    // Views for the panels of the main window: the chain of the selected track, and one plugin kept there
    juce::Component& chainView();
    juce::Component& pluginView();
    void dockChain (const juce::Uuid& trackId);                        // shows this track's chain in chainView
    void dockPlugin (const juce::Uuid& trackId, const juce::Uuid& slotId);
    bool hasDockedPlugin() const;

    // The main window fills these in. A window dragged by its header: which panel is under the pointer (-1 none)
    std::function<int (juce::Point<int> screen, bool released)> dragOver;
    std::function<void (int panel, bool single)> docked;      // a window went into that panel (single: a plugin, not a chain)
    std::function<void (bool single, int w, int h)> wantsSize;   // what the docked view needs to show the plugin

private:
    class Panel;
    class Window;
    class Float;
    class ChainView;
    class PluginView;

    void headerDragged (juce::Point<int> screen, bool released, const juce::Uuid& trackId, const juce::Uuid& slotId);
    bool heldElsewhere (const juce::Uuid& slotId) const;   // the plugin's one editor is already shown somewhere else

    void openFloat (const juce::Uuid& trackId, const juce::Uuid& slotId);
    Float* findFloat (const juce::Uuid& slotId) const;

    AppState& app;
    std::vector<std::unique_ptr<Window>> windows;
    std::vector<std::unique_ptr<Float>> floats;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    std::unique_ptr<ChainView> chain;
    std::unique_ptr<PluginView> pinned;
};
}
