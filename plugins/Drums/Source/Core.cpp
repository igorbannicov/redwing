#include "Core.h"
#include <fstream>
#include <sstream>
#include <xmmintrin.h>
#include <cstring>

DrumsCore::DrumsCore (ParamAccess& p) : params (p)
{
    setDrumMap (DrumMaps::fromPreset (DrumMaps::presets().front()), DrumMaps::presets().front().name);
    if (const auto kit = findDefaultKit(); ! kit.empty())
        loadKit (kit);
    else
        setStatus ("No kit in " + cx::fromPath (kitsFolder()));
}

DrumsCore::~DrumsCore()
{
    exportCancel = true;
    if (exporter.joinable())
        exporter.join();
    loader.reset();
}

fs::path DrumsCore::kitsFolder()
{
    const auto chosen = Prefs::get ("kitsFolder");
    return chosen.empty() ? cx::documentsFolder() / "Redwing" / "DrumKits" : cx::toPath (chosen);
}

// Every drumkit XML under the kits folder (a kit folder may hold several variants: full, small...), every composite
// kit (<composite-kit>, CompositeKit.h) and every SFZ instrument (sfz files that others #include are parts, not instruments)
std::vector<fs::path> DrumsCore::findKits()
{
    std::vector<fs::path> found, sfz;
    std::error_code ec;
    for (fs::recursive_directory_iterator it (kitsFolder(), fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment (ec))
    {
        if (ec || ! it->is_regular_file (ec))
            continue;
        const auto ext = cx::lower (cx::fromPath (it->path().extension()));
        if (ext == ".sfz")
            sfz.push_back (it->path());
        if (ext == ".drumpack")
            found.push_back (it->path());
        if (ext != ".xml")
            continue;
        // The root element is near the top: no need to parse whole instrument files
        std::ifstream in (it->path(), std::ios::binary);
        char head[4096] {};
        in.read (head, sizeof (head) - 1);
        if (const std::string h (head, (size_t) in.gcount()); cx::contains (h, "<drumkit ") || cx::contains (h, "<drumkit>") || cx::contains (h, "<composite-kit"))
            found.push_back (it->path());
    }
    for (auto& f : Sfz::topLevel (sfz))
    {
        // Libraries keep alternative key maps and per-mic parts in folders of their own
        const auto where = cx::lower (cx::fromPath (f.parent_path().lexically_relative (kitsFolder())));
        if (! cx::contains (where, "keymap") && ! cx::contains (where, "mappings") && ! cx::contains (where, "default")
            && ! cx::contains (where, "ekit") && ! cx::contains (where, "multi"))
            found.push_back (f);
    }
    std::sort (found.begin(), found.end(), [] (const fs::path& a, const fs::path& b)
               { return cx::lower (cx::fromPath (a)) < cx::lower (cx::fromPath (b)); });
    return found;
}

// The first kit found, the "full" variant preferred
fs::path DrumsCore::findDefaultKit()
{
    fs::path best;
    auto isFull = [] (const fs::path& f) { return cx::lower (cx::fromPath (f.extension())) == ".xml" && cx::contains (cx::lower (cx::fromPath (f.filename())), "full"); };
    for (const auto& f : findKits())
        if (best.empty() || (isFull (f) && ! isFull (best)))
            best = f;
    return best;
}

fs::path DrumsCore::getKitFile() const
{
    const std::scoped_lock l (statusLock);
    return kitFile;
}

std::shared_ptr<const DrumKit> DrumsCore::getKit()
{
    const std::scoped_lock l (kitsLock);
    for (auto& k : kits)
        if (k.get() == currentKit.load())
            return k;
    return nullptr;
}

void DrumsCore::setDrumMap (const DrumMaps::Map& m, const std::string& name)
{
    for (size_t i = 0; i < m.size(); ++i)
        inputMap[i] = m[i];
    const std::scoped_lock l (statusLock);
    drumMapName = name;
}

DrumMaps::Map DrumsCore::getDrumMap() const
{
    DrumMaps::Map m;
    for (size_t i = 0; i < m.size(); ++i)
        m[i] = inputMap[i].load();
    return m;
}

std::string DrumsCore::getDrumMapName() const
{
    const std::scoped_lock l (statusLock);
    return drumMapName;
}

void DrumsCore::playNote (int note, float velocity)
{
    const auto w = auditionWrite.load (std::memory_order_relaxed);
    if (w - auditionRead.load (std::memory_order_acquire) >= auditionNotes.size())
        return;
    auditionNotes[w % auditionNotes.size()] = { note, velocity };
    auditionWrite.store (w + 1, std::memory_order_release);
}

float DrumsCore::takeHitFlash (int instrument)
{
    if (instrument < 0 || instrument >= (int) hitFlash.size())   // a kit may list more than the table holds
        return 0.0f;
    return hitFlash[(size_t) instrument].exchange (0.0f);
}

float DrumsCore::takeChannelPeak (int channel)
{
    return channelPeaks[(size_t) channel].exchange (0.0f);
}

void DrumsCore::setKitFile (const fs::path& f, std::vector<KitSwap> swaps)
{
    const std::scoped_lock l (statusLock);
    kitFile = f;
    kitSwaps = std::move (swaps);
}

std::vector<KitSwap> DrumsCore::getSwaps() const
{
    const std::scoped_lock l (statusLock);
    return kitSwaps;
}

// The kit's top folder in the kits folder names it (an SFZ library keeps its programs deeper,
// e.g. SM Drums\Programs\SM_Drums_kit.sfz)
std::string DrumsCore::kitTitle (const fs::path& file)
{
    const auto rel = file.lexically_relative (kitsFolder());
    const auto folder = cx::fromPath (rel.empty() || rel.begin() == rel.end() ? file.parent_path().filename() : *rel.begin());
    auto variant = cx::fromPath (file.stem());
    if (cx::startsWith (variant, folder + "_"))
        variant = variant.substr (folder.size() + 1);
    return variant == folder ? folder : folder + "  /  " + variant;
}

void DrumsCore::setStatus (const std::string& s)
{
    const std::scoped_lock l (statusLock);
    kitStatus = s;
}

std::string DrumsCore::getKitStatus() const
{
    const std::scoped_lock l (statusLock);
    return kitStatus;
}

void DrumsCore::loadKit (const fs::path& kitXml, bool resetMixerWhenLoaded, std::vector<KitSwap> swaps)
{
    loader.reset();
    resetMixerOnInstall = resetMixerWhenLoaded;
    setKitFile (kitXml, swaps);
    loader = std::make_unique<Loader>();
    loader->thread = std::thread ([this, kitXml, swaps, l = loader.get()]
    {
        setStatus (tr ("Loading ") + cx::fromPath (kitXml.parent_path().filename()) + "...");
        std::string error;
        auto kit = KitCache::get (kitXml, swaps, Prefs::sampleBits(), error, &l->cancel);
        if (kit == nullptr)
        {
            if (! l->cancel)
                setStatus (tr ("Kit not loaded: ") + error);
            return;
        }
        installKit (std::move (kit), true);
    });
}

std::string DrumsCore::loadKitNow (const fs::path& kitXml, std::vector<KitSwap> swaps)
{
    loader.reset();
    resetMixerOnInstall = true;
    setKitFile (kitXml, swaps);
    std::string error;
    auto kit = KitCache::get (kitXml, swaps, Prefs::sampleBits(), error);
    if (kit == nullptr)
        return error.empty() ? "unknown error" : error;
    installKit (std::move (kit), false);
    return {};
}

void DrumsCore::installKit (std::shared_ptr<const DrumKit> kit, bool fromLoader)
{
    const auto* fresh = kit.get();
    setStatus (kit->name + ", " + std::to_string (kit->instruments.size()) + tr (" instruments, ")
               + cx::fixed ((double) kit->bytes() / (1024.0 * 1024.0 * 1024.0), 2) + " GB");
    if (resetMixerOnInstall.exchange (false))
    {
        if (! fromLoader)
            resetMixer (*kit);
        else
        {
            // Done by idle() on the message thread; skipped if the host restores a session before (it brings its own mixer)
            const std::scoped_lock l (statusLock);
            pendingReset = kit;
            pendingGeneration = stateGeneration.load();
        }
    }
    {
        const std::scoped_lock l (kitsLock);
        kits.push_back (std::move (kit));
    }
    currentKit = fresh;

    // Let go of the old kit once the audio thread plays the new one (a few seconds at most, if audio is stopped);
    // the cache frees it when no other instance uses it
    for (int i = 0; i < 60 && playingKit.load() != fresh && playingKit.load() != nullptr; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (50));

    const std::scoped_lock l (kitsLock);
    kits.erase (std::remove_if (kits.begin(), kits.end(), [fresh] (auto& k) { return k.get() != fresh; }), kits.end());
}

void DrumsCore::idle()
{
    std::shared_ptr<const DrumKit> kit;
    {
        const std::scoped_lock l (statusLock);
        if (pendingReset != nullptr && pendingGeneration == stateGeneration.load())
            kit = pendingReset;
        pendingReset = nullptr;
    }
    if (kit != nullptr)
        resetMixer (*kit);
}

namespace
{
    // The current file as a kit saved from Drums: it can be written over. Its base and swaps come along.
    bool readSavedKit (const fs::path& file, fs::path& base, std::vector<KitSwap>& swaps)
    {
        pugi::xml_document doc;
        if (cx::lower (cx::fromPath (file.extension())) != ".xml" || ! doc.load_file (file.c_str()))
            return false;
        const auto root = doc.child ("composite-kit");
        if (! root || root.child ("piece"))
            return false;
        auto resolve = [&file] (const char* p)
        {
            const auto path = cx::toPath (Sfz::backslashes (p));
            return (path.is_absolute() ? path : file.parent_path() / path).lexically_normal();
        };
        base = resolve (root.child ("base").attribute ("kit").as_string());
        for (auto s : root.children ("swap"))
            swaps.push_back ({ s.attribute ("slot").as_string(), resolve (s.attribute ("kit").as_string()), s.attribute ("piece").as_string() });
        return true;
    }

    bool isKitSetting (const std::string& id)
    {
        return cx::startsWith (id, "mic") || id == "bleed" || id == "glue" || id == "master" || id == "velCurve" || id == "humanVel" || id == "humanTime";
    }
}

fs::path DrumsCore::myKitFile (const std::string& name) const
{
    std::string clean;
    for (auto c : name)
        clean += std::strchr ("<>:\"/\\|?*", c) != nullptr || (unsigned char) c < 32 ? '_' : c;
    clean = cx::trim (clean);
    while (! clean.empty() && clean.back() == '.')
        clean.pop_back();

    const auto folder = kitsFolder() / "My Kits";
    const auto current = getKitFile();
    fs::path base;
    std::vector<KitSwap> ignored;
    const auto canOverwrite = readSavedKit (current, base, ignored);
    auto file = folder / cx::toPath (clean + ".xml");
    std::error_code ec;
    for (int n = 2; fs::exists (file, ec) && ! (canOverwrite && fs::equivalent (file, current, ec)); ++n)
        file = folder / cx::toPath (clean + " " + std::to_string (n) + ".xml");
    return file;
}

void DrumsCore::exportPack (const fs::path& file, const std::string& name)
{
    exportCancel = true;
    if (exporter.joinable())
        exporter.join();
    exportCancel = false;

    std::map<std::string, float> settings;
    for (int i = 0; i < Pid::count; ++i)
        if (const auto& id = Params::def (i).id; isKitSetting (id))
            settings[id] = param (i);
    const auto kitPath = getKitFile();
    const auto swaps = getSwaps();

    exporter = std::thread ([this, file, name, settings, kitPath, swaps]
    {
        setStatus (tr ("Pack: reading the kit at 24 bits..."));
        std::string error;
        const auto kit = KitCache::get (kitPath, swaps, 24, error, &exportCancel);
        if (kit != nullptr)
            error = DrumKit::savePack (*kit, name, settings, file, [this] (float done) { setStatus (tr ("Pack: ") + std::to_string ((int) (done * 100.0f)) + " %"); }, &exportCancel);
        std::error_code ec;
        setStatus (error.empty() ? tr ("Pack saved, ") + cx::fixed ((double) fs::file_size (file, ec) / (1024.0 * 1024.0 * 1024.0), 2) + " GB: " + name
                                 : tr ("Pack not saved: ") + error);
    });
}

std::string DrumsCore::saveKit (const fs::path& file, const std::string& name)
{
    const auto current = getKitFile();
    if (current.empty())
        return "no kit to save";

    // On top of a saved kit: its base and swaps, the session's swaps win
    auto base = current;
    std::vector<KitSwap> swaps;
    readSavedKit (current, base, swaps);
    for (const auto& s : getSwaps())
    {
        swaps.erase (std::remove_if (swaps.begin(), swaps.end(), [&s] (const KitSwap& o) { return o.slot == s.slot; }), swaps.end());
        swaps.push_back (s);
    }

    auto relative = [&file] (const fs::path& p)
    {
        const auto r = p.lexically_relative (file.parent_path());
        return cx::fromPath (r.empty() ? p : r);
    };
    pugi::xml_document doc;
    auto root = doc.append_child ("composite-kit");
    root.append_attribute ("name") = name.c_str();
    root.append_child ("base").append_attribute ("kit") = relative (base).c_str();
    for (const auto& s : swaps)
    {
        auto n = root.append_child ("swap");
        n.append_attribute ("slot") = s.slot.c_str();
        n.append_attribute ("kit") = relative (s.kit).c_str();
        n.append_attribute ("piece") = s.piece.c_str();
    }
    for (int i = 0; i < Pid::count; ++i)
        if (const auto& id = Params::def (i).id; isKitSetting (id))
        {
            auto p = root.append_child ("PARAM");
            p.append_attribute ("id") = id.c_str();
            p.append_attribute ("value") = param (i);
        }

    std::error_code ec;
    fs::create_directories (file.parent_path(), ec);
    if (! doc.save_file (file.c_str()))
        return "can't write " + cx::fromPath (file);

    // It's what's playing now: no need to load it, and the session remembers the new file
    setKitFile (file, {});
    setStatus (tr ("Saved as ") + name);
    return {};
}

// Every mic at unity on the main bus, panned where the kit puts it
void DrumsCore::resetMixer (const DrumKit& kit)
{
    for (int m = 0; m < numMics; ++m)
    {
        params.set (Pid::mic (m, Pid::vol), 0.0f);
        params.set (Pid::mic (m, Pid::pan), (size_t) m < kit.pan.size() ? kit.pan[(size_t) m] : 0.0f);
        // Trigger channels (some DrumGizmo kits have them: clicks for drum modules) start muted
        params.set (Pid::mic (m, Pid::mute), m < kit.numChannels() && cx::contains (cx::lower (kit.channels[(size_t) m]), "trigger") ? 1.0f : 0.0f);
        params.set (Pid::mic (m, Pid::solo), 0.0f);
        params.set (Pid::mic (m, Pid::phase), 0.0f);
        params.set (Pid::mic (m, Pid::out), 0.0f);
        for (auto f : { Pid::low, Pid::mid, Pid::high, Pid::comp })
            params.set (Pid::mic (m, f), 0.0f);
    }

    // A saved kit brings its own
    for (const auto& [id, value] : kit.settings)
        if (const auto index = Params::indexOf (id); index >= 0)
            params.set (index, Params::def (index).snap (value));
}

// Mixer settings -> per kit channel gains and bus. Gains glide (~20 ms) so moving a fader doesn't click; a mic
// sent to an output the host hasn't enabled plays on the main bus.
void DrumsCore::updateMix (const DrumKit& kit, const std::array<bool, maxBuses>& busActive, int numSamples)
{
    const auto numChannels = std::min (DrumEngine::maxChannels, kit.numChannels());
    bool anySolo = false;
    for (int m = 0; m < std::min (numMics, numChannels); ++m)
        anySolo = anySolo || param (Pid::mic (m, Pid::solo)) > 0.5f;

    const auto glide = mixFresh ? 1.0f : 1.0f - (float) std::exp (-numSamples / (0.02 * hostRate));
    mixFresh = false;

    for (int c = 0; c < numChannels; ++c)
    {
        auto gain = 1.0f, pan = (size_t) c < kit.pan.size() ? kit.pan[(size_t) c] : 0.0f;
        auto bus = 0;
        if (c < numMics)
        {
            const auto silent = param (Pid::mic (c, Pid::mute)) > 0.5f || (anySolo && param (Pid::mic (c, Pid::solo)) < 0.5f);
            const auto vol = param (Pid::mic (c, Pid::vol));
            gain = silent || vol <= -60.0f ? 0.0f : cx::dbToGain (vol);
            if (param (Pid::mic (c, Pid::phase)) > 0.5f)
                gain = -gain;
            pan = param (Pid::mic (c, Pid::pan));
            bus = cx::clamp (0, maxBuses - 1, (int) param (Pid::mic (c, Pid::out)));
            if (! busActive[(size_t) bus])
                bus = 0;
        }

        const auto angle = (pan + 1.0f) * cx::pi * 0.25f;
        const auto left = gain * std::cos (angle) * cx::sqrt2;
        const auto right = gain * std::sin (angle) * cx::sqrt2;
        auto& l = mix.left[(size_t) c];
        auto& r = mix.right[(size_t) c];
        if (mix.bus[(size_t) c] != bus)
        {
            mix.bus[(size_t) c] = bus;
            l = left;
            r = right;
        }
        l += (left - l) * glide;
        r += (right - r) * glide;
    }
    mix.bleed = param (Pid::bleed);
}

// The built-in groove: while the host's transport runs it follows it (bars line up with the host's); with the host
// stopped, standalone or offline it runs on its own clock from when Play is pressed. Tempo from the host, else the
// Tempo parameter.
template <typename Emit>
void DrumsCore::playGroove (int n, const Transport& t, Emit&& emit)
{
    const auto on = param (Pid::grooveOn) > 0.5f;
    hostBpm = (float) t.bpm;
    const auto bpm = cx::clamp (20.0, 400.0, t.bpm > 0.0 ? t.bpm : (double) param (Pid::tempo));

    if (! on)
    {
        grooveRunning = false;
        grooveStepNow = -1;
        return;
    }

    double ppqStart;
    if (! t.freeRunning && t.playing && t.hasPpq)
    {
        grooveRunning = false;
        ppqStart = t.ppq;
    }
    else
    {
        if (! grooveRunning)
            ownPpq = 0.0;
        grooveRunning = true;
        ppqStart = ownPpq;
    }

    const auto& list = Grooves::all();
    const auto& groove = list[(size_t) cx::clamp (0, (int) list.size() - 1, (int) param (Pid::groove))];
    const auto spq = groove.stepsPerQuarter, steps = groove.steps();
    const auto samplesPerQuarter = hostRate * 60.0 / bpm;
    const auto ppqEnd = ppqStart + n / samplesPerQuarter;
    ownPpq = ppqEnd;

    const auto every = Grooves::fillEveryBars[cx::clamp (0, 2, (int) param (Pid::grooveFill))];

    for (auto k = (int64_t) std::ceil (ppqStart * spq - 1.0e-9); (double) k / spq < ppqEnd; ++k)
    {
        if (k < 0)
            continue;
        const auto bar = (int) (k / groove.barSteps), inBar = (int) (k % groove.barSteps), s = (int) (k % steps);
        const auto fill = every > 0 && bar % every == every - 1;
        const auto crash = every > 0 && bar % every == 0;
        const auto at = cx::clamp (0, n - 1, (int) std::lround (((double) k / spq - ppqStart) * samplesPerQuarter));
        Grooves::step (groove, s, inBar, fill, crash, [&] (int note, float velocity) { emit (at, note, velocity); });
        grooveStepNow = fill ? steps + inBar : s;   // the pattern view shows the fill bar after the pattern
        grooveFillNow = fill && inBar >= groove.barSteps / 2;
    }
}

void DrumsCore::prepare (double sampleRate, int maxBlock)
{
    for (auto& b : channelBuffers)
        b.assign ((size_t) std::max (1, maxBlock), 0.0f);
    for (auto& eq : eqs)
        eq.prepare (sampleRate);
    for (auto& comp : comps)
        comp.prepare (sampleRate);
    glue.prepare (sampleRate);
    hostRate = sampleRate;
    mixFresh = true;
    numPending = 0;
    grooveRunning = false;
    engine.prepare (sampleRate);
    masterNow = masterTarget = cx::dbToGain (param (Pid::master));
    masterSteps = 0;
}

void DrumsCore::process (float* const* outs, int n, const NoteIn* notes, int numNotes, const Transport& transport)
{
    // No denormals in here (flush to zero, denormals are zero)
    const auto csr = _mm_getcsr();
    _mm_setcsr (csr | 0x8040);
    struct Restore { unsigned int csr; ~Restore() { _mm_setcsr (csr); } } restore { csr };

    std::array<bool, maxBuses> busActive {};
    for (int b = 0; b < maxBuses; ++b)
        if (outs[2 * b] != nullptr && outs[2 * b + 1] != nullptr)
        {
            busActive[(size_t) b] = true;
            std::fill (outs[2 * b], outs[2 * b] + n, 0.0f);
            std::fill (outs[2 * b + 1], outs[2 * b + 1] + n, 0.0f);
        }

    if (const auto* k = currentKit.load(); k != engine.getKit())
    {
        engine.setKit (k);
        mixFresh = true;
    }
    playingKit = engine.getKit();

    if (! busActive[0])
        return;
    const auto* kit = engine.getKit();
    const auto numChannels = kit != nullptr ? std::min (DrumEngine::maxChannels, kit->numChannels()) : 0;
    for (int c = 0; c < DrumEngine::maxChannels; ++c)
    {
        auto& b = channelBuffers[(size_t) c];
        if ((int) b.size() < n)   // a host may send a bigger block than announced
            b.resize ((size_t) n);
        if (c < numChannels)
            std::fill (b.begin(), b.begin() + n, 0.0f);
        channelPointers[(size_t) c] = b.data();
    }
    auto* const* channels = channelPointers.data();
    if (kit != nullptr)
        updateMix (*kit, busActive, n);
    engine.setVelocityCurve (param (Pid::velCurve));

    // This block's hits: delayed ones from earlier blocks, pads clicked in the editor, then the MIDI input with
    // humanize applied (a delayed hit may land in a later block)
    int numEvents = 0;
    auto addEvent = [&] (int at, int note, float velocity)
    {
        if (numEvents < (int) events.size())
            events[(size_t) numEvents++] = { at, note, velocity };
    };

    int kept = 0;
    for (int i = 0; i < numPending; ++i)
    {
        auto p = pending[(size_t) i];
        if (p.at < n)
            addEvent (p.at, p.note, p.velocity);
        else
        {
            p.at -= n;
            pending[(size_t) kept++] = p;
        }
    }
    numPending = kept;

    {
        const auto w = auditionWrite.load (std::memory_order_acquire);
        auto r = auditionRead.load (std::memory_order_relaxed);
        for (; r != w; ++r)
        {
            const auto& a = auditionNotes[r % auditionNotes.size()];
            addEvent (0, a.note, a.velocity);
        }
        auditionRead.store (r, std::memory_order_release);
    }

    const auto spread = param (Pid::humanVel) * 0.0025f;
    const auto maxDelay = param (Pid::humanTime) * 0.001 * hostRate;
    auto addHumanized = [&] (int at, int note, float velocity)
    {
        if (spread > 0.0f)
            velocity = cx::clamp (0.01f, 1.0f, velocity + (random.nextFloat() * 2.0f - 1.0f) * spread);
        at += (int) (random.nextFloat() * maxDelay);
        if (at < n)
            addEvent (at, note, velocity);
        else if (numPending < (int) pending.size())
            pending[(size_t) numPending++] = { at - n, note, velocity };
    };

    for (int i = 0; i < numNotes; ++i)
    {
        // The drum map turns the note into a Drums note (or drops it)
        const auto in = notes[i].note & 127;
        lastNoteIn = in;
        ++notesIn;
        if (const auto note = inputMap[(size_t) in].load(); note >= 0)
            addHumanized (cx::clamp (0, n - 1, notes[i].at), note, notes[i].velocity);
    }

    playGroove (n, transport, addHumanized);

    std::sort (events.begin(), events.begin() + numEvents, [] (const Event& a, const Event& b) { return a.at < b.at; });

    int pos = 0;
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events[(size_t) i];
        engine.render (channels, pos, e.at - pos, mix);
        pos = e.at;
        engine.noteOn (e.note, e.velocity);
        if (kit != nullptr && e.note >= 0 && e.note < 128)
            if (const auto inst = kit->noteToInstrument[(size_t) e.note]; inst >= 0 && inst < (int) hitFlash.size())
            {
                auto& flash = hitFlash[(size_t) inst];
                flash = std::max (flash.load(), e.velocity);
            }
    }
    engine.render (channels, pos, n - pos, mix);

    // Mixer strips: EQ and compressor on each mic, then its fader, pan and output; the glue on the main mix
    for (int c = 0; c < numChannels; ++c)
    {
        const auto gl = mix.left[(size_t) c], gr = mix.right[(size_t) c];
        if (gl == 0.0f && gr == 0.0f)
            continue;

        auto* d = channels[c];
        if (c < numMics)
        {
            eqs[(size_t) c].process (d, n, param (Pid::mic (c, Pid::low)), param (Pid::mic (c, Pid::mid)), param (Pid::mic (c, Pid::high)));
            comps[(size_t) c].process (d, nullptr, n, param (Pid::mic (c, Pid::comp)) * 0.01f);
        }

        const auto bus = (size_t) mix.bus[(size_t) c];
        auto* l = outs[2 * bus];
        auto* r = outs[2 * bus + 1];
        auto top = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            l[i] += d[i] * gl;
            r[i] += d[i] * gr;
            top = std::max (top, std::abs (d[i]));
        }
        auto& peak = channelPeaks[(size_t) c];
        peak = std::max (peak.load(), top * std::max (std::abs (gl), std::abs (gr)));
    }
    glue.process (outs[0], outs[1], n, param (Pid::glue) * 0.01f);

    // Master: a 20 ms ramp to a new value, on every output
    if (const auto target = cx::dbToGain (param (Pid::master)); target != masterTarget)
    {
        masterTarget = target;
        masterSteps = std::max (1, (int) (0.02 * hostRate));
        masterStep = (target - masterNow) / (float) masterSteps;
    }
    for (int i = 0; i < n; ++i)
    {
        if (masterSteps > 0)
        {
            masterNow += masterStep;
            if (--masterSteps == 0)
                masterNow = masterTarget;
        }
        for (int b = 0; b < maxBuses; ++b)
            if (busActive[(size_t) b])
            {
                outs[2 * b][i] *= masterNow;
                outs[2 * b + 1][i] *= masterNow;
            }
    }
}

