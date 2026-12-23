#pragma once

#include "Dsp.h"
#include "../libs/pugixml/pugixml.hpp"
#include <mutex>
#include <sstream>

// A parameter of an effect plugin: id (as in the saved state), name (the host shows it; the on/off switch is named
// "Power", which the chain uses for bypass), range, step, skew, unit.
struct ParamDef
{
    enum Kind { real, integer, boolean };

    std::string id, name, unit;
    Kind kind = real;
    float min = 0.0f, max = 1.0f, def = 0.0f, step = 0.0f;
    float skew = 1.0f;   // normalised = proportion ^ skew
    std::vector<std::string> labels;   // a whole number shown as one of these (0 = the first)

    static ParamDef make (std::string id, std::string name, float min, float max, float step, float def, std::string unit = {}, float centre = 0.0f)
    {
        ParamDef p;
        p.id = std::move (id); p.name = std::move (name); p.min = min; p.max = max; p.step = step; p.def = def; p.unit = std::move (unit);
        if (centre > min && centre < max)   // skew that puts `centre` in the middle of the travel
            p.skew = std::log (0.5f) / std::log ((centre - min) / (max - min));
        return p;
    }
    static ParamDef toggle (std::string id, std::string name, bool def)
    {
        ParamDef p;
        p.id = std::move (id); p.name = std::move (name); p.kind = boolean; p.def = def ? 1.0f : 0.0f;
        return p;
    }
    static ParamDef whole (std::string id, std::string name, int min, int max, int def, std::string unit = {})
    {
        ParamDef p;
        p.id = std::move (id); p.name = std::move (name); p.kind = integer; p.min = (float) min; p.max = (float) max; p.def = (float) def;
        p.unit = std::move (unit);
        return p;
    }
    static ParamDef choice (std::string id, std::string name, std::vector<std::string> labels, int def)
    {
        auto p = whole (std::move (id), std::move (name), 0, (int) labels.size() - 1, def);
        p.labels = std::move (labels);
        return p;
    }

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

    // A value typed by the user: a number (a comma may be the decimal point), anything after it is ignored
    bool parse (std::string s, float& v) const
    {
        std::replace (s.begin(), s.end(), ',', '.');
        char* end = nullptr;
        const auto x = std::strtof (s.c_str(), &end);
        if (end == s.c_str())
            return false;
        v = x;
        return true;
    }

    // As the host shows it (the unit is separate)
    std::string text (float v) const
    {
        if (kind == boolean) return v >= 0.5f ? "On" : "Off";
        if (kind == integer && ! labels.empty()) return labels[(size_t) cx::clamp (0, (int) labels.size() - 1, cx::roundInt (v))];
        if (kind == integer) return std::to_string (cx::roundInt (v));
        const auto decimals = step >= 1.0f ? 0 : step >= 0.1f ? 1 : 2;
        auto s = cx::fixed (v, decimals);
        if (s == "-0" || s == "-0.0" || s == "-0.00") s = s.substr (1);
        return s;
    }
};

// Peaks of the input and output of every audio block, for the live signal graph. The audio thread writes, the editor
// reads on a timer; a torn read of one entry doesn't matter for a picture.
struct ScopeTap
{
    struct Entry { float in = 0.0f, out = 0.0f; int samples = 0; };

    static constexpr int capacity = 4096;
    std::array<Entry, capacity> entries {};
    std::atomic<int> written { 0 };
    std::atomic<double> sampleRate { 48000.0 };

    static float peak (const float* x, int n)
    {
        float p = 0.0f;
        for (int i = 0; i < n; ++i) p = std::max (p, std::abs (x[i]));
        return p;
    }

    void add (float in, float out, int samples)
    {
        const auto n = written.load();
        entries[(size_t) (n % capacity)] = { in, out, samples };
        written = n + 1;
    }
};

// One effect without any plugin framework: the parameters, the DSP (guitar mono in, stereo out) and, for Amp Sim
// and Cab Sim, a file (NAM model, impulse response). The iPlug2 plugin (FxPlugin) and the test tool drive it.
class Effect
{
public:
    virtual ~Effect() = default;

