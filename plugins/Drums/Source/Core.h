#pragma once

#include "Params.h"
#include "DrumEngine.h"
#include "Grooves.h"
#include "DrumMaps.h"
#include "ChannelStrip.h"
#include "Prefs.h"
#include "Lang.h"
#include <mutex>
#include <thread>

// Where the host's transport is (the plugin fills it in; standalone and offline: freeRunning)
struct Transport
{
    bool freeRunning = true;     // no host transport (a stopped one is handled the same way by the groove)
    double bpm = 0.0;            // 0 = the host gives no tempo
    bool playing = false;
    bool hasPpq = false;
    double ppq = 0.0;
};

// An incoming MIDI note-on at a sample of the block
struct NoteIn { int at, note; float velocity; };

// Everything Drums does except the framework: kit loading, the voice engine, the mic mixer and strips, grooves,
// drum map and state. The plugin and the offline render tool both drive this. Parameters come through ParamAccess.
class DrumsCore
{
public:
    static constexpr int numMics = Pid::numMics, numAuxOuts = Pid::numAuxOuts, maxBuses = DrumEngine::maxBuses;

    explicit DrumsCore (ParamAccess&);
    ~DrumsCore();

    // Kits live in Documents\Redwing\DrumKits\<kit>\ (DrumGizmo layout); with no kit chosen the first one found plays
    static fs::path kitsFolder();
    static fs::path findDefaultKit();
    static std::vector<fs::path> findKits();

    // Loads in the background; the old kit keeps playing until the new one is ready. `resetMixer`: once loaded,
    // set the mic mixer to the kit's defaults (a newly chosen kit), or keep it (a restored session).
    void loadKit (const fs::path& kitXml, bool resetMixer = true, std::vector<KitSwap> swaps = {});
    // The current kit with pieces swapped (KitSwap.h); the mixer stays as it is
    void setSwaps (std::vector<KitSwap> swaps) { loadKit (getKitFile(), false, std::move (swaps)); }
    std::vector<KitSwap> getSwaps() const;
    // Writes what's playing to a .drumpack pack in the background (loads it at 24 bits for that); the status line tells how it goes
    void exportPack (const fs::path& file, const std::string& name);
    // The current kit again, at the bits now chosen in the settings
    void reloadKit() { loadKit (getKitFile(), false, getSwaps()); }

    // Saves what's playing as a kit of its own: the kit, its swaps, the mixer and feel. Chosen later, it comes back with all
    // of them. Returns an error message or empty. `myKitFile`: where a name goes in the kits folder, never over another kit.
    std::string saveKit (const fs::path& file, const std::string& name);
    fs::path myKitFile (const std::string& name) const;
    // "CrocellKit  /  full" for a kit file in its folder under the kits folder
    static std::string kitTitle (const fs::path& file);
    // For the offline renderer: loads right away, returns an error message or empty
    std::string loadKitNow (const fs::path& kitXml, std::vector<KitSwap> swaps = {});
    std::string getKitStatus() const;
    fs::path getKitFile() const;
    const DrumKit* getLoadedKit() const { return currentKit.load(); }
    std::shared_ptr<const DrumKit> getKit();   // for the editor: keeps the kit alive while it's on screen

    // Message thread, often (the plugin's idle): the mixer reset a background load asked for
    void idle();

    // Editor <-> audio: a pad click plays a note; the editor collects which instruments were hit (velocity) and
    // each kit channel's level since it last asked
    void playNote (int note, float velocity);
    float takeHitFlash (int instrument);
    float takeChannelPeak (int channel);

    // Drum map: incoming MIDI note -> Drums note. The name is the preset it came from (or "Custom").
    void setDrumMap (const DrumMaps::Map&, const std::string& name);
    DrumMaps::Map getDrumMap() const;
    std::string getDrumMapName() const;
    std::atomic<int> lastNoteIn { -1 }, notesIn { 0 };   // for the map page: the last note that came in

    // The groove's step now playing (-1 = stopped), whether it's a fill bar, the host's tempo (0 = none)
    std::atomic<int> grooveStepNow { -1 };
    std::atomic<bool> grooveFillNow { false };
    std::atomic<float> hostBpm { 0.0f };

