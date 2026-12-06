#pragma once

#include "Common.h"
#include <fstream>
#include <sstream>

// Microtuning: the pitch of every MIDI note, from a Scala scale (.scl) and, if one lies next to it with the same
// name, its keyboard mapping (.kbm). Without a mapping the scale starts on middle C (note 60) at 261.63 Hz and
// repeats every scale length keys. semis[n] = semitones from A4 (440 Hz); 12-TET is n - 69.
struct Tuning
{
    std::string name;
    float semis[128] {};

    // Lines of a Scala file without comments ('!' lines)
    static std::vector<std::string> lines (const std::string& text)
    {
        std::vector<std::string> out;
        std::istringstream in (text);
        for (std::string line; std::getline (in, line);)
            if (line = cx::trim (line); line.empty() || line[0] != '!')
                out.push_back (line);
        return out;
    }

    // One pitch of a scale in cents: "701.955" (cents, has a dot) or "3/2" / "2" (a ratio)
    static bool cents (const std::string& text, double& out)
    {
        const auto word = cx::trim (text.substr (0, text.find_first_of (" \t")));
        if (word.empty())
            return false;
        if (word.find ('.') != std::string::npos)
        {
            out = std::atof (word.c_str());
            return true;
        }
        const auto slash = word.find ('/');
        const auto num = std::atof (word.substr (0, slash).c_str());
        const auto den = slash == std::string::npos ? 1.0 : std::atof (word.substr (slash + 1).c_str());
        if (num <= 0.0 || den <= 0.0)
            return false;
        out = 1200.0 * std::log2 (num / den);
        return true;
    }

    // scl: the scale file's text; kbm: the mapping's text or empty. nullptr if the scale can't be read.
    static std::unique_ptr<Tuning> fromScala (const std::string& scl, const std::string& kbm, std::string name)
    {
        const auto s = lines (scl);
        if (s.size() < 2)
            return nullptr;
        const auto count = std::atoi (s[1].c_str());
        if (count < 1 || (int) s.size() < 2 + count)
            return nullptr;
        std::vector<double> degree { 0.0 };   // cents of degrees 0..count, the last one is the period
        for (int i = 0; i < count; ++i)
        {
            double c = 0.0;
            if (! cents (s[(size_t) (2 + i)], c))
                return nullptr;
            degree.push_back (c);
        }
        const auto period = degree.back();

        // Keyboard mapping: size, first, last, middle note, reference note, reference Hz, period degree, then the keys
        int mapSize = 0, middle = 60, refNote = 69;
        double refHz = 440.0;
        std::vector<int> map;
        const auto k = lines (kbm);
        if (k.size() >= 7)
        {
            mapSize = std::atoi (k[0].c_str());
            middle = std::atoi (k[3].c_str());
            refNote = std::atoi (k[4].c_str());
            refHz = std::atof (k[5].c_str());
            for (int i = 0; i < mapSize && 7 + i < (int) k.size(); ++i)
                map.push_back (cx::lower (k[(size_t) (7 + i)]) == "x" ? -1 : std::atoi (k[(size_t) (7 + i)].c_str()));
            if ((int) map.size() != mapSize || refHz <= 0.0)
                return nullptr;
        }
        else
        {
            middle = 60;
            refNote = 60;
            refHz = 261.6255653;
        }

        // Cents of a key above the middle note (the middle note is degree 0); unmapped keys play the key below
        auto keyCents = [&] (int note, bool& ok)
        {
            ok = true;
            const auto steps = note - middle;
            if (mapSize == 0)
            {
                const auto octaves = (int) std::floor ((double) steps / count);
                return octaves * period + degree[(size_t) (steps - octaves * count)];
            }
            const auto octaves = (int) std::floor ((double) steps / mapSize);
            const auto deg = map[(size_t) (steps - octaves * mapSize)];
            if (deg < 0)
            {
                ok = false;
                return 0.0;
            }
            const auto periods = octaves + (int) std::floor ((double) deg / count);
            return periods * period + degree[(size_t) (deg - (int) std::floor ((double) deg / count) * count)];
        };

        bool ok = true;
        const auto refCents = keyCents (refNote, ok);
        auto t = std::make_unique<Tuning>();
        t->name = std::move (name);
        auto last = (float) (69 - 69);
        for (int n = 0; n < 128; ++n)
        {
            const auto c = keyCents (n, ok);
            if (ok)
                last = (float) (12.0 * std::log2 (refHz / 440.0) + (c - refCents) / 100.0);
            t->semis[n] = last;
        }
        return t;
    }

    static std::unique_ptr<Tuning> fromFile (const fs::path& scl)
    {
        auto read = [] (const fs::path& f)
        {
            std::ifstream in (f, std::ios::binary);
            std::stringstream s;
            s << in.rdbuf();
            return s.str();
        };
        std::error_code ec;
        if (! fs::is_regular_file (scl, ec))
            return nullptr;
        auto kbm = scl;
        kbm.replace_extension (".kbm");
        return fromScala (read (scl), fs::is_regular_file (kbm, ec) ? read (kbm) : std::string(), cx::fromPath (scl.stem()));
    }
};