    std::vector<ParamDef> params;
    ScopeTap scope;

    // Ducking: with a sidechain signal (the other channel) the effect fades toward the dry guitar while the sidechain is
    // loud. An effect that wants it calls addDuckParams() last; a plain effect chain has no sidechain, so it stays off there.
    const float* sidechain = nullptr;   // the sidechain of the block being processed (set by the plugin), or none

    // Stereo: an effect that supportsStereo() gets both channels in left and right (in place) when the plugin's input is
    // stereo; otherwise left is the guitar and right is only written. The latency of such an effect delays both channels of the dry sound.
    bool stereoInput = false;           // set by the plugin before each block
    virtual bool supportsStereo() const { return false; }
    // A stereo input to a mono effect with no files and a dry-in-wet-out shape: DualMono runs one instance per channel.
    // Other effects take the sum of the two channels (mid) and give their stereo output.
    virtual bool dualMono() const { return false; }
    // Which input feeds an effect that takes the sum of a stereo input: -1 the sum,
    // 0 the first channel, 1 the second. Read from the parameter values before each block.
    virtual int inputPick (const float* v) const { (void) v; return -1; }
    void addDuckParams()
    {
        params.push_back (ParamDef::make ("duck", "Duck", 0.0f, 100.0f, 1.0f, 0.0f, "%"));
        params.push_back (ParamDef::make ("duckThr", "Duck Threshold", -60.0f, 0.0f, 0.1f, -30.0f, "dB"));
        params.push_back (ParamDef::make ("duckAtt", "Duck Attack", 1.0f, 200.0f, 1.0f, 10.0f, "ms", 30.0f));
        params.push_back (ParamDef::make ("duckRel", "Duck Release", 10.0f, 1000.0f, 1.0f, 150.0f, "ms", 150.0f));
    }