    // The current groove as a MIDI file in Documents\Drums\MIDI (or `file`); returns the file written
    fs::path writeGrooveMidi (const fs::path& file = {});

    // Audio thread. outs: 2 per bus (Main, Out 2..9), nullptr for a bus the host hasn't enabled.
    void prepare (double sampleRate, int maxBlock);
    void process (float* const* outs, int n, const NoteIn* notes, int numNotes, const Transport&);

    std::string saveState() const;
    void loadState (const std::string& xml);

    ParamAccess& params;

private:
    float param (int index) const { return params.get (index); }
    void installKit (std::shared_ptr<const DrumKit> kit, bool fromLoader);
    void resetMixer (const DrumKit& kit);
    void setKitFile (const fs::path&, std::vector<KitSwap> swaps);
    void setStatus (const std::string& s);
    template <typename Emit> void playGroove (int numSamples, const Transport&, Emit&& emit);
    void updateMix (const DrumKit& kit, const std::array<bool, maxBuses>& busActive, int numSamples);

    // Background kit loading: reading gigabytes of WAV takes a while, the plugin stays usable meanwhile
    struct Loader
    {
        std::thread thread;
        std::atomic<bool> cancel { false };
        ~Loader() { cancel = true; if (thread.joinable()) thread.join(); }
    };
    std::thread exporter;
    std::atomic<bool> exportCancel { false };
    std::unique_ptr<Loader> loader;

    // Kits come from KitCache (shared by all instances); the audio thread only follows `currentKit`. A replaced kit
    // is let go once the audio thread has moved off it (or after a short wait, if audio isn't running).
    std::mutex kitsLock;
    std::vector<std::shared_ptr<const DrumKit>> kits;
    std::atomic<const DrumKit*> currentKit { nullptr }, playingKit { nullptr };
    std::atomic<bool> resetMixerOnInstall { true };
    std::atomic<int> stateGeneration { 0 };   // counts restored sessions
    std::shared_ptr<const DrumKit> pendingReset;   // for idle(): a loaded kit whose mixer defaults are due
    int pendingGeneration = 0;
    fs::path kitFile;                // the kit asked for (may still be loading); saved in the state
    std::vector<KitSwap> kitSwaps;   // its swapped pieces, ditto
    std::string kitStatus, drumMapName;
    std::array<std::atomic<int>, 128> inputMap {};
    mutable std::mutex statusLock;   // guards kitFile, kitSwaps, kitStatus, drumMapName, pendingReset

    DrumEngine engine;
    DrumEngine::Mix mix;             // what plays; glides toward the mixer settings block by block
    bool mixFresh = true;            // jump straight to the settings (new kit, after prepare)
    double hostRate = 48000.0;
    float masterNow = 1.0f, masterStep = 0.0f, masterTarget = 1.0f;   // master gain, linear 20 ms ramps
    int masterSteps = 0;

    // Mixer strips: one mono buffer per kit channel (the engine fills them), EQ and compressor per mic slot,
    // the glue compressor on the main output
    std::vector<std::vector<float>> channelBuffers = std::vector<std::vector<float>> (DrumEngine::maxChannels);
    std::array<float*, DrumEngine::maxChannels> channelPointers {};
    std::array<Strip::Eq, numMics> eqs;
    std::vector<Strip::Compressor> comps = std::vector<Strip::Compressor> (numMics, Strip::Compressor (3.0f, 120.0f, 24.0f, 4.0f));
    Strip::Compressor glue { 10.0f, 150.0f, 18.0f, 3.0f };
    double ownPpq = 0.0;             // the groove's own clock (standalone), in quarter notes
    bool grooveRunning = false;

    struct Event { int at; int note; float velocity; };
    std::array<Event, 512> events {};
    std::array<Event, 256> pending {};     // humanized hits delayed into a later block
    int numPending = 0;
    cx::Random random;

    // Clicks from the editor: single producer (message thread), single consumer (audio thread)
    struct Audition { int note; float velocity; };
    std::array<Audition, 64> auditionNotes {};
    std::atomic<uint32_t> auditionWrite { 0 }, auditionRead { 0 };

    std::array<std::atomic<float>, DrumEngine::maxInstruments> hitFlash {};
    std::array<std::atomic<float>, DrumEngine::maxChannels> channelPeaks {};
};
