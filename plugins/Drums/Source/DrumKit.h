#pragma once

#include "../../Shared/Common.h"
#include "../../Shared/Wav.h"
#include "KitPieces.h"
#include <functional>
#include "../../libs/pugixml/pugixml.hpp"
#include <map>
#include <mutex>
#include <thread>

// A multi-mic drum kit in the DrumGizmo layout: a drumkit XML (mic channels, instruments, which mics are aimed at
// each instrument, choke groups), one XML per instrument (every recorded hit with its measured power and the WAV
// channels holding each mic), and a midimap XML (note -> instrument). Everything is read into RAM as 16 bit, each
// mic channel of each hit normalised to its own peak, so quiet hits and cymbal tails keep their resolution, and cut
// where it falls below -90 dBFS (a mic far from the hit drum goes quiet long before a cymbal does).
// A piece of the kit played by another one: `slot` (a piece of the kit) by `piece` from the kit file `kit` (KitSwap.h)
struct KitSwap
{
    std::string slot;
    fs::path kit;
    std::string piece;
    bool operator== (const KitSwap& o) const { return slot == o.slot && kit == o.kit && piece == o.piece; }
};

struct DrumKit
{
    struct Hit
    {
        float logPower = 0;              // log of the loudness the kit author measured for this hit
        int length = 0;                  // samples at the kit's rate, the longest channel
        std::vector<int16_t> data;       // all channels back to back
        std::vector<uint8_t> low;        // kept at 24 bits: the low byte of each sample of `data`; empty at 16 bits
        std::vector<size_t> offset;      // per kit channel: where its samples start in `data`
        std::vector<int> channelLength;  // per kit channel: how many samples it has (0 = nothing for this hit)
        std::vector<float> scale;        // per kit channel, int16 -> float
        int loVel = 1, hiVel = 127;      // SFZ kits: the velocities this hit is written for
        int velTop = 0;                  // ... and the velocity of full gain within them (amp_velcurve), 0: SFZ's default curve

        // Sample i of `data`, in the same units at 16 and 24 bits (times `scale` = audio)
        float sample (size_t i) const { return low.empty() ? (float) data[i] : (float) data[i] + (float) low[i] / 256.0f; }
    };

    struct Instrument
    {
        std::string piece;               // the drum it belongs to, if its name doesn't tell (pieceOf)
        std::string name, group;         // hits in the same group cut each other off (hi-hat)
        std::vector<Hit> hits;           // sorted by power, quietest first
        std::vector<char> main;          // per kit channel: the mic is aimed at this instrument (others are bleed)
        bool velocityLayers = false;     // SFZ kits: velocity picks among the hits written for it, not by loudness
        float ampVeltrack = 1.0f;        // ... and also sets the gain: SFZ's amp_veltrack, 0..1
    };

    std::string name, description;
    std::map<std::string, float> settings;   // a saved kit: its mixer and feel, parameter id -> value (CompositeKit.h)
    std::vector<std::string> credits;        // who made it and its licence, from the kit's README (About box)
    double sampleRate = 44100.0;
    std::vector<std::string> channels;
    std::vector<Instrument> instruments;
    std::array<int, 128> noteToInstrument;   // -1 = nothing on that note
    std::vector<float> pan;                  // per kit channel, -1..1: where the mic sits (drummer's view)

    int numChannels() const { return (int) channels.size(); }

    size_t bytes() const
    {
        size_t n = 0;
        for (auto& i : instruments)
            for (auto& h : i.hits)
                n += h.data.size() * sizeof (int16_t) + h.low.size();
        return n;
    }

    static std::string pieceOf (const Instrument& inst)
    {
        return inst.piece.empty() ? PieceKind::pieceKey (inst.name, PieceKind::kindOf (inst.name)) : inst.piece;
    }

    // Swapping pieces of a kit (KitSwap.h)
    struct PieceInfo { std::string key, id; };
    static std::vector<PieceInfo> listPieces (const fs::path& file);
    static std::vector<int> closeMics (const DrumKit& kit, const std::vector<int>& instruments, float& peak);
    static bool applySwaps (DrumKit& kit, const fs::path& kitFile, const std::vector<KitSwap>& swaps, std::string& error, const std::atomic<bool>* cancel);