    int indexOf (const std::string& id) const
    {
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i].id == id) return (int) i;
        return -1;
    }

    // Audio thread. left: the guitar in, both channels out. v: the parameter values (units), in `params` order.
    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        blockSize = maxBlock;
        scope.sampleRate = sr;
        prepareDsp();

        power = -1;
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i].name == "Power")
                power = (int) i;
        powerGain = -1.0f;
        powerStep = (float) (1.0 / (0.01 * sr));
        dry.assign ((size_t) maxBlock, 0.0f);
        gains.assign ((size_t) maxBlock, 0.0f);
        tail = false;
        for (auto& line : dryDelay)
        {
            line.prepare (1 << 15);
            line.setLength (latency());
        }
        poweredValues.resize (params.size());
        duck = indexOf ("duck");
        duckDry.assign ((size_t) maxBlock, 0.0f);
        duckDryRight.assign ((size_t) maxBlock, 0.0f);
        dryRight.assign ((size_t) maxBlock, 0.0f);
        duckEnv.prepare (sr);
        duckAttack = duckRelease = -1.0f;
    }
    void process (float* left, float* right, int n, const float* v)
    {
        const dsp::NoDenormals noDenormals;
        const auto in = ScopeTap::peak (left, n);
        settle (v);
        if (const auto late = latency(); late != dryDelay[0].length())
            for (auto& line : dryDelay)
                line.setLength (late);   // within what prepare() reserved: nothing is allocated here
        stereoBlock = stereoInput && supportsStereo();
        const auto ducking = duck >= 0 && sidechain != nullptr && v[duck] > 0.0f && n <= (int) duckDry.size();
        if (ducking)
        {
            std::copy (left, left + n, duckDry.begin());
            if (stereoBlock)
                std::copy (right, right + n, duckDryRight.begin());
        }
        if (power < 0)
            processDsp (left, right, n, v);
        else
            for (int done = 0; done < n;)
            {
                const auto count = std::min (n - done, blockSize);
                sidechainOffset = done;
                processPowered (left + done, right + done, count, v);
                done += count;
            }
        sidechainOffset = 0;
        if (ducking)
            applyDuck (left, right, n, v + duck);
        scope.add (in, ScopeTap::peak (left, n), n);
    }

    virtual int latency() const { return 0; }
    // Called with the parameter values before anything else: an effect whose latency depends on them changes it here
    virtual void settle (const float* v) { (void) v; }
    // Switched off, the tail rings out (delays, reverbs): the guitar stops going in, what's already in plays on.
    // The effect's output must be the dry guitar plus its wet part, so silence in gives only the tail.
    virtual bool trails() const { return false; }

    // A file the effect plays (model, impulse response): the state key and the loader (message thread). An effect may
    // play up to maxFiles of them, one per slot; an empty path clears a slot after the first.
    static constexpr int maxFiles = 2;
    virtual const char* fileKey (int slot = 0) const { (void) slot; return nullptr; }
    virtual std::string loadFile (const fs::path&, int slot = 0) { (void) slot; return {}; }
    fs::path getFile (int slot = 0) const { const std::scoped_lock l (fileLock); return currentFiles[(size_t) slot]; }

    // State: parameter values by id (units) and the file
    std::string saveState (const float* v) const
    {
        pugi::xml_document doc;
        auto root = doc.append_child ("FxState");
        for (int slot = 0; slot < maxFiles && fileKey (slot) != nullptr; ++slot)
            root.append_attribute (fileKey (slot)) = cx::fromPath (getFile (slot)).c_str();
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto p = root.append_child ("PARAM");
            p.append_attribute ("id") = params[i].id.c_str();
            p.append_attribute ("value") = v[i];
        }
        std::ostringstream out;
        doc.save (out, "", pugi::format_raw);
        return out.str();
    }

    // Calls set(index, value) for every parameter in the state; loads the file if there is one
    template <typename Set>
    void loadState (const std::string& xml, Set&& set)
    {
        pugi::xml_document doc;
        if (! doc.load_string (xml.c_str()))
            return;
        const auto root = doc.child ("FxState");
        for (auto p : root.children ("PARAM"))
            if (const auto i = indexOf (p.attribute ("id").as_string()); i >= 0)
                set (i, params[(size_t) i].snap (p.attribute ("value").as_float()));
        for (int slot = 0; slot < maxFiles && fileKey (slot) != nullptr; ++slot)
            if (const auto f = cx::toPath (root.attribute (fileKey (slot)).as_string()); ! f.empty())
            {
                std::error_code ec;
                if (fs::is_regular_file (f, ec))
                    loadFile (f, slot);
            }
            else if (slot > 0 && ! getFile (slot).empty())
                loadFile ({}, slot);
    }

    double sampleRate = 48000.0;
    int blockSize = 512;
    double tempo = 120.0;   // BPM: the host's (or our own); set before each block

protected:
    // This block has two input channels (and the effect supports them)
    bool stereo() const { return stereoBlock; }

    // The sidechain for the part of the block being processed (processDsp), or none
    const float* sidechainIn() const { return sidechain != nullptr ? sidechain + sidechainOffset : nullptr; }

    virtual void prepareDsp() = 0;
    virtual void processDsp (float* left, float* right, int n, const float* v) = 0;

    void setFile (const fs::path& f, int slot = 0) { const std::scoped_lock l (fileLock); currentFiles[(size_t) slot] = f; }

