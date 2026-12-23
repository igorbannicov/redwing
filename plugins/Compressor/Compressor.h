#pragma once

#include "../Shared/Effect.h"

// Two compressors behind one switch.
// Simple: a guitar compressor in the spirit of the Dyna Comp: SUSTAIN lowers the threshold and raises the ratio with one
// knob (the level is brought back up automatically), ATTACK — how fast it grabs the pick, LEVEL — output volume, BLEND — how
// much of the compressed signal is mixed with the dry one (parallel compression). The channels work on their own.
// Full: threshold, ratio, attack, hold, release, knee, range, makeup, mix, linked channels, a peak or RMS detector that
// hears the signal itself or the sidechain input, through a high pass and a low pass. Lookahead delays the sound (the plugin
// reports it as latency) so that the reduction can start before a peak arrives; off, there is no delay.
class CompressorFx final : public Effect
{
public:
    // The first five are older than the rest: saved sessions and automation know them by place and id
    enum { sustain, attack, level, blend, power,
           mode, threshold, ratio, fullAttack, hold, release, knee, range, makeup, autoMakeup, mix, link, detector, sidechainOn, highPass, listen, autoRelease, lowPass, lookahead };

    static constexpr float infiniteRatio = 100.0f, noRange = 60.0f, highPassOff = 20.0f, lowPassOff = 20000.0f, maxLookahead = 10.0f;   // the ends of the knobs

    // What the graph shows: peaks of the input, the output and the largest reduction (dB) of every `step` samples. The audio
    // thread writes, the editor reads on a timer; a torn read of one entry doesn't matter for a picture.
    struct History
    {
        struct Entry { float in = 0.0f, out = 0.0f, reduction = 0.0f; };
        static constexpr int capacity = 4096, step = 256;
        std::array<Entry, capacity> entries {};
        std::atomic<int> written { 0 };
    };
    History history;

