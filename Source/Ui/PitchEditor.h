#pragma once

#include <array>
#include <set>
#include "AppState.h"
#include "Core/PitchTrack.h"
#include "PictureButton.h"
#include "Theme.h"

namespace daw
{
// The key that notes are pulled toward
struct PitchTuning
{
    int root = 0, scale = 0;   // pitch class of the tonic; index into the scale list
    double strength = 1.0;     // 0..1
};

// The pitch editor of one audio clip with a single voice or instrument (one note at a time): the notes found in it are drawn as
// blobs on a pitch grid (the horizontal axis is the clip's time). Notes can be selected (click, rectangle), moved in pitch, made louder
// or softer, given less or more vibrato, tremolo and drift, glided into, deleted, cut in two, joined, have their edges dragged and be
// moved or stretched in time. The edits live in Clip::edits (and the stretch markers for time).
class PitchEditor : public juce::Component,
                    private Project::Listener,
                    private juce::Timer
{
public:
    static void show (AppState&, const juce::Uuid& clipId);   // opens the window, or brings it to the front for another clip
    static juce::Image snapshot();   // of the open window's content, empty without one
    static bool ready();             // the open window has found the notes

    explicit PitchEditor (AppState&);
    ~PitchEditor() override;

    void setClip (const juce::Uuid& id);

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { paintColours(); }   // the palette may have changed
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum class Tool { select, split, time };

    static constexpr int toolbarHeight = 36, statusHeight = 22, keyWidth = 44;
    float rowHeight = 14.0f;   // pixels per semitone

    void clipsChanged() override;
    void timerCallback() override;
    void analyse();
    Clip* clip() const { return app.project.findClip (clipId); }
    double length() const { auto* c = clip(); return c != nullptr ? c->length : 0.0; }
    const std::vector<NoteEdit>& list() const;           // the clip's notes, or (before any edit) the ones found; a drag in progress shows its preview
    const Clip* viewClip() const;                        // the clip as shown: with the stretch markers of a time drag in progress
    std::pair<double, double> noteTimes (size_t i) const;   // start and end of a note on the clip's time axis
    enum class Zone { none, body, start, end };
    Zone zoneAt (size_t note, juce::Point<int>) const;
    juce::Rectangle<int> graph() const { return getLocalBounds().withTrimmedTop (toolbarHeight).withTrimmedBottom (statusHeight); }
    float xAtTime (double t) const { return (float) (keyWidth + (t - scrollSec) * pps); }
    double timeAtX (float x) const { return scrollSec + (x - keyWidth) / pps; }
    float yAtMidi (double m) const { return (float) (toolbarHeight + (topMidi - m) * rowHeight); }
    double shiftOf (size_t i) const;                     // semitones the note is moved by now (a drag in progress counts)
    juce::Rectangle<float> blob (size_t i) const;
    int hitNote (juce::Point<int>) const;                // index or -1
    void fit();
    float cursorX() const;
    double nearestInScale (double midi) const;   // the nearest note of the chosen key (fractional input, whole result)
    double snapOffset (double midi) const;       // semitones to move a note at midi toward the key, by the strength
    void audition (size_t note);
    void setTool (Tool);
    void updateCursor (juce::Point<int>);
    void selectionChanged();

    // Every edit: one undo step, the notes stored in the clip, the clip sent to the engine
    void editClip (const std::function<void (Clip&)>&);
    void edit (const std::function<void (std::vector<NoteEdit>&)>&);
    void forSelected (const std::function<void (NoteEdit&)>&);
    void snapNotes();
    void deleteNotes();
    void joinNotes();
    void nudge (double semitones);
    void paintColours();

    AppState& app;
    juce::Uuid clipId;
    PictureButton selectTool { PictureButton::squareSelect }, splitTool { PictureButton::split }, timeTool { PictureButton::timeMove }, snap { PictureButton::snap },
                  join { PictureButton::join }, remove { PictureButton::trash }, reset { PictureButton::reset };
    // one button per number of a note that the toolbar edits; its call-out shows field * scale
    struct Param
    {
        std::unique_ptr<PictureButton> button;
        double NoteEdit::*field = nullptr;
        double lo = 0.0, hi = 1.0, step = 1.0, scale = 1.0, neutral = 0.0;
        juce::String name, suffix;
        PictureButton::Icon icon = PictureButton::gain;
    };
    std::array<Param, 5> params;
    juce::Label info;

    static inline PitchTuning tuning;   // shared by every editor window and kept while the program runs
    juce::ToggleButton auditionBox { TRANS ("Audition") };
    juce::ComboBox rootBox, scaleBox;
    juce::Slider strength;
    juce::Label keyLabel { {}, TRANS ("Key") }, strengthLabel { {}, TRANS ("Strength") };
    double auditionEnd = -1.0;   // clip time where an audition stops; negative: none

    std::vector<NoteEdit> detected;   // the notes found in the sound
    std::vector<PitchFrame> frames;
    bool analysed = false, analysing = false;
    juce::String analysedFor;       // file, offset and length the notes were found for
    double from = 0.0, to = 1.0;    // the part of the file shown, seconds
    double scrollSec = 0.0, pps = 100.0;
    double topMidi = 84.0;

    Tool tool = Tool::select;
    std::set<int> selected;
    juce::Rectangle<int> band;                 // the rectangle being dragged
    std::set<int> bandBase;                    // what was selected before it (kept with Shift)
    bool banding = false, bandMoved = false;
    double splitAt = -1.0;                     // where the split tool would cut, seconds in the file; negative: nowhere

    bool panning = false;
    juce::Point<float> panFrom;
    double panScroll = 0.0, panTop = 0.0;

    // drags that change a note's edge or its time keep a preview until the button is released
    std::vector<NoteEdit> previewEdits;
    std::unique_ptr<Clip> previewClip;
    bool previewing = false;
    int editNoteIndex = -1;
    enum class Edge { none, boundary, time } edgeDrag = Edge::none;
    Zone edgeZone = Zone::none;
    double edgeStartPos = 0.0, edgeEndPos = 0.0;   // the note's times on the clip axis when the drag began

    int dragNote = -1;                         // the note under the pointer of a drag that moves the selection
    std::vector<std::pair<int, std::pair<double, double>>> groupTimes;   // selected notes and their times at the start of a time drag
    std::vector<std::pair<int, double>> dragStart;   // selected notes and their shifts when the drag began
    double dragDelta = 0.0;
    float dragY0 = 0.0f;

    float lastCursorX = -1.0f;
    int slowTick = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
