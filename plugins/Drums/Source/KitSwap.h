#pragma once

// Included by DrumKit.h after CompositeKit.h: swapping a piece of the kit for another one (the 6.7" snare instead of the
// 6.5", another kit's kick). The piece keeps the slot's notes and mics, so the mixer and any routing stay as they are,
// and comes in at the slot's level. The drum replaced goes; its mics keep the bleed of the other drums.

// The pieces a kit file offers, without reading its audio; `id` tells whether two files hold the same piece
inline std::vector<DrumKit::PieceInfo> DrumKit::listPieces (const fs::path& file)
{
    std::vector<PieceInfo> out;
    auto add = [&out] (const std::string& key, const std::string& id)
    {
        for (auto& p : out)
            if (p.key == key)
                return;
        out.push_back ({ key, id });
    };
    if (cx::lower (cx::fromPath (file.extension())) == ".drumpack")
        return listPackPieces (file);
    if (cx::lower (cx::fromPath (file.extension())) == ".sfz")
    {
        std::map<std::string, std::string> defines;
        std::string text, error;
        int files = 0;
        if (! Sfz::preprocess (file, file.parent_path(), defines, 0, text, error, files))
            return out;
        fs::path defaultPath;
        std::set<int> keys;
        for (const auto& r : Sfz::parse (text, defaultPath))
            if (! r.sample.empty() && r.sample[0] != '*' && r.attack && r.active && r.lokey >= 0 && r.lokey <= 127 && keys.insert (r.lokey).second)
            {
                const auto cat = Sfz::regionCategory (r);
                add (Sfz::pieceIdentity (r, cat), cx::lower (cx::fromPath ((file.parent_path() / defaultPath / cx::toPath (Sfz::backslashes (r.sample))).lexically_normal())));
            }
        return out;
    }
    pugi::xml_document doc;
    if (doc.load_file (file.c_str()))
        for (auto in : doc.child ("drumkit").child ("instruments").children ("instrument"))
        {
            const std::string name = in.attribute ("name").as_string();
            add (PieceKind::pieceKey (name, PieceKind::kindOf (name)),
                 cx::lower (cx::fromPath ((file.parent_path() / cx::toPath (in.attribute ("file").as_string())).lexically_normal())));
        }
    return out;
}

// The mics really close to these instruments, with the loudest level on them: a kit marks its overheads and room as
// aimed at a cymbal too, and a dry sample doesn't belong in those
inline std::vector<int> DrumKit::closeMics (const DrumKit& kit, const std::vector<int>& instruments, float& peak)
{
    std::vector<float> peaks ((size_t) kit.numChannels(), 0.0f);
    peak = 0.0f;
    for (auto i : instruments)
        for (int c = 0; c < kit.numChannels(); ++c)
            if (kit.instruments[(size_t) i].main[(size_t) c])
                for (const auto& h : kit.instruments[(size_t) i].hits)
                {
                    peaks[(size_t) c] = std::max (peaks[(size_t) c], h.scale[(size_t) c] * 32767.0f);
                    peak = std::max (peak, peaks[(size_t) c]);
                }
    std::vector<int> mics;
    for (int c = 0; c < kit.numChannels(); ++c)
        if (peak > 0.0f && peaks[(size_t) c] >= 0.5f * peak)
            mics.push_back (c);
    return mics;
}

