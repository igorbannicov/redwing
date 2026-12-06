#include "Model.h"
#include <sstream>

const std::vector<std::string> PresetManager::categories { "Init", "Industrial", "Pad", "Lead", "Bass", "Pluck", "Keys", "FX", "Metal", "Metalcore", "Punk" };

namespace
{
    constexpr auto startupCategory = "Pad";
    constexpr auto startupName = "Three Heads";
    constexpr auto fileExtension = ".synthpreset";

    std::string numberText (double v)
    {
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%.9g", v);
        return buf;
    }

    std::string toXml (const pugi::xml_document& doc)
    {
        std::ostringstream ss;
        doc.save (ss, "  ", pugi::format_default, pugi::encoding_utf8);
        return ss.str();
    }
}

//==============================================================================
PresetManager::PresetManager (ParamAccess& p) : params (p)
{
    scan();

    bool ok = false;
    for (auto& line : cx::split (cx::readFile (getFavouritesFile(), ok), '\n'))
        if (const auto key = cx::trim (line); ! key.empty())
            favourites.push_back (key);
}

void PresetManager::loadStartup()
{
    if (const auto i = find (startupCategory, startupName, true); i >= 0)
        load (i);
}

fs::path PresetManager::getUserFolder()
{
    return cx::documentsFolder() / "Redwing" / "Synth" / "Presets";
}

fs::path PresetManager::getFavouritesFile()
{
    return getUserFolder().parent_path() / "favourites.txt";
}

std::string PresetManager::favouriteKey (int index) const
{
    const auto& p = presets[(size_t) index];
    return (p.factory ? "factory/" : "user/") + p.category + "/" + p.name;
}

bool PresetManager::isFavourite (int index) const
{
    return index >= 0 && index < (int) presets.size()
        && std::find (favourites.begin(), favourites.end(), favouriteKey (index)) != favourites.end();
}

void PresetManager::toggleFavourite (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return;

    const auto key = favouriteKey (index);
    const auto it = std::find (favourites.begin(), favourites.end(), key);
    if (it != favourites.end())
        favourites.erase (it);
    else
        favourites.push_back (key);

    std::string text;
    for (auto& f : favourites)
        text += (text.empty() ? "" : "\n") + f;
    cx::writeFile (getFavouritesFile(), text);
}

void PresetManager::scan()
{
    const auto wasFactory = current < 0 || presets[(size_t) current].factory;
    presets.clear();

    for (int i = 0; i < Embedded::presets.count; ++i)
    {
        const auto& e = Embedded::presets.files[i];
        std::string text ((const char*) e.data, e.size);
        pugi::xml_document doc;
        if (doc.load_buffer (text.data(), text.size()))
        {
            const auto root = doc.document_element();
            presets.push_back ({ root.attribute ("name").as_string(), root.attribute ("category").as_string ("Init"), true, text, {} });
        }
    }

    std::error_code ec;
    for (fs::recursive_directory_iterator it (getUserFolder(), ec), end; ! ec && it != end; it.increment (ec))
    {
        if (! it->is_regular_file (ec) || cx::lower (cx::fromPath (it->path().extension())) != fileExtension)
            continue;
        pugi::xml_document doc;
        if (doc.load_file (it->path().c_str()))
        {
            const auto root = doc.document_element();
            presets.push_back ({ root.attribute ("name").as_string (cx::fromPath (it->path().stem()).c_str()),
                                 root.attribute ("category").as_string (cx::fromPath (it->path().parent_path().filename()).c_str()),
                                 false, {}, it->path() });
        }
    }

    // Category order, factory before user, then by name
    auto categoryIndex = [] (const std::string& c)
    {
        const auto it = std::find (categories.begin(), categories.end(), c);
        return it != categories.end() ? (int) (it - categories.begin()) : (int) categories.size();   // unknown categories last
    };
    std::sort (presets.begin(), presets.end(), [&categoryIndex] (const Preset& a, const Preset& b)
    {
        const auto ca = categoryIndex (a.category), cb = categoryIndex (b.category);
        if (ca != cb)               return ca < cb;
        if (a.factory != b.factory) return a.factory;
        return cx::compareNatural (a.name, b.name) < 0;
    });

    // Keep pointing at the same preset after a rescan
    current = find (currentCategory, currentName, wasFactory);
}

int PresetManager::find (const std::string& category, const std::string& name, bool factory) const
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].category == category && presets[i].name == name && presets[i].factory == factory)
            return (int) i;
    return -1;
}

