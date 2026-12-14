#pragma once

#include "../../Shared/Common.h"

// Every parameter of the synth, in host order. The index (Pid) is what the engine, the editor and the host use;
// the text id ("cutoff") is what presets and the saved state use, so the order can change without breaking them.
namespace Pid
{
    enum : int
    {
        osc1Wave, osc1Oct, osc1Semi, osc1Fine, osc1Unison, osc1Detune, osc1Level, osc1Table, osc1Pos,
        osc2Wave, osc2Oct, osc2Semi, osc2Fine, osc2Unison, osc2Detune, osc2Level, osc2Table, osc2Pos,
        osc2Sync, fmAmount, subLevel, noiseLevel,
        filterType, cutoff, reso, drive, filterEnv, keyTrack,
        filter2Type, cutoff2, reso2, filterRouting,
        fAttack, fDecay, fSustain, fRelease,
        aAttack, aDecay, aSustain, aRelease, velocity,
        lfoShape, lfoRate, lfoAmount, lfoTarget, lfo2Shape, lfo2Rate, lfoSync, lfoDiv, lfo2Sync, lfo2Div,
        macro1, macro2, macro3, macro4,
        mod1Src, mod1Dst, mod1Amt,             // 8 slots of 3 follow from here
        modFxType = mod1Src + 3 * 8, modRate, modDepth, chorusMix,
        delaySync, delayFeedback, delayMix,
        reverbMix, reverbDecay, reverbDamp,
        eqLow, eqMidFreq, eqMid, eqHigh, limiter,
        distType, distAmount, distTone,
        arpOn, arpLatch, arpMode, arpRate, arpOctaves, arpLength, arpSteps,
        arpStep1, arpTrans1,                   // 16 steps of 2 follow from here
        gatePattern = arpStep1 + 2 * 16, gateRate, gateDepth,
        voiceMode, bendRange, glide,
        tempo,
        width, master,
        // Added later (appended, so hosts keep their automation indexes)
        lfoMode, lfoPhase, lfoDelay, lfo2Mode, lfo2Phase, lfo2Delay,
        aCurve, fCurve, mAttack, mDecay, mSustain, mRelease, mCurve,
        voices, quality, mpe,
        delayMode, delayTime, delayPingPong, delayTone,
        reverbPreDelay, reverbSize, reverbWidth,
        compOn, compThreshold, compRatio, compAttack, compRelease, compGain,
        count
    };

    constexpr int osc (int o, int field) { return osc1Wave + o * 9 + field; }   // field: osc1Wave .. osc1Pos as 0..8
    constexpr int modSrc (int slot) { return mod1Src + 3 * slot; }               // slot 0..7
    constexpr int modDst (int slot) { return mod1Dst + 3 * slot; }
    constexpr int modAmt (int slot) { return mod1Amt + 3 * slot; }
    constexpr int arpStep (int i)   { return arpStep1 + 2 * i; }                 // step 0..15
    constexpr int arpTrans (int i)  { return arpTrans1 + 2 * i; }

    enum OscField { wave, oct, semi, fine, unison, detune, level, table, pos };
}

struct ParamDef
{
    enum Kind { real, integer, choice };

    std::string id, name;
    Kind kind = real;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    float skew = 1.0f;                                  // normalised = proportion ^ skew
    std::vector<std::string> choices;
    std::function<std::string (float)> format;          // real only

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
        const auto v = min + (max - min) * p;
        return kind == real ? v : (float) std::round (v);
    }

    float snap (float v) const { return kind == real ? cx::clamp (min, max, v) : cx::clamp (min, max, (float) std::round (v)); }

    std::string text (float v) const;   // as shown under a knob and in the host
    float parse (const std::string&) const;
    bool isGlobal() const { return id == "tempo" || id == "mpe"; }   // the setup, not the sound: not stored in presets
};

namespace Params
{
    const std::vector<ParamDef>& all();
    inline const ParamDef& def (int index) { return all()[(size_t) index]; }
    int indexOf (const std::string& id);   // -1 if unknown
}

// Lists that are parameter choices and also drive the DSP
inline const std::pair<const char*, double> delayDivisions[] {   // delay time; length in quarter notes
    { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 }, { "1/16.", 0.375 }, { "1/8", 0.5 }, { "1/4T", 2.0 / 3.0 },
    { "1/8.", 0.75 }, { "1/4", 1.0 }, { "1/2T", 4.0 / 3.0 }, { "1/4.", 1.5 }, { "1/2", 2.0 }
};
