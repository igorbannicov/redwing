#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <map>
#include <set>

// A reader for the part of SFZ that sampled instrument libraries (Bass, Piano) use: #define and #include, <control>/<global>/<master>/<group>/<region>
// inheritance, key and velocity ranges, random ranges and sequence positions (round-robin), keyswitches, release triggers, choke
// groups, volume, pan, tuning, envelope times, loops (loop_continuous and loop_sustain with loop_start/loop_end). Controllers are worked out at
// their default values (set_ccN, else 0): a region whose loccN/hiccN excludes that is dropped, and modulation by controllers (xxx_onccN), filters
// and LFOs are ignored.
namespace db
{
struct Region
{
    juce::File file;
    int lokey = 0, hikey = 127, keycenter = 60, lovel = 0, hivel = 127;
    float lorand = 0.0f, hirand = 1.0f;
    int seqLength = 1, seqPosition = 1;
    enum Trigger { attack, release, first } trigger = attack;
    int group = 0, offBy = 0;
    float volumeDb = 0.0f, tuneCents = 0.0f, pan = 0.0f, attackTime = 0.003f, releaseTime = 0.1f, rtDecay = 0.0f;
    int swLast = -1;
    int64_t loopStart = -1, loopEnd = -1;   // frames of the sample; both -1 = plays once
};

struct Preset
{
    std::vector<Region> regions;
    int swLokey = -1, swHikey = -1, swDefault = -1;   // keyswitch range and the starting switch
    int missing = 0;                                  // regions dropped because their sample file is not there
};

// "c4" -> 60, "f#3" -> 54, "48" -> 48. Returns -1 when it is neither.
inline int sfzKey (const juce::String& s)
{
    auto t = s.trim().toLowerCase();
    if (t.isEmpty())
        return -1;
    if (t.containsOnly ("0123456789"))
        return t.getIntValue();
    const int letter = juce::String ("cdefgab").indexOfChar (t[0]);
    if (letter < 0)
        return -1;
    static constexpr int pitchClass[] = { 0, 2, 4, 5, 7, 9, 11 };
    int i = 1, accidental = 0;
    if (t.length() > 1 && (t[1] == '#' || t[1] == 'b'))
        accidental = t[i++] == '#' ? 1 : -1;
    const auto octave = t.substring (i);
    if (octave.isEmpty() || ! octave.removeCharacters ("-").containsOnly ("0123456789"))
        return -1;
    return (octave.getIntValue() + 1) * 12 + pitchClass[letter] + accidental;
}

class SfzParser
{
public:
    // `library` is the folder of the library: the preset's #includes and samples must lie inside it (a preset from the internet
    // must not read other files, or reach a network share)
    static Preset parse (const juce::File& root, const juce::File& library)
    {
        SfzParser p;
        p.confine = library;
        p.rootDir = root.getParentDirectory();
        p.cc.fill (0);
        p.readFile (root, 0);
        p.finishRegion();
        return std::move (p.preset);
    }

private:
    using Ops = std::map<juce::String, juce::String>;
    enum class Section { none, control, global, master, group, region, ignored };

    void readFile (const juce::File& f, int depth)
    {
        if (depth > 16 || ++filesRead > 256 || ! f.existsAsFile())   // a preset from the internet must not fan out into endless includes
            return;
        auto text = f.loadFileAsString().replace ("\r", "");
        // block comments
        for (int a = text.indexOf ("/*"); a >= 0; a = text.indexOf ("/*"))
        {
            const int b = text.indexOf (a + 2, "*/");
            text = text.substring (0, a) + (b < 0 ? juce::String() : text.substring (b + 2));
        }
        const auto here = f.getParentDirectory();
        for (auto line : juce::StringArray::fromLines (text))
        {
            if (const int c = line.indexOf ("//"); c >= 0)
                line = line.substring (0, c);
            line = line.trim();
            if (line.isEmpty())
                continue;
            if (line.startsWith ("#define"))
            {
                auto rest = line.substring (7).trim();
                const int sp = rest.indexOfAnyOf (" \t");
                if (sp > 0)
                    defines[rest.substring (0, sp)] = rest.substring (sp).trim();
                continue;
            }
            if (line.startsWith ("#include"))
            {
                auto path = substitute (line.fromFirstOccurrenceOf ("\"", false, false).upToLastOccurrenceOf ("\"", false, false)).replace ("\\", "/");
                if (! isRelative (path))
                    continue;
                auto target = here.getChildFile (path);
                if (! target.existsAsFile())
                    target = rootDir.getChildFile (path);
                if (inside (target))
                    readFile (target, depth + 1);
                continue;
            }
            tokenise (substitute (line), here);
        }
    }