    // How the next kit is kept in memory: 16 or 24 bits (KitCache sets it for each load)
    inline static std::atomic<int> storageBits { 16 };

    // .drumpack packs (Pack.cpp): the whole kit, its samples at 24 bits, in one encrypted file. The kit given must be at 24 bits.
    static std::string savePack (const DrumKit& kit, const std::string& name, const std::map<std::string, float>& settings, const fs::path& file,
                                 const std::function<void (float)>& progress, const std::atomic<bool>* cancel);
    static std::unique_ptr<DrumKit> loadPack (const fs::path& file, std::string& error, const std::atomic<bool>* cancel);
    static std::vector<PieceInfo> listPackPieces (const fs::path& file);

    // Reads the whole kit; on failure returns nullptr and says why in `error`.
    static std::unique_ptr<DrumKit> load (const fs::path& kitXml, std::string& error, const std::atomic<bool>* cancel = nullptr)
    {
        if (cx::lower (cx::fromPath (kitXml.extension())) == ".sfz")
            return loadSfz (kitXml, error, cancel);
        if (cx::lower (cx::fromPath (kitXml.extension())) == ".drumpack")
            return loadPack (kitXml, error, cancel);

        pugi::xml_document doc;
        if (doc.load_file (kitXml.c_str()) && doc.child ("composite-kit"))
            return loadComposite (kitXml, doc.child ("composite-kit"), error, cancel);
        const auto root = doc.child ("drumkit");
        if (! root)
        {
            error = "not a drumkit file: " + cx::fromPath (kitXml);
            return nullptr;
        }

        auto kit = std::make_unique<DrumKit>();
        kit->name = root.attribute ("name").as_string (cx::fromPath (kitXml.stem()).c_str());
        kit->description = root.attribute ("description").as_string();
        kit->sampleRate = root.attribute ("samplerate").as_double (44100.0);

        kit->credits = readCredits (kitXml.parent_path());
        kit->noteToInstrument.fill (-1);

        for (auto c : root.child ("channels").children ("channel"))
            kit->channels.push_back (c.attribute ("name").as_string());

        const auto numChannels = kit->numChannels();
        if (numChannels == 0)
        {
            error = "the kit lists no channels";
            return nullptr;
        }
        auto channelIndex = [&kit] (const std::string& n) -> int
        {
            const auto it = std::find (kit->channels.begin(), kit->channels.end(), n);
            return it == kit->channels.end() ? -1 : (int) (it - kit->channels.begin());
        };

        // Instrument file + its channel map (instrument channel name -> kit channel index)
        struct Pending { fs::path file; std::map<std::string, int> channelMap; };
        std::vector<Pending> pending;

        for (auto in : root.child ("instruments").children ("instrument"))
        {
            Instrument inst;
            inst.name = in.attribute ("name").as_string();
            inst.group = in.attribute ("group").as_string();
            inst.main.assign ((size_t) numChannels, 0);

            Pending p;
            p.file = kitXml.parent_path() / cx::toPath (in.attribute ("file").as_string());
            for (auto cm : in.children ("channelmap"))
            {
                const auto out = channelIndex (cm.attribute ("out").as_string());
                if (out < 0)
                    continue;
                p.channelMap[cm.attribute ("in").as_string()] = out;
                if (cm.attribute ("main").as_bool())
                    inst.main[(size_t) out] = 1;
            }

            kit->instruments.push_back (std::move (inst));
            pending.push_back (std::move (p));
        }

        // Read the instruments in parallel: the kit is gigabytes of WAV
        std::atomic<int> next { 0 };
        std::vector<std::string> errors (pending.size());
        auto worker = [&]
        {
            for (int i; (i = next++) < (int) pending.size();)
                if (cancel == nullptr || ! cancel->load())
                    errors[(size_t) i] = loadInstrument (kit->instruments[(size_t) i], pending[(size_t) i].file,
                                                         pending[(size_t) i].channelMap, numChannels);
        };

        std::vector<std::thread> threads;
        const auto numThreads = cx::clamp (1, 8, (int) std::thread::hardware_concurrency());
        for (int t = 0; t < numThreads; ++t)
            threads.emplace_back (worker);
        for (auto& t : threads)
            t.join();

        if (cancel != nullptr && cancel->load())
        {
            error = "cancelled";
            return nullptr;
        }
        for (auto& e : errors)
            if (! e.empty())
            {
                error = e;
                return nullptr;
            }

        loadMidimap (*kit, kitXml);
        kit->pan = defaultPans (kit->channels);
        return kit;
    }

