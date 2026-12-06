#pragma once

#include "Commands.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <optional>
#include <vector>

namespace daw
{
// The key bindings: every command has a list of keys. The defaults follow Reaper; the user's changes are saved in the settings.
class Shortcuts
{
public:
    struct Info
    {
        int command;
        juce::String name, category;
        std::vector<juce::KeyPress> defaults;
    };

    Shortcuts();

    void load (juce::PropertiesFile*);   // applies the saved changes over the defaults; the file is kept for saving

    const std::vector<Info>& commands() const { return infos; }
    const std::vector<juce::KeyPress>& keysFor (int command) const;
    juce::String describe (int command) const;   // "Ctrl+Shift+Z", or "Ctrl+Z, Ctrl+Y" for several
    static juce::String describe (const juce::KeyPress&);

    // The command a key press triggers, if any
    std::optional<int> find (const juce::KeyPress&) const;
    // What a key press should be stored as: printable characters typed with Shift ('+', '?') are stored as the character
    static juce::KeyPress normalised (const juce::KeyPress&);
    // The command that already uses this key, other than `except`
    std::optional<int> usedBy (const juce::KeyPress&, int except) const;

    void assign (int command, const juce::KeyPress&, bool replace);   // takes the key from any other command
    void clear (int command);
    void resetToDefault (int command);
    void resetAll();

    juce::String nameOf (int command) const;

private:
    void add (int command, const juce::String& category, const juce::String& name, std::vector<juce::KeyPress> defaults);
    void save (int command);

    std::vector<Info> infos;
    std::map<int, std::vector<juce::KeyPress>> bindings;
    juce::PropertiesFile* settings = nullptr;
};
}
