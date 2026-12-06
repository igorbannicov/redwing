#pragma once

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

// Included by DrumKit.h after the DrumKit struct: loads an SFZ instrument (the open format most free sampled kits ship
// in) as a Drums kit. Every region becomes a recorded hit of the instrument on its key; hits are ordered by their
// measured loudness, so Drums picks them by velocity like DrumGizmo hits (SFZ velocity ranges and round-robin
// opcodes are not needed for that). Each kit piece (kick, snare, toms, hi-hat, ride, cymbals, percussion) gets its own
// mixer channel, a stereo pair if its samples are stereo. Read: headers, #define/#include, default_path, sample,
// key/lokey/hikey, volume, amplitude, offset/end, trigger, group/off_by, *_label. Ignored: CC modulation, envelopes,
// tuning, filters (the samples play as recorded). Not handled: kits with several mic layers on one key.
namespace Sfz
{
    struct Region
    {
        std::string sample, label;
        int lokey = -1, hikey = -1, group = 0, offBy = 0, loVel = 1, hiVel = 127;
        float ampVeltrack = 1.0f;
        int seqPosition = 1, velTop = 0;      // velTop: amp_velcurve's point of full gain, within the layer
        float loRand = 0.0f;
        bool active = true;                   // false: its CC range or keyswitch is off at the kit's default settings
        float pan = 0.0f, tuneCents = 0.0f;   // -1..1; cents
        float holdSeconds = 0.0f, decaySeconds = 0.0f, sustain = 1.0f;   // amplifier envelope, baked in
        float gainDb = 0.0f, amplitude = 1.0f;
        long offset = 0, end = -1;
        bool attack = true;   // trigger=attack/first (release triggers are skipped)
    };

    inline std::string backslashes (std::string s)
    {
        std::replace (s.begin(), s.end(), '\\', '/');
        return s;
    }

    // "36", "c4" (= 60), "f#2", "eb3"
    inline int parseKey (const std::string& v)
    {
        const auto s = cx::lower (cx::trim (v));
        if (s.empty())
            return -1;
        if (std::isdigit ((unsigned char) s[0]) || s[0] == '-')
            return std::atoi (s.c_str());
        static const int semis[] = { 9, 11, 0, 2, 4, 5, 7 };   // a b c d e f g
        if (s[0] < 'a' || s[0] > 'g')
            return -1;
        int note = semis[s[0] - 'a'];
        size_t i = 1;
        if (i < s.size() && s[i] == '#') { ++note; ++i; }
        else if (i < s.size() && s[i] == 'b') { --note; ++i; }
        return (std::atoi (s.c_str() + i) + 1) * 12 + note;
    }

    inline std::string substitute (const std::string& line, const std::map<std::string, std::string>& defines)
    {
        if (defines.empty() || line.find ('$') == std::string::npos)
            return line;
        std::string out;
        for (size_t i = 0; i < line.size();)
        {
            if (line[i] != '$') { out += line[i++]; continue; }
            auto j = i + 1;
            while (j < line.size() && (std::isalnum ((unsigned char) line[j]) || line[j] == '_'))
                ++j;
            bool found = false;
            for (auto k = j; k > i + 1 && ! found; --k)   // the longest defined name at this position
                if (const auto it = defines.find (line.substr (i, k - i)); it != defines.end())
                {
                    out += it->second;
                    i = k;
                    found = true;
                }
            if (! found)
                out += line[i++];
        }
        return out;
    }

