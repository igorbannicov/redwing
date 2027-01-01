#pragma once

#include <optional>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace daw
{
// A MIDI note inside a clip; times are seconds from the clip's start
// How a guitarist plays a note, from a tab file: what Guitar Pro calls the effects of a note. They are kept for the tab view and for writing a
// tab back; `effects::realize` (Effects.h) turns them into what the instrument plays (pitch bend, overlaps, shorter notes, repeated notes).
struct NoteFx
{
    enum : uint32_t
    {
        hopo = 1u << 0,           // a hammer-on or pull-off to the next note on the string
        slideShift = 1u << 1,     // slides to the next note and picks it
        slideLegato = 1u << 2,    // slides to the next note without picking it
        slideOutDown = 1u << 3,
        slideOutUp = 1u << 4,
        slideInBelow = 1u << 5,
        slideInAbove = 1u << 6,
        palmMute = 1u << 7,
        dead = 1u << 8,           // a muted note: x
        ghost = 1u << 9,          // played softly, in brackets
        staccato = 1u << 10,
        letRing = 1u << 11,
        vibrato = 1u << 12,
        wideVibrato = 1u << 13,
        harmonic = 1u << 14,      // see harmonicKind
        tremoloPicking = 1u << 15, // picked over and over; the speed is in `speed`
        accent = 1u << 16,
        heavyAccent = 1u << 17,
        tapped = 1u << 18,
        slap = 1u << 19,
        pop = 1u << 20,
        trill = 1u << 21,         // alternates with the note `trillFret` of its string, `speed` is how fast
        grace = 1u << 22,         // a grace note: a short note just before the beat
        strokeUp = 1u << 23,      // the notes of a chord are played one after the other, from the highest string
        strokeDown = 1u << 24,    // ... from the lowest; `strokeSpeed` is the gap
        fadeIn = 1u << 25
    };
    enum Harmonic : uint8_t { none = 0, natural, artificial, tappedH, pinch, semi };

    uint32_t flags = 0;
    uint8_t harmonicKind = 0;   // Harmonic
    uint8_t speed = 0;          // tremolo picking and trill: the note value of one stroke as a denominator (8, 16, 32)
    uint8_t strokeSpeed = 0;    // the gap between the notes of a stroke, as a note value denominator (8 .. 128)
    int8_t trillFret = 0;
    uint8_t bendCount = 0;      // a bend (or the tremolo bar of the beat): up to 6 points, the position along the note 0..12, the value in quarter tones
    int8_t bendPos[6] = {};
    int8_t bendVal[6] = {};

    bool has (uint32_t f) const { return (flags & f) != 0; }
    bool any() const { return flags != 0 || bendCount != 0; }
};

struct Note
{
    double start = 0.0, length = 0.25;
    int note = 60, velocity = 100;
    int shape = 0;   // how the piano roll draws it: 0 rectangle, 1 triangle, 2 diamond (a look only, for telling drum hits apart)
    int string = 0, fret = 0;   // where a guitarist plays it, from a tab file: the string (1 is the lowest of the track's tuning; 0: not set, the tab view finds one) and the fret
    NoteFx fx;
};

// A stretch marker: the sound at src seconds in the file plays pos seconds after the start of the clip. Between two markers the
// audio is stretched (pitch kept) so that it fits; after the last one it plays at its own speed.
struct StretchMarker
{
    double src = 0.0, pos = 0.0;
};

// One sung or played note of a recording in the pitch editor: the sound from start to end (seconds in the file), found at pitch
// midi (a fractional MIDI note). It can be moved in pitch (its length stays), made louder or softer, have its vibrato scaled
// (1 = as sung, 0 = flat, 2 = twice as deep), its loudness wobble (tremolo, same scale), its slow pitch drift taken out (0..1), glide
// into it from the note before (seconds) or be deleted (silence). A clip keeps the whole list once the notes were edited. Moving a
// note in time is done with the clip's stretch markers.
struct NoteEdit
{
    double start = 0.0, end = 0.0;
    float midi = 0.0f;
    double semitones = 0.0, gainDb = 0.0, vibrato = 1.0, tremolo = 1.0, drift = 0.0, glide = 0.0;
    bool deleted = false;

    bool active() const
    {
        return deleted || std::abs (semitones) > 1.0e-6 || std::abs (gainDb) > 1.0e-6 || std::abs (vibrato - 1.0) > 1.0e-6
               || std::abs (tremolo - 1.0) > 1.0e-6 || drift > 1.0e-6 || glide > 1.0e-3;
    }
};

// An audio clip's source: the file and where in it the clip begins
struct Take
{
    juce::File file;
    double offset = 0.0;
    std::vector<StretchMarker> stretch;
    double pitch = 0.0;
    std::vector<NoteEdit> edits;
};

// A MIDI controller change inside a clip (seconds from its start). controller 0..127 is a control change (value 0..127),
// controller 128 is the pitch bend (value 0..16383, 8192 is the middle)
struct CcEvent
{
    double time = 0.0;
    int controller = 1, value = 0;
    static constexpr int pitchBend = 128;
};

// One bell filter of a track's (or the master's) EQ: the mix doctor cuts a band with it. Up to maxEqBands of them.
struct EqBand
{
    float freq = 1000.0f, gainDb = 0.0f, q = 1.0f;
};
constexpr int maxEqBands = 6;

// A chord written over a clip: from src to srcEnd seconds of that file, so moving, trimming and splitting keep it in place
// (MIDI: no file, seconds of the clip plus its offset)
struct ChordMark
{
    juce::File file;
    double src = 0.0, srcEnd = 0.0;
    juce::String name;
};

struct PluginSlot
{
    juce::Uuid id;
    juce::PluginDescription desc;
    juce::MemoryBlock state;   // saved with the project; refreshed from the live plugin before saving
    bool bypassed = false;
    std::vector<std::pair<juce::String, float>> initial;   // parameters (name, value) to set while there is no state yet; not saved
};

struct Clip
{
    enum class Type { audio, midi };

    Type type = Type::audio;
    juce::Uuid id;
    juce::String name;
    double start = 0.0;    // on the timeline, seconds
    double length = 1.0;   // seconds
    double offset = 0.0;   // audio: where in the file the clip begins, seconds
    float gain = 1.0f;
    double fadeIn = 0.003, fadeOut = 0.003;
    int fadeInShape = 0, fadeOutShape = 0;            // see Fade.h
    bool fadeInLowPass = false, fadeOutLowPass = false;   // the fade also closes a low-pass filter
    juce::File file;               // audio
    std::vector<Note> notes;       // midi
    std::vector<CcEvent> cc;       // midi: controllers and pitch bend, in time order
    std::vector<Take> takes;       // audio: the other takes, "Next take" swaps one in
    std::vector<StretchMarker> stretch;   // audio: in time order (pos and src both rise)
    double pitch = 0.0;                   // audio: semitones, the length stays
    std::vector<NoteEdit> edits;        // audio: the notes of the pitch editor with their edits, in time order, not overlapping
    std::vector<ChordMark> chords;        // see Chords.h
    bool showChords = false;              // midi: the chords are read from its notes (until one is edited by hand)
    bool processed() const { return ! stretch.empty() || std::any_of (edits.begin(), edits.end(), [] (auto& n) { return n.active(); }) || std::abs (pitch) > 1.0e-6; }   // plays a rendered copy (Project::stretchFile)

    // Looping, as Reaper's "loop source": a clip pulled out past the end of what it holds repeats it.
    // Audio: loopLength > 0 means the file repeats from its start (the clip is then not stretched or pitched).
    // MIDI: the notes that begin in [loopOrigin, loopOrigin + loopLength) (clip seconds) repeat every loopLength seconds.
    double loopLength = 0.0, loopOrigin = 0.0;
    bool audioLoops() const { return type == Type::audio && loopLength > 0.0 && ! processed(); }
    std::vector<Note> repeatedNotes() const;       // MIDI: the copies of the pattern after the first, inside the clip (not stored in notes)
    std::vector<CcEvent> repeatedCc() const;
    void bakeLoop();                               // MIDI: the copies become real notes, the clip stops looping

    // Audio: the clip's own plugins, between its gain and fades and the track's chain. Every clip has its own instances, so a copy needs renew()
    std::vector<PluginSlot> plugins;
    void renew()   // new ids, for a copy
    {
        id = juce::Uuid();
        for (auto& s : plugins)
            s.id = juce::Uuid();
    }

    double end() const { return start + length; }
    double sourceAt (double pos) const;
    double posAt (double src) const;      // audio: where in the clip (seconds after its start) the sound at src seconds of the file plays   // audio: seconds in the file that play pos seconds after the clip start
    void trimStart (double d);            // audio: the start moves d seconds later (earlier when negative); offset and markers follow
};

// Where a track's sound goes: the master, another track (a bus or group), or a pair of device output channels
struct Output
{
    enum class Kind { master, track, hardware, none };   // none: the track plays nowhere (its sends may still go somewhere)

    Kind kind = Kind::master;
    juce::Uuid track;   // Kind::track
    int channel = 0;    // Kind::hardware: first of two active device output channels
};

// One more device input recorded on the same track (the track's own inputChannel/inputStereo is the first). All of them are summed:
// a mono one plays on both sides of a stereo take, the take is stereo when any of them is.
struct InputTap
{
    int channel = 0;
    bool stereo = false;   // channels channel and channel + 1
};
constexpr int maxInputTaps = 8;   // the track's own input and up to seven more

// A copy of a track's sound sent somewhere: another track (its input, or its sidechain input), the master, or device outputs
struct Send
{
    enum class To { track, master, hardware };

    juce::Uuid id, dest;   // dest: the track, when to == track
    float db = 0.0f;
    bool preFader = false, mute = false;
    To to = To::track;
    int toChannel = 0;     // hardware: the first device output channel; track: 0 its input, 2 its sidechain input
    int srcBus = 0;        // 0: the track's own sound; b: the extra output b of its instrument plugin
    int mono = 0;          // 0 stereo; 1 only the left channel, 2 only the right (to a hardware output: one channel; elsewhere: both sides)
    float pan = 0.0f;      // -1..1, stereo copies and mono ones going to a track or the master
};

// A point of an automation envelope. shape is how the value gets to the next point: 0 straight, 1 jumps there at once (square),
// 2 smooth (slow start and end)
struct EnvPoint
{
    double time = 0.0, value = 0.0;   // seconds; the value in the units of the envelope
    int shape = 0;
};

// An automation envelope of a track, as in Reaper. It drives one thing while the project plays: the volume (dB, added to the
// fader), the pan (-1..1, added to the pan knob), the mute (0 or 1, above half mutes) or one parameter of a plugin of the track
// (0..1, as the plugin reports it). An envelope without points does nothing.
struct Envelope
{
    juce::Uuid id;
    juce::String target;   // "volume", "pan", "mute" or "plugin:<slot id>:<parameter index>"
    juce::String name;
    std::vector<EnvPoint> points;   // in time order
    bool shown = true;               // its lane is open under the track
    int height = 0;                  // the height of its lane in pixels; 0 is the usual one

    bool isParam() const { return target.startsWith ("plugin:"); }
    double minValue() const { return target == "volume" ? -60.0 : target == "pan" ? -1.0 : 0.0; }
    double maxValue() const { return target == "volume" ? 12.0 : 1.0; }
    double neutral() const { return target == "volume" || target == "pan" || target == "mute" ? 0.0 : 0.5; }
    double valueAt (double t) const;   // neutral() when there are no points
};

// A low frequency oscillator on one thing of a track, as Reaper's parameter modulation: it moves the volume (dB, added to the
// fader), the pan (added to the knob) or one parameter of a plugin of the track (around a centre, 0..1) all the time the project
// plays. It runs in seconds (rate in Hz) or in beats (sync: rate is the beats of one cycle), so it needs no envelope.
struct Modulator
{
    juce::Uuid id;
    juce::String target;   // "volume", "pan" or "plugin:<slot id>:<parameter index>"
    juce::String name;
    int shape = 0;         // 0 sine, 1 triangle, 2 saw, 3 square, 4 sample and hold
    bool on = true, sync = false;
    double rate = 1.0;     // Hz, or beats per cycle when sync
    double depth = 0.0;    // dB for the volume, -1..1 units for the pan, 0..1 of the range for a parameter
    double center = 0.5;   // a parameter: the value the wave moves around
    double phase = 0.0;    // 0..1 of a cycle
    // Instead of the wave, the loudness of another track moves it: depth * level (0 silent .. 1 at 0 dB, 60 dB range), added to
    // the centre of a parameter, to the fader (dB) or to the pan knob. invert turns it round (ducking); attack and release smooth it.
    juce::String source;   // the id of that track; empty: the wave
    bool invert = false;
    double attack = 10.0, release = 150.0;   // ms

    bool isParam() const { return target.startsWith ("plugin:"); }
    double maxDepth() const { return target == "volume" ? 24.0 : 1.0; }
    double minRate() const { return sync ? 0.0625 : 0.01; }
    double maxRate() const { return sync ? 64.0 : 50.0; }
    double wave (double cycles) const;   // -1..1 at this many cycles (the phase is added here)
    double valueAt (double cycles) const;   // what is applied: dB, pan offset or the parameter value
    double fromLevel (double level) const;   // the same, for a source track's smoothed level 0..1
};

// One kind of track, as in Reaper: it holds audio and MIDI clips, a plugin chain, and records from an audio input or from MIDI
struct Track
{
    enum class Input { audio, midi };

    Input input = Input::audio;   // what recording captures on this track
    juce::Uuid id;
    juce::String name;
    juce::Colour colour;
    float volumeDb = 0.0f;
    float pan = 0.0f;   // -1 .. 1
    bool mute = false, solo = false, armed = false;
    // How the track follows and records its automation: 0 Trim/Read (the envelopes are added to the fader and knob), 1 Read
    // (the envelopes drive the volume and pan), 2 Touch (a moved control writes while it is held), 3 Latch (from the first
    // touch to the stop), 4 Write (every shown envelope writes all the time). 1..4 are absolute: the fader is overridden.
    int autoMode = 0;
    int editGroup = 0;          // tracks with the same number (above 0) are edited together: see AppState::groupClips
    std::vector<int> tuning;    // MIDI notes of the open strings of a stringed instrument, lowest first, for the tab view (empty: guitar, E A D G B E)
    int inputChannel = 0;       // audio input: first device channel
    bool inputStereo = false;   // audio input: record channels inputChannel and inputChannel + 1
    std::vector<InputTap> moreInputs;   // audio: further device inputs summed into the take (up to maxInputTaps - 1)
    bool inputPatched = false;  // the rack shows the input as a cable even when the track is not armed (saved; armed is not)
    Output out;
    std::vector<Send> sends;
    // The track also plays one extra output of another track's instrument (fedBus 1 is its second output); null: none
    juce::Uuid fedBy = juce::Uuid::null();
    int fedBus = 0;
    juce::Uuid parent = juce::Uuid::null();   // the folder track this track is inside (its children follow it in the track list)
    bool collapsed = false;                   // folder: the tracks inside are hidden
    bool halfFolded = false;                  // folder: the tracks inside are shown at half height
    bool unfolding = false;                   // folder at half height: the next click opens it rather than closes (not saved)
    // The folder's chevron: open, half height, closed, half height, open
    void clickFold()
    {
        if (halfFolded)
        {
            halfFolded = false;
            collapsed = ! unfolding;
        }
        else
        {
            unfolding = collapsed;
            halfFolded = true;
            collapsed = false;
        }
    }
    // Freeze: the track as it sounds before its fader (clips and plugins) rendered to a file; it plays that instead, and its
    // plugins are bypassed, until it is unfrozen. The clips are kept.
    bool frozen = false;
    juce::File frozenFile;
    double frozenLength = 0.0;
    int height = 0;                           // of its lane in the timeline, pixels; 0 is the common one
    bool takeLanes = false;                   // the other takes of the clips are shown in lanes under the track
    std::vector<Clip> clips;
    std::vector<PluginSlot> plugins;
    std::vector<Envelope> envelopes;
    std::vector<Modulator> modulators;
    std::vector<EqBand> eq;                   // built-in bell cuts before the fader (mix doctor)
};

// A marker on the ruler, or a region (a marker with an end): for finding places and for choosing what to render
struct Marker
{
    juce::Uuid id;
    double time = 0.0, end = 0.0;   // seconds; end above time makes it a region
    juce::String name;
    bool isRegion() const { return end > time; }
};

// A change of tempo and time signature somewhere in the project (the project's own bpm and time signature hold from time 0).
// The bar lines are counted from it: a marker starts a new bar.
struct TempoMarker
{
    double time = 0.0;   // seconds
    double bpm = 120.0;
    int num = 4, den = 4;
    bool glide = false;    // the tempo before it moves to this one beat by beat, from the previous change (or the start) up to here
    juce::String groups {};   // accents inside the bars from here on, "3+2+2"; empty: as the project says (clickGroups)
};

// A stretch of the project with one tempo and time signature. A gradual change is a row of them, one per beat
struct TempoSegment
{
    double start = 0.0, end = 1.0e12;   // seconds
    double bpm = 120.0;
    int num = 4, den = 4;
    juce::int64 firstBar = 0;   // bar number (from 0) of its first bar
    int firstBeat = 0;          // the beat of that bar it begins on: not 0 only inside a gradual change
    bool glide = false;         // one beat of a gradual change
    bool joined = false;        // it goes on from the one before: no tempo change was put here
    juce::String groups {};     // its own accents inside the bar, see TempoMarker

    double secondsPerBeat() const { return 60.0 / bpm * 4.0 / (double) den; }
    double secondsPerBar() const { return secondsPerBeat() * (double) num; }
    double barOrigin() const { return start - (double) firstBeat * secondsPerBeat(); }   // where its first bar would begin at this tempo
};

// The signatures the menus offer (the second one too)
inline const std::vector<std::pair<int, int>>& commonSignatures()
{
    static const std::vector<std::pair<int, int>> list { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 2, 2 }, { 3, 2 },
                                                         { 3, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 } };
    return list;
}

