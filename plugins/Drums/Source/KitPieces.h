#pragma once

// Which drum or cymbal an instrument of a kit belongs to, by its name. Used by the kit picture and by piece swapping.

#include "../../Shared/Common.h"
#include <algorithm>
#include <string>
#include <vector>

namespace Names
{
    inline bool isUpper (char c) { return c >= 'A' && c <= 'Z'; }
    inline bool isLower (char c) { return c >= 'a' && c <= 'z'; }
    inline bool isDigit (char c) { return c >= '0' && c <= '9'; }

    // "OHLeft" -> "OH Left", "SnareRimShot" -> "Snare Rim Shot", "FTom1" -> "FTom 1"
    inline std::string splitWords (const std::string& s)
    {
        std::string out;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const auto c = s[i];
            const char prev = i > 0 ? s[i - 1] : char (0);
            const char next = i + 1 < s.size() ? s[i + 1] : char (0);
            const auto boundary = i > 0
                && ((isUpper (c) && (isLower (prev) || (isUpper (prev) && isLower (next)))) || (isDigit (c) && ! isDigit (prev)));
            if (boundary)
                out += ' ';
            out += c;
        }
        return out;
    }

    inline std::string replaceAll (std::string s, const std::string& from, const std::string& to)
    {
        for (size_t at = 0; (at = s.find (from, at)) != std::string::npos; at += to.size())
            s.replace (at, from.size(), to);
        return s;
    }
}

struct PieceKind
{
    enum Kind { kick, snare, tom, floorTom, hihat, ride, crash, china, splash, other };

    static Kind kindOf (const std::string& name)
    {
        const auto s = cx::lower (name);
        using cx::contains;
        if (contains (s, "kick") || contains (s, "kdrum") || cx::startsWith (s, "bd"))      return kick;
        if (contains (s, "hihat") || contains (s, "hi-hat") || cx::startsWith (s, "hh"))    return hihat;
        if (contains (s, "snare"))                                                          return snare;
        if (contains (s, "ftom") || contains (s, "floor"))                                  return floorTom;
        if (contains (s, "tom"))                                                            return tom;
        if (contains (s, "ride"))                                                           return ride;
        if (contains (s, "china"))                                                          return china;
        if (contains (s, "splash"))                                                         return splash;
        if (contains (s, "crash") || contains (s, "cymbal"))                                return crash;
        return other;
    }

    // Pieces of one family can stand in for each other: any snare for a snare, a china for a crash...
    static int familyOf (Kind k)
    {
        return k == floorTom ? (int) tom : k == china || k == splash ? (int) crash : (int) k;
    }

    // The drum or cymbal an instrument belongs to: its name without the playing technique. Names come as
    // "HihatClosed", "Hihat_closed", "hihat_closed1"...: split into words, drop the technique words (and a number
    // right after one: "bell1", "closed2"), join the rest. A kick's left/right pedal is the same drum.
    static std::string pieceKey (const std::string& name, Kind kind)
    {
        static const std::vector<std::string> techniques { "closed", "open", "semi", "foot", "pedal", "hit", "tip", "shank", "whisker",
                                                           "bell", "rest", "rim", "shot", "stop", "stopped", "choke", "mute", "with",
                                                           "without", "contact", "center", "on", "off", "no", "circle", "chain" };
        std::vector<std::string> words;
        for (auto& w : cx::split (Names::splitWords (Names::replaceAll (name, "_", " ")), ' '))
            if (! w.empty())
                words.push_back (w);
        std::string key;
        bool afterTechnique = false;
        for (size_t i = 0; i < words.size(); ++i)
        {
            const auto w = cx::lower (words[i]);
            const auto technique = i > 0 && std::find (techniques.begin(), techniques.end(), w) != techniques.end();
            const auto number = Names::isDigit (w[0]);
            const auto side = kind == kick && i > 0 && (w == "l" || w == "r" || w == "left" || w == "right");
            if (! technique && ! side && ! (number && afterTechnique))
                key += words[i];
            afterTechnique = technique || (number && afterTechnique);
        }
        return key.empty() ? name : key;
    }
};