    // An SFZ instrument (SfzKit.h): every region becomes a hit, each kit piece gets its own channel(s)
    static std::unique_ptr<DrumKit> loadSfz (const fs::path& sfz, std::string& error, const std::atomic<bool>* cancel);

    // A kit put together from others (CompositeKit.h): a base kit with some pieces (kick, snare...) from other kits
    static std::unique_ptr<DrumKit> loadComposite (const fs::path& file, pugi::xml_node root, std::string& error, const std::atomic<bool>* cancel);

    // Copies the given kit channels of one hit into `hit` as 16 bit: each channel cut where it falls below -90 dBFS
    // and normalised to its own peak (`audio[c]` = the samples for kit channel c)
    static void storeChannels (Hit& hit, const std::vector<const std::vector<float>*>& audio, const std::vector<int>& kitChannels, int numChannels)
    {
        const auto bits24 = storageBits.load() == 24;
        const float floor = bits24 ? 1.0e-6f : 3.0e-5f;   // -120 dBFS, -90 dBFS
        hit.scale.assign ((size_t) numChannels, 0.0f);
        hit.offset.assign ((size_t) numChannels, 0);
        hit.channelLength.assign ((size_t) numChannels, 0);
        size_t total = 0;
        for (auto c : kitChannels)
        {
            const auto& src = *audio[(size_t) c];
            auto len = (int) src.size();
            while (len > 0 && std::abs (src[(size_t) len - 1]) < floor)
                --len;
            hit.channelLength[(size_t) c] = len;
            hit.offset[(size_t) c] = total;
            total += (size_t) len;
            hit.length = std::max (hit.length, len);
        }

        hit.data.assign (total, 0);
        hit.low.assign (bits24 ? total : 0, 0);
        for (auto c : kitChannels)
        {
            const auto len = hit.channelLength[(size_t) c];
            const auto& src = *audio[(size_t) c];
            float peak = 0.0f;
            for (int i = 0; i < len; ++i)
                peak = std::max (peak, std::abs (src[(size_t) i]));
            if (peak <= 0.0f)
            {
                hit.channelLength[(size_t) c] = 0;
                continue;
            }
            hit.scale[(size_t) c] = peak / 32767.0f;
            const auto toInt = 32767.0f / peak;
            auto* dst = hit.data.data() + hit.offset[(size_t) c];
            if (bits24)
            {
                auto* lowBytes = hit.low.data() + hit.offset[(size_t) c];
                for (int i = 0; i < len; ++i)
                {
                    const auto x = (double) src[(size_t) i] * toInt * 256.0;
                    const auto v = (int32_t) (x + (x < 0.0 ? -0.5 : 0.5));
                    dst[i] = (int16_t) (v >> 8);
                    lowBytes[i] = (uint8_t) (v & 0xff);
                }
            }
            else
                for (int i = 0; i < len; ++i)
                    { const auto x = src[(size_t) i] * toInt; dst[i] = (int16_t) (x + (x < 0.0f ? -0.5f : 0.5f)); }   // lround is slow over gigabytes
        }
    }