class Project
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void structureChanged() {}   // tracks or plugins added/removed/reordered
        virtual void clipsChanged() {}       // clips added/removed/edited
        virtual void mixChanged() {}         // volume, pan, mute, solo, arm, input
        virtual void settingsChanged() {}    // tempo, loop, snap, grid, metronome, monitor
        virtual void foldersChanged() {}     // a folder was opened or closed
        virtual void automationChanged() {}  // an envelope was added, removed or edited
    };

    juce::File folder;
    juce::String name { "Untitled" };
    double bpm = 120.0;                  // quarter notes per minute
    int timeSigNum = 4, timeSigDen = 4;   // beats per bar, and the note value of a beat (1, 2, 4, 8, 16)
    juce::String startGroups;             // accents inside the bar from time 0 to the first change, see TempoMarker
    float masterDb = 0.0f;
    std::vector<EqBand> masterEq;
    int masterOut = 0;                   // first of the two device output channels the master plays on
    std::map<juce::String, juce::Point<int>> routingLayout;   // places of the rack's modules the user moved (key: track id, "master", ...)
    std::vector<Send> masterSends;       // more places the master plays on: device outputs (to == hardware) or tracks (to == track, dest)
    bool loopOn = false;
    double loopStart = 0.0, loopEnd = 0.0;   // loopEnd <= loopStart: no region, the whole project loops
    bool punchOn = false;                    // recording writes only inside the time selection (punchStart..punchEnd); the rest just plays
    double punchStart = 0.0, punchEnd = 0.0;
    bool snap = true, metronome = false, monitor = true;
    int gridDiv = 0;                     // timeline grid as 1/gridDiv of a whole note (2..64); 0 = follows the zoom
    int polyNum = 0, polyDen = 4;        // a second time signature laid over the first, at the same tempo (4/4 over 7/8); polyNum 0 = off
    bool clipSpectrum = false;           // audio clips show their spectrogram instead of the waveform
    bool showMasterTrack = false;        // the master channel (volume, plugins) pinned under the timeline ruler
    int rippleMode = 0;                  // 0 off; 1 deleting or shortening a clip pulls the later clips of its track back; 2 all tracks
    int countInBars = 0;                 // recording starts after this many bars of clicks (0 = at once)
    int clickSound = 0;                  // 0 beep, 1 short click
    float clickDb = -9.0f;
    bool clickAccent = true;             // a higher click on the first beat of a bar
    int clickOut = -1;                   // the first device output of the click's own pair; -1: with the master
    bool clickPoly = false;              // the beats of the second time signature are heard too
    juce::String clickGroups;            // accents inside the bar, "2+2+3, 3+2": the first one that fills a bar of the signature is used
    juce::String clickPolyGroups;        // the same for the second time signature
    juce::uint32 accentMask (int beats, const juce::String& own = {}) const;   // the beats (bit 1: the second) of a bar of so many beats that begin a group. own: goes before clickGroups if it fills the bar
    static std::optional<juce::uint32> beatGroups (const juce::String& groups, int beats);   // none: no group in the list fills a bar of so many beats
    std::vector<TempoMarker> tempoMarkers;   // changes after time 0, in time order
    std::vector<Marker> markers;             // in time order

    std::vector<TempoSegment> tempoSegments() const;   // always at least one
    TempoSegment tempoAt (double seconds) const;
    double nearestBarLine (double seconds) const;
    // From t0 to t1 (bar lines, one tempo between them) the tempo moves to newBpm and stays there. The bars keep their number, so
    // what follows shifts. clips: 0 stay where they are, 1 keep their bars and beats, 2 also stretch the audio. False: not possible there
    bool glideTempo (double t0, double t1, double newBpm, int clips);
    // Moves the note starts of a MIDI clip toward a grid (gridBeats: 1 = a beat). strength 0..1 is how far (1 snaps onto it);
    // swing 0.5..0.75 is where the second note of each pair of grid steps sits in the pair (0.5 straight, 0.667 triplet feel);
    // lengths: also round the lengths. only: indices of the notes to move (null: all)
    void quantizeNotes (Clip& c, double gridBeats, double strength, double swing, bool lengths, const std::set<int>* only = nullptr) const;
    // The tempo from t0 to t1 (1e12: to the end) is about to change by factor (old bpm / new bpm; above 1 is slower): what comes
    // after t0 moves with it, keeping its bars and beats. MIDI clips are scaled; audio clips only move, or with stretchAudio are
    // also stretched (stretch markers) to keep their length in bars. No checkpoint.
    void followTempo (double t0, double t1, double factor, bool stretchAudio);
    // The tempo at the start, as the toolbar sets it: clips up to the first tempo change keep their bars, audio is stretched. One undo step.
    void setStartTempo (double newBpm);
    // Ripple editing: the clips of the track (or of every track, in mode 2) that start at or after from move by delta seconds
    void ripple (const juce::Uuid& track, double from, double delta, const std::vector<juce::Uuid>& except = {});

    std::vector<std::unique_ptr<Track>> tracks;
    juce::ListenerList<Listener> listeners;

    Project();

    // The master channel's plugin chain is the plugins of a hidden track that findTrack (masterTrackId()) returns, so the plugin
    // menus and windows work on it like on any track. It is not in `tracks`.
    static const juce::Uuid& masterTrackId() { static const juce::Uuid id ("0000000000000000000000000000fa11"); return id; }
    mutable Track masterTrack;
    Track* findTrack (const juce::Uuid& id) const;
    Clip* findClip (const juce::Uuid& id, Track** owner = nullptr) const;
    // A plugin chain belongs to a track, the master or an audio clip, and is named by the id of its owner
    std::vector<PluginSlot>* findChain (const juce::Uuid& owner) const;
    juce::String chainName (const juce::Uuid& owner) const;
    bool chainLocked (const juce::Uuid& owner) const;   // on a frozen track
    void eachChain (const std::function<void (std::vector<PluginSlot>&)>& use) const;   // every chain of the current branch
    std::function<void()> syncClipPlugins;   // set by the engine: the live states go into the clips, as undo keeps the clips with their plugins

    Track& addTrack();
    void removeTrack (const juce::Uuid& id, bool withContents = false, bool undoStep = true);   // a folder: also the tracks inside it
    // True when a track can send or output to another (or to masterTrackId()) without making a loop.
    // ignoreMainOutput: as if `to` did not play into the master (it is about to be taken off it)
    bool canRoute (const juce::Uuid& from, const juce::Uuid& to, bool ignoreMainOutput = false) const;
    // The master also plays on a track (send.dest; its input, or its plugins' sidechain). A track that plays into the master
    // is taken off it first. The checkpoint is the caller's; false when it would make a loop or the send is there already
    bool canFeedFromMaster (const juce::Uuid& dest, bool sidechain) const;
    bool feedFromMaster (const Send& send);
    // Folders (as in Reaper): a folder is a track with other tracks inside it. The tracks inside follow it in the list, play
    // through it (their output is the folder, so its fader, plugins, mute and solo act on all of them) and can be hidden.
    int depth (const Track&) const;
    bool isInside (const Track&, const juce::Uuid& folder) const;   // the folder is somewhere above the track
    bool isFolder (const juce::Uuid&) const;
    bool hiddenByFolder (const Track&) const;                       // inside a closed folder
    bool halvedByFolder (const Track&) const;                       // inside a half folded folder
    int visibleRow (int index) const;                               // row of a track in the lists, -1 when hidden
    int visibleCount() const;
    int trackAtRow (int row) const;
    // Moves the track (with the tracks inside it) into a folder (at its end), or out of its folder when the folder is null.
    // No checkpoint.
    void setFolder (const juce::Uuid& id, const juce::Uuid& folder);
    // Moves the track (with the tracks inside it) next to another track, into that track's folder. No checkpoint.
    void moveBeside (const juce::Uuid& id, const juce::Uuid& target, bool after);
    // Drag and drop routing: a send from one track to another, or an output to a track (a null target is the master).
    // False when it would make a loop or already exists.
    bool addSend (const juce::Uuid& from, const juce::Uuid& to);
    bool routeOutput (const juce::Uuid& from, const juce::Uuid& to);
    Track& addTrackInFolder (const juce::Uuid& folder);
    // A new track beside the source that plays output `bus` (from 1) of the source's instrument
    Track& addOutputTrack (const juce::Uuid& source, int bus, const juce::String& name);
    // The same for a track that is already there; a null source takes the output away. False if it would make a loop.
    bool setOutputFeed (const juce::Uuid& trackId, const juce::Uuid& source, int bus);
    Track& addDrumKit();   // a "Drums" folder with a track for every drum of a multitrack kit (one undo step); returns the folder

    void moveClipToTrack (const juce::Uuid& clipId, const juce::Uuid& trackId);

    double length() const;   // end of the last clip, seconds
    double secondsPerBeat() const { return 60.0 / bpm * 4.0 / (double) timeSigDen; }   // a beat is 1/timeSigDen of a whole note
    double secondsPerBar() const { return secondsPerBeat() * (double) timeSigNum; }
    // The second signature: a beat of it at the tempo of a segment (0 when it is off); its bars run from the start of the segment
    double polyBeat (const TempoSegment& s) const { return polyNum > 0 ? 60.0 / s.bpm * 4.0 / (double) polyDen : 0.0; }
    static bool isGridDiv (int d) { return d == 0 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32 || d == 64; }

    // Undo/redo of the arrangement: clip edits and adding/removing tracks (a removed track comes back with its clips, mix settings
    // and plugins). Call checkpoint() before changing something; withPluginStates also keeps the plugin states in the snapshot
    // (needed when a track is removed; the engine must have synced them into the slots first).
    void checkpoint (bool withPluginStates = false, bool withMix = false, bool withChains = false, bool withRouting = false);
    void discardCheckpoint() { if (! undoStack.empty()) undoStack.pop_back(); }   // the last checkpoint was not needed after all
    // Branches: other versions of the arrangement (tracks with their clips, plugins and mix, markers, tempo) inside one session; the
    // media files are shared. Empty until the first one is made; then the list holds the current branch too (its data is stale until
    // you leave it). The master channel and the loop stay as they are. Switching clears the undo history.
    struct Branch { juce::Uuid id; juce::String name; juce::var data; };
    std::vector<Branch> branches;
    juce::Uuid currentBranch;
    enum MergePart { mergeClips = 1, mergeChain = 2, mergeMix = 4 };
    juce::Uuid createBranch (const juce::String& newName);   // a copy of the current one, which you are now in; call syncPluginStates first
    bool switchBranch (const juce::Uuid& id);                // call syncPluginStates first
    bool renameBranch (const juce::Uuid& id, const juce::String& newName);
    bool deleteBranch (const juce::Uuid& id);                // not the current one; the last other one left turns the list off
    bool mergeFromBranch (const juce::Uuid& branch, const juce::Uuid& track, int parts);   // MergePart bits; one undo step
    std::set<juce::String> branchSlotIds() const;            // plugin slots of the other branches, so the engine keeps them loaded
    bool undo();
    bool redo();

    juce::File mediaFolder() const { return folder.getChildFile ("Media"); }
    // Where the stretched audio of a clip with markers is kept once it has been rendered (it is made again when it is missing)
    juce::File stretchFile (const Clip&) const;
    // A subproject is tracks moved into a session of their own, Subprojects/<name>; here they play as a clip of its render.wav
    juce::File subprojectsFolder() const { return folder.getChildFile ("Subprojects"); }
    juce::File subprojectOf (const Clip&) const;   // the session behind such a clip, no file for any other clip
    juce::File parentSession() const;              // the song's session when this one is a subproject, else no file
    juce::File projectFile() const { return folder.getChildFile ("session.redwing"); }

    juce::var toVar() const;
    bool fromVar (const juce::var& v);
    bool save() const;
    bool load (const juce::File& projectFile);
    // One .redwingz file (a zip) with the session file and all the media. unpackPackage makes a new session folder and returns
    // its session.redwing (a file that does not exist when it failed).
    juce::String savePackage (const juce::File& dest) const;   // an error text, empty when done
    static juce::File unpackPackage (const juce::File& package);
    void reset (const juce::File& newFolder);
    // Gives the session a human name: its folder goes under sessionsRoot() by that name, adding " (2)" etc. on a clash (a saved
    // session is moved, an unsaved one is copied). False (no change) on an empty name or if the folder couldn't be moved.
    bool rename (const juce::String& newName);
    // Copies the session folder to another (new or empty) one, goes on there and saves; the old folder stays.
    bool saveAs (const juce::File& target);
    // A session that was never saved lives under unsavedRoot() (/tmp), not among the user's sessions
    bool isUntitled() const { return folder.isAChildOf (unsavedRoot()); }
    static juce::File unsavedRoot();

    static juce::File newSessionFolder();
    static juce::File& sessionsRoot();   // where new sessions are created
    static juce::Colour trackColour (int index);

    std::function<void (const juce::Uuid&)> trackWillBeRemoved;   // so the UI can close the plugin windows of the track

    static double backupIntervalSeconds;   // a session backup is made at most this often when saving
    static int backupsKept;                // the newest backups kept in the session's Backups folder
    static int undoDepth;                  // the undo steps kept

    void sendStructure() { listeners.call (&Listener::structureChanged); }
    void sendClips() { listeners.call (&Listener::clipsChanged); }
    void sendMix() { listeners.call (&Listener::mixChanged); }
    void sendSettings() { listeners.call (&Listener::settingsChanged); }
    void sendFolders() { listeners.call (&Listener::foldersChanged); }
    void sendAutomation() { listeners.call (&Listener::automationChanged); }

