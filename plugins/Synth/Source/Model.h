#pragma once

#include "Engine.h"
#include "../../libs/pugixml/pugixml.hpp"

// How the model reaches the parameters: in the plugin through the host (gesture + notify + editor update),
// in the render tool straight into an array. Values are normalised 0..1.
struct ParamAccess
{
    virtual ~ParamAccess() = default;
    virtual float getNormalised (int index) const = 0;
    virtual void setNormalised (int index, float value) = 0;   // one complete change, as if the user moved the control

    float get (int index) const { return Params::def (index).fromNormalised (getNormalised (index)); }
    void set (int index, float value) { setNormalised (index, Params::def (index).toNormalised (value)); }
};

// Presets: factory ones are compiled in (Presets/*.synthpreset), user ones live in
// Documents/Synth/Presets/<Category>/<Name>.synthpreset. A .synthpreset file is XML:
//   <SynthPreset name=".." category=".." version="1"><PARAM id="cutoff" value="3000"/>...</SynthPreset>
// Values are in parameter units (choice = index). Parameters missing from a file get their default,
// so old presets keep loading when new parameters are added. Global parameters (tempo) are left alone.
// All methods are for the message thread.
class PresetManager
{
public:
    static const std::vector<std::string> categories;

    struct Preset
    {
        std::string name, category;
        bool factory = false;
        std::string xml;     // factory: file contents
        fs::path file;       // user: where it lives
    };

    explicit PresetManager (ParamAccess&);

    const std::vector<Preset>& getPresets() const { return presets; }
    int getCurrentIndex() const { return current; }
    const std::string& getCurrentName() const     { return currentName; }
    const std::string& getCurrentCategory() const { return currentCategory; }

    bool load (int index);
    void step (int delta);                    // next / previous within the current category
    int find (const std::string& category, const std::string& name, bool factory) const;
    bool userPresetExists (const std::string& category, const std::string& name) const;
    bool save (const std::string& category, const std::string& name);
    void loadStartup();
    void setCurrent (const std::string& category, const std::string& name);   // after the host restored the state

    static fs::path getUserFolder();

    // Data that is not a parameter (user wavetable files): onSave adds it to a preset being saved,
    // onLoad reads it back after the parameters are applied (also for presets that don't have it)
    std::function<void (pugi::xml_node&)> onSave;
    std::function<void (const pugi::xml_node&)> onLoad;
    std::function<void()> onChanged;   // a preset was loaded or saved: the sound now equals it

    // Favourites, kept in Documents/Synth/favourites.txt
    bool isFavourite (int index) const;
    void toggleFavourite (int index);

private:
    void scan();
    void apply (const pugi::xml_node&);
    std::string favouriteKey (int index) const;
    static fs::path getFavouritesFile();

    ParamAccess& params;
    std::vector<Preset> presets;
    int current = -1;
    std::string currentName = "Init", currentCategory = "Init";
    std::vector<std::string> favourites;
};

// The sound as a whole, outside the audio thread: presets, user wavetables, undo / A-B snapshots, MIDI learn and
// the saved state.
class Model
{
public:
    Model (ParamAccess&, Engine&);

    PresetManager presets;

    // The whole sound for undo and A/B: all parameters (normalised) plus the user wavetable files
    struct Snapshot
    {
        std::vector<float> params;
        std::string tables[2];

        bool operator== (const Snapshot& o) const { return params == o.params && tables[0] == o.tables[0] && tables[1] == o.tables[1]; }
        bool operator!= (const Snapshot& o) const { return ! operator== (o); }
    };
    Snapshot snapshot() const;
    void restore (const Snapshot&);

    // Changed since the last preset load or save (the star after the name)
    bool isModified() const;

    // A/B comparison: two slots, the inactive one holds the other sound
    int getAbSlot() const { return abSlot; }
    void selectAb (int slot);
    void copyAbToOther();

    // User wavetables. Files normally live in Documents/Synth/Wavetables; presets and the state remember them
    // by path relative to that folder (absolute if the file is elsewhere).
    static fs::path getWavetableFolder();
    bool loadUserTable (int osc, const fs::path&);     // and selects it (Table = User); false if unreadable
    std::string getUserTableName (int osc) const;      // empty if none
    bool isUserTableMissing (int osc) const { return userMissing[osc]; }
    const Wavetable& getTable (int osc) const;         // what the oscillator plays now

    // MIDI learn: the next CC that arrives is bound to the parameter being learned. Bindings live in the
    // plugin state (not in presets). The audio thread reads ccMap.
    std::atomic<int> ccMap[128];          // CC number -> parameter index, -1 = none
    std::atomic<int> learning { -1 };
    int ccFor (int paramIndex) const;
    void forgetCc (int paramIndex);

    // Microtuning: a Scala scale (.scl, with a .kbm of the same name if there is one). A setup of the instance: it is
    // in the saved state, not in presets. Files normally live in Documents/Synth/Tunings.
    static fs::path getTuningFolder();
    bool loadTuning (const fs::path& scl);     // false if unreadable
    void resetTuning();                        // back to 12-TET
    std::string getTuningName() const;         // empty = 12-TET
    const fs::path& getTuningFile() const { return tuningFile; }

    std::string saveState() const;
    bool loadState (const std::string& xml);

    ParamAccess& params;
    Engine& engine;

private:
    void setUserTable (int osc, std::unique_ptr<Wavetable>, const std::string& ref);
    void restoreUserTable (int osc, const std::string& ref);   // from a preset or the state; no parameter change
    void markClean() { baseline = snapshot(); hasBaseline = true; }

    std::unique_ptr<Wavetable> userOwned[2];
    std::vector<std::pair<std::unique_ptr<Wavetable>, uint32_t>> graveyard;   // replaced tables, freed after 5 s
    std::string userRef[2];
    bool userMissing[2] {};

    void setTuning (std::unique_ptr<Tuning>);
    std::unique_ptr<Tuning> tuningOwned;
    std::vector<std::pair<std::unique_ptr<Tuning>, uint32_t>> tuningGraveyard;   // replaced tunings, freed after 5 s
    fs::path tuningFile;

    Snapshot abSlots[2];
    int abSlot = 0;
    Snapshot baseline;
    bool hasBaseline = false;
};
