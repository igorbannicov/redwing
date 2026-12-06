#include "Params.h"
#include "Effects.h"
#include <map>

namespace
{
    using Format = std::function<std::string (float)>;

    std::string sign (float v) { return v > 0.0f ? "+" : ""; }

    const Format plain   = [] (float v) { return cx::fixed (v, 2); };
    const Format bipolar = [] (float v) { return sign (v) + cx::fixed (v, 2); };
    const Format hz      = [] (float v) { return v >= 1000.0f ? cx::fixed (v / 1000.0f, 2) + " kHz" : std::to_string (cx::roundInt (v)) + " Hz"; };
    const Format rate    = [] (float v) { return cx::fixed (v, 2) + " Hz"; };
    const Format secs    = [] (float v) { return v < 1.0f ? std::to_string (cx::roundInt (v * 1000.0f)) + " ms" : cx::fixed (v, 2) + " s"; };
    const Format db      = [] (float v) { return cx::fixed (v, 1) + " dB"; };
    const Format cents   = [] (float v) { return sign (v) + std::to_string (cx::roundInt (v)) + " ct"; };

    // Skew that puts `centre` in the middle of the knob's travel
    float skewFor (float min, float max, float centre) { return std::log (0.5f) / std::log ((centre - min) / (max - min)); }

    template <typename List>
    std::vector<std::string> namesOf (const List& list)
    {
        std::vector<std::string> names;
        for (auto& d : list)
            names.push_back (d.first);
        return names;
    }

