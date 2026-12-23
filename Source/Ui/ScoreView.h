#pragma once

#include "AppState.h"
#include "Core/Notation.h"
#include "Core/Tab.h"
#include "Theme.h"

namespace daw
{
// The notes of a MIDI clip as a score (see Core/Notation.h): a grand staff, scrolling sideways. Read only; a click moves the playhead.
class ScoreView : public juce::Component,
                  private juce::ScrollBar::Listener
{
public:
    explicit ScoreView (AppState&);

    // The same notes as a tab: the strings of the track's tuning as lines, the fret numbers on them, the rhythm under them
    void setTab (bool on);
    bool isTab() const { return tab; }

    void setClip (const juce::Uuid&);
    void rebuild();   // the notes changed

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void followPlayhead();   // while playing, keeps the playhead in view

    // The pictures of the manual and the checks: what is drawn needs no window
    const notation::Score& score() const { return notes; }

    // For printing: black on white, no scroll bar and no playhead, `width` pixels wide at the size of the screen (a staff space is 8 pixels).
    // lineStarts() says which bar begins each line; showLine() brings a line into view, to be drawn
    void forPrint (const juce::Uuid& clip, int width, bool asTab = false);
    std::vector<size_t> lineStarts() const;
    void showLine (size_t firstBar, size_t endBar);   // the bars from firstBar to endBar (not included)

private:
    struct Slot { int onset; float x; };
    struct BarLayout
    {
        float x0 = 0.0f, x1 = 0.0f;       // the bar, bar line to bar line
        float contentX = 0.0f;            // where the notes may start (after a time signature)
        std::vector<Slot> slots;          // the onsets of both staves, left to right, then the end of the bar
        int ticks = 192;
    };

    void scrollBarMoved (juce::ScrollBar*, double newStart) override { scrollX = newStart; repaint(); }
    void layout();
    float xAt (const BarLayout&, int tick) const;
    float xOfEvent (size_t bar, int onset) const;
    float playheadX() const;
    void updateScrollBar();

    // geometry
    float staffSpace() const { return 8.0f; }
    float yOfStep (int staff, int step) const;
    float staffBottom (int staff) const;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat(); }

    void drawStaves (juce::Graphics&, float width) const;
    void drawHeader (juce::Graphics&) const;
    void drawBar (juce::Graphics&, size_t) const;
    void drawEvent (juce::Graphics&, size_t bar, int staff, size_t index) const;
    void drawRest (juce::Graphics&, const notation::Event&, float x, int staff) const;
    void drawAccidental (juce::Graphics&, int accidental, float x, float y) const;
    void drawBeams (juce::Graphics&, size_t bar, int staff) const;
    void drawTies (juce::Graphics&, int staff) const;

    // the tab
    void paintTab (juce::Graphics&);
    float tabSpace() const { return 1.3f * staffSpace(); }
    float tabLineY (int string) const;   // string 0 is the lowest, at the bottom
    float tabBottom() const { return tabLineY (0); }
    void drawTabHeader (juce::Graphics&) const;
    void drawTabBar (juce::Graphics&, size_t) const;
    void drawTabEffects (juce::Graphics&, size_t barIndex, size_t k, const notation::Head&, float cx, float y, float w, float topY, float bottomY, const notation::Event* before) const;
    void drawTabTies (juce::Graphics&) const;

    AppState& app;
    juce::Uuid clipId;
    notation::Score notes;
    std::vector<BarLayout> bars;
    float headerWidth = 0.0f, totalWidth = 0.0f;
    double scrollX = 0.0;
    juce::ScrollBar hBar { false };
    float top = 0.0f;   // the y of the top line of the treble staff
    bool tab = false;
    std::vector<int> tuning;   // the strings, when tab
    bool printing = false;
    size_t printFirst = 0, printEnd = 0;   // the bars of the line that is drawn
    float stretch = 1.0f;                  // spreads the notes of a printed line to the width of the page
    float barHeight() const { return printing ? 0.0f : 12.0f; }   // the scroll bar at the bottom
};
}
