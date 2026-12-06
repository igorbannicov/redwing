#pragma once

#include "Controls.h"

// The libraries of Amp Sim's models and Cab Sim's impulses: the installer fills them, the plugins
// list them as menus
namespace Library
{
    struct Kind { fs::path folder; std::string extensions; };   // extensions without dots, space-separated

    inline Kind ampSim() { return { cx::documentsFolder() / "Redwing" / "AmpSim", "nam" }; }
    inline Kind cabSim() { return { cx::documentsFolder() / "Redwing" / "CabSim", "wav aif aiff flac" }; }

    inline bool contains (const fs::path& folder, const fs::path& file)
    {
        if (file.empty())
            return false;
        const auto base = cx::lower (cx::fromPath (folder.lexically_normal())) + "/";
        return cx::startsWith (cx::lower (cx::fromPath (file.lexically_normal())), base);
    }
}

// A popup menu whose items run functions (submenus too). Built as a tree, shown as a juce::PopupMenu.
struct ActionMenu
{
    struct Level;
    struct Item
    {
        std::string text;
        std::function<void()> action;
        bool checked = false, enabled = true, separator = false;
        std::unique_ptr<Level> sub;
    };
    struct Level
    {
        std::vector<Item> items;
        int NItems() const { return (int) items.size(); }
    };

    Level root;

    void item (Level& m, const std::string& text, std::function<void()> action, bool checked = false, bool enabled = true)
    {
        Item i;
        i.text = tr (text); i.action = std::move (action); i.checked = checked; i.enabled = enabled;
        m.items.push_back (std::move (i));
    }

    void separator (Level& m)
    {
        Item i;
        i.separator = true;
        m.items.push_back (std::move (i));
    }

    Level& submenu (Level& parent, const std::string& text, bool checked)
    {
        Item i;
        i.text = tr (text); i.checked = checked;
        i.sub = std::make_unique<Level>();
        auto& level = *i.sub;
        parent.items.push_back (std::move (i));
        return level;
    }

    // Shows it at `area` (in the coordinates of `target`'s parent, like the controls' own); the chosen item's function runs
    void show (juce::Component& target, const Rect& area)
    {
        std::vector<std::function<void()>> actions;
        auto popup = build (root, actions);
        const auto screen = target.getParentComponent() != nullptr
            ? target.getParentComponent()->localAreaToGlobal (area.juce().getSmallestIntegerContainer())
            : target.localAreaToGlobal (area.juce().getSmallestIntegerContainer());
        popup.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screen).withMinimumWidth (area.W() > 0 ? (int) area.W() : 0),
                             [actions = std::move (actions)] (int result)
                             {
                                 if (result > 0 && (size_t) result <= actions.size() && actions[(size_t) result - 1])
                                     actions[(size_t) result - 1]();
                             });
    }

    // The library's files with the right extensions, a submenu per folder, in natural order; the current file ticked
    void addLibrary (Level& level, const fs::path& folder, const std::string& extensions, const fs::path& current,
                     const std::function<void (const fs::path&)>& pick)
    {
        const auto exts = cx::split (extensions, ' ');
        std::vector<fs::path> folders, files;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator (folder, ec))
        {
            const auto ext = cx::lower (cx::fromPath (entry.path().extension()));
            if (entry.is_directory (ec))
                folders.push_back (entry.path());
            else if (! ext.empty() && std::find (exts.begin(), exts.end(), ext.substr (1)) != exts.end())
                files.push_back (entry.path());
        }
        auto natural = [] (const fs::path& a, const fs::path& b) { return cx::compareNatural (cx::fromPath (a.filename()), cx::fromPath (b.filename())) < 0; };
        std::sort (folders.begin(), folders.end(), natural);
        std::sort (files.begin(), files.end(), natural);
        for (const auto& f : folders)
            addLibrary (submenu (level, cx::fromPath (f.filename()), Library::contains (f, current)), f, extensions, current, pick);
        for (const auto& f : files)
            item (level, cx::fromPath (f.stem()), [pick, f] { pick (f); }, f == current);
    }

private:
    static juce::PopupMenu build (const Level& level, std::vector<std::function<void()>>& actions)
    {
        juce::PopupMenu menu;
        for (const auto& i : level.items)
        {
            if (i.separator)
                menu.addSeparator();
            else if (i.sub != nullptr)
                menu.addSubMenu (juce::String::fromUTF8 (i.text.c_str()), build (*i.sub, actions), true, nullptr, i.checked);
            else
            {
                actions.push_back (i.action);
                menu.addItem ((int) actions.size(), juce::String::fromUTF8 (i.text.c_str()), i.enabled, i.checked);
            }
        }
        return menu;
    }
};
