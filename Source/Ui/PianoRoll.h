#pragma once

#include "AppState.h"
#include "PictureButton.h"
#include "ScoreView.h"
#include "Theme.h"
#include <set>

namespace daw
{
// The note editor of one MIDI clip: keyboard, grid, notes, velocity lane
class PianoRoll : public juce::Component,
                  private Project::Listener,
                  private juce::ChangeListener,
                  private juce::ScrollBar::Listener,
                  private juce::Timer
{
public:
    explicit PianoRoll (AppState&);
    ~PianoRoll() override;

    void setClip (const juce::Uuid& clipId);
    juce::Uuid getClip() const { return clipId; }
    int notationShown() const { return score.isVisible() ? 1 : tabView.isVisible() ? 2 : 0; }   // 0 the roll, 1 the score, 2 the tab
    void setNotationShown (int mode) { scoreButton.setToggleState (mode == 1, juce::dontSendNotification); tabButton.setToggleState (mode == 2, juce::dontSendNotification); showNotation (mode); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    static constexpr int rulerHeight = 24, velocityHeight = 70, toolbarHeight = 34, barHeight = 12;

    struct Original { int index; Note note; };
    enum class Drag { none, move, resize, velocity, scrub, ccDraw, ccErase, marquee };

    void structureChanged() override { update(); }
    void clipsChanged() override { update(); }
    void settingsChanged() override { poly.setSelectedId (app.project.polyNum > 0 ? app.project.polyNum * 100 + app.project.polyDen : 1, juce::dontSendNotification); repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double newStart) override { setScroll (newStart, topNote); }
    void updateScrollBar();
    void updateNoteNames();   // the instrument's names for its notes (the drums of a kit)

    void update();
    Clip* clip() const { return app.project.findClip (clipId); }
    Track* owner() const;
    juce::Rectangle<int> notesArea() const;
    juce::Rectangle<int> velocityArea() const;
    float xAtTime (double t) const { return (float) (keyWidth + (t - scrollSec) * pps); }
    double timeAtX (float x) const { return scrollSec + (x - keyWidth) / pps; }
    int yAtNote (int note) const { return toolbarHeight + rulerHeight + (topNote - note) * noteHeight; }
    int noteAtY (int y) const { return topNote - (int) std::floor ((double) (y - toolbarHeight - rulerHeight) / noteHeight); }
    double gridStep() const { return 240.0 / segment().bpm * gridNote; }   // gridNote: fraction of a whole note
    TempoSegment segment() const { auto* c = clip(); return app.project.tempoAt (c != nullptr ? c->start : 0.0); }   // the tempo the clip lives in
    double snapped (double t, bool bypass) const;
    int hitNote (juce::Point<int> p) const;   // index or -1
    juce::Rectangle<float> noteRect (const Note& n) const;   // where a note is drawn and hit: a shape keeps its size: a diamond is centred on the start, a triangle begins there
    void setScroll (double sec, int top);
    void preview (int note, bool on);
    void finishEdit();
    void copyNotes (bool cut);
    void pasteNotes();

    AppState& app;
    juce::Uuid clipId;
    juce::Label title;
    juce::ComboBox grid;
    ScoreView score { app };   // the same notes as a score, over the notes and the velocity lane
    juce::TextButton scoreButton { TRANS ("Score") };
    ScoreView tabView { app };   // and as a tab
    juce::TextButton tabButton { TRANS ("Tab") };
    juce::ComboBox tuningBox;    // the strings of the track, when the tab is shown
    void showNotation (int mode);
    void syncTuningBox();   // 0 the roll, 1 the score, 2 the tab
    juce::ComboBox poly;   // the project's second time signature (item id = beats * 100 + note value, 1 = off)
    PictureButton quantize { PictureButton::quantize }, humanize { PictureButton::humanize };
    std::unique_ptr<juce::Button> shapeButtons[3];   // rectangle, triangle, diamond: the look of the selected notes, and of the next new ones
    int newShape = 0;
    int quantizeStrength = 100, quantizeSwing = 50;   // percent: how far the notes move toward the grid, and the swing
    double humanizeMs = 10.0;     // the spread of the note starts, milliseconds either way
    int humanizeVelocity = 10;    // the spread of the velocities either way
    juce::ScrollBar hBar { false };
    juce::StringArray noteNames;   // 128 entries when the instrument names its notes, else empty
    int keyWidth = 62, namesTick = 0;

    double pps = 140.0, scrollSec = 0.0, gridNote = 1.0 / 16.0;
    int noteHeight = 14, topNote = 96;
    std::set<int> selection;
    std::vector<Note> noteClipboard;   // start is counted from the earliest note; kept between clips
    std::vector<Original> originals;
    // The lane under the notes shows the velocities, or one MIDI controller (0 = velocity, 1..127 = that control change, 128 = pitch bend)
    int laneMode = 0;
    static juce::String laneName (int mode);
    float laneY (int value, int mode) const;   // where a controller value sits in the lane
    int laneValue (int y, int mode) const;
    void showLaneMenu();
    Drag drag = Drag::none;
    juce::Rectangle<int> marquee;            // the rubber band while it is dragged
    std::set<int> selectionBefore;           // what Shift keeps when a rubber band starts
    double grabTime = 0.0;
    int grabNote = 0, primaryIndex = -1, previewing = -1;
    bool checkpointed = false;
    double lastLength = 0.25;
    int lastPlayheadX = -1;
};
}