    std::vector<ParamDef> build()
    {
        std::vector<ParamDef> defs;
        auto addFloat = [&defs] (const std::string& id, const std::string& name, float min, float max, float def, const Format& format, float skew = 1.0f)
        {
            ParamDef p;
            p.id = id; p.name = name; p.kind = ParamDef::real; p.min = min; p.max = max; p.def = def; p.format = format; p.skew = skew;
            defs.push_back (p);
        };
        auto addInt = [&defs] (const std::string& id, const std::string& name, int lo, int hi, int def)
        {
            ParamDef p;
            p.id = id; p.name = name; p.kind = ParamDef::integer; p.min = (float) lo; p.max = (float) hi; p.def = (float) def;
            defs.push_back (p);
        };
        auto addChoice = [&defs] (const std::string& id, const std::string& name, std::vector<std::string> choices, int def)
        {
            ParamDef p;
            p.id = id; p.name = name; p.kind = ParamDef::choice; p.min = 0.0f; p.max = (float) choices.size() - 1.0f; p.def = (float) def;
            p.choices = std::move (choices);
            defs.push_back (p);
        };
        auto time = [&addFloat] (const std::string& id, const std::string& name, float maxSeconds, float def)
        {
            addFloat (id, name, 0.001f, maxSeconds, def, secs, skewFor (0.001f, maxSeconds, maxSeconds / 10.0f));
        };

        const std::vector<std::string> waves { "Saw", "Square", "Triangle", "Sine", "Wavetable" };
        const auto tableNames = Wavetables::parameterChoices();

        // Defaults = the "Init" patch: one plain saw, open filter, no FX
        for (auto o : { "1", "2" })
        {
            const std::string pre = std::string ("osc") + o;
            const auto first = std::string (o) == "1";

            addChoice (pre + "Wave", "Wave", waves, 0);
            addInt    (pre + "Oct", "Octave", -2, 2, first ? 0 : -1);
            addInt    (pre + "Semi", "Semi", -12, 12, 0);
            addFloat  (pre + "Fine", "Fine", -100.0f, 100.0f, 0.0f, cents);
            addInt    (pre + "Unison", "Unison", 1, UnisonOsc::maxVoices, 1);
            addFloat  (pre + "Detune", "Detune", 0.0f, 1.0f, 0.3f, plain);
            addFloat  (pre + "Level", "Level", 0.0f, 1.0f, first ? 0.8f : 0.0f, plain);
            addChoice (pre + "Table", "Table", tableNames, 0);
            addFloat  (pre + "Pos", "Position", 0.0f, 1.0f, 0.0f, plain);
        }

        addChoice ("osc2Sync", "Sync", { "Off", "On" }, 0);
        addFloat  ("fmAmount", "FM", 0.0f, 1.0f, 0.0f, plain);
        addFloat  ("subLevel", "Sub", 0.0f, 1.0f, 0.0f, plain);
        addFloat  ("noiseLevel", "Noise", 0.0f, 1.0f, 0.0f, plain);

        const auto cutoffSkew = skewFor (20.0f, 20000.0f, 1000.0f);
        addChoice ("filterType", "Type", { "LP", "HP", "BP", "LP24", "HP24", "Notch" }, 0);
        addFloat  ("cutoff", "Cutoff", 20.0f, 20000.0f, 12000.0f, hz, cutoffSkew);
        addFloat  ("reso", "Resonance", 0.0f, 1.0f, 0.1f, plain);
        addFloat  ("drive", "Drive", 0.0f, 24.0f, 0.0f, db);
        addFloat  ("filterEnv", "Env", -1.0f, 1.0f, 0.0f, bipolar);
        addFloat  ("keyTrack", "Key Track", 0.0f, 1.0f, 0.5f, plain);

        addChoice ("filter2Type", "Type", { "Off", "LP", "HP", "BP", "LP24", "HP24", "Notch" }, 0);
        addFloat  ("cutoff2", "Cutoff", 20.0f, 20000.0f, 2000.0f, hz, cutoffSkew);
        addFloat  ("reso2", "Resonance", 0.0f, 1.0f, 0.1f, plain);
        addChoice ("filterRouting", "Routing", { "Serial", "Parallel" }, 0);

        time ("fAttack", "Attack", 5.0f, 0.005f);
        time ("fDecay", "Decay", 5.0f, 0.6f);
        addFloat ("fSustain", "Sustain", 0.0f, 1.0f, 0.2f, plain);
        time ("fRelease", "Release", 5.0f, 0.5f);

        time ("aAttack", "Attack", 5.0f, 0.005f);
        time ("aDecay", "Decay", 5.0f, 0.3f);
        addFloat ("aSustain", "Sustain", 0.0f, 1.0f, 1.0f, plain);
        time ("aRelease", "Release", 5.0f, 0.2f);
        addFloat ("velocity", "Velocity", 0.0f, 1.0f, 0.5f, plain);

        const auto lfoSkew = skewFor (0.05f, 20.0f, 2.0f);
        const std::vector<std::string> lfoShapes { "Sine", "Triangle", "Saw", "Square", "S&H" };
        addChoice ("lfoShape", "Shape", lfoShapes, 0);
        addFloat  ("lfoRate", "Rate", 0.05f, 20.0f, 2.0f, rate, lfoSkew);
        addFloat  ("lfoAmount", "Amount", 0.0f, 1.0f, 0.0f, plain);
        addChoice ("lfoTarget", "Target", { "Cutoff", "Pitch" }, 0);
        addChoice ("lfo2Shape", "Shape", lfoShapes, 0);
        addFloat  ("lfo2Rate", "Rate", 0.05f, 20.0f, 0.5f, rate, lfoSkew);
        addChoice ("lfoSync", "LFO 1 Sync", { "Free", "Sync" }, 0);
        addChoice ("lfoDiv", "LFO 1 Length", namesOf (lfoDivisions), defaultLfoDivision);
        addChoice ("lfo2Sync", "LFO 2 Sync", { "Free", "Sync" }, 0);
        addChoice ("lfo2Div", "LFO 2 Length", namesOf (lfoDivisions), defaultLfoDivision);
        for (int m = 1; m <= numMacros; ++m)
            addFloat ("macro" + std::to_string (m), "Macro " + std::to_string (m), 0.0f, 1.0f, 0.0f, plain);

        // Modulation matrix; slot 1 starts as mod wheel -> cutoff, so the wheel does something in every patch
        std::vector<std::string> sources (std::begin (modSourceNames), std::end (modSourceNames));
        std::vector<std::string> dests (std::begin (modDestNames), std::end (modDestNames));
        for (int i = 1; i <= numModSlots; ++i)
        {
            const auto n = std::to_string (i);
            addChoice ("mod" + n + "Src", "Mod " + n + " Source", sources, i == 1 ? srcModWheel : srcOff);
            addChoice ("mod" + n + "Dst", "Mod " + n + " Target", dests, i == 1 ? dstCutoff1 : dstOff);
            addFloat  ("mod" + n + "Amt", "Mod " + n + " Amount", -1.0f, 1.0f, i == 1 ? 0.5f : 0.0f, bipolar);
        }

        addChoice ("modFxType", "Mod FX", { "Chorus", "Flanger", "Phaser" }, 0);
        addFloat  ("modRate", "Rate", 0.05f, 20.0f, 0.8f, rate, lfoSkew);
        addFloat  ("modDepth", "Depth", 0.0f, 1.0f, 0.5f, plain);
        addFloat  ("chorusMix", "Mix", 0.0f, 1.0f, 0.0f, plain);
        addChoice ("delaySync", "Delay Time", namesOf (delayDivisions), 5);
        addFloat  ("delayFeedback", "Feedback", 0.0f, 0.9f, 0.35f, plain);
        addFloat  ("delayMix", "Delay", 0.0f, 1.0f, 0.0f, plain);
        addFloat  ("reverbMix", "Reverb", 0.0f, 1.0f, 0.0f, plain);
        addFloat  ("reverbDecay", "Decay", 0.3f, 10.0f, 2.5f, secs, skewFor (0.3f, 10.0f, 2.0f));
        addFloat  ("reverbDamp", "Damping", 0.0f, 1.0f, 0.5f, plain);

        addFloat  ("eqLow", "Low", -15.0f, 15.0f, 0.0f, db);
        addFloat  ("eqMidFreq", "Mid Freq", 200.0f, 8000.0f, 1000.0f, hz, skewFor (200.0f, 8000.0f, 1200.0f));
        addFloat  ("eqMid", "Mid", -15.0f, 15.0f, 0.0f, db);
        addFloat  ("eqHigh", "High", -15.0f, 15.0f, 0.0f, db);
        addChoice ("limiter", "Limiter", { "Off", "On" }, 1);

        addChoice ("distType", "Dist", { "Off", "Drive", "Clip", "Crush" }, 0);
        addFloat  ("distAmount", "Amount", 0.0f, 1.0f, 0.5f, plain);
        addFloat  ("distTone", "Tone", 0.0f, 1.0f, 0.6f, plain);

        addChoice ("arpOn", "Arp", { "Off", "On" }, 0);
        addChoice ("arpLatch", "Latch", { "Off", "On" }, 0);
        addChoice ("arpMode", "Arp Mode", { "Up", "Down", "Up/Down", "Random" }, 0);
        addChoice ("arpRate", "Rate", namesOf (stepRates), 3);
        addInt    ("arpOctaves", "Octaves", 1, 3, 1);
        addFloat  ("arpLength", "Length", 0.05f, 1.0f, 0.5f, plain);
        addInt    ("arpSteps", "Steps", 1, Arpeggiator::maxSteps, Arpeggiator::maxSteps);
        for (int i = 1; i <= Arpeggiator::maxSteps; ++i)
        {
            const auto n = std::to_string (i);
            addChoice ("arpStep" + n, "Step " + n, { "Rest", "Note", "Accent", "Tie" }, Arpeggiator::note);
            addInt    ("arpTrans" + n, "Step " + n + " Transpose", -12, 12, 0);
        }

        addChoice ("gatePattern", "Pattern", namesOf (gatePatterns), 0);
        addChoice ("gateRate", "Rate", namesOf (stepRates), 3);
        addFloat  ("gateDepth", "Depth", 0.0f, 1.0f, 0.0f, plain);

        addChoice ("voiceMode", "Mode", { "Poly", "Mono", "Legato" }, 0);
        addInt    ("bendRange", "Bend Range", 0, 24, 2);
        addFloat  ("glide", "Glide", 0.0f, 2.0f, 0.0f, secs, skewFor (0.0f, 2.0f, 0.25f));

        addInt   ("tempo", "Tempo", 40, 240, 120);   // used when the host gives no tempo (Standalone); not part of presets

        addFloat ("width", "Width", 0.0f, 1.0f, 0.8f, plain);
        addFloat ("master", "Volume", -48.0f, 6.0f, -6.0f, db);

        // Added later. Their defaults leave older presets sounding exactly as before.
        // LFOs: Retrig starts the cycle at Phase on every note; Free runs one cycle for all voices (locked to the song
        // when synced and the host plays). Delay fades the LFO in after the note starts.
        for (auto n : { "", "2" })
        {
            const std::string pre = std::string ("lfo") + n;
            addChoice (pre + "Mode", "Mode", { "Retrig", "Free" }, 0);
            addFloat  (pre + "Phase", "Phase", 0.0f, 1.0f, 0.0f, [] (float v) { return std::to_string (cx::roundInt (v * 360.0f)) + "\xc2\xb0"; });
            addFloat  (pre + "Delay", "Delay", 0.0f, 5.0f, 0.0f, secs, skewFor (0.0f, 5.0f, 0.5f));
        }
        // Envelope curves: 0 = straight lines, up = exponential (fast start, long tail); the third envelope is for the matrix
        const Format percent = [] (float v) { return std::to_string (cx::roundInt (v * 100.0f)) + " %"; };
        addFloat ("aCurve", "Curve", 0.0f, 1.0f, 0.0f, percent);
        addFloat ("fCurve", "Curve", 0.0f, 1.0f, 0.0f, percent);
        time ("mAttack", "Attack", 5.0f, 0.005f);
        time ("mDecay", "Decay", 5.0f, 0.5f);
        addFloat ("mSustain", "Sustain", 0.0f, 1.0f, 0.0f, plain);
        time ("mRelease", "Release", 5.0f, 0.5f);
        addFloat ("mCurve", "Curve", 0.0f, 1.0f, 0.0f, percent);

        addInt    ("voices", "Voices", 1, SynthVoices::maxVoices, 16);
        addChoice ("quality", "Quality", { "Normal", "High" }, 0);   // High: the voices run 2x oversampled
        addChoice ("mpe", "MPE", { "Off", "On" }, 0);               // a setup, not part of presets

        addChoice ("delayMode", "Delay Mode", { "Sync", "Time" }, 0);
        addFloat  ("delayTime", "Time", 0.01f, 2.0f, 0.375f, secs, skewFor (0.01f, 2.0f, 0.4f));
        addChoice ("delayPingPong", "Ping-Pong", { "Off", "On" }, 0);
        addFloat  ("delayTone", "Tone", 0.0f, 1.0f, 1.0f, percent);   // low-pass in the repeats; 100 % = none

        addFloat ("reverbPreDelay", "Pre-Delay", 0.0f, 0.2f, 0.012f, secs, skewFor (0.0f, 0.2f, 0.04f));
        addFloat ("reverbSize", "Size", 0.5f, 1.5f, 1.0f, percent);
        addFloat ("reverbWidth", "Width", 0.0f, 1.0f, 1.0f, percent);

        addChoice ("compOn", "Compressor", { "Off", "On" }, 0);
        addFloat  ("compThreshold", "Threshold", -40.0f, 0.0f, -12.0f, db);
        addFloat  ("compRatio", "Ratio", 1.0f, 20.0f, 4.0f, [] (float v) { return cx::fixed (v, 1) + ":1"; }, skewFor (1.0f, 20.0f, 4.0f));
        time ("compAttack", "Attack", 0.1f, 0.01f);
        time ("compRelease", "Release", 1.0f, 0.15f);
        addFloat  ("compGain", "Gain", 0.0f, 24.0f, 0.0f, db);

        return defs;
    }
}