    // The file's text without comments, #include expanded (relative to the main file's folder) and $variables replaced
    inline bool preprocess (const fs::path& file, const fs::path& root, std::map<std::string, std::string>& defines,
                            int depth, std::string& out, std::string& error, int& files)
    {
        // a file that includes itself twice per level stays within the depth limit and still never ends
        if (++files > 4096 || out.size() > (size_t) 64 * 1024 * 1024)
        {
            error = "too much #include in " + cx::fromPath (file);
            return false;
        }
        bool ok = false;
        const auto text = cx::readFile (file, ok);
        if (! ok)
        {
            error = "can't read " + cx::fromPath (file);
            return false;
        }

        std::string clean;
        clean.reserve (text.size());
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '/')
            {
                while (i < text.size() && text[i] != '\n')
                    ++i;
                clean += '\n';
            }
            else if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '*')
            {
                const auto e = text.find ("*/", i + 2);
                i = e == std::string::npos ? text.size() : e + 1;
                clean += ' ';
            }
            else
                clean += text[i];
        }

        for (auto line : cx::split (clean, '\n'))
        {
            line = cx::trim (line);
            if (cx::startsWith (line, "#define"))
            {
                std::istringstream in (line.substr (7));
                std::string name, value;
                in >> name;
                std::getline (in, value);
                defines[name] = cx::trim (value);
                continue;
            }
            line = substitute (line, defines);
            if (cx::startsWith (line, "#include"))
            {
                const auto a = line.find ('"'), b = line.find ('"', a + 1);
                if (a == std::string::npos || b == std::string::npos || depth > 16)
                    continue;
                if (! preprocess (root / cx::toPath (backslashes (line.substr (a + 1, b - a - 1))), root, defines, depth + 1, out, error, files))
                    return false;
                continue;
            }
            out += line;
            out += '\n';
        }
        return true;
    }

    // Splits "a=1 sample=My Kick 01.wav key=36" into opcodes; a value runs up to the next "name=" (sample names have spaces)
    inline std::vector<std::pair<std::string, std::string>> opcodes (const std::string& s)
    {
        std::vector<std::pair<size_t, size_t>> starts;   // (name start, '=' position)
        for (size_t eq = s.find ('='); eq != std::string::npos; eq = s.find ('=', eq + 1))
        {
            auto n = eq;
            while (n > 0 && (std::isalnum ((unsigned char) s[n - 1]) || s[n - 1] == '_'))
                --n;
            if (n < eq && (n == 0 || std::isspace ((unsigned char) s[n - 1])))
                starts.push_back ({ n, eq });
        }
        std::vector<std::pair<std::string, std::string>> out;
        for (size_t i = 0; i < starts.size(); ++i)
        {
            const auto valueEnd = i + 1 < starts.size() ? starts[i + 1].first : s.size();
            out.push_back ({ s.substr (starts[i].first, starts[i].second - starts[i].first),
                             cx::trim (s.substr (starts[i].second + 1, valueEnd - starts[i].second - 1)) });
        }
        return out;
    }

    using Ops = std::map<std::string, std::string>;
    using Curve = std::array<float, 128>;

    // SFZ's built-in curves; 0 straight, 1 bipolar, 2 and 3 their inverses, 4 and 5 bent
    inline float builtInCurve (int index, float x)
    {
        switch (index)
        {
            case 1:  return 2.0f * x - 1.0f;
            case 2:  return 1.0f - x;
            case 3:  return 1.0f - 2.0f * x;
            case 4:  return x * x;
            case 5:  return std::sqrt (x);
            case 6:  return std::sqrt (1.0f - x);
            default: return x;
        }
    }

    // A region's sound at the kit's default controller settings. A sampler moves these live; here they're worked out once:
    // what's off is left out, levels and pans of the mics are mixed in as the kit's author set them.
    inline void evaluateControllers (const Ops& all, Region& r, const std::map<int, float>& cc, const std::map<int, Curve>& curves)
    {
        auto number = [] (const std::string& s) { return (float) std::atof (s.c_str()); };
        auto ccOf = [&cc] (int n) { const auto it = cc.find (n); return it == cc.end() ? 0.0f : it->second; };
        // opcode's value at this controller, through the curve it names
        auto shaped = [&] (const std::string& base, int n, float amount)
        {
            const auto x = ccOf (n) / 127.0f;
            const auto c = all.find (base + "_curvecc" + std::to_string (n));
            const auto index = c == all.end() ? 0 : std::atoi (c->second.c_str());
            const auto custom = curves.find (index);
            return amount * (custom != curves.end() ? custom->second[(size_t) cx::clamp (0, 127, cx::roundInt (x * 127.0f))] : builtInCurve (index, x));
        };
        auto trailing = [] (const std::string& k, const char* prefix, int& n)
        {
            const std::string p (prefix);
            if (k.size() <= p.size() || k.compare (0, p.size(), p) != 0 || ! std::all_of (k.begin() + (long) p.size(), k.end(), [] (char c) { return std::isdigit ((unsigned char) c) != 0; }))
                return false;
            n = std::atoi (k.c_str() + p.size());
            return true;
        };

        float pan = 0.0f, tune = 0.0f, hold = 0.0f, decay = 0.0f, sustain = 100.0f;
        for (const auto& [k, v] : all)
        {
            int n = 0;
            const auto value = number (v);
            if (k == "seq_position")       r.seqPosition = std::atoi (v.c_str());
            else if (k == "lorand")        r.loRand = value;
            else if (k == "pan")           pan += value;
            else if (k == "tune" || k == "pitch")  tune += value;
            else if (k == "transpose")     tune += value * 100.0f;
            else if (k == "ampeg_hold")    hold += value;
            else if (k == "ampeg_decay")   decay += value;
            else if (k == "ampeg_sustain") sustain = value;
            else if (trailing (k, "locc", n)) { if (ccOf (n) < value) r.active = false; }
            else if (trailing (k, "hicc", n)) { if (ccOf (n) > value) r.active = false; }
            else if (trailing (k, "amplitude_oncc", n) || trailing (k, "amplitude_cc", n))  r.amplitude *= shaped ("amplitude", n, value / 100.0f);
            else if (trailing (k, "volume_oncc", n) || trailing (k, "volume_cc", n) || trailing (k, "gain_oncc", n) || trailing (k, "gain_cc", n))
                r.gainDb += shaped ("volume", n, value);
            else if (trailing (k, "pan_oncc", n) || trailing (k, "pan_cc", n))              pan += shaped ("pan", n, value);
            else if (trailing (k, "tune_oncc", n) || trailing (k, "tune_cc", n) || trailing (k, "pitch_oncc", n))  tune += shaped ("tune", n, value);
            else if (trailing (k, "ampeg_hold_oncc", n) || trailing (k, "ampeg_holdcc", n))   hold += shaped ("ampeg_hold", n, value);
            else if (trailing (k, "ampeg_decay_oncc", n) || trailing (k, "ampeg_decaycc", n)) decay += shaped ("ampeg_decay", n, value);
            else if (trailing (k, "ampeg_sustain_oncc", n) || trailing (k, "ampeg_sustaincc", n)) sustain += shaped ("ampeg_sustain", n, value);
            else if (trailing (k, "amp_velcurve_", n) && value >= 0.999f && (r.velTop == 0 || n < r.velTop)) r.velTop = n;
        }
        // A keyswitched kit: the regions of its default switch
        if (const auto sw = all.find ("sw_last"), def = all.find ("sw_default"); sw != all.end() && def != all.end() && parseKey (sw->second) != parseKey (def->second))
            r.active = false;

        r.pan = cx::clamp (-1.0f, 1.0f, pan / 100.0f);
        r.tuneCents = std::abs (tune) < 10.0f ? 0.0f : cx::clamp (-4800.0f, 4800.0f, tune);   // defaults meant as centre land a few cents off it
        r.holdSeconds = std::max (0.0f, hold);
        r.decaySeconds = std::max (0.0f, decay);
        r.sustain = cx::clamp (0.0f, 1.0f, sustain / 100.0f);
    }

    // All regions with the opcodes inherited from <global>, <master> and <group>
    inline std::vector<Region> parse (const std::string& text, fs::path& defaultPath)
    {
        Ops global, master, group, region, curvePoints;
        std::map<int, float> cc;
        std::map<int, Curve> curves;
        std::string header;
        std::vector<Region> regions;

        auto finishRegion = [&]
        {
            if (header != "region")
                return;
            Ops all = global;
            for (auto* level : { &master, &group, &region })
                for (auto& [k, v] : *level)
                    all[k] = v;
            Region r;
            for (auto& [k, v] : all)
            {
                if (k == "sample")                        r.sample = v;
                else if (k == "key")                      r.lokey = r.hikey = parseKey (v);
                else if (k == "lokey")                    r.lokey = parseKey (v);
                else if (k == "hikey")                    r.hikey = parseKey (v);
                else if (k == "lovel")                    r.loVel = std::atoi (v.c_str());
                else if (k == "hivel")                    r.hiVel = std::atoi (v.c_str());
                else if (k == "amp_veltrack")             r.ampVeltrack = (float) std::atof (v.c_str()) / 100.0f;
                else if (k == "volume" || k == "gain")    r.gainDb = (float) std::atof (v.c_str());
                else if (k == "amplitude")                r.amplitude = (float) std::atof (v.c_str()) / 100.0f;
                else if (k == "offset")                   r.offset = std::atol (v.c_str());
                else if (k == "end")                      r.end = std::atol (v.c_str());
                else if (k == "trigger")                  r.attack = v == "attack" || v == "first";
                else if (k == "group")                    r.group = std::atoi (v.c_str());
                else if (k == "off_by" || k == "offby")   r.offBy = std::atoi (v.c_str());
                else if (cx::contains (k, "_label") && ! cx::contains (k, "cc") && r.label.empty())
                    r.label = v;
            }
            evaluateControllers (all, r, cc, curves);
            if (all.count ("master_label")) r.label = all["master_label"];
            else if (all.count ("group_label")) r.label = all["group_label"];
            else if (all.count ("region_label")) r.label = all["region_label"];
            if (r.hikey < 0) r.hikey = r.lokey;
            if (r.lokey < 0) r.lokey = r.hikey;
            regions.push_back (std::move (r));
        };

        for (const auto& line : cx::split (text, '\n'))
        {
            size_t pos = 0;
            while (pos < line.size())
            {
                const auto lt = line.find ('<', pos);
                const auto part = line.substr (pos, (lt == std::string::npos ? line.size() : lt) - pos);
                for (auto& [k, v] : opcodes (part))
                {
                    if (header == "control" && k == "default_path")   defaultPath = cx::toPath (backslashes (v));
                    else if (header == "control" && cx::startsWith (k, "set_hdcc"))  cc[std::atoi (k.c_str() + 8)] = (float) std::atof (v.c_str()) * 127.0f;
                    else if (header == "control" && cx::startsWith (k, "set_cc"))    cc[std::atoi (k.c_str() + 6)] = (float) std::atof (v.c_str());
                    else if (header == "curve")                       curvePoints[k] = v;
                    else if (header == "global")                      global[k] = v;
                    else if (header == "master")                      master[k] = v;
                    else if (header == "group")                       group[k] = v;
                    else if (header == "region")                      region[k] = v;
                }
                if (lt == std::string::npos)
                    break;
                const auto gt = line.find ('>', lt);
                if (gt == std::string::npos)
                    break;
                finishRegion();
                if (header == "curve" && curvePoints.count ("curve_index"))
                {
                    // Points given, straight lines between them
                    Curve c {};
                    int lastAt = 0;
                    float last = 0.0f;
                    for (int i = 0; i < 128; ++i)
                    {
                        char name[8];
                        std::snprintf (name, sizeof (name), "v%03d", i);
                        if (const auto it = curvePoints.find (name); it != curvePoints.end())
                        {
                            const auto value = (float) std::atof (it->second.c_str());
                            for (int j = lastAt + 1; j < i; ++j)
                                c[(size_t) j] = last + (value - last) * (float) (j - lastAt) / (float) (i - lastAt);
                            c[(size_t) i] = value;
                            lastAt = i;
                            last = value;
                        }
                    }
                    for (int j = lastAt + 1; j < 128; ++j)
                        c[(size_t) j] = last;
                    curves[std::atoi (curvePoints["curve_index"].c_str())] = c;
                }
                curvePoints.clear();
                header = line.substr (lt + 1, gt - lt - 1);
                if (header == "global")       { global.clear(); master.clear(); group.clear(); }
                else if (header == "master")  { master.clear(); group.clear(); }
                else if (header == "group")   group.clear();
                region.clear();
                pos = gt + 1;
            }
        }
        finishRegion();
        return regions;
    }

    // Kit pieces by words in the sample path / label, else by the General MIDI drum note
    inline int category (const std::string& text, int key)
    {
        enum { kick, snare, toms, hihat, ride, cymbals, perc };
        auto s = cx::lower (text);
        for (const std::string notDrum : { "bottom", "custom", "atom", "kickmic", "snaremic", "kick mic", "snare mic" })
            for (size_t at; (at = s.find (notDrum)) != std::string::npos;)
                s.erase (at, notDrum.size());
        auto firstAt = std::string::npos;
        int found = -1;
        for (auto [word, c] : std::initializer_list<std::pair<const char*, int>> {
                 { "kick", kick }, { "kik", kick }, { "kdrum", kick }, { "bassdrum", kick }, { "snare", snare }, { "snr", snare },
                 { "rim", snare }, { "sidestick", snare }, { "tom", toms }, { "hihat", hihat }, { "hi-hat", hihat }, { "hat", hihat },
                 { "ride", ride }, { "crash", cymbals }, { "china", cymbals }, { "splash", cymbals }, { "cymbal", cymbals } })
            if (const auto at = s.find (word); at != std::string::npos && at < firstAt)
            {
                firstAt = at;
                found = c;
            }
        if (found >= 0)   // the first word counts: "snare_kickmic" is a snare
            return found;
        if (key < 0) return perc;   // words only
        if (key == 35 || key == 36) return kick;
        if (key >= 37 && key <= 40) return snare;
        if (key == 41 || key == 43 || key == 45 || key == 47 || key == 48 || key == 50) return toms;
        if (key == 42 || key == 44 || key == 46) return hihat;
        if (key == 51 || key == 53 || key == 59) return ride;
        if (key == 49 || key == 52 || key == 55 || key == 57) return cymbals;
        return perc;
    }

    // The piece a region belongs to: the label and the file's name say it best, then the sample's folders (tom_22,
    // crash_17 — the kit author's own grouping; mic-name folders like "Kick Mic/snare.flac" are stripped in category()),
    // and only then the General MIDI note as a last resort. The note is a weak guess — GM note 50 is a tom, so a kit
    // that puts its crash choke there would read as a tom if the note were trusted over the clear crash_17 folder.
    inline int regionCategory (const Region& r)
    {
        constexpr int perc = 6;
        const auto own = category (r.label + " " + cx::fromPath (cx::toPath (backslashes (r.sample)).stem()), -1);
        if (own != perc)
            return own;
        const auto byPath = category (r.sample, -1);
        return byPath != perc ? byPath : category ({}, r.lokey);
    }

    inline const char* categoryName (int c)
    {
        static const char* names[] = { "Kick", "Snare", "Toms", "Hihat", "Ride", "Cymbals", "Perc" };
        return names[c];
    }

    // A readable instrument name: the label, or the sample's folder / file name without round-robin and layer numbers
    // The drum an instrument belongs to: one kick and one hi-hat per kit; otherwise its name without round-robin,
    // channel and technique words ("01_Ride_Bell_17in_L_Tip_RR" -> "Ride 17in")
    inline std::string pieceName (const std::string& name, int cat)
    {
        if (cat == 0) return "Kick";
        if (cat == 3) return "Hihat";
        static const char* drop[] = { "rr", "stereo", "ster", "str", "l", "r", "cnt", "tip", "bell", "edge", "cl", "btm", "top", "oh", "rm" };
        std::string out, word;
        auto flush = [&]
        {
            const auto low = cx::lower (word);
            const auto digits = ! low.empty() && std::all_of (low.begin(), low.end(), [] (char c) { return std::isdigit ((unsigned char) c); });
            if (digits && (cat == 2 || cat == 5) && ! out.empty())   // toms and crashes: each is a drum of its own
                out += " " + word;
            else if (! low.empty() && ! digits && std::none_of (std::begin (drop), std::end (drop), [&low] (const char* d) { return low == d; }))
                out += (out.empty() ? "" : " ") + word;
            word.clear();
        };
        for (auto c : name)
            if (c == '_' || c == ' ' || c == '-' || c == ',')
                flush();
            else
                word += c;
        flush();
        return out.empty() ? name : out;
    }

    // The physical drum a region's sample sits in: a path folder that names it (e.g. "tom_22", "crash_17"), so every
    // articulation of one drum (rim click, stick click, brush, stir, release) groups together instead of splitting by
    // note. A folder carrying a size digit is the drum's identity; empty when the path doesn't name a drum.
    inline std::string drumFolder (const std::string& sample, std::initializer_list<const char*> catwords)
    {
        auto parts = cx::split (backslashes (sample), '/');
        if (! parts.empty()) parts.pop_back();                 // drop the file name
        std::string best;
        for (const auto& part : parts)
        {
            const auto low = cx::lower (part);
            for (auto* w : catwords)
                if (cx::contains (low, w))
                {
                    best = part;
                    if (std::any_of (part.begin(), part.end(), [] (char c) { return Names::isDigit (c); }))
                        return part;                            // a sized folder names the drum exactly
                }
        }
        return best;
    }

    inline std::string instrumentName (const Region& r, int cat)
    {
        auto detail = r.label;
        if (detail.empty())
        {
            const auto p = cx::toPath (r.sample);
            auto isGeneric = [] (std::string n)
            {
                n = cx::lower (n);
                return n.empty() || n == "wav" || n == "samples" || n == "." || n == ".." || cx::startsWith (n, "rr")
                       || std::all_of (n.begin(), n.end(), [] (char c) { return std::isdigit ((unsigned char) c) || c == '_'; });
            };
            for (auto dir = p.parent_path(); ! dir.empty() && detail.empty(); dir = dir.parent_path())
                if (! isGeneric (cx::fromPath (dir.filename())))
                    detail = cx::fromPath (dir.filename());
            if (detail.empty() || cx::contains (cx::lower (detail), "sample"))
            {
                detail = cx::fromPath (p.stem());
                while (! detail.empty() && (std::isdigit ((unsigned char) detail.back()) || detail.back() == '_' || detail.back() == ' '))
                    detail.pop_back();
            }
        }
        const char* words[] = { "kick", "snare", "tom", "hat", "ride", "crash", "perc" };
        const auto low = cx::lower (detail);
        if (cx::contains (low, words[cat]) || (cat == 5 && (cx::contains (low, "china") || cx::contains (low, "splash"))))
            return detail;
        return std::string (cat == 5 ? "Crash" : cat == 2 ? "Tom" : categoryName (cat)) + " " + detail;
    }

    // The piece a region belongs to. Toms and crashes group by the drum's own sample folder, so a drum mapped across
    // many notes (hit, rim/stick click, brush, stir) stays one piece; otherwise by the instrument name. The note is a
    // last resort, only for toms/crashes whose path doesn't name the drum. Used for both loading and the swap list.
    inline std::string pieceIdentity (const Region& r, int cat)
    {
        const auto drum = cat == 2 ? drumFolder (r.sample, { "tom" })
                        : cat == 5 ? drumFolder (r.sample, { "crash", "china", "splash" }) : std::string();
        return ! drum.empty() ? pieceName (drum, cat)
             : pieceName (instrumentName (r, cat) + ((cat == 2 || cat == 5) ? " " + std::to_string (r.lokey) : std::string()), cat);
    }

    // Outside this the file is broken, and resampling it could ask for any amount of memory
    inline bool plausibleRate (double rate) { return rate >= 4000.0 && rate <= 768000.0; }

    // Channel count and rate from the start of a WAV (the data chunk is not needed)
    inline bool header (const fs::path& f, int& channels, double& rate)
    {
        std::ifstream in (f, std::ios::binary);
        std::string head (65536, '\0');
        in.read (head.data(), (std::streamsize) head.size());
        if (in.gcount() >= 22 && head.compare (0, 4, "fLaC") == 0)   // FLAC's first block: rate 20 bits, channels - 1 in 3 bits
        {
            const auto* b = reinterpret_cast<const uint8_t*> (head.data()) + 18;
            rate = (double) (((uint32_t) b[0] << 12) | ((uint32_t) b[1] << 4) | (b[2] >> 4));
            channels = ((b[2] >> 1) & 7) + 1;
            return plausibleRate (rate);
        }
        Wav::Audio a;
        if (! Wav::read (head.data(), (size_t) in.gcount(), a))
            return false;
        channels = a.channels;
        rate = a.sampleRate;
        return plausibleRate (rate);
    }

    inline std::vector<float> resample (const std::vector<float>& x, double ratio)   // ratio = new rate / old rate
    {
        std::vector<float> y ((size_t) std::max (0.0, std::floor ((double) x.size() * ratio)));
        for (size_t i = 0; i < y.size(); ++i)
        {
            const auto pos = (double) i / ratio;
            const auto j = (size_t) pos;
            const auto frac = (float) (pos - (double) j);
            y[i] = j + 1 < x.size() ? x[j] + frac * (x[j + 1] - x[j]) : x[std::min (j, x.size() - 1)];
        }
        return y;
    }

    // Drums plays General MIDI drum notes. An SFZ kit with its own key map (SM Drums puts hi-hats on 49 and 51, where
    // GM has crash and ride) gets each GM note taken by an instrument of the piece GM expects there, chosen by name;
    // an instrument pushed off its only note moves to a free note from 72 up (the MAP page shows where).
    inline void mapToGeneralMidi (DrumKit& kit, const std::vector<int>& categoryOf)
    {
        enum { kick, snare, toms, hihat, ride, cymbals };
        struct Slot { int note, category; std::vector<const char*> prefer, avoid; };
        const std::vector<Slot> slots {
            { 36, kick, {}, {} }, { 38, snare, { "snare" }, { "rim", "side" } }, { 37, snare, { "side" }, {} },
            { 40, snare, { "rim" }, {} }, { 42, hihat, { "clos", "tight" }, { "open", "foot", "pedal" } },
            { 44, hihat, { "foot", "pedal" }, { "open" } }, { 46, hihat, { "open" }, { "foot", "pedal" } },
            { 49, cymbals, { "crash" }, {} }, { 57, cymbals, { "crash" }, {} }, { 52, cymbals, { "china" }, {} },
            { 55, cymbals, { "splash" }, {} }, { 51, ride, {}, { "bell" } }, { 53, ride, { "bell" }, {} },
            { 59, ride, {}, { "bell" } } };

        std::vector<char> assigned (kit.instruments.size(), 0);
        for (const auto& s : slots)
        {
            const auto current = kit.noteToInstrument[(size_t) s.note];
            if (current >= 0 && categoryOf[(size_t) current] == s.category)
            {
                assigned[(size_t) current] = 1;
                continue;
            }
            int best = -1, bestScore = -1;
            for (size_t i = 0; i < kit.instruments.size(); ++i)
            {
                if (categoryOf[i] != s.category)
                    continue;
                const auto name = cx::lower (kit.instruments[i].name);
                auto score = assigned[i] ? 0 : 4;
                for (auto* w : s.prefer) if (cx::contains (name, w)) score += 2;
                for (auto* w : s.avoid)  if (cx::contains (name, w)) score -= 3;
                if (score > bestScore)
                    best = (int) i, bestScore = score;
            }
            if (best < 0)
                continue;
            kit.noteToInstrument[(size_t) s.note] = best;
            assigned[(size_t) best] = 1;
        }

        int free = 72;
        for (size_t i = 0; i < kit.instruments.size(); ++i)
            if (std::find (kit.noteToInstrument.begin(), kit.noteToInstrument.end(), (int) i) == kit.noteToInstrument.end())
            {
                while (free < 128 && kit.noteToInstrument[(size_t) free] >= 0)
                    ++free;
                if (free < 128)
                    kit.noteToInstrument[(size_t) free] = (int) i;
            }
    }

    // The sfz files that other sfz files don't #include: those are the instruments a user picks
    inline std::vector<fs::path> topLevel (const std::vector<fs::path>& files)
    {
        std::set<std::string> included;
        for (const auto& f : files)
        {
            bool ok = false;
            for (const auto& line : cx::split (cx::readFile (f, ok), '\n'))
            {
                const auto t = cx::trim (line);
                const auto a = t.find ('"'), b = t.find ('"', a + 1);
                if (cx::startsWith (t, "#include") && a != std::string::npos && b != std::string::npos)
                    included.insert (cx::lower (cx::fromPath ((f.parent_path() / cx::toPath (backslashes (t.substr (a + 1, b - a - 1)))).lexically_normal())));
            }
        }
        std::vector<fs::path> out;
        for (const auto& f : files)
            if (! included.count (cx::lower (cx::fromPath (f.lexically_normal()))))
                out.push_back (f);
        return out;
    }
}

