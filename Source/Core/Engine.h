#pragma once

#include "Click.h"
#include "GraphRunner.h"
#include "HardwareInsert.h"
#include "Media.h"
#include "Model.h"
#include "Nodes.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <set>

namespace daw
{
// The automation envelopes as the audio thread reads them
struct AutoRT
{
    struct Lane
    {
        int kind = 0;   // 0 volume, 1 pan, 2 mute, 3 plugin parameter
        Envelope env;
        juce::AudioProcessorGraph::Node::Ptr plugin;   // kind 3: keeps the plugin alive while this is in use
        int paramIndex = 0;
    };
    struct TrackAuto
    {
        juce::AudioProcessorGraph::Node::Ptr strip;
        bool absolute = false;   // the track's automation mode replaces the fader and the pan knob
        std::vector<Lane> lanes;
    };
    std::vector<TrackAuto> tracks;
};

class Engine : public juce::AudioIODeviceCallback,
               private juce::AudioProcessorListener,
               private juce::AsyncUpdater,
               public juce::AudioPlayHead,
               public juce::MidiInputCallback,
               private Project::Listener,
               private juce::Timer
{
public:
    Engine (Project&, juce::AudioPluginFormatManager&, MediaPool&, const juce::KnownPluginList* = nullptr);   // the list: see setKnownPlugins; needed here when the project already has plugins
    ~Engine() override;

    juce::AudioDeviceManager deviceManager;

    // Opens the audio device (48 kHz preferred) and starts the engine; returns an error text or empty
    juce::String start (const juce::XmlElement* savedDeviceState);

    // Transport
    void togglePlay();
    void stop();
    bool startRecording();   // false when no track is armed
    void setPosition (double seconds);
    double getPositionSeconds() const { return (double) rt.pos.load() / sampleRate; }
    bool isPlaying() const { return rt.playing.load(); }
    double playStart = 0.0;   // where playback or recording began: stopping with Space returns here (as the edit cursor does in Reaper)
    bool isRecording() const { return recording.load(); }
    // Loops a piece of audio (at the device's rate) to the master's outputs, past all the processing; null stops it.
    // The transport stops, and starting it ends the piece.
    void audition (std::shared_ptr<const juce::AudioBuffer<float>> piece);
    double recordingLength() const;   // seconds recorded so far
    static constexpr int peakStep = 256, maxPeaks = 1 << 20;   // one live-waveform peak per peakStep samples
    std::vector<float> recordingPeaks (const juce::Uuid& trackId) const;   // the level of the take in progress
    double getSampleRate() const { return sampleRate; }
    int getGraphLatency() const { return graph.getLatencySamples(); }   // what the plugins' delays add up to

    // How many device output channels the graph drives (at least 2); normally taken from the device
    void setNumOutputs (int n);

    // Sends a note (keyboard preview) to a MIDI track's instrument
    void sendLiveMidi (const juce::Uuid& trackId, juce::MidiMessage message);

    // Meters: peaks since the last call
    std::pair<float, float> takePeaks (const juce::Uuid& trackId);
    std::pair<float, float> takeMasterPeaks();

    // Plugins
    // The chains are named by their owner: a track, the master or an audio clip (see Project::findChain). What is done to a clip's
    // chain is an undo step, as the chain is undone with the clip.
    void addPlugin (const juce::Uuid& owner, const juce::PluginDescription&);
    void removePlugin (const juce::Uuid& owner, const juce::Uuid& slotId);
    void reorderPlugin (const juce::Uuid& owner, const juce::Uuid& slotId, int index);   // its new place in the same chain
    bool canHost (const juce::Uuid& owner, const juce::PluginDescription&) const;   // a clip takes no hardware insert
    std::function<void (const juce::Uuid& slotId)> onPluginGoing;   // the plugin is about to be deleted: its editor has to go first
    const ClipSleep* clipSleep (const juce::Uuid& clipId) const;   // null: the clip has no plugins (for the self-check)
    // Moves (or copies) a plugin with its envelopes to a place in a track's chain; index < 0: the end. One undo step.
    void movePlugin (const juce::Uuid& from, const juce::Uuid& slotId, const juce::Uuid& to, int index, bool copy, bool undoStep = true);
    void moveChain (const juce::Uuid& from, const juce::Uuid& to, bool copy);   // all the plugins of a track, one undo step
    void setBypassed (const juce::Uuid& slotId, bool bypassed);
    bool isSlotOn (const PluginSlot& slot) const;   // not bypassed, and for our plugins their own Power switch is on
    juce::AudioPluginInstance* getPluginInstance (const juce::Uuid& slotId) const;
    // The parameter whose control was grabbed last in a plugin's window, when that plugin is this one; -1: none
    int lastTouchedParam (const juce::Uuid& slotId) const;
    // Envelope targets ("plugin:...") being written now: their envelopes do not play, or they would undo the moves. Set, then Project::sendAutomation()
    std::set<juce::String> writtenParams;
    int connectionsInto (const juce::Uuid& slotId) const;   // wires that end in the plugin's inputs (the self-check counts them)
    // The extra outputs of the track's instrument: element 0 is fedBus 1. Empty when it has none (or is not loaded yet).
    juce::StringArray extraOutputs (const juce::Uuid& trackId) const;
    // A session, a chain or a template is a file that may come from anyone, so the plugin path in it is never used: a plugin loads
    // only from the list of scanned plugins, from the place the scan found it in.
    void setKnownPlugins (const juce::KnownPluginList* list) { knownPlugins = list; }
    std::optional<juce::PluginDescription> scanned (const juce::PluginDescription& wanted) const;   // none: not in the list
    void retryPlugins();   // after a scan: the missing ones may be there now
    std::function<void()> onPluginMissing;   // a plugin of the session is not in the list
    bool pluginsLoading() const { return ! loadingPlugins.empty(); }
    bool pluginFailed (const juce::Uuid& slotId) const { return failedPlugins.count (slotId.toString()) > 0; }
    void syncPluginStates();   // copies the live plugin states into the project (before saving)
    void applyPluginStates();  // the other way: plugins whose live state differs from the project's get the project's (after a branch switch)
    void duckMaster (bool on);   // the master goes silent within a block and comes back; around a branch switch

    // Renders audio clips (gain, fades, crossfades; no track volume or plugins) from startSec to endSec into a 24-bit stereo WAV.
    // Used to glue clips. Returns false when a file is missing or cannot be written.
    // The clips' own plugins are in it. tail: when given, the file goes on until they are silent, maxTail seconds at most; returns how long.
    bool renderClips (const std::vector<Clip>& clips, double startSec, double endSec, const juce::File& out, double maxTail = 0.0, double* tail = nullptr);

    struct RenderResult { bool ok = false; float peak = 0.0f; juce::String error; };   // error: why it failed; empty when it was cancelled
    struct RenderFormat
    {
        double sampleRate = 0.0;   // 0: the one the audio device runs at
        int bits = 24;             // 16 (dithered), 24, or 32 (floating point; a FLAC gets 24)
        juce::Uuid tapTrack;       // not null: render this track before its fader (a freeze) instead of the master mix
    };
    // Bounces start..end (+ tail) of the whole project to a WAV, or a FLAC when the file is named so. progress gets 0..1 and returns false to cancel.
    // With a hardware insert on the way it runs in real time through the audio device, else as fast as it can.
    RenderResult renderToFile (const juce::File& out, double startSec, double endSec, double tailSec,
                               const std::function<bool (float)>& progress, RenderFormat format);
    // an overload, not a default argument: GCC cannot default a nested struct with member initialisers
    RenderResult renderToFile (const juce::File& out, double startSec, double endSec, double tailSec,
                               const std::function<bool (float)>& progress)
    {
        return renderToFile (out, startSec, endSec, tailSec, progress, RenderFormat());
    }

    std::function<void (const juce::MidiMessage&)> onMidiMessage;   // any thread (the MIDI input thread): every message from the enabled inputs, for controlling the app
    std::function<void()> onRecordingFinished;   // message thread, after the new clips are in the project

    // Safety fuse: a track that gets louder than db (dBFS) is muted at once; past the same level the whole output goes
    // silent until resetOutputFuse(). Renders are not touched.
    void setFuse (bool on, float db);
    void pollFuses();   // message thread (the timer): mutes the tracks whose fuse blew
    void resetOutputFuse() { outputBlown = false; outputReported = false; }
    bool outputFuseBlown() const { return outputBlown.load(); }
    std::function<void (const juce::String& text)> onInsertMeasured;   // what a hardware insert found when it measured its latency
    std::function<void (const juce::String& trackName)> onFuse;   // empty name: the output

    // AudioIODeviceCallback
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    // AudioPlayHead
    juce::Optional<PositionInfo> getPosition() const override;
    // MidiInputCallback
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

private:
    using Node = juce::AudioProcessorGraph::Node;

    struct TrackNodes
    {
        Node::Ptr player, strip;
        TrackPlayer* p = nullptr;
        Strip* s = nullptr;
        bool fuseReported = false;   // the track is muted for it: unmuting puts the fuse back
    };

    struct Recorder
    {
        juce::Uuid trackId;
        juce::File file;
        int channel = 0, numChannels = 1;
        bool inputStereo = false;     // the track's own input is a pair
        std::vector<InputTap> more;   // inputs summed with channel (mono or the pair), in mix
        std::vector<float> mix[2];
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
        std::atomic<juce::int64> written { 0 };
        // The level of the take so far, for the timeline: the peak of every peakStep samples
        std::unique_ptr<std::atomic<float>[]> peaks { new std::atomic<float>[maxPeaks] };
        std::atomic<int> numPeaks { 0 };
        float acc = 0.0f;
        int accCount = 0;
    };

    struct MidiEvent
    {
        juce::Uuid trackId;
        double time;
        juce::MidiMessage message;
    };

    // Project::Listener
    void structureChanged() override;
    void clipsChanged() override;
    void mixChanged() override;
    void settingsChanged() override;
    void updateLoop();   // the loop range for the audio thread: without a region of its own, the whole project
    void automationChanged() override { rebuildAutomation(); }
    void timerCallback() override;

    void prepare (double sr, int blockSize);
    void rebuildGraph();
    std::vector<HardwareInsert*> insertsInto (const Node::Ptr& node) const;   // the hardware inserts in use on the way to it
    RenderResult renderLive (const juce::File& out, double startSec, double endSec, const std::function<bool (float)>& progress, const RenderFormat& format);
    int latencyInto (const Node::Ptr& node) const;   // how late the sound is at its input: the slowest way there
    void rebuildSnapshots();
    void rebuildAutomation();
    void applyAutomation (juce::int64 pos, bool playing);   // sets what the envelopes say at pos, before a block is processed
    std::shared_ptr<TrackRT> buildTrackRT (const std::vector<Clip>& clips);
    void updateMix();
#if JUCE_LINUX
    // The input is open only while an audio track is armed: an open microphone makes PipeWire switch a Bluetooth headset
    // to its phone profile, which stops other players and ruins their sound.
    void applyInputGate();
    bool inputWanted() const;
    bool inputRequested = false;
#endif
    void loadPlugin (const PluginSlot&);
    // A plugin changed its latency (Pitch Correction's Voice): the graph lines the tracks up again
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor* plugin, int index) override { touchedPlugin = plugin; touchedParam = index; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override { if (details.latencyChanged) triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void connectAudio (const Node::Ptr& src, const Node::Ptr& dst, int dstChannel = 0);
    void finishRecording (bool keepPlaying = false);   // keepPlaying: the punch-out, the music goes on
    PluginSlot* findSlot (const juce::String& slotId) const;
    void process (juce::AudioBuffer<float>& view, juce::int64 pos);

    Project& project;
    juce::AudioPluginFormatManager& formats;
    MediaPool& media;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);

    RtContext rt;
    double sampleRate = 48000.0;
    int blockSize = 512;
    int inputLatency = 0;
    int numOutputs = 2;
    std::atomic<int> masterPair { 0 };   // first graph output channel of the master (and the click)
    int hwPair (int channel) const { return channel + 1 < numOutputs ? channel : 0; }

    juce::AudioProcessorGraph graph;
    Node::Ptr outNode, masterNode;
    Strip* master = nullptr;
    std::map<juce::String, TrackNodes> trackNodes;
    std::map<juce::String, Node::Ptr> pluginNodes, sendNodes;
    // An audio clip with plugins has a player of its own: player -> its plugins -> the sum of its track -> the track's plugins
    struct ClipNodes
    {
        Node::Ptr player;
        TrackPlayer* p = nullptr;
        std::shared_ptr<ClipSleep> sleep;
    };
    std::map<juce::String, ClipNodes> clipNodes;
    std::map<juce::String, Node::Ptr> sumNodes;   // by track
    juce::String clipChains() const;              // what the graph depends on: which clips have which plugins on which track
    juce::String builtChains;
    void syncChain (std::vector<PluginSlot>&) const;   // the live states go into the slots
    void setUpPlugin (juce::AudioPluginInstance&, PluginSlot&);   // a new instance: its channels and its saved state
    std::set<juce::String> loadingPlugins, failedPlugins;
    const juce::KnownPluginList* knownPlugins;   // without it only the hardware insert loads
    std::atomic<juce::AudioProcessor*> touchedPlugin { nullptr };   // only compared, never used
    std::atomic<int> touchedParam { -1 };

    juce::AudioBuffer<float> scratch;
    std::vector<float> silence;

    std::atomic<float> fuseLimit { 0.0f };   // linear; 0 = off
    std::atomic<bool> outputBlown { false };
    bool outputReported = false;
    std::atomic<bool> loopOn { false }, metronome { false }, clickAccent { true }, clickPoly { false };
    std::atomic<int> clickSound { 0 }, clickOut { -1 };
    std::atomic<float> clickGain { 0.35f };
    std::atomic<juce::int64> loopStart { 0 }, loopEnd { 0 };
    RtSnapshot<AutoRT> automation;
    const AutoRT* lastAuto = nullptr;
    juce::int64 lastAutoPos = -1;
    mutable RtSnapshot<TempoMapRT> metronomeTempo, hostTempo;   // two readers: the click and the plugins' play head
    std::atomic<const TempoMapRT*> blockTempo { nullptr };   // hostTempo of this block: the plugins ask from several threads
    RtSnapshot<juce::AudioBuffer<float>> auditioned;
    RtSnapshot<std::vector<Node::Ptr>> inserts;   // the hardware inserts, for the audio thread
    const juce::AudioBuffer<float>* lastAudition = nullptr;
    int auditionPos = 0;
    ClickVoice clickVoice, clickPolyVoice { true };

    juce::TimeSliceThread writerThread { "Redwing writer" };

    // A render that runs in real time: the audio thread hands the mix over as it plays
    struct LiveRender
    {
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
        juce::int64 first = 0, last = 0;              // what to write, as positions of the late mix
        Strip* tapStrip = nullptr;                    // null: the master
        mutable juce::AudioBuffer<float> tap, mix;
        bool dithered = false;
        mutable juce::Random dither;
        mutable std::atomic<float> peak { 0.0f };
        mutable std::atomic<bool> taken { false }, stop { false }, done { false }, lost { false };   // taken: the audio thread has it; lost: the disk was too slow
    };
    RtSnapshot<LiveRender> liveRender;
    void capture (const LiveRender&, const juce::AudioBuffer<float>& view, juce::int64 pos);
    juce::CriticalSection recLock, midiLock;
    std::vector<std::pair<juce::Uuid, TrackPlayer*>> armedMidi;   // under midiLock
    std::vector<std::unique_ptr<Recorder>> recorders;
    std::vector<MidiEvent> midiEvents;
    std::atomic<bool> recording { false };
    juce::int64 recordStart = 0;
    juce::int64 countInEnd = 0;                      // the clicks stop here (the playhead when recording was pressed); the pre-roll of a punch plays from here to recordStart
    std::atomic<juce::int64> recordEnd { 0 };       // the punch-out (0: record till stopped)
    bool punched = false;                            // this recording is a punch: it replaces what is under it
    std::atomic<juce::int64> recLoopStart { 0 }, recLoopEnd { 0 };   // the loop the recording goes round (equal: none)
    double recordWallStart = 0.0;
    std::atomic<juce::int64> recordedSamples { 0 };
    bool deviceRunning = false;
    GraphRunner runner;   // processes the graph on several cores; last, so that its threads stop first
};
}