fs::path DrumsCore::writeGrooveMidi (const fs::path& target)
{
    const auto& list = Grooves::all();
    const auto& g = list[(size_t) cx::clamp (0, (int) list.size() - 1, (int) param (Pid::groove))];
    const auto every = Grooves::fillEveryBars[cx::clamp (0, 2, (int) param (Pid::grooveFill))];
    const auto host = hostBpm.load();
    const auto bpm = host > 0.0f ? (double) host : (double) param (Pid::tempo);
    const auto map = getDrumMap();

    const auto notes = Grooves::toMidiNotes (g, every, [&map] (int note) { return DrumMaps::noteFor (map, note); });
    auto file = target;
    if (file.empty())
        file = cx::documentsFolder() / "Redwing" / "DrumMidi"
             / cx::toPath (cx::legalFileName (std::string ("Drums ") + g.category + " - " + g.name + " " + std::to_string (cx::roundInt (bpm)) + " BPM") + ".mid");
    cx::writeFile (file, Grooves::midiFile (g, notes, bpm));
    return file;
}

std::string DrumsCore::saveState() const
{
    pugi::xml_document doc;
    auto root = doc.append_child ("DrumsState");
    std::string map;
    for (auto& n : inputMap)
        map += (map.empty() ? "" : ",") + std::to_string (n.load());
    root.append_attribute ("drumMap") = map.c_str();
    {
        const std::scoped_lock l (statusLock);
        root.append_attribute ("kitFile") = cx::fromPath (kitFile).c_str();
        root.append_attribute ("drumMapName") = drumMapName.c_str();
        for (const auto& s : kitSwaps)
        {
            auto n = root.append_child ("SWAP");
            n.append_attribute ("slot") = s.slot.c_str();
            n.append_attribute ("kit") = cx::fromPath (s.kit).c_str();
            n.append_attribute ("piece") = s.piece.c_str();
        }
    }
    for (int i = 0; i < Pid::count; ++i)
    {
        auto p = root.append_child ("PARAM");
        p.append_attribute ("id") = Params::def (i).id.c_str();
        p.append_attribute ("value") = param (i);
    }
    std::ostringstream out;
    doc.save (out, "", pugi::format_raw);
    return out.str();
}