bool PresetManager::userPresetExists (const std::string& category, const std::string& name) const
{
    std::error_code ec;
    return fs::is_regular_file (getUserFolder() / cx::toPath (category) / cx::toPath (cx::legalFileName (name) + fileExtension), ec);
}

void PresetManager::apply (const pugi::xml_node& root)
{
    for (int i = 0; i < Pid::count; ++i)
    {
        const auto& def = Params::def (i);
        if (def.isGlobal())
            continue;

        auto normalised = def.toNormalised (def.def);
        for (auto e : root.children ("PARAM"))
            if (def.id == e.attribute ("id").as_string())
                normalised = def.toNormalised (def.snap ((float) e.attribute ("value").as_double()));

        if (params.getNormalised (i) != normalised)
            params.setNormalised (i, normalised);
    }
}

bool PresetManager::load (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return false;

    const auto& p = presets[(size_t) index];
    pugi::xml_document doc;
    const auto ok = p.factory ? doc.load_buffer (p.xml.data(), p.xml.size()) : doc.load_file (p.file.c_str());
    if (! ok)
        return false;

    const auto root = doc.document_element();
    apply (root);
    if (onLoad)
        onLoad (root);
    current = index;
    currentName = p.name;
    currentCategory = p.category;
    if (onChanged)
        onChanged();
    return true;
}

void PresetManager::step (int delta)
{
    if (presets.empty())
        return;

    if (current < 0)
    {
        load (0);
        return;
    }

    // Indices of the presets in the current category, then move within them with wrap-around
    std::vector<int> same;
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].category == presets[(size_t) current].category)
            same.push_back ((int) i);

    const auto pos = (int) (std::find (same.begin(), same.end(), current) - same.begin());
    const auto n = (int) same.size();
    load (same[(size_t) (((pos + delta) % n + n) % n)]);
}

bool PresetManager::save (const std::string& category, const std::string& name)
{
    pugi::xml_document doc;
    auto decl = doc.append_child (pugi::node_declaration);
    decl.append_attribute ("version") = "1.0";
    decl.append_attribute ("encoding") = "UTF-8";
    auto root = doc.append_child ("SynthPreset");
    root.append_attribute ("name") = name.c_str();
    root.append_attribute ("category") = category.c_str();
    root.append_attribute ("version") = 1;

    for (int i = 0; i < Pid::count; ++i)
        if (const auto& def = Params::def (i); ! def.isGlobal())
        {
            auto e = root.append_child ("PARAM");
            e.append_attribute ("id") = def.id.c_str();
            e.append_attribute ("value") = numberText (params.get (i)).c_str();
        }

    if (onSave)
        onSave (root);

    const auto file = getUserFolder() / cx::toPath (category) / cx::toPath (cx::legalFileName (name) + fileExtension);
    if (! cx::writeFile (file, toXml (doc)))
        return false;

    currentName = name;
    currentCategory = category;
    scan();
    current = find (category, name, false);
    if (onChanged)
        onChanged();
    return true;
}

void PresetManager::setCurrent (const std::string& category, const std::string& name)
{
    currentName = name;
    currentCategory = category;
    current = find (currentCategory, currentName, false);
    if (current < 0)
        current = find (currentCategory, currentName, true);
}

//==============================================================================
Model::Model (ParamAccess& p, Engine& e) : presets (p), params (p), engine (e)
{
    for (auto& c : ccMap)
        c = -1;

    presets.onSave = [this] (pugi::xml_node& root)
    {
        for (int o = 0; o < 2; ++o)
            if (! userRef[o].empty())
            {
                auto t = root.append_child ("TABLE");
                t.append_attribute ("osc") = o + 1;
                t.append_attribute ("file") = userRef[o].c_str();
            }
    };
    presets.onLoad = [this] (const pugi::xml_node& root)
    {
        std::string refs[2];
        for (auto t : root.children ("TABLE"))
            if (const auto o = t.attribute ("osc").as_int() - 1; o == 0 || o == 1)
                refs[o] = t.attribute ("file").as_string();
        for (int o = 0; o < 2; ++o)
            restoreUserTable (o, refs[o]);
    };
    presets.onChanged = [this] { markClean(); };

    presets.loadStartup();
}

Model::Snapshot Model::snapshot() const
{
    Snapshot snap;
    snap.params.reserve (Pid::count);
    for (int i = 0; i < Pid::count; ++i)
        snap.params.push_back (params.getNormalised (i));
    for (int o = 0; o < 2; ++o)
        snap.tables[o] = userRef[o];
    return snap;
}

