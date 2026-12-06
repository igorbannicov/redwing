#include "PluginMenu.h"

namespace daw::pluginmenu
{
namespace
{
juce::PopupMenu::Options optionsFor (juce::Component* target)
{
    return juce::PopupMenu::Options().withTargetComponent (target);
}
}

juce::String dragText (const juce::Uuid& trackId, const juce::Uuid& slotId) { return "plugin:" + trackId.toString() + ":" + slotId.toString(); }

juce::String chainDragText (const juce::Uuid& trackId) { return "plugin:" + trackId.toString() + ":all"; }

bool isDrag (const juce::var& description) { return description.toString().startsWith ("plugin:"); }

void drop (AppState& app, const juce::var& description, const juce::Uuid& trackId, int index)
{
    const auto parts = juce::StringArray::fromTokens (description.toString(), ":", {});
    const juce::Uuid from (parts[1]), slot (parts[2]);
    const bool copy = juce::ModifierKeys::currentModifiers.isCtrlDown();
    // the buttons and rows are rebuilt by the move, so do it after the drop has returned
    if (parts[2] == "all")
    {
        juce::MessageManager::callAsync ([&app, from, trackId, copy]
        {
            if (auto* t = app.project.findTrack (from); t != nullptr && ! copy && from != trackId && app.releasePluginEditor)
                for (auto& s : t->plugins)
                    app.releasePluginEditor (s.id);
            app.engine->moveChain (from, trackId, copy);
        });
        return;
    }
    juce::MessageManager::callAsync ([&app, from, slot, trackId, index, copy]
    {
        if (! copy && from != trackId && app.releasePluginEditor)
            app.releasePluginEditor (slot);
        app.engine->movePlugin (from, slot, trackId, index, copy);
    });
}

void showAddMenu (AppState& app, const juce::Uuid& trackId, juce::Component* target)
{
    auto* track = app.project.findTrack (trackId);
    if (track == nullptr)
        return;

    auto types = app.knownPlugins.getTypes();
    if (types.isEmpty())
    {
        if (app.showPluginManager)
            app.showPluginManager();
        return;
    }

    std::vector<juce::PluginDescription> list (types.begin(), types.end());
    std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });

    std::map<juce::String, juce::PopupMenu> byMaker;
    int id = 1;
    for (auto& d : list)
    {
        const auto maker = d.manufacturerName.isEmpty() ? juce::String (TRANS ("Other")) : d.manufacturerName;
        byMaker[maker].addItem (id++, d.name + (d.isInstrument ? TRANS ("  (instrument)") : ""));
    }

    juce::PopupMenu menu;
    for (auto& [maker, sub] : byMaker)
        menu.addSubMenu (maker, sub);
    menu.addSeparator();
    menu.addItem (100000, TRANS ("Manage plugins..."));

    menu.showMenuAsync (optionsFor (target), [&app, trackId, list] (int result)
    {
        if (result == 100000)
        {
            if (app.showPluginManager)
                app.showPluginManager();
        }
        else if (result > 0 && result <= (int) list.size())
            app.engine->addPlugin (trackId, list[(size_t) result - 1]);
    });
}

void showSlotMenu (AppState& app, const juce::Uuid& trackId, const juce::Uuid& slotId, juce::Component* target)
{
    auto* track = app.project.findTrack (trackId);
    if (track == nullptr)
        return;
    const PluginSlot* slot = nullptr;
    for (auto& s : track->plugins)
        if (s.id == slotId)
            slot = &s;
    if (slot == nullptr)
        return;

    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Open editor"), app.engine->getPluginInstance (slotId) != nullptr);
    menu.addItem (2, TRANS ("Bypass"), true, ! app.engine->isSlotOn (*slot));
    menu.addItem (3, TRANS ("Move up"));
    menu.addItem (4, TRANS ("Move down"));
    menu.addSeparator();
    menu.addItem (5, TRANS ("Remove"));

    menu.showMenuAsync (optionsFor (target), [&app, trackId, slotId] (int result)
    {
        auto* t = app.project.findTrack (trackId);
        if (t == nullptr)
            return;
        auto it = std::find_if (t->plugins.begin(), t->plugins.end(), [&] (auto& s) { return s.id == slotId; });
        if (it == t->plugins.end())
            return;
        const auto index = (size_t) (it - t->plugins.begin());

        if (result == 1 && app.openPluginEditor)
            app.openPluginEditor (trackId, slotId);
        else if (result == 2)
            app.engine->setBypassed (slotId, app.engine->isSlotOn (*it));
        else if (result == 3 && index > 0)
        {
            std::swap (t->plugins[index], t->plugins[index - 1]);
            app.project.sendStructure();
        }
        else if (result == 4 && index + 1 < t->plugins.size())
        {
            std::swap (t->plugins[index], t->plugins[index + 1]);
            app.project.sendStructure();
        }
        else if (result == 5)
        {
            if (app.closePluginWindows)
                app.closePluginWindows (trackId);
            app.engine->removePlugin (trackId, slotId);
        }
    });
}
}