    // Lines of the kit's README naming who made it and its licence (shown in About)
    static std::vector<std::string> readCredits (const fs::path& dir)
    {
        std::vector<std::string> credits;
        bool ok = false;
        for (auto line : cx::split (cx::readFile (dir / "README.md", ok), '\n'))
        {
            const auto start = line.find_first_not_of ("*# \t");
            line = cx::trim (start == std::string::npos ? std::string() : line.substr (start));
            const auto low = cx::lower (line);
            if ((cx::contains (low, " by:") || cx::contains (low, "licen")) && ! cx::startsWith (low, "drumgizmo is"))   // not the player's licence
                credits.push_back (line);
        }
        return credits;
    }

private:
    static std::string loadInstrument (Instrument& inst, const fs::path& file, const std::map<std::string, int>& channelMap, int numChannels)
    {
        pugi::xml_document doc;
        const auto samples = doc.load_file (file.c_str()) ? doc.document_element().child ("samples") : pugi::xml_node();
        if (! samples)
            return "can't read instrument " + cx::fromPath (file);

        // Reused for every hit: allocating (and touching fresh pages for) gigabytes again and again is slow
        std::string bytes;
        std::vector<Wav::Audio> wavs;

        for (auto s : samples.children ("sample"))
        {
            // Which WAV channel feeds which kit channel; usually all mics of a hit sit in one multichannel WAV
            std::map<std::string, std::vector<std::pair<int, int>>> perFile;   // wav -> (file channel, kit channel)
            for (auto af : s.children ("audiofile"))
            {
                const auto it = channelMap.find (af.attribute ("channel").as_string());
                if (it != channelMap.end())
                    perFile[af.attribute ("file").as_string()].push_back ({ af.attribute ("filechannel").as_int (1) - 1, it->second });
            }

            Hit hit;
            hit.logPower = (float) std::log (std::max (1.0e-6, s.attribute ("power").as_double (1.0)));

            std::vector<const std::vector<float>*> audio ((size_t) numChannels, nullptr);
            std::vector<int> kitChannelOf;
            size_t fileIndex = 0;
            for (auto& [wavName, chans] : perFile)
            {
                const auto wavFile = file.parent_path() / cx::toPath (wavName);
                if (wavs.size() <= fileIndex)
                    wavs.resize (fileIndex + 1);
                auto& wav = wavs[fileIndex++];
                if (! cx::readFileInto (wavFile, bytes) || ! Wav::read (bytes.data(), bytes.size(), wav))
                    return "can't read " + cx::fromPath (wavFile);

                for (auto [fileChannel, kitChannel] : chans)
                    if (fileChannel >= 0 && fileChannel < wav.channels)
                    {
                        audio[(size_t) kitChannel] = &wav.data[(size_t) fileChannel];
                        kitChannelOf.push_back (kitChannel);
                    }
            }

            storeChannels (hit, audio, kitChannelOf, numChannels);
            inst.hits.push_back (std::move (hit));
        }

        if (inst.hits.empty())
            return "no hits in " + cx::fromPath (file);

        std::sort (inst.hits.begin(), inst.hits.end(), [] (const Hit& a, const Hit& b) { return a.logPower < b.logPower; });
        return {};
    }

    // Mics panned by their names (drummer's view: hi-hat on the left)
    static std::vector<float> defaultPans (const std::vector<std::string>& channels)
    {
        std::vector<float> pans;
        for (const auto& name : channels)
        {
            const auto low = cx::lower (name);
            auto pan = 0.0f;
            const auto room = cx::startsWith (low, "amb") || cx::startsWith (low, "room");
            // Overheads are named from the audience side in CrocellKit: the hi-hat, Tom1 and CrashL are loudest
            // in OHRight, the ride side in OHLeft (DrumsRender --info), so for the drummer's view they swap
            if (cx::contains (low, "left"))           pan = room ? -1.0f : 0.8f;
            else if (cx::contains (low, "right"))     pan = room ? 1.0f : -0.8f;
            else if (cx::startsWith (low, "hihat"))   pan = -0.35f;
            else if (cx::startsWith (low, "ride"))    pan = 0.35f;
            else if (name == "Tom1")  pan = -0.2f;
            else if (name == "Tom2")  pan = 0.05f;
            else if (name == "FTom1") pan = 0.3f;
            else if (name == "FTom2") pan = 0.45f;
            pans.push_back (pan);
        }
        return pans;
    }