    CompressorFx()
    {
        // Off until switched on: in a ready chain the compressor shouldn't change the sound at once
        params = { ParamDef::make ("sustain", "Sustain", 0.0f, 10.0f, 0.1f, 5.0f),
                   ParamDef::make ("attack", "Attack", 1.0f, 50.0f, 0.1f, 1.0f, "ms", 8.0f),
                   ParamDef::make ("level", "Level", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::make ("blend", "Blend", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::toggle ("power", "Power", false),
                   ParamDef::choice ("mode", "Mode", { "Simple", "Full" }, 0),
                   ParamDef::make ("threshold", "Threshold", -60.0f, 0.0f, 0.1f, -24.0f, "dB"),
                   ParamDef::make ("ratio", "Ratio", 1.0f, infiniteRatio, 0.1f, 4.0f, ":1", 6.0f),
                   ParamDef::make ("fullAttack", "Full Attack", 0.1f, 200.0f, 0.1f, 5.0f, "ms", 10.0f),
                   ParamDef::make ("hold", "Hold", 0.0f, 500.0f, 1.0f, 20.0f, "ms", 50.0f),
                   ParamDef::make ("release", "Release", 10.0f, 2000.0f, 1.0f, 150.0f, "ms", 200.0f),
                   ParamDef::make ("knee", "Knee", 0.0f, 24.0f, 0.1f, 6.0f, "dB"),
                   ParamDef::make ("range", "Range", 0.0f, noRange, 0.1f, noRange, "dB"),
                   ParamDef::make ("makeup", "Makeup", -12.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   ParamDef::toggle ("autoMakeup", "Auto Makeup", false),
                   ParamDef::make ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::make ("link", "Stereo Link", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                   ParamDef::choice ("detector", "Detector", { "Peak", "RMS" }, 0),
                   ParamDef::choice ("sidechain", "Sidechain", { "Internal", "External" }, 0),
                   ParamDef::make ("highPass", "Sidechain High-pass", highPassOff, 1000.0f, 1.0f, highPassOff, "Hz", 150.0f),
                   ParamDef::toggle ("listen", "Sidechain Listen", false),
                   ParamDef::toggle ("autoRelease", "Auto Release", false),
                   ParamDef::make ("lowPass", "Sidechain Low-pass", 1000.0f, lowPassOff, 1.0f, lowPassOff, "Hz", 5000.0f),
                   ParamDef::make ("lookahead", "Lookahead", 0.0f, maxLookahead, 0.1f, 0.0f, "ms", 2.0f) };
    }

    bool supportsStereo() const override { return true; }

    // Lookahead is part of Full only
    int latency() const override { return lookaheadSamples; }
    void settle (const float* v) override { lookaheadSamples = isFull (v) ? cx::roundInt (v[lookahead] * 0.001f * (float) sampleRate) : 0; }

    static bool isFull (const float* v) { return v[mode] >= 0.5f; }

    // The reduction (dB) of a level over a threshold, with a soft knee
    static float curve (float over, float slope, float kneeDb)
    {
        return over <= -kneeDb / 2.0f ? 0.0f
             : over >= kneeDb / 2.0f  ? over * slope
                                      : slope * (over + kneeDb / 2.0f) * (over + kneeDb / 2.0f) / (2.0f * kneeDb);
    }
    // The same with the knobs of Full
    static float fullReduction (float levelDb, const float* v)
    {
        const auto slope = v[ratio] >= infiniteRatio ? 1.0f : 1.0f - 1.0f / v[ratio];
        const auto r = curve (levelDb - v[threshold], slope, v[knee]);
        return v[range] >= noRange ? r : std::min (r, v[range]);
    }
    // Auto makeup gives back half of the reduction of a full scale signal. A signal ducked by another one is at its own level
    // between the hits, so there is nothing to give back.
    static float makeupDb (const float* v)
    {
        return v[autoMakeup] < 0.5f ? v[makeup] : v[sidechainOn] >= 0.5f ? 0.0f : 0.5f * fullReduction (0.0f, v);
    }

protected:
    void prepareDsp() override
    {
        for (auto& c : channels)
        {
            c = {};
            c.blendSmooth.reset (sampleRate, 0.05);
            c.levelSmooth.reset (sampleRate, 0.05);
            c.filter.type = dsp::Svf::highpass;
            c.filter.prepare (sampleRate);
            c.lowFilter.type = dsp::Svf::lowpass;
            c.lowFilter.prepare (sampleRate);
            const auto most = (int) (0.001 * maxLookahead * sampleRate) + 1;
            c.delay.prepare (most);
            c.window.prepare (most + 1);
        }
        makeupSmooth.reset (sampleRate, 0.05);
        mixSmooth.reset (sampleRate, 0.05);
        listenSmooth.reset (sampleRate, 0.01);
        cutoff = lowCutoff = -1.0f;
        lookaheadSamples = appliedLookahead = 0;
        first = true;
        pending = {};
        pendingSamples = 0;
    }

    void processDsp (float* left, float* right, int n, const float* v) override
    {
        const auto count = stereo() ? 2 : 1;
        float* const x[] { left, right };
        if (first)   // start from the knobs' values, not the defaults
        {
            for (auto& c : channels)
            {
                c.blendSmooth.setCurrentAndTarget (v[blend] / 100.0f);
                c.levelSmooth.setCurrentAndTarget (v[level]);
            }
            makeupSmooth.setCurrentAndTarget (makeupDb (v));
            mixSmooth.setCurrentAndTarget (v[mix] / 100.0f);
            listenSmooth.setCurrentAndTarget (v[listen]);
            first = false;
        }

        // Off or in Simple the lookahead lines are not fed: they start empty when Full plays again
        if (v[power] < 0.5f)
        {
            appliedLookahead = 0;
            for (int i = 0; i < n; ++i)
            {
                const auto peak = count == 2 ? std::max (std::abs (left[i]), std::abs (right[i])) : std::abs (left[i]);
                record (peak, peak, 0.0f);
            }
        }
        else if (isFull (v))
            processFull (x, count, n, v);
        else
        {
            appliedLookahead = 0;
            processSimple (x, count, n, v);
        }

        if (count == 1)
            std::copy (left, left + n, right);
    }

private:
    struct Channel
    {
        float envelope = 0.0f;                          // Simple: the amplitude
        dsp::Smoothed blendSmooth, levelSmooth;
        dsp::Svf filter;                                // Full: the detector's high pass,
        dsp::Svf lowFilter;                             // and low pass
        float power = 0.0f, held = 0.0f, reduction = 0.0f;   // mean square, the reduction with hold and release, then with attack
        float average = 0.0f;                           // the wanted reduction averaged over 400 ms: it sets the auto release
        dsp::DelayLine delay;                           // lookahead: the sound is this late, the detector hears it now
        dsp::SlidingMax window;                         // and the reduction it wants lasts that long before the sound it is for
        int holdLeft = 0;
    };

    void processSimple (float* const* x, int count, int n, const float* v)
    {
        const auto sr = (float) sampleRate;

        // SUSTAIN 0-10: threshold from -20 to -50 dBFS, ratio from 2:1 to 10:1, 6 dB soft knee.
        // The automatic makeup gives back three quarters of the reduction of a -12 dBFS signal.
        const auto s = v[sustain] / 10.0f;
        const auto thresholdDb = -20.0f - 30.0f * s;
        const auto slope = 1.0f - 1.0f / (2.0f + 8.0f * s);
        const auto gain = 0.75f * std::max (0.0f, -12.0f - thresholdDb) * slope;

        const auto att = std::exp (-1000.0f / (v[attack] * sr));
        const auto rel = std::exp (-1000.0f / (200.0f * sr));
        for (int ch = 0; ch < count; ++ch)
        {
            channels[ch].blendSmooth.setTarget (v[blend] / 100.0f);
            channels[ch].levelSmooth.setTarget (v[level]);
        }

        for (int i = 0; i < n; ++i)
        {
            float in = 0.0f, out = 0.0f, most = 0.0f;
            for (int ch = 0; ch < count; ++ch)
            {
                auto& c = channels[ch];
                auto& sample = x[ch][i];

                // Envelope of the amplitude (not in dB): from silence to a pick attack it gets there in ATTACK
                const auto magnitude = std::abs (sample);
                const auto coef = magnitude > c.envelope ? att : rel;
                c.envelope = magnitude + coef * (c.envelope - magnitude);

                const auto reductionDb = curve (cx::gainToDb (c.envelope, -100.0f) - thresholdDb, slope, 6.0f);
                const auto compressed = sample * cx::dbToGain (gain - reductionDb);
                const auto b = c.blendSmooth.getNext();
                sample = cx::dbToGain (c.levelSmooth.getNext()) * (b * compressed + (1.0f - b) * sample);

                in = std::max (in, magnitude);
                out = std::max (out, std::abs (sample));
                most = std::max (most, reductionDb);
            }
            record (in, out, most);
        }
    }

    void processFull (float* const* x, int count, int n, const float* v)
    {
        const auto coefficient = [this] (float ms) { return (float) std::exp (-1000.0 / (ms * sampleRate)); };
        const auto att = coefficient (v[fullAttack]), rel = coefficient (v[release]), average = coefficient (10.0f), slow = coefficient (400.0f);
        const auto holdSamples = (int) (v[hold] * 0.001 * sampleRate);
        const auto linked = v[link] / 100.0f;
        const auto rms = v[detector] >= 0.5f, external = v[sidechainOn] >= 0.5f, filtered = v[highPass] > highPassOff, lowered = v[lowPass] < lowPassOff, automatic = v[autoRelease] >= 0.5f;
        const auto* key = sidechainIn();
        if (lookaheadSamples != appliedLookahead)
        {
            const auto fresh = lookaheadSamples == 0 || appliedLookahead == 0;   // a line that was not running holds old sound
            for (auto& c : channels)
            {
                c.delay.setLength (lookaheadSamples, fresh);
                c.window.setWindow (lookaheadSamples + 1);
                if (fresh)
                    c.window.reset();
            }
            appliedLookahead = lookaheadSamples;
        }
        const auto ahead = appliedLookahead > 0;
        if (v[highPass] != cutoff)
        {
            cutoff = v[highPass];
            for (auto& c : channels)
                c.filter.setCutoff (cutoff);
        }
        if (v[lowPass] != lowCutoff)
        {
            lowCutoff = v[lowPass];
            for (auto& c : channels)
                c.lowFilter.setCutoff (std::min (lowCutoff, 0.45f * (float) sampleRate));
        }
        makeupSmooth.setTarget (makeupDb (v));
        mixSmooth.setTarget (v[mix] / 100.0f);
        listenSmooth.setTarget (v[listen]);

        for (int i = 0; i < n; ++i)
        {
            float heard[2] {}, target[2] {};
            for (int ch = 0; ch < count; ++ch)
            {
                auto& c = channels[ch];
                heard[ch] = ! external ? x[ch][i] : key != nullptr ? key[i] : 0.0f;
                if (filtered)
                    heard[ch] = c.filter.process (heard[ch]);
                if (lowered)
                    heard[ch] = c.lowFilter.process (heard[ch]);
                c.power = heard[ch] * heard[ch] + average * (c.power - heard[ch] * heard[ch]);
                target[ch] = fullReduction (cx::gainToDb (rms ? std::sqrt (c.power) : std::abs (heard[ch]), -100.0f), v);
            }
            const auto larger = std::max (target[0], target[1]);

            const auto gain = makeupSmooth.getNext(), wet = mixSmooth.getNext(), solo = listenSmooth.getNext();
            float in = 0.0f, out = 0.0f, most = 0.0f;
            for (int ch = 0; ch < count; ++ch)
            {
                auto& c = channels[ch];
                auto& sample = x[ch][i];
                if (count == 2)
                    target[ch] += linked * (larger - target[ch]);
                if (ahead)
                    target[ch] = c.window.process (target[ch]);

                // The peak of the wanted reduction is held and falls with RELEASE; the reduction follows it with ATTACK. Auto release:
                // short peaks come back in about 30 ms, a reduction that has lasted a while (12 dB over 400 ms) in a second.
                c.average = target[ch] + slow * (c.average - target[ch]);
                if (target[ch] >= c.held)
                {
                    c.held = target[ch];
                    c.holdLeft = holdSamples;
                }
                else if (c.holdLeft > 0)
                    --c.holdLeft;
                else
                    c.held = target[ch] + (automatic ? coefficient (30.0f + 1000.0f * std::min (c.average / 12.0f, 1.0f)) : rel) * (c.held - target[ch]);
                c.reduction = c.held + att * (c.reduction - c.held);

                in = std::max (in, std::abs (sample));
                const auto audio = ahead ? c.delay.process (sample) : sample;
                const auto mixed = audio * (1.0f - wet + wet * cx::dbToGain (gain - c.reduction));
                sample = mixed + solo * (heard[ch] - mixed);
                out = std::max (out, std::abs (sample));
                most = std::max (most, c.reduction);
            }
            record (in, out, most);
        }
    }

    void record (float in, float out, float reductionDb)
    {
        pending.in = std::max (pending.in, in);
        pending.out = std::max (pending.out, out);
        pending.reduction = std::max (pending.reduction, reductionDb);
        if (++pendingSamples < History::step)
            return;
        const auto at = history.written.load();
        history.entries[(size_t) (at % History::capacity)] = pending;
        history.written = at + 1;
        pending = {};
        pendingSamples = 0;
    }

    Channel channels[2];
    dsp::Smoothed makeupSmooth, mixSmooth, listenSmooth;
    float cutoff = -1.0f, lowCutoff = -1.0f;
    int lookaheadSamples = 0, appliedLookahead = 0;   // what the knob asks for, what the lines have
    bool first = true;
    History::Entry pending;
    int pendingSamples = 0;
};