    juce::String substitute (juce::String s) const
    {
        if (! s.contains ("$"))
            return s;
        // longest names first, so $KSW1 is not taken for $KSW
        std::vector<const std::pair<const juce::String, juce::String>*> byLength;
        for (auto& d : defines)
            byLength.push_back (&d);
        std::sort (byLength.begin(), byLength.end(), [] (auto* a, auto* b) { return a->first.length() > b->first.length(); });
        for (auto* d : byLength)
            s = s.replace (d->first, d->second);
        return s;
    }

    static bool isNameChar (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c) || c == '_' || c == '$'; }

    // The end of an opcode's value: the next "name=" or "<header>" (a sample path may hold spaces)
    static int valueEnd (const juce::String& s, int from)
    {
        const int n = s.length();
        for (int j = from; j < n; ++j)
            if (s[j] == ' ' || s[j] == '\t')
            {
                int k = j;
                while (k < n && (s[k] == ' ' || s[k] == '\t'))
                    ++k;
                if (k < n && s[k] == '<')
                    return j;
                int m = k;
                while (m < n && isNameChar (s[m]))
                    ++m;
                if (m > k && m < n && s[m] == '=')
                    return j;
                j = k - 1;
            }
        return n;
    }

    void tokenise (const juce::String& s, const juce::File& here)
    {
        const int n = s.length();
        int i = 0;
        while (i < n)
        {
            while (i < n && (s[i] == ' ' || s[i] == '\t'))
                ++i;
            if (i >= n)
                break;
            if (s[i] == '<')
            {
                const int e = s.indexOfChar (i, '>');
                if (e < 0)
                    break;
                header (s.substring (i + 1, e).trim().toLowerCase(), here);
                i = e + 1;
                continue;
            }
            int m = i;
            while (m < n && isNameChar (s[m]))
                ++m;
            if (m == i || m >= n || s[m] != '=')
            {
                while (i < n && s[i] != ' ' && s[i] != '\t')
                    ++i;
                continue;
            }
            const auto name = s.substring (i, m);
            const int end = valueEnd (s, m + 1);
            setOpcode (name, s.substring (m + 1, end).trim());
            i = end;
        }
    }

    void header (const juce::String& name, const juce::File& here)
    {
        if (name == "control")
        {
            finishRegion();
            section = Section::control;
        }
        else if (name == "global")
        {
            finishRegion();
            global.clear(); master.clear(); group.clear(); region.clear();
            section = Section::global;
        }
        else if (name == "master")
        {
            finishRegion();
            master.clear(); group.clear(); region.clear();
            section = Section::master;
        }
        else if (name == "group")
        {
            finishRegion();
            group.clear(); region.clear();
            section = Section::group;
        }
        else if (name == "region")
        {
            finishRegion();
            region.clear();
            regionDir = here;
            section = Section::region;
        }
        else
        {
            finishRegion();
            section = Section::ignored;
        }
    }

    void setOpcode (const juce::String& name, const juce::String& value)
    {
        switch (section)
        {
            case Section::control:
                if (name == "default_path")
                    defaultPath = isRelative (value.replace ("\\", "/")) ? value.replace ("\\", "/") : juce::String();
                else if (name.startsWith ("set_cc") && name.substring (6).containsOnly ("0123456789"))
                    cc[(size_t) juce::jlimit (0, 127, name.substring (6).getIntValue())] = value.getIntValue();
                break;
            case Section::global: global[name] = value; break;
            case Section::master: master[name] = value; break;
            case Section::group:  group[name] = value; break;
            case Section::region: region[name] = value; break;
            default: break;
        }
    }

    // A relative path: no drive letter, no leading slash, no \server share
    static bool isRelative (const juce::String& path)
    {
        return path.isNotEmpty() && ! juce::File::isAbsolutePath (path) && path[0] != '/' && path[0] != '\\' && path[1] != ':';
    }

    bool inside (const juce::File& f) const { return f.isAChildOf (confine); }

    juce::File findSample (const juce::String& path) const
    {
        const auto p = path.replace ("\\", "/");
        if (! isRelative (p))
            return {};
        for (auto& dir : { rootDir, regionDir })
        {
            auto f = dir.getChildFile (defaultPath + p);
            if (f.existsAsFile() && inside (f))
                return f;
            f = dir.getChildFile (p);
            if (f.existsAsFile() && inside (f))
                return f;
        }
        return {};
    }

