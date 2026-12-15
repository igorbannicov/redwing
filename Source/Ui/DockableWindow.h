#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw
{
// A window that can be dragged by its header into a panel of the main window. The header is our own, not the system's:
// only then are the pointer and the release of the button seen while the window moves
class DockableWindow : public juce::DocumentWindow
{
public:
    DockableWindow (const juce::String& title, juce::Colour background, int buttons)
        : juce::DocumentWindow (title, background, buttons)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (30);
    }

    // Where the pointer is while the header is dragged; released: the button went up there
    std::function<void (juce::Point<int> screen, bool released)> onHeaderDrag;

    // Taken at the press: later the window has moved under the pointer, and where the press was can no longer be told
    void mouseDown (const juce::MouseEvent& e) override
    {
        pressedHeader = e.eventComponent == this && e.y < getTitleBarHeight() + 8;
        juce::DocumentWindow::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        juce::DocumentWindow::mouseDrag (e);
        if (byHeader (e) && onHeaderDrag)
            onHeaderDrag (e.getScreenPosition(), false);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::DocumentWindow::mouseUp (e);
        if (byHeader (e) && onHeaderDrag)
            onHeaderDrag (e.getScreenPosition(), true);
    }

private:
    bool byHeader (const juce::MouseEvent& e) const { return pressedHeader && e.eventComponent == this && e.mouseWasDraggedSinceMouseDown(); }

    bool pressedHeader = false;
};
}