private:
    // Ducking: the level of the sidechain (peak with attack and release) above the threshold, over 6 dB, takes the
    // effect away: output = dry + (effect - dry) * (1 - ducking). v: duck (%), threshold, attack, release.
    void applyDuck (float* left, float* right, int n, const float* v)
    {
        if (v[2] != duckAttack) { duckEnv.setAttack (v[2]); duckAttack = v[2]; }
        if (v[3] != duckRelease) { duckEnv.setRelease (v[3]); duckRelease = v[3]; }
        const auto amount = v[0] * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const auto level = duckEnv.process (sidechain[i]);
            const auto engage = amount * cx::clamp (0.0f, 1.0f, (cx::gainToDb (level, -120.0f) - v[1]) / 6.0f);
            const auto d = duckDry[(size_t) i], dr = stereoBlock ? duckDryRight[(size_t) i] : d;
            left[i] = d + (left[i] - d) * (1.0f - engage);
            right[i] = dr + (right[i] - dr) * (1.0f - engage);
        }
    }

    // The power switch fades (10 ms) between the effect and the dry guitar. The dry guitar is delayed by the effect's
    // latency, so on and off line up and the latency stays the same either way.
    void processPowered (float* left, float* right, int n, const float* v)
    {
        const auto target = v[power] >= 0.5f ? 1.0f : 0.0f;
        if (powerGain < 0.0f)
            powerGain = target;   // the first block: no fade

        std::copy (left, left + n, dry.data());
        if (stereoBlock)
            std::copy (right, right + n, dryRight.data());
        dryDelay[0].process (dry.data(), n);
        if (stereoBlock)
            dryDelay[1].process (dryRight.data(), n);

        std::copy (v, v + params.size(), poweredValues.data());
        poweredValues[(size_t) power] = 1.0f;

        if (powerGain == target && (target == 1.0f || ! tail))
        {
            processDsp (left, right, n, v);   // off, it still sees the switch (some start clean when switched on)
            if (target == 0.0f)
            {
                std::copy (dry.data(), dry.data() + n, left);
                std::copy (stereoBlock ? dryRight.data() : dry.data(), (stereoBlock ? dryRight.data() : dry.data()) + n, right);
            }
            tail = target == 1.0f && trails();
            return;
        }

        for (int i = 0; i < n; ++i)
            gains[(size_t) i] = powerGain = target > powerGain ? std::min (target, powerGain + powerStep) : std::max (target, powerGain - powerStep);

        if (trails())
        {
            // The guitar fades in or out of the effect, which keeps playing switched on; the dry guitar makes up the rest
            for (int i = 0; i < n; ++i)
                left[i] *= gains[(size_t) i];
            processDsp (left, right, n, poweredValues.data());
            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
                left[i] += dry[(size_t) i] * (1.0f - gains[(size_t) i]);
                right[i] += dry[(size_t) i] * (1.0f - gains[(size_t) i]);
            }
            // Off and the tail has died away (-100 dB): from now on simply off
            tail = target == 1.0f || powerGain > 0.0f || peak > 1.0e-5f;
            return;
        }

        // Fading: the effect plays switched on, mixed with the dry guitar
        processDsp (left, right, n, poweredValues.data());
        for (int i = 0; i < n; ++i)
        {
            const auto dr = stereoBlock ? dryRight[(size_t) i] : dry[(size_t) i];
            left[i] = dry[(size_t) i] + (left[i] - dry[(size_t) i]) * gains[(size_t) i];
            right[i] = dr + (right[i] - dr) * gains[(size_t) i];
        }
    }

    mutable std::mutex fileLock;
    fs::path currentFiles[maxFiles];
    int power = -1, duck = -1, sidechainOffset = 0;
    float duckAttack = -1.0f, duckRelease = -1.0f;
    dsp::Ballistics duckEnv;
    std::vector<float> duckDry;
    float powerGain = -1.0f, powerStep = 0.0f;   // powerGain: 1 on, 0 off, between: fading; < 0 not started
    bool tail = false;                            // trails: switched off, the tail still rings
    bool stereoBlock = false;
    std::vector<float> dry, dryRight, poweredValues, gains, duckDryRight;
    dsp::DelayLine dryDelay[2];   // the dry sound of each channel, as late as the effect
};

// A stereo input to an effect that dualMono(): the effect and a second instance of it, each playing one channel with the same
// parameters. Left and right come out as the two instances' main outputs.
class DualMono
{
public:
    void prepare (std::unique_ptr<Effect> other, double sampleRate, int maxBlock)
    {
        second = std::move (other);
        second->prepare (sampleRate, maxBlock);
        scratch.assign ((size_t) maxBlock, 0.0f);
    }
    bool ready() const { return second != nullptr; }
    void process (Effect& first, float* left, float* right, int n, const float* v)
    {
        second->tempo = first.tempo;
        first.process (left, scratch.data(), n, v);
        second->process (right, scratch.data(), n, v);
    }

private:
    std::unique_ptr<Effect> second;
    std::vector<float> scratch;
};

// Each plugin's source defines this
std::unique_ptr<Effect> createEffect();
