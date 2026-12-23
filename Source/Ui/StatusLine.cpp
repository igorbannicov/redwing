#include "StatusLine.h"

#include "Theme.h"

namespace daw
{
using namespace theme;

StatusLine::StatusLine (juce::Component& w) : watched (w)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (TRANS ("The latest messages: click for the list"));
    startTimerHz (10);
}

StatusLine::~StatusLine() { stopTimer(); }

void StatusLine::show (const juce::String& message)
{
    if (message.isEmpty())
        return;
    log.push_back ({ juce::Time::getCurrentTime(), message });
    while (log.size() > 200)
        log.pop_front();
    shown = message;
    shownAt = juce::Time::getMillisecondCounter();
    repaint();
}

juce::String StatusLine::hint() const
{
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (c == nullptr || c == this || ! (c == &watched || watched.isParentOf (c)))
        return {};
    for (; c != nullptr && c != &watched; c = c->getParentComponent())
        if (auto* client = dynamic_cast<juce::TooltipClient*> (c))
            if (auto tip = client->getTooltip(); tip.isNotEmpty())
                return tip;
    return {};
}

void StatusLine::timerCallback()
{
    const auto tip = hint();
    const bool fresh = tip.isEmpty() && shown.isNotEmpty() && juce::Time::getMillisecondCounter() - shownAt < 6000;
    const auto text = tip.isNotEmpty() ? tip : shown;
    if (text != lastDrawn || fresh != lastFresh || (tip.isNotEmpty()) != hovering)
    {
        lastDrawn = text;
        lastFresh = fresh;
        hovering = tip.isNotEmpty();
        repaint();
    }
}

void StatusLine::paint (juce::Graphics& g)
{
    g.setFont (font (12.5f, lastFresh));
    g.setColour (lastFresh ? orange.darker (0.3f) : inkDim);
    g.drawText (lastDrawn, getLocalBounds().reduced (6, 0), juce::Justification::centredLeft, true);
}

void StatusLine::mouseDown (const juce::MouseEvent&)
{
    auto box = std::make_unique<juce::TextEditor>();
    box->setMultiLine (true, true);
    box->setReadOnly (true);
    box->setScrollbarsShown (true);
    box->setFont (font (12.5f));
    box->setColour (juce::TextEditor::backgroundColourId, bodyTop);
    box->setColour (juce::TextEditor::textColourId, ink);
    box->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    juce::String text;
    for (auto& e : log)
        text += e.time.formatted ("%H:%M:%S  ") + e.text + "\n";
    box->setText (log.empty() ? TRANS ("No messages yet") : text, false);
    box->moveCaretToEnd();
    box->setSize (520, 260);
    juce::CallOutBox::launchAsynchronously (std::move (box), getScreenBounds(), nullptr);
}
}