inline std::unique_ptr<DrumKit> DrumKit::loadSfz (const fs::path& sfz, std::string& error, const std::atomic<bool>* cancel)
{
    const auto root = sfz.parent_path();
    std::map<std::string, std::string> defines;
    std::string text;
    int files = 0;
    if (! Sfz::preprocess (sfz, root, defines, 0, text, error, files))
        return nullptr;
    fs::path defaultPath;
    auto regions = Sfz::parse (text, defaultPath);
    regions.erase (std::remove_if (regions.begin(), regions.end(), [] (const Sfz::Region& r)
                                   { return r.sample.empty() || r.sample[0] == '*' || ! r.attack || ! r.active || r.lokey < 0 || r.lokey > 127; }),
                   regions.end());
    if (regions.empty())
    {
        error = "no playable regions in " + cx::fromPath (sfz);
        return nullptr;
    }
    auto fileOf = [&] (const Sfz::Region& r) { return (root / defaultPath / cx::toPath (Sfz::backslashes (r.sample))).lexically_normal(); };

    auto kit = std::make_unique<DrumKit>();
    kit->name = cx::fromPath (sfz.stem());
    kit->credits = readCredits (root);
    if (kit->credits.empty())
        kit->credits = readCredits (root.parent_path());
    kit->noteToInstrument.fill (-1);

    // Instruments: one per key (the first region on a key names it); which piece each one is
    std::vector<std::vector<const Sfz::Region*>> regionsOf;
    std::vector<int> categoryOf;
    std::set<int> chokeGroups;
    for (const auto& r : regions)
        if (r.offBy != 0)
            chokeGroups.insert (r.offBy);
    for (const auto& r : regions)
    {
        auto index = kit->noteToInstrument[(size_t) r.lokey];
        if (index < 0)
        {
            index = (int) kit->instruments.size();
            const auto cat = Sfz::regionCategory (r);
            Instrument inst;
            inst.velocityLayers = true;
            inst.ampVeltrack = r.ampVeltrack;
            inst.name = Sfz::instrumentName (r, cat);
            inst.piece = Sfz::pieceIdentity (r, cat);
            for (auto& other : kit->instruments)
                if (other.name == inst.name)
                    inst.name += " " + std::to_string (r.lokey);
            if (chokeGroups.count (r.group))
                inst.group = "sfz" + std::to_string (r.group);
            kit->instruments.push_back (std::move (inst));
            regionsOf.emplace_back();
            categoryOf.push_back (cat);
            for (int k = r.lokey; k <= std::min (127, r.hikey); ++k)
                if (kit->noteToInstrument[(size_t) k] < 0)
                    kit->noteToInstrument[(size_t) k] = index;
        }
        regionsOf[(size_t) index].push_back (&r);
    }
    Sfz::mapToGeneralMidi (*kit, categoryOf);

    // Channels: one per piece present, a left/right pair if its samples are stereo; the rate of the first sample
    std::array<int, 7> firstChannel, width {};
    firstChannel.fill (-1);
    for (size_t i = 0; i < kit->instruments.size(); ++i)
    {
        int channels = 0;
        double rate = 0;
        if (! Sfz::header (fileOf (*regionsOf[i].front()), channels, rate))
        {
            error = "can't read " + cx::fromPath (fileOf (*regionsOf[i].front()));
            return nullptr;
        }
        if (kit->channels.empty())
            kit->sampleRate = rate;
        auto& w = width[(size_t) categoryOf[i]];
        w = std::max (w, std::min (2, channels));
        for (const auto* r : regionsOf[i])
            if (r->pan != 0.0f)
                w = 2;
    }
    for (int c = 0; c < 7; ++c)
        if (width[(size_t) c] > 0)
        {
            firstChannel[(size_t) c] = kit->numChannels();
            const std::string n = Sfz::categoryName (c);
            if (width[(size_t) c] == 1)
            {
                kit->channels.push_back (n);
                kit->pan.push_back (c == 3 ? -0.35f : c == 4 ? 0.35f : 0.0f);
            }
            else
            {
                kit->channels.push_back (n + " L");
                kit->channels.push_back (n + " R");
                kit->pan.push_back (-1.0f);
                kit->pan.push_back (1.0f);
            }
        }
    const auto numChannels = kit->numChannels();
    for (size_t i = 0; i < kit->instruments.size(); ++i)
    {
        auto& main = kit->instruments[i].main;
        main.assign ((size_t) numChannels, 0);
        const auto c = categoryOf[i];
        for (int k = 0; k < width[(size_t) c]; ++k)
            main[(size_t) (firstChannel[(size_t) c] + k)] = 1;
    }

    // Read the samples, instruments in parallel
    std::atomic<int> next { 0 };
    std::vector<std::string> errors (kit->instruments.size());
    auto worker = [&]
    {
        std::string bytes;
        Wav::Audio wav;
        for (int i; (i = next++) < (int) kit->instruments.size();)
        {
            auto& inst = kit->instruments[(size_t) i];
            const auto c = categoryOf[(size_t) i];
            // Regions of one hit sound together (a kit's mics, layers): same velocities, same place in the round robin
            using HitKey = std::tuple<int, int, int, float>;
            std::map<HitKey, std::vector<const Sfz::Region*>> hitsOf;
            for (const auto* r : regionsOf[(size_t) i])
                hitsOf[{ r->loVel, r->hiVel, r->seqPosition, r->loRand }].push_back (r);

            for (const auto& [hitKey, layers] : hitsOf)
            {
                if (cancel != nullptr && cancel->load())
                    return;

                std::array<std::vector<float>, 2> mixed;
                for (const auto* r : layers)
                {
                    const auto file = fileOf (*r);
                    if (! cx::readFileInto (file, bytes) || ! Wav::read (bytes.data(), bytes.size(), wav) || ! Sfz::plausibleRate (wav.sampleRate))
                    {
                        errors[(size_t) i] = "can't read " + cx::fromPath (file);
                        break;
                    }

                    // The region's part of the sample, its gain, pan, pitch and envelope, the kit's rate
                    const auto gain = cx::dbToGain (r->gainDb) * r->amplitude;
                    const float sideGain[2] { gain * (r->pan > 0.0f ? 1.0f - r->pan : 1.0f), gain * (r->pan < 0.0f ? 1.0f + r->pan : 1.0f) };
                    const auto rateRatio = kit->sampleRate / wav.sampleRate / std::pow (2.0, (double) r->tuneCents / 1200.0);
                    // each is bounded alone, together they could still stretch a sample thousands of times
                    if (rateRatio > 16.001 || rateRatio < 1.0 / 64.0)
                    {
                        errors[(size_t) i] = "sample rate and tune out of range: " + cx::fromPath (file);
                        break;
                    }
                    for (int side = 0; side < 2; ++side)
                    {
                        if (wav.channels == 0)
                            continue;
                        const auto& src = wav.data[(size_t) std::min (side, wav.channels - 1)];   // mono into both sides
                        const auto from = (size_t) std::clamp<long> (r->offset, 0, (long) src.size());
                        const auto to = r->end >= 0 ? (size_t) std::clamp<long> (r->end + 1, (long) from, (long) src.size()) : src.size();
                        std::vector<float> part (src.begin() + (long) from, src.begin() + (long) to);
                        if (r->sustain < 1.0f && r->decaySeconds > 0.0f)
                        {
                            const auto holdEnd = (double) r->holdSeconds * wav.sampleRate, decayLength = (double) r->decaySeconds * wav.sampleRate;
                            for (size_t j = 0; j < part.size(); ++j)
                            {
                                const auto t = std::clamp (((double) j - holdEnd) / decayLength, 0.0, 1.0);
                                part[j] *= (float) (1.0 - t * (1.0 - (double) r->sustain));
                            }
                        }
                        if (std::abs (rateRatio - 1.0) > 1.0e-4)
                            part = Sfz::resample (part, rateRatio);
                        auto& into = mixed[(size_t) side];
                        into.resize (std::max (into.size(), part.size()), 0.0f);
                        for (size_t j = 0; j < part.size(); ++j)
                            into[j] += part[j] * sideGain[side];
                    }
                }
                if (! errors[(size_t) i].empty())
                    break;
                if (mixed[0].empty())
                    continue;

                Hit hit;
                hit.loVel = std::get<0> (hitKey);
                hit.hiVel = std::get<1> (hitKey);
                hit.velTop = layers.front()->velTop;
                // Loudness (the order of the hits): energy of the first 100 ms
                double energy = 0;
                const auto n = std::min (mixed[0].size(), (size_t) (0.1 * kit->sampleRate));
                for (auto& ch : mixed)
                    for (size_t j = 0; j < n; ++j)
                        energy += (double) ch[j] * ch[j];
                hit.logPower = (float) std::log (std::max (1.0e-9, energy / std::max<size_t> (1, n * 2)));

                std::vector<const std::vector<float>*> audio ((size_t) numChannels, nullptr);
                std::vector<int> used;
                for (int k = 0; k < width[(size_t) c]; ++k)
                {
                    const auto kc = firstChannel[(size_t) c] + k;
                    audio[(size_t) kc] = &mixed[(size_t) k];
                    used.push_back (kc);
                }
                storeChannels (hit, audio, used, numChannels);
                inst.hits.push_back (std::move (hit));
            }
            std::sort (inst.hits.begin(), inst.hits.end(), [] (const Hit& a, const Hit& b) { return a.logPower < b.logPower; });
        }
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
    for (size_t i = 0; i < errors.size(); ++i)
        if (! errors[i].empty() || kit->instruments[i].hits.empty())
        {
            error = errors[i].empty() ? "no hits for " + kit->instruments[i].name : errors[i];
            return nullptr;
        }

    // SFZ libraries are usually mastered close to 0 dBFS per hit (DrumGizmo kits sit far lower): the whole kit is
    // brought down together, its loudest hit to -12 dBFS, so the pieces keep the author's balance and a full groove
    // has headroom like the DrumGizmo kits
    float peak = 0.0f;
    for (auto& inst : kit->instruments)
        for (auto& h : inst.hits)
            for (auto s : h.scale)
                peak = std::max (peak, s * 32767.0f);
    if (peak > 0.0f)
        for (auto& inst : kit->instruments)
            for (auto& h : inst.hits)
                for (auto& s : h.scale)
                    s *= cx::dbToGain (-12.0f) / peak;
    return kit;
}
