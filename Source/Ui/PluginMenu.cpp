#include "PluginMenu.h"

namespace daw::pluginmenu
{
namespace
{
juce::PopupMenu::Options optionsFor (juce::Component* target)
{
    return juce::PopupMenu::Options().withTargetComponent (target);
}

// The group of the "Add plugin" menu: ours by what they do, other makers' effects by the maker, all instruments together
juce::String groupOf (const juce::PluginDescription& d)
{
    if (d.isInstrument)
        return "Instruments";
    if (d.manufacturerName != "DarkRooms")
        return d.manufacturerName.isEmpty() ? juce::String ("Other") : d.manufacturerName;
    static const std::pair<const char*, const char*> groups[] {
        { "Guitar", "Amp Sim,Tube Amp,Cab Sim,Overdrive,Fuzz" },
        { "Dynamics", "Noise Gate,Compressor,De-Esser,Leveler,Vocal Rider,Clipper,Limiter,Multiband Comp,Transient Shaper" },
        { "EQ and filters", "Graphic EQ,Parametric EQ,Mid-Side EQ,Spectra EQ,High Pass,Low Pass,Band Pass" },
        { "Distortion", "Saturator,Bit Crusher,Lo-Fi" },
        { "Modulation", "Chorus,Flanger,Doubler,Phaser,Tremolo,Ring Mod,Auto-Wah" },
        { "Delay and reverb", "Delay,Reverb,Shimmer" },
        { "Pitch", "Pitch Correction,Harmonizer" },
        { "Utility", "Tuner,Denoiser,Utility,Imager,Meter,Hardware Insert" } };
    for (auto& [group, names] : groups)
        if (juce::StringArray::fromTokens (names, ",", {}).contains (d.name))
            return group;
    return "Other";
}

void askChainName (AppState& app, const juce::Uuid& trackId)
{
    auto* track = app.project.findTrack (trackId);
    if (track == nullptr)
        return;
    auto* w = new juce::AlertWindow (TRANS ("FX chain"), TRANS ("The plugins and their settings are kept for any track"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", track->name, TRANS ("Name"));
    w->addButton (TRANS ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([&app, trackId, w] (int r)
    {
        if (r != 1)
            return;
        const auto error = app.saveChain (trackId, w->getTextEditorContents ("name"));
        if (app.notify)
            app.notify (error.isEmpty() ? TRANS ("Chain saved") : error);
    }), true);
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
    list.push_back (HardwareInsert::description());
    std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });

    std::map<juce::String, juce::PopupMenu> byGroup;
    int id = 1;
    for (auto& d : list)
        byGroup[groupOf (d)].addItem (id++, d.name);

    // ours in this order, then the other makers by name
    juce::StringArray order { "Instruments", "Guitar", "Dynamics", "EQ and filters", "Distortion", "Modulation",
                              "Delay and reverb", "Pitch", "Utility" };
    for (auto& [group, sub] : byGroup)
        order.addIfNotAlreadyThere (group);

    juce::PopupMenu menu;
    for (auto& group : order)
        if (const auto it = byGroup.find (group); it != byGroup.end())
            menu.addSubMenu (TRANS (group), it->second);
    menu.addSeparator();
    const auto chains = AppState::chainsFolder().findChildFiles (juce::File::findFiles, false, "*.apchain");
    juce::PopupMenu chainMenu;
    std::vector<juce::File> chainFiles (chains.begin(), chains.end());
    std::sort (chainFiles.begin(), chainFiles.end(), [] (auto& a, auto& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    int chainId = 100010;
    for (auto& f : chainFiles)
        chainMenu.addItem (chainId++, f.getFileNameWithoutExtension());
    menu.addSubMenu (TRANS ("Load chain"), chainMenu, ! chainFiles.empty() && ! track->frozen);
    menu.addItem (100001, TRANS ("Save chain as..."), ! track->plugins.empty());
    menu.addItem (100000, TRANS ("Manage plugins..."));

    menu.showMenuAsync (optionsFor (target), [&app, trackId, list, chainFiles] (int result)
    {
        if (result == 100000)
        {
            if (app.showPluginManager)
                app.showPluginManager();
        }
        else if (result == 100001)
            askChainName (app, trackId);
        else if (result >= 100010 && result < 100010 + (int) chainFiles.size())
        {
            const auto error = app.loadChain (trackId, chainFiles[(size_t) (result - 100010)]);
            if (error.isNotEmpty() && app.notify)
                app.notify (error);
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

    constexpr int firstParam = 1000;
    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Open editor"), app.engine->getPluginInstance (slotId) != nullptr);
    menu.addItem (2, TRANS ("Bypass"), true, ! app.engine->isSlotOn (*slot));
    menu.addItem (3, TRANS ("Move up"));
    menu.addItem (4, TRANS ("Move down"));
    menu.addSeparator();
    const int touched = app.engine->lastTouchedParam (slotId);
    if (auto* instance = app.engine->getPluginInstance (slotId))
    {
        auto& params = instance->getParameters();
        juce::PopupMenu learnMenu;
        bool anyBound = false;
        for (int i = 0; i < params.size(); ++i)
        {
            const auto paramId = AppState::paramTarget (slotId, i);
            const auto bound = app.midiControl.describe (paramId);
            const auto text = params[i]->getName (40) + (bound.isNotEmpty() ? "  (" + bound + ")" : juce::String());
            anyBound = anyBound || bound.isNotEmpty();
            if (i == touched)   // the control moved last in the plugin's window
                menu.addItem (firstParam + i, TRANS ("MIDI learn") + ": " + text, true, app.midiControl.isLearning (paramId));
            if (params[i]->isAutomatable())
                learnMenu.addItem (firstParam + i, text, true, app.midiControl.isLearning (paramId));
        }
        menu.addSubMenu (TRANS ("MIDI learn"), learnMenu, learnMenu.getNumItems() > 0);
        menu.addItem (6, TRANS ("Remove the MIDI controls of this plugin"), anyBound);
        menu.addSeparator();
    }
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
        else if (result == 6)
        {
            for (auto& b : app.midiControl.bindings())
                if (b.target.startsWith ("plugin:" + slotId.toString() + ":"))
                    app.midiControl.unbind (b.target);
        }
        else if (result >= firstParam)
        {
            const auto paramId = AppState::paramTarget (slotId, result - firstParam);
            if (app.midiControl.isLearning (paramId))
                app.midiControl.cancelLearn();
            else
            {
                app.midiControl.learn (paramId);
                if (app.notify)
                    app.notify (TRANS ("Move a knob or press a key on your MIDI controller"));
            }
        }
    });
}
}
