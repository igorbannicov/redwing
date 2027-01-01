#pragma once

#include "Mixer.h"
#include "AppState.h"
#include "Knob.h"
#include "Meter.h"
#include "Theme.h"

namespace daw
{
// The folder's open / closed chevron: down when the tracks inside show (toggled), right when they are hidden
class FoldButton : public juce::Button
{
public:
    FoldButton() : juce::Button ("fold") {}
    bool half = false;   // the tracks inside are at half height: the chevron stands between open and closed

private:
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        const auto c = r.getCentre();
        if (highlighted || down)
        {
            g.setColour (theme::ink.withAlpha (down ? 0.16f : 0.09f));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
        }
        const float s = d * 0.22f;
        juce::Path p;
        p.startNewSubPath (c.x - s * 0.5f, c.y - s);
        p.lineTo (c.x + s * 0.5f, c.y);
        p.lineTo (c.x - s * 0.5f, c.y + s);
        if (getToggleState())
            p.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi * (half ? 0.5f : 1.0f), c.x, c.y));
        g.setColour (highlighted ? theme::ink : theme::inkDim);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.6f, d * 0.11f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

// The left cell of a track in the timeline: name, record arm (right click: input), mute, solo, volume, pan, plugins, meter
class TrackHeader : public juce::Component,
                    public juce::DragAndDropTarget
{
public:
    TrackHeader (AppState&, const juce::Uuid& id);

    void refresh();   // reads the track's values into the controls
    void setPeaks (float l, float r) { meter.setPeaks (l, r); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    bool hitTest (int, int y) override { return y < getHeight() - 3; }   // the bottom edge is the timeline's: it sizes the track

    // Dragging a header moves the track: onto the middle of another header puts it inside that folder, near the top or
    // bottom edge puts it before or after
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails& d) override { itemDragMove (d); }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { dropZone = 0; repaint(); }
    void itemDropped (const SourceDetails&) override;

    const juce::Uuid trackId;

private:
    Track* track() const { return app.project.findTrack (trackId); }
    std::vector<Track*> targets() const;   // the chosen tracks when this one is among them (Mute, Solo, Arm, volume, pan act on all), else just this one
    std::vector<juce::Uuid> groupIds (const juce::Uuid& source) const;   // the chosen tracks when source is among them, else just source
    bool collapseOnUp = false;   // a plain click on a chosen track keeps the choice until the button is up, so that the group can be dragged
    void showMenu();
    void showInputMenu();
    void showEnvelopeMenu();   // which automation envelopes the track shows

    juce::Rectangle<int> volText, panText;   // where the volume and pan values are written
    int dropZone = 0;   // while a track is dragged over: 1 before, 2 inside, 3 after

    AppState& app;
    juce::Label nameLabel;
    ArmButton rec;
    juce::TextButton mute { "M" }, solo { "S" }, env { TRANS ("Env") };
    DragButton fx;   // dragged to another track: its plugins
    FoldButton fold;
    FineSlider vol { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    Knob pan;
    MeterBar meter { true };
};

// The master channel as the first row of the track list, under the ruler: name, volume, plugins, meter
class MasterHeader : public juce::Component
{
public:
    explicit MasterHeader (AppState&);

    void refresh();
    void setPeaks (float l, float r) { meter.setPeaks (l, r); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AppState& app;
    juce::Label nameLabel;
    juce::TextButton fx;
    FineSlider vol { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    MeterBar meter { true };
};

class TimelineView : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     private Project::Listener,
                     private juce::ChangeListener,
                     private juce::ScrollBar::Listener,
                     private juce::Timer
{
public:
    explicit TimelineView (AppState&);
    ~TimelineView() override;

    static constexpr int rulerHeight = 24, barSize = 10, masterRowHeight = 36;
    int laneHeight = 60;   // Ctrl + wheel over the track list changes it
    int headerWidth = 230;   // the track list; the user drags its right edge

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int x, int y) override;

    std::function<void (juce::Point<int> screen, double time)> onEmptyMenu;   // right click below the last track
    void setFollowing (bool f) { following = f; }
    bool isFollowing() const { return following; }
    void zoomBy (double factor);
    void zoomToFit();
    void showItemProperties();   // rate and pitch of the selected clips
    void addStretchMarkerAtMouse();   // on the clip under the mouse, or at the playhead when the mouse is not over a clip
    void insertTempoAtPlayhead();   // asks for a tempo / time signature change at the nearest bar of the playhead
    double playhead() const;
    double timeAtX (float x) const { return scrollSec + (x - headerWidth) / pps; }
    float xAtTime (double t) const { return (float) (headerWidth + (t - scrollSec) * pps); }

private:
    struct Original
    {
        juce::Uuid id;
        double start = 0.0, length = 0.0, offset = 0.0;
        std::vector<Note> notes;
        std::vector<StretchMarker> stretch;
        juce::Uuid track;
    };
    enum class Drag { none, scrub, move, trimLeft, trimRight, resizeHeader, fadeIn, fadeOut, stretchMarker, timeSelect, envPoint, envResize, markerMove, takeSwipe, trackResize, razorDraw, razorMove };

    // Project::Listener / ChangeListener / ScrollBar::Listener / Timer
    void structureChanged() override;
    void foldersChanged() override;
    void clipsChanged() override { repaint(); }
    void mixChanged() override;
    void settingsChanged() override { resized(); }   // the master row may have come or gone
    void automationChanged() override { setScroll (scrollSec, scrollY); }   // lanes opened or closed: lay the tracks out again
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void timerCallback() override;
    std::pair<double, double> shownSelection { 0.0, 0.0 };   // the time selection as Repeat last saw it

    int lanesTop() const { return rulerHeight + (app.project.showMasterTrack ? masterRowHeight : 0); }   // the master row (when shown) stays under the ruler
    juce::Rectangle<int> lanesArea() const;
    int trackIndexAt (int y) const;
    int laneTop (int index) const;   // the top of the track's own lane; its envelope lanes follow it
    static constexpr int minTrackHeight = 56;   // all the controls of the header still show
    int trackHeight (int index) const   // the track's own lane: dragged by its bottom edge, else the common one
    {
        if (app.project.halvedByFolder (*app.project.tracks[(size_t) index]))
            return minTrackHeight / 2;
        const int own = app.project.tracks[(size_t) index]->height;
        return own > 0 ? own : laneHeight;
    }
    int trackEdgeAt (juce::Point<int> p) const;   // the track whose bottom edge is at p, or -1
    int envHeight() const { return juce::jmax (36, laneHeight * 2 / 3); }
    int shownEnvelopes (const Track&) const;
    int envHeightOf (const Envelope& e) const { return e.height > 0 ? e.height : envHeight(); }
    int takeLaneCount (const Track&) const;   // lanes for the other takes (0 when the track does not show them)
    int blockHeight (int index) const
    {
        int h = trackHeight (index) + takeLaneCount (*app.project.tracks[(size_t) index]) * envHeight();
        for (auto& e : app.project.tracks[(size_t) index]->envelopes)
            if (e.shown)
                h += envHeightOf (e);
        return h;
    }
    int contentHeight() const;
    bool belowTracks (juce::Point<int> p) const { return p.y >= lanesTop() && p.y - lanesTop() + scrollY >= contentHeight(); }
    // Automation lanes (TimelineEnvelopes.cpp)
    struct EnvLane { int track = -1, env = -1; juce::Rectangle<int> area; };   // area: the whole width of the lane
    bool envLaneAt (juce::Point<int> p, EnvLane&) const;
    bool envLaneOf (const juce::Uuid& track, const juce::Uuid& env, EnvLane&) const;
    float envY (const Envelope&, double value, const juce::Rectangle<int>& lane) const;
    double envValueAt (const Envelope&, int y, const juce::Rectangle<int>& lane) const;
    int hitEnvPoint (const Envelope&, const juce::Rectangle<int>& lane, juce::Point<int> p) const;
    juce::String envText (const Track&, const Envelope&, double value) const;
    void paintEnvelopeLane (juce::Graphics&, const Track&, const Envelope&, const juce::Rectangle<int>& lane);
    void paintEnvelopeLabel (juce::Graphics&, const Track&, const Envelope&, const juce::Rectangle<int>& lane);
    // Take lanes (TimelineTakes.cpp)
    int takeLanesTop (int index) const;
    void paintTakeLanes (juce::Graphics&, int index);
    void paintTakeLaneLabels (juce::Graphics&, int index);
    bool takeLaneAt (juce::Point<int> p, int& trackIndex, int& lane, Clip*& clip) const;
    bool takeMouseDown (const juce::MouseEvent&);
    void takeMouseDrag (const juce::MouseEvent&);   // swipe comping: dragging over a take lane picks that part of the take
    void takeMouseUp (const juce::MouseEvent&);
    // The razor area (TimelineRazor.cpp)
    int razorTrackAt (int y) const;   // the visible track at y, its envelope and take lanes included; the nearest one above or below the lanes
    bool razorMouseDown (const juce::MouseEvent&);
    void razorMouseDrag (const juce::MouseEvent&);
    void razorMouseUp (const juce::MouseEvent&);
    void paintRazor (juce::Graphics&);
    // Markers and regions on the ruler (TimelineMarkers.cpp)
    void paintMarkers (juce::Graphics&);
    bool markerAt (juce::Point<int> p, juce::Uuid& id, bool& atEnd) const;
    bool markerMouseDown (const juce::MouseEvent&);
    void markerMouseDrag (const juce::MouseEvent&);
    bool markerDoubleClick (const juce::MouseEvent&);
    void renameMarker (const juce::Uuid&);
    void showMarkerMenu (const juce::Uuid&, juce::Point<int> screen);
    bool envEdgeAt (juce::Point<int> p, EnvLane&) const;   // the bottom edge of a lane, which can be dragged to size it
    bool envMouseDown (const juce::MouseEvent&);
    void envMouseDrag (const juce::MouseEvent&);
    bool envDoubleClick (const juce::MouseEvent&);
    void addEnvPoint (const juce::Uuid& track, const juce::Uuid& env, double time, double value);
    void showEnvMenu (const juce::Uuid& track, const juce::Uuid& env, juce::Point<int> screen, int point, double time, double value);
    juce::Rectangle<float> clipRect (int trackIndex, const Clip&) const;
    bool hitClip (juce::Point<int> p, Track*& track, Clip*& clip, int& trackIndex) const;
    juce::Point<float> fadeHandle (int trackIndex, const Clip&, bool in) const;   // where the fade handle sits
    juce::Rectangle<float> clipLabel (int trackIndex, const Clip&) const;   // the line with the clip's name; stays in view when the clip begins off screen
    juce::Rectangle<float> fxButton (int trackIndex, const Clip&) const;    // at the start of that line: opens the clip's plugins. Empty when there is no room
    bool hitFxButton (juce::Point<int> p, juce::Uuid& clipId) const;
    int hitFadeHandle (juce::Point<int> p, int trackIndex, const Clip&) const;     // 1 = fade in, 2 = fade out, 0 = none
    void paintCrossfades (juce::Graphics&, const Track&, int trackIndex);
    int fadeZone (juce::Point<int> p, int trackIndex, const Clip&) const;   // right-click zone of a fade: 1 in, 2 out, 0 none
    void showFadeMenu (const juce::Uuid& clipId, bool fadeIn, juce::Point<int> screenPos);
    void editGlide (double time, double end);   // asks for the tempo a gradual change ends at
    double gridStep (double at) const;   // seconds between grid lines at a time of the project
    double snapped (double t, bool bypass) const;
    void setScroll (double sec, int y);
    void updateScrollBars();
    void rebuildHeaders();
    void layoutHeaders();
    void paintRuler (juce::Graphics&);
    void paintGrid (juce::Graphics&, juce::Rectangle<int> area);
    void paintClip (juce::Graphics&, const Track&, int trackIndex, const Clip&);
    std::vector<std::pair<juce::Rectangle<float>, Chord>> chordBoxes (int trackIndex, const Clip&) const;   // the chord names over a clip
    bool chordAt (juce::Point<int> p, int trackIndex, const Clip&, Chord& found) const;
    void editChord (const juce::Uuid& clip, double pos, const juce::String& current);   // asks for the name
    void showClipMenu (juce::Point<int> where, const juce::Uuid& clip, double time, int marker);   // marker: the stretch marker under the mouse or -1
    int hitStretchMarker (juce::Point<int> p, int trackIndex, const Clip&) const;   // the marker whose handle is at p, or -1
    void paintStretchMarkers (juce::Graphics&, const juce::Rectangle<float>& clipArea, const Clip&);
    void showLaneMenu (const juce::MouseEvent&);
    void showTempoMenu (const juce::MouseEvent&);   // right click on the ruler: tempo and time signature changes
    void editTempo (double time, double end = -1.0);   // asks for the tempo and time signature from a time on, or between two times (end)
    void createMidiClip (Track&, double at);

    AppState& app;
    double scrollSec = 0.0;
    int scrollY = 0;
    double pps = 80.0;   // pixels per second

    std::vector<std::unique_ptr<TrackHeader>> headers;
    MasterHeader masterHeader { app };
    juce::TextButton backButton;   // in a subproject: back to the song
    void openSubproject (const juce::Uuid& clipId);
    juce::ScrollBar hBar { false }, vBar { true };

    Drag drag = Drag::none;
    std::vector<Original> originals;
    juce::Uuid primary;
    double grabTime = 0.0;
    int stretchIndex = -1;   // the marker being dragged
    juce::Uuid markerId;            // the marker being dragged (markerEnd: by the end of a region)
    bool markerEnd = false;
    int razorTrack = -1;             // the track the razor drag began on
    double razorShift = 0.0;         // while the area is dragged: how far, in time and in visible tracks
    int razorRows = 0;
    juce::Uuid swipeClip;           // the clip whose take lane is being swiped
    int swipeLane = 0;
    bool takeCarried = false;        // the take was dragged out of its lane: it is moved, not swiped
    juce::Uuid envTrackId, envId;   // the envelope point being dragged
    int envPoint = -1;
    int lastPlayheadX = -1;
    bool following = true;
    bool checkpointed = false;
    float lastMouseX = 0.0f;
    juce::Uuid hoverClip = juce::Uuid::null();   // the audio clip under the mouse: it shows its FX button
    bool hoverFx = false;                        // the mouse is on the button itself
};
}
