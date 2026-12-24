#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace daw
{
class AppState;

// A MIDI controller driving the app: a note or a controller number is tied to a target.
// Targets: "cmd:<command>" (a menu/shortcut command; a note-on, or a controller crossing the middle, runs it),
//          "vol:<track id | master>", "pan:<track id>", "mute:<track id>", "solo:<track id>" (a controller sets the value; a note toggles),
//          "plugin:<slot id>:<parameter index>" (any parameter of any plugin; the same).
// The bindings are saved in the settings. Learn: the next note or controller received is tied to the chosen target.
class MidiControl
{
public:
    struct Binding
    {
        int channel = 0;      // 1..16; 0 any
        bool note = false;    // note or controller
        int number = 0;
        juce::String target;
    };

    explicit MidiControl (AppState&);
    ~MidiControl();

    std::function<void (int)> runCommand;   // set by the window: runs a menu command (message thread)
    std::function<void (const juce::String&)> onLearned;   // the target that has just been tied (message thread)

    void load (juce::PropertiesFile*);
    std::vector<Binding> bindings() const;
    juce::String describe (const juce::String& target) const;   // "CC 7", "Note 36 (ch 10)", or empty
    void bind (const Binding&);   // replaces the earlier binding of the target and any other target on the same control (but not plugins of other sessions)
    void unbind (const juce::String& target);
    void learn (const juce::String& target) { const std::lock_guard<std::mutex> l (lock); learning = target; }
    void cancelLearn() { learn ({}); }
    bool isLearning (const juce::String& target) const { const std::lock_guard<std::mutex> l (lock); return learning == target; }

    // Any thread (the MIDI input thread): the work is passed to the message thread
    void incoming (const juce::MidiMessage&);
    // Message thread
    void handle (const juce::MidiMessage&);

    static juce::String trackTarget (const char* what, const juce::Uuid& track) { return juce::String (what) + ":" + (track.isNull() ? juce::String ("master") : track.toString()); }

private:
    void save();
    void apply (const Binding&, const juce::MidiMessage&);
    static double decibels (int value);   // the fader's law: 0 is -inf, 127 is +12 dB, the middle of the throw about -12 dB

    AppState& app;
    juce::PropertiesFile* settings = nullptr;
    mutable std::mutex lock;
    std::vector<Binding> list;
    juce::String learning;
    std::map<int, int> last;   // the last value of each controller (the key: channel * 256 + number), for the crossing
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