    void finishRegion()
    {
        if (section != Section::region)
            return;
        section = Section::none;
        Ops m = global;
        for (auto* layer : { &master, &group, &region })
            for (auto& [k, v] : *layer)
                m[k] = v;
        if (m.count ("sample") == 0 || m["sample"].isEmpty() || m["sample"].startsWith ("*") || m.count ("end") && m["end"].getIntValue() < 0)
            return;

        // controllers at their defaults
        for (auto& [k, v] : m)
        {
            const bool lo = k.startsWith ("locc"), hi = k.startsWith ("hicc");
            if ((lo || hi) && k.substring (4).containsOnly ("0123456789"))
            {
                const int value = cc[(size_t) juce::jlimit (0, 127, k.substring (4).getIntValue())];
                if ((lo && value < v.getIntValue()) || (hi && value > v.getIntValue()))
                    return;
            }
        }

        auto get = [&m] (const char* k, const juce::String& fallback = {}) { auto it = m.find (k); return it == m.end() ? fallback : it->second; };
        Region r;
        r.file = findSample (m["sample"]);
        if (r.file == juce::File())
        {
            ++preset.missing;
            return;
        }
        if (auto k = get ("key"); k.isNotEmpty())
            r.lokey = r.hikey = r.keycenter = juce::jlimit (0, 127, sfzKey (k));
        if (auto k = get ("lokey"); k.isNotEmpty()) r.lokey = juce::jlimit (0, 127, sfzKey (k));
        if (auto k = get ("hikey"); k.isNotEmpty()) r.hikey = juce::jlimit (0, 127, sfzKey (k));
        if (auto k = get ("pitch_keycenter"); k.isNotEmpty()) r.keycenter = juce::jlimit (0, 127, sfzKey (k));
        r.lovel = juce::jlimit (0, 127, get ("lovel", "0").getIntValue());
        r.hivel = juce::jlimit (0, 127, get ("hivel", "127").getIntValue());
        r.lorand = get ("lorand", "0").getFloatValue();
        r.hirand = get ("hirand", "1").getFloatValue();
        r.seqLength = std::max (1, get ("seq_length", "1").getIntValue());
        r.seqPosition = std::max (1, get ("seq_position", "1").getIntValue());
        const auto trigger = get ("trigger", "attack");
        if (trigger == "release" || trigger == "release_key")
            r.trigger = Region::release;
        else if (trigger == "first")
            r.trigger = Region::first;
        else if (trigger != "attack")
            return;   // legato and the like are not played
        r.group = get ("group").getIntValue();
        r.offBy = get ("off_by").getIntValue();
        auto number = [&get] (const char* k, float lo, float hi) { const auto v = get (k).getFloatValue(); return std::isfinite (v) ? juce::jlimit (lo, hi, v) : 0.0f; };
        r.volumeDb = number ("volume", -144.0f, 48.0f);
        r.tuneCents = number ("tune", -2400.0f, 2400.0f) + 100.0f * (float) juce::jlimit (-48, 48, get ("transpose").getIntValue());
        r.pan = juce::jlimit (-100.0f, 100.0f, get ("pan").getFloatValue());
        r.attackTime = get ("ampeg_attack", "0.003").getFloatValue();
        r.releaseTime = get ("ampeg_release", "0.1").getFloatValue();
        r.rtDecay = number ("rt_decay", 0.0f, 100.0f);
        if (const auto mode = get ("loop_mode", get ("loopmode")); mode == "loop_continuous" || mode == "loop_sustain")
        {
            const auto start = get ("loop_start", get ("loopstart", "0")).getLargeIntValue();
            const auto end = get ("loop_end", get ("loopend", "-1")).getLargeIntValue();
            if (end > start && start >= 0)
            {
                r.loopStart = start;
                r.loopEnd = end;
            }
        }
        if (auto s = get ("sw_last"); s.isNotEmpty())
            r.swLast = sfzKey (s);
        if (auto s = get ("sw_lokey"); s.isNotEmpty()) preset.swLokey = sfzKey (s);
        if (auto s = get ("sw_hikey"); s.isNotEmpty()) preset.swHikey = sfzKey (s);
        if (auto s = get ("sw_default"); s.isNotEmpty()) preset.swDefault = sfzKey (s);
        preset.regions.push_back (std::move (r));
    }

    Preset preset;
    int filesRead = 0;
    juce::File rootDir, regionDir, confine;
    juce::String defaultPath;
    std::map<juce::String, juce::String> defines;
    std::array<int, 128> cc {};
    Section section = Section::none;
    Ops global, master, group, region;
};
}
