#pragma once

#include "AppState.h"
#include "Theme.h"
#include <set>

namespace daw
{
// The note editor of one MIDI clip: keyboard, grid, notes, velocity lane
class PianoRoll : public juce::Component,
                  private Project::Listener,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    explicit PianoRoll (AppState&);
    ~PianoRoll() override;

    void setClip (const juce::Uuid& clipId);
    juce::Uuid getClip() const { return clipId; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    static constexpr int keyWidth = 62, rulerHeight = 24, velocityHeight = 70, toolbarHeight = 34;

    struct Original { int index; Note note; };
    enum class Drag { none, move, resize, velocity, scrub, ccDraw, ccErase };

    void structureChanged() override { update(); }
    void clipsChanged() override { update(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }
    void timerCallback() override;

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
    void setScroll (double sec, int top);
    void preview (int note, bool on);
    void finishEdit();

    AppState& app;
    juce::Uuid clipId;
    juce::Label title;
    juce::ComboBox grid;
    juce::TextButton quantize { TRANS ("Quantize") };

    double pps = 140.0, scrollSec = 0.0, gridNote = 1.0 / 16.0;
    int noteHeight = 14, topNote = 96;
    std::set<int> selection;
    std::vector<Original> originals;
    // The lane under the notes shows the velocities, or one MIDI controller (0 = velocity, 1..127 = that control change, 128 = pitch bend)
    int laneMode = 0;
    static juce::String laneName (int mode);
    float laneY (int value, int mode) const;   // where a controller value sits in the lane
    int laneValue (int y, int mode) const;
    void showLaneMenu();
    Drag drag = Drag::none;
    double grabTime = 0.0;
    int grabNote = 0, primaryIndex = -1, previewing = -1;
    bool checkpointed = false;
    double lastLength = 0.25;
    int lastPlayheadX = -1;
};
}
