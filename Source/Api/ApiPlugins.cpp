#include "Api.h"

namespace daw
{
using apijson::Obj;

namespace
{
juce::PluginDescription findDescription (AppState& app, const juce::String& query)
{
    const auto q = query.trim();
    if (q.isEmpty())
        throw ApiError ("Missing the plugin (a name, or the uid from plugin.list)");
    auto types = app.knownPlugins.getTypes();
    types.add (HardwareInsert::description());
    for (auto& d : types)
        if (d.createIdentifierString() == q)
            return d;
    std::vector<juce::PluginDescription> exact, partial;
    for (auto& d : types)
    {
        if (d.name.equalsIgnoreCase (q))
            exact.push_back (d);
        else if (d.name.containsIgnoreCase (q))
            partial.push_back (d);
    }
    auto& pick = ! exact.empty() ? exact : partial;
    if (pick.empty())
        throw ApiError ("No plugin matches \"" + q + "\" (plugin.list shows what is installed; plugin.scan looks for new ones)");
    if (pick.size() > 1)
    {
        juce::StringArray names;
        for (auto& d : pick)
            names.add (d.name + " (" + d.manufacturerName + ", uid " + d.createIdentifierString() + ", " + d.fileOrIdentifier + ")");
        throw ApiError ("More than one plugin matches \"" + q + "\": " + names.joinIntoString (", ") + ". Pass the uid instead of the name.");
    }
    return pick.front();
}

// Waits for the plugin of a slot to finish loading; the loading is finished by the message loop, so it runs here
void waitLoaded (Api& api, const juce::Uuid& id)
{
    const auto deadline = juce::Time::getMillisecondCounter() + 60000;
    while (api.app.engine->getPluginInstance (id) == nullptr && ! api.app.engine->pluginFailed (id) && juce::Time::getMillisecondCounter() < deadline)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
}

juce::AudioProcessorParameter& findParam (juce::AudioPluginInstance& plugin, const juce::var& which)
{
    auto& params = plugin.getParameters();
    if (which.isInt() || which.isInt64() || which.isDouble())
    {
        const int i = (int) which;
        if (i < 0 || i >= params.size())
            throw ApiError ("The plugin has no parameter number " + juce::String (i));
        return *params[i];
    }
    const auto name = which.toString().trim();
    if (name.isEmpty())
        throw ApiError ("Missing the parameter (an index or a name)");
    if (name.containsOnly ("0123456789"))
        return findParam (plugin, juce::var (name.getIntValue()));
    juce::AudioProcessorParameter* found = nullptr;
    for (auto* p : params)
        if (p->getName (128).equalsIgnoreCase (name))
            return *p;
    for (auto* p : params)
        if (p->getName (128).containsIgnoreCase (name))
        {
            if (found != nullptr)
                throw ApiError ("More than one parameter matches \"" + name + "\" (plugin.params lists them; use the index)");
            found = p;
        }
    if (found == nullptr)
        throw ApiError ("The plugin has no parameter named \"" + name + "\"");
    return *found;
}

juce::var paramJson (juce::AudioProcessorParameter& p)
{
    return juce::var (Obj().set ("index", p.getParameterIndex()).set ("name", p.getName (128)).set ("value", (double) p.getValue())
                          .set ("text", p.getCurrentValueAsText()).set ("label", p.getLabel())
                          .set ("steps", p.isDiscrete() ? p.getNumSteps() : 0).set ("automatable", p.isAutomatable()));
}

void setParam (juce::AudioProcessorParameter& p, const juce::var& value, const juce::var& text)
{
    float v = p.getValue();
    if (! text.isVoid())
        v = p.getValueForText (text.toString());
    else
    {
        const double d = (double) value;
        if (! std::isfinite (d))
            throw ApiError ("value must be a number 0..1");
        v = (float) juce::jlimit (0.0, 1.0, d);
    }
    p.setValueNotifyingHost (v);
}
}

void registerPluginMethods (Api& api)
{
    auto* self = &api;

    api.add ("plugin.list", "The plugins Redwing knows. params: filter (text in the name or maker), instruments (true: only instruments)", [self] (const juce::var& p)
    {
        const auto filter = Api::str (p, "filter");
        const bool onlyInstruments = Api::flag (p, "instruments", false);
        std::vector<juce::PluginDescription> list;
        auto types = self->app.knownPlugins.getTypes();
        types.add (HardwareInsert::description());
        for (auto& d : types)
            if ((filter.isEmpty() || d.name.containsIgnoreCase (filter) || d.manufacturerName.containsIgnoreCase (filter)) && (! onlyInstruments || d.isInstrument))
                list.push_back (d);
        std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        juce::Array<juce::var> out;
        for (auto& d : list)
            out.add (juce::var (Obj().set ("name", d.name).set ("manufacturer", d.manufacturerName).set ("format", d.pluginFormatName)
                                    .set ("category", d.category).set ("isInstrument", d.isInstrument).set ("uid", d.createIdentifierString())
                                    .set ("file", d.fileOrIdentifier)));
        return juce::var (out);
    });

    api.add ("plugin.scan", "Looks for new plugins in the plugin folders (can take a while). Returns a one-line result", [self] (const juce::var&)
    {
        return juce::var (Obj().set ("result", self->app.scanPlugins()));
    });

    api.add ("plugin.folders", "The extra folders scanned for plugins. params: add (a folder), remove (a folder); then plugin.scan", [self] (const juce::var& p)
    {
        auto& a = self->app;
        if (Api::has (p, "add"))
        {
            const auto f = Api::str (p, "add");
            if (! juce::File (f).isDirectory())
                throw ApiError ("No such folder: " + f);
            a.pluginFolders.addIfNotAlreadyThere (f);
        }
        if (Api::has (p, "remove"))
            a.pluginFolders.removeString (Api::str (p, "remove"));
        if (Api::has (p, "add") || Api::has (p, "remove"))
            a.savePluginFolders();
        juce::Array<juce::var> list;
        for (auto& f : a.pluginFolders)
            list.add (f);
        return juce::var (list);
    });

    api.add ("plugin.add", "Puts a plugin at the end of a track's chain (or the master's) and waits until it has loaded. params: track (or \"master\"), plugin (a name or the uid from plugin.list). Returns the slot",
             [self] (const juce::var& p)
    {
        auto& a = self->app;
        auto& t = self->track (p);
        const auto desc = findDescription (a, Api::needStr (p, "plugin"));
        a.engine->addPlugin (t.id, desc);
        const auto id = t.plugins.back().id;
        waitLoaded (*self, id);
        auto json = apijson::slotJson (t.plugins.back(), a.engine.get());
        if (a.engine->pluginFailed (id))
            throw ApiError ("The plugin " + desc.name + " could not be loaded. The slot " + id.toString() + " stays on the track; remove it with plugin.remove.");
        return json;
    });

    api.add ("plugin.remove", "Takes a plugin out of its chain. params: slot, or track + plugin (name or index)", [self] (const juce::var& p)
    {
        Track* owner = nullptr;
        auto& s = self->slot (p, &owner);
        if (self->app.closePluginWindows)
            self->app.closePluginWindows (owner->id);
        self->app.engine->removePlugin (owner->id, s.id);
        return Api::ok();
    });

    api.add ("plugin.move", "Changes a plugin's place in its chain. params: slot (or track + plugin), to (the new index, from 0)", [self] (const juce::var& p)
    {
        Track* owner = nullptr;
        auto& s = self->slot (p, &owner);
        const int to = Api::integer (p, "to", -1);
        if (to < 0 || to >= (int) owner->plugins.size())
            throw ApiError ("to must be between 0 and " + juce::String ((int) owner->plugins.size() - 1));
        const auto id = s.id;
        auto it = std::find_if (owner->plugins.begin(), owner->plugins.end(), [&] (auto& x) { return x.id == id; });
        const auto from = (int) (it - owner->plugins.begin());
        if (from != to)
        {
            auto moved = std::move (*it);
            owner->plugins.erase (it);
            owner->plugins.insert (owner->plugins.begin() + to, std::move (moved));
            self->app.project.sendStructure();
        }
        return Api::ok();
    });

    api.add ("plugin.bypass", "Bypasses or enables a plugin. params: slot (or track + plugin), bypassed (default true)", [self] (const juce::var& p)
    {
        auto& s = self->slot (p);
        self->app.engine->setBypassed (s.id, Api::flag (p, "bypassed", true));
        return Api::ok();
    });

    api.add ("plugin.get", "A plugin slot: name, loaded, bypassed, number of parameters. params: slot (or track + plugin)", [self] (const juce::var& p)
    {
        return apijson::slotJson (self->slot (p), self->app.engine.get());
    });

    api.add ("plugin.params", "The parameters of a plugin with their values (0..1) and the text the plugin shows. params: slot (or track + plugin), filter (text in the name), limit (default 400)",
             [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        const auto filter = Api::str (p, "filter");
        const int limit = Api::integer (p, "limit", 400);
        juce::Array<juce::var> list;
        for (auto* param : plugin->getParameters())
        {
            if (list.size() >= limit)
                break;
            if (param->getName (128).isEmpty() || (filter.isNotEmpty() && ! param->getName (128).containsIgnoreCase (filter)))
                continue;
            list.add (paramJson (*param));
        }
        return juce::var (list);
    });

    api.add ("plugin.setParam", "Sets one parameter. params: slot (or track + plugin), param (index or name), and value (0..1) or text (as the plugin shows it, e.g. \"-6 dB\"). Returns the parameter as the plugin now has it",
             [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        auto& param = findParam (*plugin, p["param"]);
        if (! Api::has (p, "value") && ! Api::has (p, "text"))
            throw ApiError ("Give value (0..1) or text");
        setParam (param, p["value"], p["text"]);
        return paramJson (param);
    });

    api.add ("plugin.setParams", "Sets several parameters at once. params: slot (or track + plugin), values: {\"<name or index>\": 0..1, ...}. Returns each parameter as the plugin now has it",
             [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        auto* values = p["values"].getDynamicObject();
        if (values == nullptr)
            throw ApiError ("values must be an object {\"parameter name\": value, ...}");
        juce::Array<juce::var> changed;
        for (auto& prop : values->getProperties())
        {
            auto& param = findParam (*plugin, juce::var (prop.name.toString()));
            setParam (param, prop.value, {});
            changed.add (paramJson (param));
        }
        return juce::var (changed);
    });

    api.add ("plugin.programs", "The factory programs (presets) a plugin offers. params: slot (or track + plugin)", [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        juce::Array<juce::var> list;
        for (int i = 0; i < plugin->getNumPrograms(); ++i)
            list.add (juce::var (Obj().set ("index", i).set ("name", plugin->getProgramName (i)).set ("current", i == plugin->getCurrentProgram())));
        return juce::var (list);
    });

    api.add ("plugin.setProgram", "Loads a factory program. params: slot (or track + plugin), program (index or name)", [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        int index = -1;
        const auto& which = p["program"];
        if (which.isInt() || which.isInt64() || which.isDouble())
            index = (int) which;
        else
            for (int i = 0; i < plugin->getNumPrograms(); ++i)
                if (plugin->getProgramName (i).equalsIgnoreCase (which.toString()))
                    index = i;
        if (index < 0 || index >= plugin->getNumPrograms())
            throw ApiError ("No such program (plugin.programs lists them)");
        plugin->setCurrentProgram (index);
        return Api::ok();
    });

    api.add ("plugin.preset.save", "Writes the plugin's whole state to a file. params: slot (or track + plugin), file", [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        juce::MemoryBlock state;
        plugin->getStateInformation (state);
        const auto f = self->file (p);
        f.getParentDirectory().createDirectory();
        if (! f.replaceWithData (state.getData(), state.getSize()))
            throw ApiError ("Cannot write " + f.getFullPathName());
        return juce::var (Obj().set ("bytes", (int) state.getSize()));
    });

    api.add ("plugin.preset.load", "Restores a state written by plugin.preset.save. params: slot (or track + plugin), file", [self] (const juce::var& p)
    {
        auto* plugin = self->instance (self->slot (p));
        const auto f = self->file (p);
        juce::MemoryBlock state;
        if (! f.existsAsFile() || ! f.loadFileAsData (state))
            throw ApiError ("Cannot read " + f.getFullPathName());
        plugin->setStateInformation (state.getData(), (int) state.getSize());
        return Api::ok();
    });

    api.add ("plugin.editor", "Opens or closes a plugin's window. params: slot (or track + plugin), open (default true)", [self] (const juce::var& p)
    {
        Track* owner = nullptr;
        auto& s = self->slot (p, &owner);
        if (Api::flag (p, "open", true))
        {
            self->instance (s);
            if (self->app.openPluginEditor)
                self->app.openPluginEditor (owner->id, s.id);
        }
        else if (self->app.closePluginWindows)
            self->app.closePluginWindows (owner->id);
        return Api::ok();
    });
}
}
