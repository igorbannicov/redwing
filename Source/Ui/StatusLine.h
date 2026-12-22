#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>

namespace daw
{
// The line at the bottom of the window, next to the panel buttons: the hint of what the mouse is over, and otherwise the latest message
// (a new message stands out for a few seconds, then stays dim). Click it for the list of the recent messages.
class StatusLine : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::Timer
{
public:
    StatusLine (juce::Component& watched);
    ~StatusLine() override;

    void show (const juce::String& message);   // a message for the user, kept in the list

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::String hint() const;   // the tooltip of the component under the mouse, if it is inside the watched window

    struct Entry { juce::Time time; juce::String text; };

    juce::Component& watched;
    std::deque<Entry> log;
    juce::String shown;
    juce::uint32 shownAt = 0;
    bool hovering = false;
    juce::String lastDrawn;
    bool lastFresh = false;
};
}
