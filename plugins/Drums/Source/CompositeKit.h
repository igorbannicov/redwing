#pragma once

// Included by DrumKit.h after SfzKit.h: a kit put together from other kits, e.g. a metal kick and snare (SFZ) in an
// acoustic kit (DrumGizmo). The file (in the kits folder, any name ending in .xml):
//
//   <composite-kit name="Industrial">
//     <base kit="SM Drums/Programs/SM_Drums_kit.sfz"/>     paths relative to this file's folder, or absolute
//     <piece type="kick" kit="TMKD/Kick1 Inferno.sfz"/>     types: kick snare toms hihat ride cymbals perc
//   </composite-kit>
//
// The base kit's instruments of the replaced pieces go, with the mics only they were aimed at (the bleed of the
// remaining drums into those mics goes with them); the piece kit's instruments of that piece come in with the mics
// aimed at them, resampled to the base kit's rate if needed, on the General MIDI notes they had there.
//
// A kit saved from Drums (DrumsCore::saveKit) has no <piece>: its base kit whole, with
//     <swap slot="Snare" kit="TMKD/Snare1 BB14x6.sfz" piece="TMKD SNARE1 BB14x6"/>     KitSwap.h
//     <PARAM id="mic0Vol" value="-3"/>                                                 mixer and feel, set when it's chosen
inline std::unique_ptr<DrumKit> DrumKit::loadComposite (const fs::path& file, pugi::xml_node root, std::string& error,
                                                        const std::atomic<bool>* cancel)
{
    static const char* types[] = { "kick", "snare", "toms", "hihat", "ride", "cymbals", "perc" };
    auto resolve = [&file] (const char* p)
    {
        const auto path = cx::toPath (Sfz::backslashes (p));
        return (path.is_absolute() ? path : file.parent_path() / path).lexically_normal();
    };
    auto loadPart = [&] (const char* p) -> std::unique_ptr<DrumKit>
    {
        const auto path = resolve (p);
        if (cx::lower (cx::fromPath (path)) == cx::lower (cx::fromPath (file.lexically_normal())))
        {
            error = cx::fromPath (file) + " uses itself";
            return nullptr;
        }
        std::string e;
        auto k = load (path, e, cancel);
        if (k == nullptr)
            error = cx::fromPath (path) + ": " + e;
        return k;
    };

    // The kits and, per kit, which of its instruments are taken
    struct Source { std::unique_ptr<DrumKit> kit; std::vector<char> take; std::vector<int> newChannel; std::string prefix; };
    std::vector<Source> sources;
    auto categories = [] (const DrumKit& k)
    {
        std::vector<int> note (k.instruments.size(), -1), cat (k.instruments.size());
        for (int n = 127; n >= 0; --n)
            if (k.noteToInstrument[(size_t) n] >= 0)
                note[(size_t) k.noteToInstrument[(size_t) n]] = n;   // its lowest note
        for (size_t i = 0; i < cat.size(); ++i)
            cat[i] = Sfz::category (k.instruments[i].name, note[i]);
        return cat;
    };

    std::set<int> replaced;
    std::vector<std::pair<int, const char*>> pieces;
    for (auto p : root.children ("piece"))
    {
        const auto type = cx::lower (p.attribute ("type").as_string());
        const auto c = (int) (std::find_if (std::begin (types), std::end (types), [&type] (const char* t) { return type == t; }) - std::begin (types));
        if (c >= 7)
        {
            error = "unknown piece type \"" + type + "\" in " + cx::fromPath (file);
            return nullptr;
        }
        replaced.insert (c);
        pieces.push_back ({ c, p.attribute ("kit").as_string() });
    }

    auto readSettings = [&root] (DrumKit& k)
    {
        k.settings.clear();
        for (auto p : root.children ("PARAM"))
            k.settings[p.attribute ("id").as_string()] = p.attribute ("value").as_float();
    };

    // Saved from Drums: the mics stay exactly as in the base kit, the settings are per mic
    if (pieces.empty())
    {
        auto kit = loadPart (root.child ("base").attribute ("kit").as_string());
        if (kit == nullptr)
            return nullptr;
        std::vector<KitSwap> swaps;
        for (auto s : root.children ("swap"))
            swaps.push_back ({ s.attribute ("slot").as_string(), resolve (s.attribute ("kit").as_string()), s.attribute ("piece").as_string() });
        if (! applySwaps (*kit, resolve (root.child ("base").attribute ("kit").as_string()), swaps, error, cancel))
            return nullptr;
        kit->name = root.attribute ("name").as_string (cx::fromPath (file.stem()).c_str());
        readSettings (*kit);
        return kit;
    }

    if (auto base = loadPart (root.child ("base").attribute ("kit").as_string()))
    {
        const auto cat = categories (*base);
        Source s { std::move (base), {}, {}, {} };
        for (auto c : cat)
            s.take.push_back (replaced.count (c) ? 0 : 1);
        sources.push_back (std::move (s));
    }
    else
        return nullptr;
    for (auto& [c, path] : pieces)
    {
        auto k = loadPart (path);
        if (k == nullptr)
            return nullptr;
        const auto cat = categories (*k);
        Source s { std::move (k), {}, {}, {} };
        for (auto ic : cat)
            s.take.push_back (ic == c ? 1 : 0);
        if (std::find (s.take.begin(), s.take.end(), 1) == s.take.end())
        {
            error = "no " + std::string (types[c]) + " in " + cx::fromPath (resolve (path));
            return nullptr;
        }
        s.prefix = s.kit->name;
        sources.push_back (std::move (s));
    }

    auto kit = std::make_unique<DrumKit>();
    kit->name = root.attribute ("name").as_string (cx::fromPath (file.stem()).c_str());
    kit->sampleRate = sources.front().kit->sampleRate;
    kit->noteToInstrument.fill (-1);

    // Mics: per kit, those aimed at a taken instrument
    for (auto& s : sources)
    {
        s.newChannel.assign ((size_t) s.kit->numChannels(), -1);
        for (size_t i = 0; i < s.kit->instruments.size(); ++i)
            for (size_t ch = 0; ch < s.newChannel.size(); ++ch)
                if (s.take[i] && s.kit->instruments[i].main[ch] && s.newChannel[ch] < 0)
                {
                    s.newChannel[ch] = kit->numChannels();
                    auto name = s.kit->channels[ch];
                    if (std::find (kit->channels.begin(), kit->channels.end(), name) != kit->channels.end())
                        name = s.prefix + " " + name;
                    kit->channels.push_back (name);
                    kit->pan.push_back (ch < s.kit->pan.size() ? s.kit->pan[ch] : 0.0f);
                }
        for (auto& c : s.kit->credits)
            if (std::find (kit->credits.begin(), kit->credits.end(), c) == kit->credits.end())
                kit->credits.push_back (c);
    }
    const auto numChannels = kit->numChannels();
    if (numChannels > 16)
    {
        error = kit->name + " needs " + std::to_string (numChannels) + " mic channels, Drums mixes up to 16";
        return nullptr;
    }

    // Instruments, their hits moved over (resampled when the kit's rate differs) and their notes
    for (auto& s : sources)
    {
        const auto ratio = kit->sampleRate / s.kit->sampleRate;
        std::vector<int> newIndex (s.kit->instruments.size(), -1);
        for (size_t i = 0; i < s.kit->instruments.size(); ++i)
        {
            if (! s.take[i])
                continue;
            auto& src = s.kit->instruments[i];
            Instrument inst;
            inst.name = src.name;
            for (auto& other : kit->instruments)
                if (other.name == inst.name)
                    inst.name = s.prefix + " " + inst.name;
            inst.group = src.group.empty() || s.prefix.empty() ? src.group : s.prefix + ":" + src.group;
            inst.piece = src.piece;
            inst.velocityLayers = src.velocityLayers;
            inst.ampVeltrack = src.ampVeltrack;
            inst.main.assign ((size_t) numChannels, 0);
            for (size_t ch = 0; ch < s.newChannel.size(); ++ch)
                if (s.newChannel[ch] >= 0 && src.main[ch])
                    inst.main[(size_t) s.newChannel[ch]] = 1;

            for (auto& h : src.hits)
            {
                Hit hit;
                hit.logPower = h.logPower;
                hit.loVel = h.loVel;
                hit.hiVel = h.hiVel;
                hit.velTop = h.velTop;
                if (std::abs (ratio - 1.0) < 1.0e-6)
                {
                    hit.offset.assign ((size_t) numChannels, 0);
                    hit.channelLength.assign ((size_t) numChannels, 0);
                    hit.scale.assign ((size_t) numChannels, 0.0f);
                    for (size_t ch = 0; ch < s.newChannel.size(); ++ch)
                        if (const auto n = s.newChannel[ch]; n >= 0)
                        {
                            hit.offset[(size_t) n] = h.offset[ch];
                            hit.channelLength[(size_t) n] = h.channelLength[ch];
                            hit.scale[(size_t) n] = h.scale[ch];
                            hit.length = std::max (hit.length, h.channelLength[ch]);
                        }
                    hit.data = std::move (h.data);
                    hit.low = std::move (h.low);
                }
                else
                {
                    std::vector<std::vector<float>> decoded;
                    decoded.reserve (s.newChannel.size());
                    std::vector<const std::vector<float>*> audio ((size_t) numChannels, nullptr);
                    std::vector<int> used;
                    for (size_t ch = 0; ch < s.newChannel.size(); ++ch)
                        if (const auto n = s.newChannel[ch]; n >= 0)
                        {
                            std::vector<float> x ((size_t) h.channelLength[ch]);
                            for (size_t j = 0; j < x.size(); ++j)
                                x[j] = h.sample (h.offset[ch] + j) * h.scale[ch];
                            decoded.push_back (Sfz::resample (x, ratio));
                            audio[(size_t) n] = &decoded.back();
                            used.push_back (n);
                        }
                    storeChannels (hit, audio, used, numChannels);
                }
                inst.hits.push_back (std::move (hit));
            }
            newIndex[i] = (int) kit->instruments.size();
            kit->instruments.push_back (std::move (inst));
        }
        for (size_t n = 0; n < 128; ++n)
            if (const auto i = s.kit->noteToInstrument[n]; i >= 0 && newIndex[(size_t) i] >= 0)
                kit->noteToInstrument[n] = newIndex[(size_t) i];   // a piece kit's notes win over the base kit's
    }
    readSettings (*kit);
    return kit;
}
