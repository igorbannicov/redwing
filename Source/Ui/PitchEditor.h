#pragma once

#include "AppState.h"
#include "Core/PitchTrack.h"
#include "Theme.h"

namespace daw
{
// The pitch editor of one audio clip with a single voice or instrument (one note at a time): the notes found in it are drawn as
// blobs on a pitch grid; a blob dragged up or down moves that note in pitch, its length stays (Clip::shifts)
class PitchEditor : public juce::Component,
                    private Project::Listener,
                    private juce::Timer
{
public:
    static void show (AppState&, const juce::Uuid& clipId);   // opens the window, or brings it to the front for another clip

    PitchEditor (AppState&, const juce::Uuid& clipId);
    ~PitchEditor() override;

    static juce::Image snapshot();   // of the open window's content, empty without one
    static bool ready();             // the open window has found the notes

    void setClip (const juce::Uuid& id);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    static constexpr int toolbarHeight = 34, keyWidth = 44;
    float rowHeight = 14.0f;   // pixels per semitone

    void clipsChanged() override { repaint(); }
    void timerCallback() override;
    void analyse();
    Clip* clip() const { return app.project.findClip (clipId); }
    float xAtTime (double t) const { return (float) (keyWidth + (t - scrollSec) * pps); }
    double timeAtX (float x) const { return scrollSec + (x - keyWidth) / pps; }
    float yAtMidi (double m) const { return (float) (toolbarHeight + (topMidi - m) * rowHeight); }
    double shiftOf (size_t i) const;                     // semitones the note is moved by now (a drag in progress counts)
    juce::Rectangle<float> blob (size_t i) const;
    int hitNote (juce::Point<int>) const;                // index or -1
    void setShift (size_t note, double semitones);       // writes Clip::shifts; no checkpoint
    void fit();
    float cursorX() const;
    float lastCursorX = -1.0f;
    int slowTick = 0;

    AppState& app;
    juce::Uuid clipId;
    juce::TextButton correct { TRANS ("Snap all to the nearest note") }, reset { TRANS ("Reset all") };
    juce::Label info;

    std::vector<PitchNote> notes;   // of the clip's part of the file
    std::vector<PitchFrame> frames;
    bool analysed = false, analysing = false;
    juce::String analysedFor;       // file, offset and length the notes were found for
    double from = 0.0, to = 1.0;    // the part of the file shown, seconds
    double scrollSec = 0.0, pps = 100.0;
    double topMidi = 84.0;

    bool panning = false;
    juce::Point<float> panFrom;
    double panScroll = 0.0, panTop = 0.0;

    int dragNote = -1;
    double dragShift = 0.0, dragStartShift = 0.0;
    float dragY0 = 0.0f;
    bool checkpointed = false;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