inline bool DrumKit::applySwaps (DrumKit& kit, const fs::path& kitFile, const std::vector<KitSwap>& swaps, std::string& error, const std::atomic<bool>* cancel)
{
    if (swaps.empty())
        return true;

    // Everything is copied before anything goes: a slot may take a piece another swap replaces
    struct Replacement
    {
        std::vector<char> gone;                      // per instrument of the kit
        std::vector<Instrument> instruments;
        std::array<int, 128> notes;                  // the slot's notes -> index in `instruments`, or -1
        std::array<int, 128> extraNotes;             // the piece's other notes, used where nothing else plays
    };
    std::vector<Replacement> replacements;
    std::map<std::string, std::unique_ptr<DrumKit>> loaded;

    for (const auto& swap : swaps)
    {
        const auto sameKit = cx::lower (cx::fromPath (swap.kit)) == cx::lower (cx::fromPath (kitFile));
        const DrumKit* source = &kit;
        if (! sameKit)
        {
            auto& k = loaded[cx::lower (cx::fromPath (swap.kit))];
            if (k == nullptr)
                k = load (swap.kit, error, cancel);
            if (k == nullptr)
                return false;
            source = k.get();
        }

        Replacement r;
        r.gone.assign (kit.instruments.size(), 0);
        r.notes.fill (-1);
        r.extraNotes.fill (-1);

        // The slot: its mics and its loudest hit
        std::vector<int> slotInstruments;
        for (size_t i = 0; i < kit.instruments.size(); ++i)
            if (pieceOf (kit.instruments[i]) == swap.slot)
            {
                r.gone[i] = 1;
                slotInstruments.push_back ((int) i);
            }
        float slotPeak = 0.0f;
        const auto mics = closeMics (kit, slotInstruments, slotPeak);
        if (mics.empty())
        {
            error = "the kit has no " + swap.slot;
            return false;
        }

        // The piece: its instruments, how loud
        std::vector<int> taken, newIndex (source->instruments.size(), -1);
        for (size_t i = 0; i < source->instruments.size(); ++i)
            if (pieceOf (source->instruments[i]) == swap.piece)
            {
                newIndex[i] = (int) taken.size();
                taken.push_back ((int) i);
            }
        float piecePeak = 0.0f;
        const auto from = closeMics (*source, taken, piecePeak);
        if (from.empty())
        {
            error = "no " + swap.piece + " in " + cx::fromPath (swap.kit);
            return false;
        }
        const auto levelMatch = piecePeak > 0.0f && slotPeak > 0.0f ? slotPeak / piecePeak : 1.0f;
        const auto ratio = kit.sampleRate / source->sampleRate;

        // Its hits on the slot's mics: as many as there are, spread over more mics or summed into fewer
        for (auto i : taken)
        {
            if (cancel != nullptr && cancel->load())
            {
                error = "cancelled";
                return false;
            }
            const auto& src = source->instruments[(size_t) i];

            Instrument inst;
            inst.name = src.name;
            inst.piece = swap.slot;
            inst.group = src.group.empty() ? src.group : source->name + ":" + src.group;
            inst.velocityLayers = src.velocityLayers;
            inst.ampVeltrack = src.ampVeltrack;
            inst.main.assign ((size_t) kit.numChannels(), 0);
            for (auto m : mics)
                inst.main[(size_t) m] = 1;

            for (const auto& h : src.hits)
            {
                Hit hit;
                hit.logPower = h.logPower;
                hit.loVel = h.loVel;
                hit.hiVel = h.hiVel;
                hit.velTop = h.velTop;

                std::vector<std::vector<float>> decoded (mics.size());
                std::vector<const std::vector<float>*> audio ((size_t) kit.numChannels(), nullptr);
                for (size_t m = 0; m < mics.size(); ++m)
                {
                    auto& x = decoded[m];
                    int summed = 0;
                    for (size_t f = 0; f < from.size(); ++f)
                        if (from.size() >= mics.size() ? f % mics.size() == m : f == m % from.size())
                        {
                            const auto c = (size_t) from[f];
                            x.resize (std::max (x.size(), (size_t) h.channelLength[c]), 0.0f);
                            for (int j = 0; j < h.channelLength[c]; ++j)
                                x[(size_t) j] += h.sample (h.offset[c] + (size_t) j) * h.scale[c];
                            ++summed;
                        }
                    for (auto& s : x)
                        s /= (float) std::max (1, summed);
                    if (std::abs (ratio - 1.0) > 1.0e-6)
                        x = Sfz::resample (x, ratio);
                    audio[(size_t) mics[m]] = &x;
                }
                storeChannels (hit, audio, mics, kit.numChannels());
                for (auto& s : hit.scale)
                    s *= levelMatch;
                inst.hits.push_back (std::move (hit));
            }
            r.instruments.push_back (std::move (inst));
        }

        // The slot's notes: the piece's instrument on that note, else its main one (the most hits)
        int mainInstrument = 0;
        for (size_t i = 0; i < r.instruments.size(); ++i)
            if (r.instruments[i].hits.size() > r.instruments[(size_t) mainInstrument].hits.size())
                mainInstrument = (int) i;
        for (size_t n = 0; n < 128; ++n)
        {
            const auto own = source->noteToInstrument[n] >= 0 ? newIndex[(size_t) source->noteToInstrument[n]] : -1;
            const auto slotHere = kit.noteToInstrument[n] >= 0 && r.gone[(size_t) kit.noteToInstrument[n]];
            if (slotHere)
                r.notes[n] = own >= 0 ? own : mainInstrument;
            else
                r.extraNotes[n] = own;
        }
        for (auto& c : source->credits)
            if (std::find (kit.credits.begin(), kit.credits.end(), c) == kit.credits.end())
                kit.credits.push_back (c);
        replacements.push_back (std::move (r));
    }

    // What stays, then the pieces with their notes
    std::vector<int> kept (kit.instruments.size(), -1);
    std::vector<Instrument> instruments;
    for (size_t i = 0; i < kit.instruments.size(); ++i)
    {
        const auto gone = std::any_of (replacements.begin(), replacements.end(), [i] (const Replacement& r) { return r.gone[i] != 0; });
        if (! gone)
        {
            kept[i] = (int) instruments.size();
            instruments.push_back (std::move (kit.instruments[i]));
        }
    }
    std::array<int, 128> notes;
    for (size_t n = 0; n < 128; ++n)
        notes[n] = kit.noteToInstrument[n] >= 0 ? kept[(size_t) kit.noteToInstrument[n]] : -1;
    std::vector<int> first;
    for (auto& r : replacements)
    {
        first.push_back ((int) instruments.size());
        for (size_t n = 0; n < 128; ++n)
            if (r.notes[n] >= 0)
                notes[n] = first.back() + r.notes[n];
        for (auto& inst : r.instruments)
            instruments.push_back (std::move (inst));
    }
    for (size_t r = 0; r < replacements.size(); ++r)
        for (size_t n = 0; n < 128; ++n)
            if (notes[n] < 0 && replacements[r].extraNotes[n] >= 0)
                notes[n] = first[r] + replacements[r].extraNotes[n];
    kit.instruments = std::move (instruments);
    kit.noteToInstrument = notes;
    return true;
}