private:
    void moveTrack (const juce::Uuid& id, const juce::Uuid& folder, const juce::Uuid& target, bool after);

    struct Snapshot
    {
        std::vector<Track> tracks;
        std::vector<TempoMarker> tempoMarkers;   // the tempo map and the markers come back with undo too
        std::vector<Marker> markers;
        double bpm = 120.0, loopStart = 0.0, loopEnd = 0.0;
        int num = 4, den = 4;
        juce::String startGroups;
        // Only when the checkpoint asked for it (the mix doctor): the faders, pans and EQ cuts, and the master's. Other undo steps leave
        // the mix as it is now.
        bool mix = false;
        bool chains = false;   // the plugin chains come back too (a plugin was moved or copied)
        std::vector<PluginSlot> masterPlugins;
        struct MixValues { juce::Uuid track; float volumeDb = 0.0f, pan = 0.0f; std::vector<EqBand> eq; };
        std::vector<MixValues> mixTracks;
        float masterDb = 0.0f;
        std::vector<EqBand> masterEq;
        // Only when the checkpoint asked for it (a routing change): outputs, sends, instrument feeds and recording inputs of the tracks,
        // and the master's own sends. Other undo steps leave the routing as it is now.
        bool routing = false;
        struct Route
        {
            juce::Uuid track;
            Output out;
            std::vector<Send> sends;
            juce::Uuid fedBy;
            int fedBus = 0;
            Track::Input input = Track::Input::audio;
            int inputChannel = 0;
            bool inputStereo = false, armed = false, inputPatched = false;
            std::vector<InputTap> moreInputs;
        };
        std::vector<Route> routes;
        std::vector<Send> masterSends;
        int masterOut = 0;
    };
    juce::var arrangementVar() const;   // toVar() without the branches
    void applyArrangement (const juce::var&);
    void relocate (const juce::File& newFolder);   // the folder changed: every file inside the old one follows
    Snapshot capture (bool withPluginStates, bool withMix = false, bool withChains = false, bool withRouting = false) const;
    void restore (const Snapshot&);

    std::vector<Snapshot> undoStack, redoStack;
};
}
