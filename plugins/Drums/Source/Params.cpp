#include "Params.h"
#include "Grooves.h"
#include <map>

namespace
{
    // Skew that puts `centre` in the middle of the knob's travel
    float skewFor (float min, float max, float centre) { return std::log (0.5f) / std::log ((centre - min) / (max - min)); }

    std::vector<ParamDef> build()
    {
        std::vector<ParamDef> defs;
        auto addFloat = [&defs] (const std::string& id, const std::string& name, float min, float max, float step, float def,
                                 const std::string& unit = {}, float skew = 1.0f)
        {
            ParamDef p;
            p.id = id; p.name = name; p.min = min; p.max = max; p.step = step; p.def = def; p.unit = unit; p.skew = skew;
            p.decimals = step >= 1.0f ? 0 : step >= 0.1f ? 1 : 2;
            defs.push_back (p);
        };
        auto addBool = [&defs] (const std::string& id, const std::string& name, bool def)
        {
            ParamDef p;
            p.id = id; p.name = name; p.kind = ParamDef::boolean; p.def = def ? 1.0f : 0.0f;
            p.choices = { "Off", "On" };
            defs.push_back (p);
        };
        auto addChoice = [&defs] (const std::string& id, const std::string& name, std::vector<std::string> choices, int def)
        {
            ParamDef p;
            p.id = id; p.name = name; p.kind = ParamDef::choice; p.max = (float) choices.size() - 1.0f; p.def = (float) def;
            p.choices = std::move (choices);
            defs.push_back (p);
        };

        addFloat ("master", "Master", -36.0f, 12.0f, 0.1f, -6.0f, "dB");
        addFloat ("bleed", "Bleed", 0.0f, 1.0f, 0.01f, 1.0f);
        // Exponent of velocity -> loudness: 1 = straight across the kit's range, lower = mid velocities louder
        addFloat ("velCurve", "Velocity Curve", 0.3f, 1.0f, 0.01f, 0.6f);
        // Humanize: random velocity spread (100 % = +-0.25 of full velocity) and random delay of each hit
        addFloat ("humanVel", "Humanize Velocity", 0.0f, 100.0f, 1.0f, 0.0f, "%");
        addFloat ("humanTime", "Humanize Timing", 0.0f, 20.0f, 0.1f, 0.0f, "ms");

        // Built-in grooves
        addBool ("grooveOn", "Groove Play", false);
        std::vector<std::string> grooveNames;
        for (const auto& g : Grooves::all())
            grooveNames.push_back (std::string (g.category) + " / " + g.name);
        addChoice ("groove", "Groove", grooveNames, 0);
        addChoice ("grooveFill", "Groove Fill", { "Off", "Every 4 bars", "Every 8 bars" }, 1);
        // Tempo when the host gives none (standalone)
        addFloat ("tempo", "Tempo", 40.0f, 300.0f, 1.0f, 120.0f, "BPM");

        std::vector<std::string> outs { "Main" };
        for (int i = 0; i < Pid::numAuxOuts; ++i)
            outs.push_back ("Out " + std::to_string (i + 2));

        auto micId = [] (int m, const char* what) { return "mic" + std::to_string (m + 1) + what; };
        for (int m = 0; m < Pid::numMics; ++m)
        {
            const auto name = "Mic " + std::to_string (m + 1) + " ";
            addFloat (micId (m, "Vol"), name + "Volume", -60.0f, 12.0f, 0.1f, 0.0f, "dB", skewFor (-60.0f, 12.0f, -12.0f));
            addFloat (micId (m, "Pan"), name + "Pan", -1.0f, 1.0f, 0.01f, 0.0f);
            addBool (micId (m, "Mute"), name + "Mute", false);
            addBool (micId (m, "Solo"), name + "Solo", false);
            addBool (micId (m, "Phase"), name + "Phase", false);
            addChoice (micId (m, "Out"), name + "Output", outs, 0);
        }

        // Channel strips (after the first mixer parameters, as in the JUCE version): EQ and compressor
        for (int m = 0; m < Pid::numMics; ++m)
        {
            const auto name = "Mic " + std::to_string (m + 1) + " ";
            for (auto [what, title] : { std::pair { "Low", "EQ Low" }, std::pair { "Mid", "EQ Mid" }, std::pair { "High", "EQ High" } })
                addFloat (micId (m, what), name + title, -12.0f, 12.0f, 0.1f, 0.0f, "dB");
            addFloat (micId (m, "Comp"), name + "Compressor", 0.0f, 100.0f, 1.0f, 0.0f, "%");
        }
        addFloat ("glue", "Glue Compressor", 0.0f, 100.0f, 1.0f, 0.0f, "%");
        return defs;
    }
}

const std::vector<ParamDef>& Params::all()
{
    static const auto defs = []
    {
        auto d = build();
        // The Pid order and the list must match
        if ((int) d.size() != Pid::count || d[(size_t) Pid::mic (3, Pid::out)].id != "mic4Out"
            || d[(size_t) Pid::mic (15, Pid::comp)].id != "mic16Comp" || d[Pid::glue].id != "glue" || d[Pid::tempo].id != "tempo")
            std::abort();
        return d;
    }();
    return defs;
}

int Params::indexOf (const std::string& id)
{
    static const auto map = []
    {
        std::map<std::string, int> m;
        for (size_t i = 0; i < all().size(); ++i)
            m[all()[i].id] = (int) i;
        return m;
    }();
    const auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}

std::string ParamDef::text (float v) const
{
    if (kind != real)
        return choices[(size_t) cx::clamp (0, (int) choices.size() - 1, cx::roundInt (v))];
    if (unit == "dB" && min <= -60.0f && v <= -59.95f)
        return "-inf";
    auto s = cx::fixed (v, decimals);
    if (s == "-0" || s == "-0.0" || s == "-0.00")
        s = s.substr (1);
    return s;
}

float ParamDef::parse (const std::string& s) const
{
    for (size_t i = 0; i < choices.size(); ++i)
        if (cx::lower (choices[i]) == cx::lower (cx::trim (s)))
            return (float) i;
    try { return snap (std::stof (s)); }
    catch (...) { return def; }
}
