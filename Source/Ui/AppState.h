#pragma once

#include "Core/AudioToMidi.h"
#include "Core/Chords.h"
#include "Core/Engine.h"
#include "Core/Glue.h"
#include "Core/Media.h"
#include "Core/MixAnalysis.h"
#include "Core/StemSeparation.h"
#include "Core/Model.h"
#include "Core/Effects.h"
#include "Core/MusicXml.h"
#include "Core/Mp3.h"
#include "Core/Stretch.h"
#include "Core/TempoDetect.h"
#include "MidiControl.h"
#include "Shortcuts.h"
#include "Core/PluginScan.h"
#include <functional>

namespace daw
{
// Everything the windows share: the project, the engine, the plugin list, the selection and a few callbacks into the main window
class AppState : private juce::Timer,
                 private Project::Listener,
                 private juce::ChangeListener
{
public:
    AppState();
    ~AppState() override;

    Project project;
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList knownPlugins;
    MediaPool media;
    MidiControl midiControl { *this };   // a MIDI controller driving commands, faders, mute and solo (before the engine: the MIDI thread stops first)
    std::unique_ptr<Engine> engine;
    juce::ApplicationProperties props;
    Shortcuts shortcuts;   // key bindings, defaults as in Reaper
    juce::String deviceError;   // from opening the audio device at start-up
    juce::StringArray pluginFolders;   // extra folders to scan for plugins, besides the default VST3 folders

    // Selection (clips) and the track the user is working on
    juce::ChangeBroadcaster selectionChanged;
    juce::ChangeBroadcaster mediaLoaded;
    std::vector<juce::Uuid> selectedClips;
    juce::Uuid selectedTrack;
    std::vector<juce::Uuid> selectedTracks;   // several tracks chosen with Ctrl or Shift; counts only while it holds selectedTrack
    double selStart = 0.0, selEnd = 0.0;   // the time selection (drag on an empty part of the lanes): operations apply to it only
    bool hasTimeSelection() const { return selEnd - selStart > 0.01; }

    // The razor area: a stretch of time on some tracks. The edits below take just that part, cutting the clips at its edges
    struct RazorArea { double start = 0.0, end = 0.0; std::vector<juce::Uuid> tracks; };   // tracks in the order of the track list
    RazorArea razor;
    bool razorTool = false;   // the toolbar button: a left drag over the lanes draws an area
    bool hasRazor() const { return razor.end - razor.start > 0.001 && ! razor.tracks.empty(); }
    bool setRazor (double start, double end, const std::vector<juce::Uuid>& tracks);   // with the tracks of their edit groups; false when a frozen track was left out
    void clearRazor();
    std::vector<juce::Uuid> razorTargets (int rows) const;   // the area's tracks moved down by so many visible tracks; empty when one has no place to go
    // The next ones are one undo step each. What lies under the destination of a move, a copy or a paste is replaced
    bool razorMove (double delta, const std::vector<juce::Uuid>& targets, bool copy);   // false when there is nothing in the area
    void razorDelete();   // ripple editing closes the gap
    void razorCopy();
    void razorCut();
    bool razorSplit();   // false when no clip crosses an edge

    bool isSelected (const juce::Uuid& clip) const;
    void select (const juce::Uuid& clip, bool additive);   // with the clips edited together with it
    // The clip and those of the tracks in its edit group that begin and end where it does
    std::vector<juce::Uuid> groupClips (const juce::Uuid& clip) const;
    std::vector<std::vector<juce::Uuid>> byGroup (const std::vector<juce::Uuid>& clips) const;   // the clips with their groups, each clip once
    juce::StringArray outputNames() const;   // of the device outputs that are switched on, in the order the engine uses them
    void clearSelection();
    void selectTrack (const juce::Uuid& track);          // just this one
    void toggleTrack (const juce::Uuid& track);          // Ctrl+click: in or out of the chosen tracks
    void selectTrackRange (const juce::Uuid& track);     // Shift+click: from the track chosen last to this one (not the hidden ones)
    std::vector<juce::Uuid> trackSelection() const;      // the chosen tracks, in the order of the track list
    bool isTrackSelected (const juce::Uuid& track) const;

    // Latest meter peaks, polled by the timeline for everyone
    std::map<juce::String, std::pair<float, float>> peaks;
    std::pair<float, float> masterPeaks;

    // Callbacks the main window fills in
    std::function<void (const juce::Uuid& clipId)> openPianoRoll;
    std::function<void (const juce::Uuid& clipId)> openPitchEditor;   // the pitch editor panel
    std::function<void (int)> showNotation;   // the piano roll shows its notes as a roll (0), a score (1) or a tab (2)
    std::function<void (const juce::Uuid& trackId, const juce::Uuid& slotId)> openPluginEditor;
    std::function<void (const juce::Uuid& slotId)> releasePluginEditor;   // before a plugin goes to another chain
    std::function<void (const juce::Uuid& trackId)> closePluginWindows;   // null id = all
    std::function<bool (const juce::KeyPress&)> transportKey;   // play / record keys pressed in a plugin window; true if used
    std::function<void()> showPluginManager;
    std::function<void()> showAudioSettings;
    std::function<void (int mode)> setThemeMode;   // 0 light, 1 dark, 2 follow the system (theme::Mode), 3 classic light, 4 classic dark
    // Options > General > Sessions: backupMinutes, backupsKept, autosaveSeconds, undoDepth (numbers) and openLastSession (0 or 1)
    int sessionOption (const juce::String& key);
    void applySessionOptions();
    void setSessionOption (const juce::String& key, int value);   // saved, and applied at once
    std::function<juce::String (bool on)> setRemoteControl;   // starts or stops the remote control API; returns an error text or empty
    std::function<int()> remoteControlPort;   // 0 = the API is off
    std::function<void (const juce::Uuid& regionId)> renderRegion;   // opens the render options for a region
    std::function<void (const juce::String&)> notify;   // short message for the user

    // Editing helpers (all create an undo step)
    Clip* importAudio (const juce::File& file, Track& track, double atTime);
    Track* importMidiFile (const juce::File& file, double atTime);
    // A MusicXML file (.musicxml, .xml, .mxl): a new MIDI track for each part, laid on the project's bars from atTime. Returns an error text, empty if it worked
    juce::String importMusicXml (const juce::File& file, double atTime, std::vector<Track*>* created = nullptr);
    // A Guitar Pro 7/8 file (.gp): the same, with the strings and frets and the tuning of each track
    juce::String importGuitarPro (const juce::File& file, double atTime, std::vector<Track*>* created = nullptr);
    // Writes the given MIDI clips as the tabs of a .gp file (one track each, strings and frets found as the tab view finds them)
    juce::String exportTab (const juce::File& dest, const std::vector<juce::Uuid>& clips);
    juce::String importScore (const musicxml::Imported&, const juce::String& fallbackName, double atTime, std::vector<Track*>* created);
    void splitAt (double time);
    void splitAtTransients (double threshold = 0.25);   // cuts the selected audio clips (or the part under a time selection) where sounds begin; one undo step
    void deleteSelected();
    void duplicateSelected();
    void copySelected();
    void cutSelected();
    void glueSelected();   // renders the selected clips into one (or merges MIDI clips)
    void healSelected();   // joins neighbouring pieces of one recording again, without rendering
    void paste (double atTime);
    void normalizeSelected();
    void separateStemsSelected (bool sixStems);   // the stems of each selected audio clip, in a folder of new tracks
    void audioToMidiSelected();   // the notes of each selected audio clip, on a new MIDI track
    void detectChords (const juce::Uuid& track);   // writes the chords over the track's clips (audio: in the background)
    void removeChords (const juce::Uuid& track);
    void setChord (const juce::Uuid& clip, double pos, const juce::String& name);   // by hand, see Chords.h
    void reverseSelectedAsTake();   // a reversed copy of the audio becomes a new take of each selected audio clip
    void renderAsNewTake (const juce::Uuid& clip, int takeIndex);   // renders a take (-1: the one that plays) with its stretch and pitch to a new take
    void useTake (const juce::Uuid& clip, int takeIndex);   // the clip plays its other take number takeIndex (the one it played goes into that place)
    void useTakeForRange (juce::Uuid clip, int takeIndex, double from, double to);   // only from..to (comping): the clip is split there
    void swapTakes (const juce::Uuid& clip, int a, int b);   // two take lanes change places
    // The take leaves its clip and becomes a clip of its own on the track, starting at `at`
    void moveTake (const juce::Uuid& clip, int takeIndex, const juce::Uuid& track, double at);
    void combineAsTakes();   // the selected clips of a track become the takes of the first one
    void previousTakeSelected();    // the other way round
    void nextTakeSelected();      // switches the selected audio clips to their next take
    void addStretchMarker (double time);   // a marker at a time of the project on each selected audio clip that covers it; nothing moves yet
    void insertMarker (double time);   // an undoable marker on the ruler
    void insertRegion();               // a region over the time selection
    void goToMarker (bool next);       // moves the playhead to the next or previous marker or region edge
    // Automation recording (Touch, Latch, Write): while the project plays, a track in one of these modes writes its controls into
    // their envelopes. down: a fader, knob or plugin control was grabbed (true) or let go (false).
    void automationTouch (const juce::Uuid& track, const juce::String& target, bool down);
    static juce::String paramTarget (const juce::Uuid& slot, int index) { return "plugin:" + slot.toString() + ":" + juce::String (index); }
    void moveParam (const juce::Uuid& slot, int index, float value);   // from a MIDI controller; value 0..1. Written like a control moved by hand
    // Item properties: playback rate (a factor of the current speed; the clip gets shorter or longer) and pitch (semitones, absolute)
    void setItemProperties (double rateFactor, double pitchSemitones);
    // Writes the selected MIDI clips to a .mid file (one track each, placed as in the project, with the tempo map)
    juce::String exportMidi (const juce::File& dest);
    // Writes the given MIDI clips as the score of a MusicXML file (one part each; see Core/Notation.h)
    juce::String exportMusicXml (const juce::File& dest, const std::vector<juce::Uuid>& clips);
    void freezeTrack (const juce::Uuid& track);     // renders the track (clips and plugins, before the fader) to a file; it plays that from then on
    void unfreezeTrack (const juce::Uuid& track);
    void stackTrack (const juce::Uuid& track);   // a summing stack: a new folder track where the track is, with the track inside it
    Track* addClickTrack (double start, double end);   // a new track with the metronome's clicks as an audio clip, the second time signature included; end 0: to the end of the project
    void bounceInPlace (const juce::Uuid& track);   // renders the track (the time selection, or all its clips) with its plugins to a new track next to it; the original is muted
    // The mix doctor: renders the master and every track with clips (before its fader) and measures them. Asks for a render, so it
    // takes a moment; the time selection, or the whole project. Returns an error text, empty when done.
    struct MixReport
    {
        std::vector<juce::Uuid> trackIds;   // the same order as the tracks in `signals`
        std::vector<NamedSignal> signals;
        SignalMetrics master;
        std::vector<Finding> findings;
        double startSec = 0.0;   // where the analysed part starts in the project
    };
    juce::String analyzeMix (MixReport& report, bool masterOnly = false);   // masterOnly: just the master (the tracks are left out)
    // "Trouble Spot": what sticks out between from and to (seconds), and the part each track has in it. Renders, so it takes
    // a moment. Returns an error text, empty when done.
    struct SpotReport
    {
        using Audio = std::shared_ptr<const juce::AudioBuffer<float>>;
        struct Track { juce::Uuid id; juce::String name; float share = 0.0f; Audio audio; juce::Colour colour; };   // audio: the piece, at the fader's level
        struct Spot { float hz = 0.0f, excessDb = 0.0f; std::vector<Track> tracks; };   // the biggest part first
        std::vector<Spot> spots;   // the worst first
        Audio mix;               // the piece of the master
        double sampleRate = 48000.0;
    };
    juce::String findTroubleSpots (double from, double to, SpotReport& report);
    void changeMasterGain (float deltaDb, bool newUndoStep = true);   // undoable
    void balanceMix (const MixReport&);   // faders of the tracks to a sensible balance (autoBalance), master fader to 0; one undo step
    void addMarkers (const juce::String& name, const std::vector<float>& times, double offset);   // on the ruler, one undo step
    void addTrackEq (const juce::Uuid& track, EqBand band);   // a bell cut; a band near the same frequency is replaced; undoable
    void addMasterEq (EqBand band, bool accumulate = false, bool newUndoStep = true);   // accumulate: a band near the same frequency adds its gain
    // Fits the master's EQ to the reference's spectrum: bell cuts and boosts are added, the master is measured again, and the next round
    // goes on from there (up to three), until the distance stops shrinking. One undo step. Returns an error text, empty when done.
    struct MatchResult { std::vector<float> before, after; float rmsBefore = 0.0f, rmsAfter = 0.0f; int bands = 0; };
    juce::String matchMasterEq (const SignalMetrics& reference, MixReport& current, MatchResult& result);
    void clearTrackEq (const juce::Uuid& track);
    void changeTrackGain (const juce::Uuid& track, float deltaDb);   // undoable (Ctrl+Z)
    // Subprojects (Subprojects.cpp): tracks moved into a session of their own, which plays here as one clip (Project::subprojectOf)
    struct SubprojectPlan
    {
        std::vector<juce::Uuid> tracks;   // the chosen ones with the tracks inside them
        juce::StringArray cut;            // the connections to other tracks that would be lost, for the user
        juce::String error;               // why it cannot be done
    };
    SubprojectPlan planSubproject (const std::vector<juce::Uuid>& ids) const;
    // These return an error text, empty when done
    juce::String makeSubproject (const std::vector<juce::Uuid>& ids, const juce::String& name);   // one undo step
    juce::String openSubproject (const juce::Uuid& clip);   // in place of the song
    juce::String closeSubproject();   // back to the song; what changed is rendered first. When the render fails the song keeps the old sound

    void trimMedia();   // lets go of the audio no clip, take or frozen track uses any more
    // Track templates: tracks with their plugins (and their states), volume, pan, colour and the routing between them (outputs, sends,
    // instrument outputs, folders), without clips, kept in a file
    static juce::File templatesFolder();
    juce::String saveTrackTemplate (const std::vector<juce::Uuid>& tracks, const juce::String& name);   // an error text, empty when done
    void addTrackFromTemplate (const juce::File& file);
    // FX chains: only the plugins of a track (or the master), with their settings, kept in a file and added to any chain
    static juce::File chainsFolder();
    juce::String saveChain (const juce::Uuid& track, const juce::String& name);   // an error text, empty when done
    juce::String loadChain (const juce::Uuid& track, const juce::File& file);     // at the end of the chain, one undo step; the same
    // Branches (see Project): another version of the arrangement. Switching is quiet (the master ducks for a moment) and clears the undo history.
    juce::Uuid createBranch (const juce::String& name);   // a copy of this one, and you are in it
    bool switchBranch (const juce::Uuid& id);
    bool mergeBranch (const juce::Uuid& branch, const juce::Uuid& track, int parts);   // Project::MergePart bits; one undo step
    static juce::StringArray factoryTemplates();   // the voice chains that come with Redwing
    void addFactoryTemplate (const juce::String& name);
    void smartTempo();              // finds the tempo of the selected audio clip; the project tempo (or its tempo map) can follow it
    void autoStretchSelected();    // stretch markers that put the beats of the selected audio clips on the grid
    void renderStretchesNow();      // makes every stretched sound that is still missing, and waits (before an export)
    void deleteTrack (const juce::Uuid& trackId, bool withContents = false);   // undoable (Ctrl+Z); keeps the plugin states
    void deleteTracks (const std::vector<juce::Uuid>& trackIds, bool withContents = false);   // all in one undo step
    std::vector<juce::Uuid> duplicateTracks (const std::vector<juce::Uuid>& trackIds);   // copies with clips, plugins and envelopes, right after the last of them (a folder takes the tracks inside it); one undo step; returns the copies

    // Sessions
    void newSession();
    bool openSession (const juce::File& projectFile);   // a session.redwing, or a .redwingz package (unpacked into a new session folder first)
    // Packs the session (settings, plugin states and all the media) into one .redwingz file; returns an error text, empty when done
    juce::String savePackage (const juce::File& dest);
    void saveNow();
    juce::StringArray recentSessions();   // session files, the newest first, only those that still exist
    void rememberSession();                     // sets the last session and puts a saved one at the head of the recent list
    // A copy of the session in another folder, which becomes the open one; an unsaved session leaves /tmp. An error text, empty when done.
    juce::String saveAs (const juce::File& folder);
    void discardUntitled();   // deletes the unsaved session and starts an empty one
    // Renders part of the project (or each track) to .wav, .flac or .mp3 (the extension decides); done gets an error text when it failed
    struct RenderSettings
    {
        double start = 0.0, end = 0.0;   // seconds; end 0 is the end of the project
        double sampleRate = 0.0;         // 0: as the audio device
        int bits = 24;                   // 16, 24 or 32 (float; a .flac gets 24); a .mp3 ignores it
        bool stems = false;              // one file per track instead of the mix
    };
    void renderMix (const juce::File& out, const RenderSettings&, std::function<void (bool ok, float peak, const juce::String& error)> done);

    // Scans the plugin folders with a progress window; returns a one-line result
    juce::String scanPlugins();
    void savePluginFolders();
    void saveSessionsRoot();

private:
    bool splitOne (const juce::Uuid& clip, double time, juce::Uuid& created);   // cuts one clip in two; the new right half is returned
    juce::String renderSubproject (Engine&, Project&);   // the project given is the subproject; it is saved too
    void reportOldSubprojects() const;                   // tells which subprojects were changed but not rendered since
    std::pair<juce::File, double> songPosition;          // where the song stood when a subproject of it was opened
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void structureChanged() override { dirty = true; }
    void clipsChanged() override { dirty = true; scheduleStretch (400); }
    void mixChanged() override { dirty = true; }
    void settingsChanged() override { dirty = true; }
    void automationChanged() override { dirty = true; syncWatchers(); }

    // A clip with stretch markers plays a rendered copy (Project::stretchFile); it is made in the background shortly after an edit
    void scheduleStretch (int delayMs);
    void renderStretches (bool wait);
    juce::ThreadPool stretchPool { 1 };
    juce::ThreadPool mlPool { 1 };   // audio to MIDI
    bool downloadingStemModel = false;
    std::set<juce::String> stretchBusy;   // files being rendered
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    int stretchGeneration = 0;

    struct WriterState
    {
        bool active = false, latched = false, gesture = false;
        double lastTime = -1.0, lastValue = 0.0;
        juce::uint32 lastMove = 0;   // when a plugin control last moved (plugins without gestures)
    };
    class SlotWatcher;
    std::map<juce::String, WriterState> writers;                 // track id + "|" + target
    std::map<juce::String, std::unique_ptr<SlotWatcher>> watchers;   // plugin slot id: hears the plugin's own controls move
    struct Poller : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    } poller;
    int pollCount = 0;
    void pollAutomation();
    void holdWrittenParams();   // tells the engine which plugin parameters are being written
    void syncWatchers();
    double controlValue (const Track&, const juce::String& target) const;
    void writeAutomationPoint (Track&, const juce::String& target, double time, double value, WriterState&, bool force);
    void paramMoved (const juce::Uuid& track, const juce::Uuid& slot, int index);
    void paramGesture (const juce::Uuid& track, const juce::Uuid& slot, int index, bool down);

    bool dirty = false;
    std::vector<std::pair<juce::Uuid, Clip>> clipboard;   // source track id, clip
    void pasteRazor (double atTime);
    RazorArea clipboardArea;   // where the clipboard was copied from, when that was a razor area
};
}