std::string ParamDef::text (float v) const
{
    switch (kind)
    {
        case choice:  return choices[(size_t) cx::clamp (0, (int) choices.size() - 1, cx::roundInt (v))];
        case integer: return std::to_string (cx::roundInt (v));
        default:      return format ? format (v) : cx::fixed (v, 2);
    }
}

// Typed text back to a value: "2.5 kHz" -> 2500, "375 ms" -> 0.375, a choice by its name or number
float ParamDef::parse (const std::string& text) const
{
    const auto t = cx::lower (cx::trim (text));
    if (kind == choice)
        for (size_t i = 0; i < choices.size(); ++i)
            if (cx::lower (choices[i]) == t)
                return (float) i;

    auto v = (float) std::atof (t.c_str());
    if (cx::contains (t, "khz"))     v *= 1000.0f;
    else if (cx::contains (t, "ms")) v /= 1000.0f;
    return snap (v);
}

const std::vector<ParamDef>& Params::all()
{
    static const auto defs = []
    {
        auto d = build();
        if ((int) d.size() != Pid::count || d[Pid::cutoff].id != "cutoff" || d[Pid::mod1Src + 3 * numModSlots - 1].id != "mod8Amt"
            || d[Pid::gatePattern].id != "gatePattern" || d[Pid::master].id != "master" || d[Pid::lfo2Delay].id != "lfo2Delay"
            || d[Pid::mCurve].id != "mCurve" || d[Pid::mpe].id != "mpe" || d[Pid::compGain].id != "compGain")
            std::abort();   // the Pid enum and the list went out of step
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
    return it != map.end() ? it->second : -1;
}