    // "Kit_full.xml" pairs with "Midimap_full.xml", "kit-minimal.xml" with "midimap-minimal.xml", a kit without
    // a variant suffix with "Midimap.xml"; otherwise any midimap in the folder
    static void loadMidimap (DrumKit& kit, const fs::path& kitXml)
    {
        const auto dir = kitXml.parent_path();
        const auto base = cx::fromPath (kitXml.stem());
        const auto cut = base.find_last_of ("_-");
        auto file = dir / cx::toPath ("Midimap" + (cut != std::string::npos ? base.substr (cut) : std::string()) + ".xml");
        std::error_code ec;
        if (! fs::is_regular_file (file, ec))
        {
            file.clear();
            std::vector<fs::path> found;
            for (auto& e : fs::directory_iterator (dir, ec))
            {
                const auto n = cx::lower (cx::fromPath (e.path().filename()));
                if (e.is_regular_file() && cx::contains (n, "idimap") && n.size() > 4 && n.substr (n.size() - 4) == ".xml")
                    found.push_back (e.path());
            }
            if (found.empty())
                return;
            std::sort (found.begin(), found.end());
            file = found.front();
        }

        pugi::xml_document doc;
        if (! doc.load_file (file.c_str()))
            return;
        for (auto m : doc.document_element().children ("map"))
        {
            const auto note = m.attribute ("note").as_int (-1);
            const std::string name = m.attribute ("instr").as_string();
            if (note < 0 || note > 127)
                continue;
            for (size_t i = 0; i < kit.instruments.size(); ++i)
                if (kit.instruments[i].name == name)
                    kit.noteToInstrument[(size_t) note] = (int) i;
        }
    }
};

#include "SfzKit.h"
#include "CompositeKit.h"
#include "KitSwap.h"

// One copy of each kit per process: every Drums instance in the DAW playing the same kit shares it. The kit is freed
// when the last instance lets go of it.
struct KitCache
{
    static std::shared_ptr<const DrumKit> get (const fs::path& kitXml, const std::vector<KitSwap>& swaps, int bits, std::string& error, const std::atomic<bool>* cancel = nullptr)
    {
        auto& c = instance();
        std::error_code ec;   // the time: a kit saved again is another kit, whoever still plays the old one
        auto key = cx::lower (cx::fromPath (kitXml)) + "|" + std::to_string (fs::last_write_time (kitXml, ec).time_since_epoch().count())
                   + "|" + std::to_string (bits);
        for (auto& s : swaps)
            key += "|" + s.slot + "|" + cx::fromPath (s.kit) + "|" + s.piece;

        // One load at a time: a second instance asking for the same kit waits, then finds it in the cache
        std::unique_lock<std::timed_mutex> loading (c.loadLock, std::defer_lock);
        while (! loading.try_lock_for (std::chrono::milliseconds (100)))
            if (cancel != nullptr && cancel->load())
            {
                error = "cancelled";
                return nullptr;
            }

        {
            const std::scoped_lock l (c.mapLock);
            if (auto kit = c.kits[key].lock())
                return kit;
        }

        DrumKit::storageBits = bits;
        auto loaded = DrumKit::load (kitXml, error, cancel);
        if (loaded != nullptr && ! DrumKit::applySwaps (*loaded, kitXml, swaps, error, cancel))
            loaded = nullptr;
        std::shared_ptr<const DrumKit> kit = std::move (loaded);
        if (kit != nullptr)
        {
            const std::scoped_lock l (c.mapLock);
            c.kits[key] = kit;
        }
        return kit;
    }

private:
    static KitCache& instance()
    {
        static KitCache c;
        return c;
    }

    std::timed_mutex loadLock;
    std::mutex mapLock;
    std::map<std::string, std::weak_ptr<const DrumKit>> kits;
};