void Model::restore (const Snapshot& snap)
{
    for (int o = 0; o < 2; ++o)
        restoreUserTable (o, snap.tables[o]);

    for (int i = 0; i < Pid::count && i < (int) snap.params.size(); ++i)
        if (! Params::def (i).isGlobal() && params.getNormalised (i) != snap.params[(size_t) i])
            params.setNormalised (i, snap.params[(size_t) i]);
}

bool Model::isModified() const
{
    if (! hasBaseline)
        return true;
    if (userRef[0] != baseline.tables[0] || userRef[1] != baseline.tables[1])
        return true;
    for (int i = 0; i < Pid::count; ++i)
        if (! Params::def (i).isGlobal() && std::abs (params.getNormalised (i) - baseline.params[(size_t) i]) > 1.0e-5f)
            return true;
    return false;
}

void Model::selectAb (int slot)
{
    if (slot == abSlot)
        return;

    abSlots[abSlot] = snapshot();
    abSlot = slot;
    if (abSlots[slot].params.empty())   // first visit: B starts as a copy of A
        abSlots[slot] = abSlots[1 - slot];
    restore (abSlots[slot]);
}

void Model::copyAbToOther()
{
    abSlots[1 - abSlot] = snapshot();
}

fs::path Model::getWavetableFolder()
{
    return PresetManager::getUserFolder().parent_path() / "Wavetables";
}

void Model::setUserTable (int osc, std::unique_ptr<Wavetable> table, const std::string& ref)
{
    // The audio thread may still be reading the old table this block: keep it a while before freeing
    const auto now = cx::millis();
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [now] (auto& g) { return now - g.second > 5000; }),
                     graveyard.end());
    if (userOwned[osc] != nullptr)
        graveyard.emplace_back (std::move (userOwned[osc]), now);

    userOwned[osc] = std::move (table);
    engine.synth.userTables.table[osc].store (userOwned[osc].get(), std::memory_order_release);
    userRef[osc] = ref;
}

bool Model::loadUserTable (int osc, const fs::path& file)
{
    auto table = Wavetable::fromFile (file);
    if (table == nullptr)
        return false;

    const auto folder = getWavetableFolder();
    const auto relative = file.lexically_relative (folder);
    const auto inside = ! relative.empty() && cx::fromPath (relative).rfind ("..", 0) != 0 && relative.is_relative();
    auto ref = inside ? cx::fromPath (relative) : cx::fromPath (file);
    if (inside)
        std::replace (ref.begin(), ref.end(), '\\', '/');
    setUserTable (osc, std::move (table), ref);
    userMissing[osc] = false;

    params.set (Pid::osc (osc, Pid::table), (float) Wavetables::userIndex);
    return true;
}

void Model::restoreUserTable (int osc, const std::string& ref)
{
    userMissing[osc] = false;
    if (ref == userRef[osc] && (ref.empty() || userOwned[osc] != nullptr))
        return;

    if (ref.empty())
    {
        setUserTable (osc, nullptr, {});
        return;
    }

    // Relative to the wavetable folder, then as an absolute path, then by file name anywhere in the folder
    std::error_code ec;
    const auto folder = getWavetableFolder();
    auto file = folder / cx::toPath (ref);
    if (! fs::is_regular_file (file, ec) && cx::toPath (ref).is_absolute())
        file = cx::toPath (ref);
    if (! fs::is_regular_file (file, ec))
    {
        const auto name = cx::toPath (ref).filename();
        for (fs::recursive_directory_iterator it (folder, ec), end; ! ec && it != end; it.increment (ec))
            if (it->path().filename() == name)
                file = it->path();
    }

    auto table = fs::is_regular_file (file, ec) ? Wavetable::fromFile (file) : nullptr;
    userMissing[osc] = table == nullptr;
    setUserTable (osc, std::move (table), ref);   // a missing table keeps its name, so saving the preset keeps the link
}

std::string Model::getUserTableName (int osc) const
{
    auto name = userRef[osc];
    if (const auto slash = name.find_last_of ("/\\"); slash != std::string::npos)
        name = name.substr (slash + 1);
    if (const auto dot = name.rfind ('.'); dot != std::string::npos)
        name = name.substr (0, dot);
    return name;
}

const Wavetable& Model::getTable (int osc) const
{
    const auto index = (int) params.get (Pid::osc (osc, Pid::table));
    if (index != Wavetables::userIndex)
        return Wavetables::get (index);
    return userOwned[osc] != nullptr ? *userOwned[osc] : Wavetables::get (0);
}

