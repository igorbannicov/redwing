#include "Shortcuts.h"

namespace daw
{
namespace
{
constexpr int ctrl = juce::ModifierKeys::ctrlModifier, shift = juce::ModifierKeys::shiftModifier, alt = juce::ModifierKeys::altModifier;

juce::KeyPress key (int code, int mods = 0) { return juce::KeyPress (code, juce::ModifierKeys (mods), 0); }
}

Shortcuts::Shortcuts()
{
    using K = std::vector<juce::KeyPress>;
    const int space = juce::KeyPress::spaceKey, enter = juce::KeyPress::returnKey, home = juce::KeyPress::homeKey, end = juce::KeyPress::endKey;
    const int del = juce::KeyPress::deleteKey, back = juce::KeyPress::backspaceKey, plus = juce::KeyPress::numberPadAdd, minus = juce::KeyPress::numberPadSubtract;

    add (miPlay, "Transport", "Play / stop", K { key (enter) });
    add (miPlayPause, "Transport", "Play / pause", K { key (space) });
    add (miStop, "Transport", "Stop", K {});
    add (miRecord, "Transport", "Record", K { key ('R', ctrl) });
    add (miLoop, "Transport", "Repeat (loop)", K { key ('R') });
    add (miPunch, "Transport", "Punch in/out", K { key ('R', ctrl | shift) });
    add (miMetronome, "Transport", "Metronome", K { key ('M', ctrl | shift) });
    add (miInsertMarker, "Transport", "Insert a marker at the cursor", K { key ('M') });
    add (miInsertRegion, "Transport", "Insert a region from the time selection", K { key ('R', shift) });
    add (miMarkerList, "Transport", "Markers and regions list", K {});
    add (miMixDoctor, "File", "Mix doctor", K {});
    add (miTroubleSpot, "File", "Trouble Spot (hold while playing)", K { key ('H') });
    add (miCompareReference, "File", "Compare the mix with a reference song", K {});
    add (miNextMarker, "Transport", "Go to the next marker", K { key (juce::KeyPress::rightKey, ctrl) });
    add (miPrevMarker, "Transport", "Go to the previous marker", K { key (juce::KeyPress::leftKey, ctrl) });
    add (miToStart, "Transport", "Go to the start of the project", K { key (home) });
    add (miToEnd, "Transport", "Go to the end of the project", K { key (end) });

    add (miUndo, "Edit", "Undo", K { key ('Z', ctrl) });
    add (miRedo, "Edit", "Redo", K { key ('Z', ctrl | shift), key ('Y', ctrl) });
    add (miCut, "Edit", "Cut clips", K { key ('X', ctrl) });
    add (miCopy, "Edit", "Copy clips", K { key ('C', ctrl) });
    add (miPaste, "Edit", "Paste at the cursor", K { key ('V', ctrl) });
    add (miDuplicate, "Edit", "Duplicate clips", K { key ('D', ctrl) });
    add (miDelete, "Edit", "Delete clips", K { key (del), key (back) });
    add (miSplit, "Edit", "Split at the cursor", K { key ('S') });
    add (miGlue, "Edit", "Glue clips", K { key ('G', ctrl | alt) });
    add (miHeal, "Edit", "Heal splits", K { key ('H', ctrl | alt) });
    add (miSelectAll, "Edit", "Select all clips", K { key ('A', ctrl) });
    add (miItemProperties, "Edit", "Item properties (rate and pitch)", K { key (juce::KeyPress::F2Key) });
    add (miRippleCycle, "Edit", "Cycle the ripple editing mode (off, track, all tracks)", K { key ('P', alt) });
    add (miAddStretchMarker, "Edit", "Add a stretch marker at the mouse (or the cursor)", K { key ('W') });
    add (miSmartTempo, "Edit", "Smart Tempo: tempo of the selected clip", K {});
    add (miAutoStretch, "Edit", "Auto stretch markers (beats to the grid)", K {});
    add (miReverseTake, "Edit", "Reverse the clips as a new take", K {});
    add (miNextTake, "Edit", "Next take", K { key ('T') });
    add (miPrevTake, "Edit", "Previous take", K { key ('T', shift) });
    add (miNormalize, "Edit", "Normalize clips", K { key ('N', shift) });
    add (miTempoMarker, "Edit", "Tempo / time signature change at the cursor", K { key ('C', shift) });

    add (miNewTrack, "Track", "New track", K { key ('T', ctrl) });
    add (miNewDrumKit, "Track", "New drum kit (folder with a track for each drum)", K {});
    add (miRemoveTrack, "Track", "Remove the selected track", K { key (del, ctrl) });
    add (miDuplicateTrack, "Track", "Duplicate the selected tracks", K { key ('D', ctrl | shift) });

    add (miNewSession, "File", "New session", K { key ('N', ctrl) });
    add (miOpenSession, "File", "Open session", K { key ('O', ctrl) });
    add (miSave, "File", "Save", K { key ('S', ctrl) });
    add (miBackToSong, "File", "Back to the song", K {});
    add (miSaveAs, "File", "Save as", K { key ('S', ctrl | shift) });
    add (miRenameSession, "File", "Rename session", K {});
    add (miSavePackage, "File", "Save as one file (.redwingz)", K {});
    add (miRender, "File", "Render the mix", K { key ('R', ctrl | alt) });
    add (miOptions, "File", "Options", K { key ('P', ctrl), key (',', ctrl) });

    add (miRouting, "View", "Routing panel", K {});
    add (miDarkTheme, "View", "Dark theme", K {});
    add (miToggleMixer, "View", "Show / hide the mixer", K { key ('M', alt) });
    add (miZoomIn, "View", "Zoom in", K { key ('+'), key ('='), key (plus) });
    add (miZoomOut, "View", "Zoom out", K { key ('-'), key (minus) });
    add (miZoomFit, "View", "Zoom to fit the project", K { key ('F'), key ('0', ctrl) });
    add (miFollow, "View", "Follow the playhead", K {});
    add (miSnap, "View", "Snap to grid", K {});
    add (miRoll, "View", "Show the piano roll", K {});
    add (miMixer, "View", "Show the mixer", K {});
    add (miHideDock, "View", "Hide the bottom panel", K {});
    add (miMasterTrack, "View", "Master track in the track list", K {});
    add (miSpectrogram, "View", "Spectrogram in audio clips", K {});
    add (miKeyboard, "View", "Show the MIDI keyboard", K {});
    add (miPitchEditor, "View", "Show the pitch editor", K {});
    add (miDetachPanel, "View", "Bottom panel into its own window", K {});

    for (auto& i : infos)
        bindings[i.command] = i.defaults;
}

void Shortcuts::add (int command, const juce::String& category, const juce::String& name, std::vector<juce::KeyPress> defaults)
{
    infos.push_back ({ command, juce::translate (name), juce::translate (category), std::move (defaults) });
}

void Shortcuts::load (juce::PropertiesFile* file)
{
    settings = file;
    if (settings == nullptr)
        return;
    for (auto& info : infos)
    {
        const auto name = "key" + juce::String (info.command);
        if (! settings->containsKey (name))
            continue;
        std::vector<juce::KeyPress> keys;
        for (auto& text : juce::StringArray::fromTokens (settings->getValue (name), "|", ""))
            if (auto k = juce::KeyPress::createFromDescription (text); k.isValid())
                keys.push_back (k);
        bindings[info.command] = std::move (keys);
    }
}

void Shortcuts::save (int command)
{
    if (settings == nullptr)
        return;
    const auto& keys = keysFor (command);
    for (auto& i : infos)
        if (i.command == command && i.defaults == keys)
        {
            settings->removeValue ("key" + juce::String (command));   // back to the default: nothing to remember
            settings->saveIfNeeded();
            return;
        }
    juce::StringArray texts;
    for (auto& k : keys)
        texts.add (k.getTextDescription());
    settings->setValue ("key" + juce::String (command), texts.joinIntoString ("|"));
    settings->saveIfNeeded();
}

const std::vector<juce::KeyPress>& Shortcuts::keysFor (int command) const
{
    static const std::vector<juce::KeyPress> none;
    auto it = bindings.find (command);
    return it == bindings.end() ? none : it->second;
}

juce::String Shortcuts::nameOf (int command) const
{
    for (auto& i : infos)
        if (i.command == command)
            return i.name;
    return {};
}

juce::String Shortcuts::describe (const juce::KeyPress& k)
{
    juce::String text;
    if (k.getModifiers().isCtrlDown())
        text << "Ctrl+";
    if (k.getModifiers().isAltDown())
        text << "Alt+";
    if (k.getModifiers().isShiftDown())
        text << "Shift+";

    auto name = juce::KeyPress (k.getKeyCode()).getTextDescription();
    if (name == "spacebar") name = "Space";
    else if (name == "return") name = "Enter";
    else if (name == "delete") name = "Del";
    else if (name == "backspace") name = "Backspace";
    else if (name == "escape") name = "Esc";
    else if (name == "numpad +") name = "Num +";
    else if (name == "numpad -") name = "Num -";
    else if (name.length() == 1) name = name.toUpperCase();
    else if (name.isNotEmpty()) name = name.substring (0, 1).toUpperCase() + name.substring (1);
    return text + name;
}

juce::String Shortcuts::describe (int command) const
{
    juce::StringArray parts;
    for (auto& k : keysFor (command))
        parts.add (describe (k));
    return parts.joinIntoString (", ");
}

juce::KeyPress Shortcuts::normalised (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const auto c = k.getTextCharacter();
    if (mods.isShiftDown() && ! mods.isCtrlDown() && ! mods.isAltDown() && c >= 33 && c < 127 && ! juce::CharacterFunctions::isLetterOrDigit (c))
        return juce::KeyPress ((int) c);
    return juce::KeyPress (k.getKeyCode(), mods, 0);
}

std::optional<int> Shortcuts::find (const juce::KeyPress& event) const
{
    const auto n = normalised (event);
    for (auto& [command, keys] : bindings)
        for (auto& k : keys)
            if (k == event || k == n)
                return command;
    return std::nullopt;
}

std::optional<int> Shortcuts::usedBy (const juce::KeyPress& k, int except) const
{
    for (auto& [command, keys] : bindings)
        if (command != except)
            for (auto& other : keys)
                if (other == k)
                    return command;
    return std::nullopt;
}

void Shortcuts::assign (int command, const juce::KeyPress& k, bool replace)
{
    for (auto& [other, keys] : bindings)
        if (other != command)
        {
            const auto before = keys.size();
            std::erase_if (keys, [&] (auto& x) { return x == k; });
            if (keys.size() != before)
                save (other);
        }

    auto& mine = bindings[command];
    if (replace)
        mine.clear();
    if (std::find (mine.begin(), mine.end(), k) == mine.end())
        mine.push_back (k);
    save (command);
}

void Shortcuts::clear (int command)
{
    bindings[command].clear();
    save (command);
}

void Shortcuts::resetToDefault (int command)
{
    for (auto& i : infos)
        if (i.command == command)
        {
            for (auto& k : i.defaults)   // a default key may now belong to another command: it comes back to this one
                for (auto& [other, keys] : bindings)
                    if (other != command)
                        std::erase_if (keys, [&] (auto& x) { return x == k; });
            bindings[command] = i.defaults;
        }
    for (auto& i : infos)
        save (i.command);
}

void Shortcuts::resetAll()
{
    for (auto& i : infos)
    {
        bindings[i.command] = i.defaults;
        if (settings != nullptr)
            settings->removeValue ("key" + juce::String (i.command));
    }
    if (settings != nullptr)
        settings->saveIfNeeded();
}
}