void DrumsCore::loadState (const std::string& xml)
{
    pugi::xml_document doc;
    if (! doc.load_string (xml.c_str()))
        return;
    const auto root = doc.child ("DrumsState");
    if (! root)
        return;

    for (auto p : root.children ("PARAM"))
        if (const auto index = Params::indexOf (p.attribute ("id").as_string()); index >= 0)
            params.set (index, Params::def (index).snap (p.attribute ("value").as_float()));

    const auto map = cx::split (root.attribute ("drumMap").as_string(), ',');
    if (map.size() == 128)
    {
        DrumMaps::Map m;
        for (size_t i = 0; i < 128; ++i)
            m[i] = cx::clamp (-1, 127, std::atoi (map[i].c_str()));
        setDrumMap (m, root.attribute ("drumMapName").as_string());
    }

    const auto wanted = cx::toPath (root.attribute ("kitFile").as_string());
    std::vector<KitSwap> swaps;
    for (auto n : root.children ("SWAP"))
        swaps.push_back ({ n.attribute ("slot").as_string(), cx::toPath (n.attribute ("kit").as_string()), n.attribute ("piece").as_string() });
    bool same;
    {
        const std::scoped_lock l (statusLock);
        same = wanted == kitFile && swaps == kitSwaps;
    }
    resetMixerOnInstall = false;   // the restored mixer belongs to this session
    ++stateGeneration;
    std::error_code ec;
    if (! wanted.empty() && fs::is_regular_file (wanted, ec) && ! same)
        loadKit (wanted, false, std::move (swaps));
}