fs::path Model::getTuningFolder()
{
    return PresetManager::getUserFolder().parent_path() / "Tunings";
}

void Model::setTuning (std::unique_ptr<Tuning> tuning)
{
    // The audio thread may still be reading the old one this block: keep it a while before freeing
    const auto now = cx::millis();
    tuningGraveyard.erase (std::remove_if (tuningGraveyard.begin(), tuningGraveyard.end(), [now] (auto& g) { return now - g.second > 5000; }),
                           tuningGraveyard.end());
    if (tuningOwned != nullptr)
        tuningGraveyard.emplace_back (std::move (tuningOwned), now);
    tuningOwned = std::move (tuning);
    engine.synth.controllers.tuning.store (tuningOwned.get(), std::memory_order_release);
}

bool Model::loadTuning (const fs::path& scl)
{
    auto tuning = Tuning::fromFile (scl);
    if (tuning == nullptr)
        return false;
    setTuning (std::move (tuning));
    tuningFile = scl;
    return true;
}

void Model::resetTuning()
{
    setTuning (nullptr);
    tuningFile.clear();
}

std::string Model::getTuningName() const
{
    return tuningOwned != nullptr ? tuningOwned->name : std::string();
}

int Model::ccFor (int paramIndex) const
{
    for (int cc = 0; cc < 128; ++cc)
        if (ccMap[cc] == paramIndex)
            return cc;
    return -1;
}

void Model::forgetCc (int paramIndex)
{
    for (auto& c : ccMap)
        if (c == paramIndex)
            c = -1;
}

std::string Model::saveState() const
{
    pugi::xml_document doc;
    auto root = doc.append_child ("SynthState");
    root.append_attribute ("version") = 1;
    root.append_attribute ("presetName") = presets.getCurrentName().c_str();
    root.append_attribute ("presetCategory") = presets.getCurrentCategory().c_str();
    root.append_attribute ("presetModified") = isModified();

    std::string bindings;   // "cc:paramID;..."
    for (int cc = 0; cc < 128; ++cc)
        if (const auto i = ccMap[cc].load(); i >= 0 && i < Pid::count)
            bindings += (bindings.empty() ? "" : ";") + std::to_string (cc) + ":" + Params::def (i).id;
    root.append_attribute ("midiLearn") = bindings.c_str();
    root.append_attribute ("osc1UserTable") = userRef[0].c_str();
    root.append_attribute ("osc2UserTable") = userRef[1].c_str();
    root.append_attribute ("tuning") = cx::fromPath (tuningFile).c_str();

    for (int i = 0; i < Pid::count; ++i)
    {
        auto e = root.append_child ("PARAM");
        e.append_attribute ("id") = Params::def (i).id.c_str();
        e.append_attribute ("value") = numberText (params.get (i)).c_str();
    }
    return toXml (doc);
}

bool Model::loadState (const std::string& xml)
{
    pugi::xml_document doc;
    if (! doc.load_buffer (xml.data(), xml.size()) || std::string (doc.document_element().name()) != "SynthState")
        return false;

    const auto root = doc.document_element();
    for (int i = 0; i < Pid::count; ++i)
    {
        const auto& def = Params::def (i);
        auto value = def.def;
        for (auto e : root.children ("PARAM"))
            if (def.id == e.attribute ("id").as_string())
                value = def.snap ((float) e.attribute ("value").as_double());
        params.set (i, value);
    }

    restoreUserTable (0, root.attribute ("osc1UserTable").as_string());
    restoreUserTable (1, root.attribute ("osc2UserTable").as_string());

    // A tuning whose file is gone falls back to 12-TET
    if (const auto scl = cx::toPath (root.attribute ("tuning").as_string()); scl.empty() || ! loadTuning (scl))
        resetTuning();
    presets.setCurrent (root.attribute ("presetCategory").as_string ("Init"), root.attribute ("presetName").as_string ("Init"));
    if (root.attribute ("presetModified").as_bool (true))
        hasBaseline = false;
    else
        markClean();

    for (auto& c : ccMap)
        c = -1;
    for (auto& b : cx::split (root.attribute ("midiLearn").as_string(), ';'))
        if (const auto colon = b.find (':'); colon != std::string::npos)
            if (const auto index = Params::indexOf (b.substr (colon + 1)); index >= 0)
                ccMap[cx::clamp (0, 127, std::atoi (b.c_str()))] = index;
    return true;
}
