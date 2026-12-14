#pragma once

#include "../../Shared/Common.h"

// Every parameter, in host order (as in the JUCE version). The index (Pid) is what the core, the editor and the
// host use; the text id ("mic3Vol") is what the saved state uses.
namespace Pid
{
    constexpr int numMics = 16, numAuxOuts = 8;

    enum : int
    {
        master, bleed, velCurve, humanVel, humanTime,
        grooveOn, groove, grooveFill, tempo,
        mic1Vol,                                        // 16 mics of 6 follow from here: Vol, Pan, Mute, Solo, Phase, Out
        mic1Low = mic1Vol + 6 * numMics,                // then 16 channel strips of 4: Low, Mid, High, Comp
        glue = mic1Low + 4 * numMics,
        count
    };

    enum MicField { vol, pan, mute, solo, phase, out, low, mid, high, comp };

    constexpr int mic (int m, int field) { return field < low ? mic1Vol + 6 * m + field : mic1Low + 4 * m + (field - low); }
}

struct ParamDef
{
    enum Kind { real, boolean, choice };

    std::string id, name, unit;
    Kind kind = real;
    float min = 0.0f, max = 1.0f, def = 0.0f, step = 0.0f;
    float skew = 1.0f;                                  // normalised = proportion ^ skew
    int decimals = 2;
    std::vector<std::string> choices;

    float toNormalised (float v) const
    {
        if (max <= min) return 0.0f;
        const auto p = cx::clamp (0.0f, 1.0f, (v - min) / (max - min));
        return skew == 1.0f ? p : std::pow (p, skew);
    }

    float fromNormalised (float n) const
    {
        n = cx::clamp (0.0f, 1.0f, n);
        const auto p = skew == 1.0f || n <= 0.0f ? n : std::exp (std::log (n) / skew);
        return snap (min + (max - min) * p);
    }

    float snap (float v) const
    {
        v = cx::clamp (min, max, v);
        if (kind != real) return std::round (v);
        return step > 0.0f ? cx::clamp (min, max, min + std::round ((v - min) / step) * step) : v;
    }

    std::string text (float v) const;    // as shown under a knob and in the host (the unit is separate)
    float parse (const std::string&) const;
};

namespace Params
{
    const std::vector<ParamDef>& all();
    inline const ParamDef& def (int index) { return all()[(size_t) index]; }
    int indexOf (const std::string& id);   // -1 if unknown
}

// The parameters as the core sees them: values in units. The plugin keeps them in its own parameters (and tells
// the host about changes), the render tool in a plain array.
struct ParamAccess
{
    virtual ~ParamAccess() = default;
    virtual float get (int index) const = 0;                // any thread
    virtual void set (int index, float value) = 0;          // message thread: one complete change
};
