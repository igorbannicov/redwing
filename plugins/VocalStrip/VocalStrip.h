#pragma once

#include "../Shared/Effect.h"
#include "Denoiser.h"
#include "SpectralDenoiser.h"

// The voice channel strip in one plugin, for speech and for sung vocals. Mono in (a stereo input is summed), stereo out.
// The order: input trim and low cut -> denoiser (RNNoise, or a classic spectral gate) -> gate -> de-esser -> tone EQ -> leveler -> compressor ->
// saturation -> reverb and ping-pong delay -> output gain and limiter. Every stage has its own switch.
class VocalStripFx final : public Effect
{
public:
    enum
    {
        trim, lcOn, lcFreq,
        dnOn, dnMode, dnAmt,
        gtOn, gtThr, gtRange, gtRel,
        dsOn, dsFreq, dsThr, dsAmt,
        eqOn, eqLow, eqMud, eqPres, eqAir,
        lvOn, lvAmt,
        cpOn, cpThr, cpRatio, cpAtt, cpRel, cpMakeup,
        saOn, saDrive, saMix,
        rvOn, rvSize, rvDamp, rvPre, rvMix,
        dlOn, dlTime, dlFb, dlMix,
        limOn, limCeil, outGain,
        power,
        inCh, outCh,   // after power, so projects saved before them still load
        paramCount
    };

    // The meters the editor reads
    std::atomic<float> compReduction { 0.0f }, essReduction { 0.0f };   // the largest gain reduction (dB) since the editor looked
    std::atomic<bool> gateOpen { true };
    float voiceProbability() const { return denoiser.voiceProbability(); }
    float takeCompReduction() { return compReduction.exchange (0.0f); }
    float takeEssReduction() { return essReduction.exchange (0.0f); }

    VocalStripFx()
    {
        using P = ParamDef;
        params = { P::make ("trim", "Input", -24.0f, 24.0f, 0.1f, 0.0f, "dB"),
                   P::toggle ("lcOn", "Low Cut On", true), P::make ("lcFreq", "Low Cut", 20.0f, 400.0f, 1.0f, 80.0f, "Hz", 100.0f),
                   P::toggle ("dnOn", "Denoise On", true), P::choice ("dnMode", "Denoise Mode", { "AI", "Classic" }, 0), P::make ("dnAmt", "Denoise", 0.0f, 100.0f, 1.0f, 70.0f, "%"),
                   P::toggle ("gtOn", "Gate On", false), P::make ("gtThr", "Gate Threshold", -80.0f, -20.0f, 0.1f, -55.0f, "dB"),
                   P::make ("gtRange", "Gate Range", -80.0f, 0.0f, 1.0f, -30.0f, "dB"), P::make ("gtRel", "Gate Release", 20.0f, 500.0f, 1.0f, 150.0f, "ms", 150.0f),
                   P::toggle ("dsOn", "De-Esser On", true), P::make ("dsFreq", "De-Esser Freq", 3000.0f, 10000.0f, 10.0f, 6500.0f, "Hz", 6000.0f),
                   P::make ("dsThr", "De-Esser Threshold", -50.0f, 0.0f, 0.1f, -28.0f, "dB"), P::make ("dsAmt", "De-Esser Range", 0.0f, 20.0f, 0.1f, 6.0f, "dB"),
                   P::toggle ("eqOn", "EQ On", true), P::make ("eqLow", "Body", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   P::make ("eqMud", "Mud", -12.0f, 12.0f, 0.1f, 0.0f, "dB"), P::make ("eqPres", "Presence", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   P::make ("eqAir", "Air", -12.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   P::toggle ("lvOn", "Leveler On", false), P::make ("lvAmt", "Leveler", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   P::toggle ("cpOn", "Compressor On", true), P::make ("cpThr", "Comp Threshold", -50.0f, 0.0f, 0.1f, -20.0f, "dB"),
                   P::make ("cpRatio", "Comp Ratio", 1.0f, 20.0f, 0.1f, 3.0f, ":1", 4.0f), P::make ("cpAtt", "Comp Attack", 0.1f, 100.0f, 0.1f, 10.0f, "ms", 10.0f),
                   P::make ("cpRel", "Comp Release", 10.0f, 1000.0f, 1.0f, 120.0f, "ms", 150.0f), P::make ("cpMakeup", "Comp Makeup", 0.0f, 24.0f, 0.1f, 3.0f, "dB"),
                   P::toggle ("saOn", "Saturation On", false), P::make ("saDrive", "Drive", 0.0f, 100.0f, 1.0f, 25.0f, "%"),
                   P::make ("saMix", "Saturation Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                   P::toggle ("rvOn", "Reverb On", false), P::make ("rvSize", "Reverb Size", 0.0f, 100.0f, 1.0f, 40.0f, "%"),
                   P::make ("rvDamp", "Reverb Damping", 0.0f, 100.0f, 1.0f, 50.0f, "%"), P::make ("rvPre", "Reverb Pre-Delay", 0.0f, 100.0f, 1.0f, 15.0f, "ms"),
                   P::make ("rvMix", "Reverb Mix", 0.0f, 100.0f, 1.0f, 12.0f, "%"),
                   P::toggle ("dlOn", "Delay On", false), P::make ("dlTime", "Delay Time", 20.0f, (float) maxDelayMs, 1.0f, 250.0f, "ms", 250.0f),
                   P::make ("dlFb", "Delay Feedback", 0.0f, 90.0f, 1.0f, 25.0f, "%"), P::make ("dlMix", "Delay Mix", 0.0f, 100.0f, 1.0f, 10.0f, "%"),
                   P::toggle ("limOn", "Limiter On", true), P::make ("limCeil", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, "dB"),
                   P::make ("outGain", "Output", -24.0f, 12.0f, 0.1f, 0.0f, "dB"),
                   P::toggle ("power", "Power", true),
                   P::choice ("inCh", "Input Channel", { "In 1", "In 2", "In 1+2" }, 2), P::choice ("outCh", "Output Channel", { "Stereo", "Left", "Right" }, 0) };
    }

    // A stereo input: In 1, In 2, or the two summed (the default, as before)
    int inputPick (const float* v) const override { const auto c = (int) v[inCh]; return c == 2 ? -1 : c; }

    // Factory presets: what differs from the parameters' defaults, by id
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> list
        {
            { "Default", {} },
            { "Voiceover", { { "lcFreq", 80 }, { "dnAmt", 85 }, { "gtOn", 1 }, { "gtThr", -52 }, { "gtRange", -30 }, { "dsAmt", 6 },
                             { "eqMud", -2 }, { "eqPres", 2 }, { "eqAir", 1.5f }, { "lvOn", 1 }, { "lvAmt", 60 },
                             { "cpThr", -22 }, { "cpRatio", 3 }, { "cpAtt", 10 }, { "cpRel", 150 }, { "cpMakeup", 3 }, { "limCeil", -1 } } },
            { "Podcast", { { "lcFreq", 90 }, { "dnAmt", 80 }, { "gtOn", 1 }, { "gtThr", -50 }, { "gtRange", -25 }, { "dsAmt", 7 },
                           { "eqLow", 2 }, { "eqMud", -2 }, { "eqPres", 3 }, { "eqAir", 1 }, { "lvOn", 1 }, { "lvAmt", 50 },
                           { "cpThr", -24 }, { "cpRatio", 4 }, { "cpAtt", 6 }, { "cpRel", 120 }, { "cpMakeup", 5 },
                           { "saOn", 1 }, { "saDrive", 15 }, { "saMix", 40 }, { "limCeil", -1.5f } } },
            { "Vocal: Clean Pop", { { "lcFreq", 90 }, { "dnAmt", 30 }, { "dsFreq", 7000 }, { "dsAmt", 8 },
                                    { "eqMud", -2 }, { "eqPres", 2 }, { "eqAir", 3 }, { "cpThr", -18 }, { "cpRatio", 3 }, { "cpAtt", 15 },
                                    { "cpRel", 100 }, { "cpMakeup", 3 }, { "saOn", 1 }, { "saDrive", 25 }, { "saMix", 40 },
                                    { "rvOn", 1 }, { "rvSize", 35 }, { "rvMix", 12 }, { "dlOn", 1 }, { "dlTime", 250 }, { "dlFb", 20 }, { "dlMix", 8 } } },
            { "Vocal: Warm", { { "lcFreq", 80 }, { "dnAmt", 25 }, { "dsFreq", 6500 }, { "dsAmt", 6 }, { "eqLow", 2 }, { "eqMud", -1.5f },
                               { "eqPres", 1 }, { "eqAir", 1.5f }, { "cpThr", -18 }, { "cpRatio", 4 }, { "cpAtt", 5 }, { "cpRel", 80 },
                               { "cpMakeup", 4 }, { "saOn", 1 }, { "saDrive", 40 }, { "saMix", 60 }, { "rvOn", 1 }, { "rvSize", 30 }, { "rvMix", 8 } } },
            { "Vocal: Tracking", { { "lcFreq", 80 }, { "dnOn", 0 }, { "dsOn", 0 }, { "eqOn", 0 }, { "cpThr", -14 }, { "cpRatio", 2 },
                                   { "cpAtt", 20 }, { "cpRel", 150 }, { "cpMakeup", 1 }, { "limCeil", -2 } } },
        };
        return list;
    }

    int latency() const override { return stripLatency + look; }
    bool trails() const override { return true; }

protected:
    static constexpr int maxDelayMs = 1000;

    void prepareDsp() override
    {
        const auto sr = sampleRate;
        denoiser.prepare (sr);
        spectral.prepare();
        stripLatency = std::max (denoiser.latency(), spectral.latency());   // both denoisers come out this late
        aiExtra.prepare (stripLatency - denoiser.latency());
        classicExtra.prepare (stripLatency - spectral.latency());
        dryLine.assign ((size_t) std::max (1, stripLatency), 0.0f);
        dryPos = 0;
        denoised.assign ((size_t) blockSize, 0.0f);
        classic.assign ((size_t) blockSize, 0.0f);
        modeMix.reset (sr, 0.03);
        modeMix.setCurrentAndTarget (0.0f);
        wetL.assign ((size_t) blockSize, 0.0f);
        wetR.assign ((size_t) blockSize, 0.0f);

        trimGain.prepare (sr, 0.05);
        outputLinear.reset (sr, 0.05);
        for (auto& f : lowCut)
        {
            f.type = dsp::Svf::highpass;
            f.prepare (sr);
            f.setResonance (0.707f);
        }
        lowCutFreq = -1.0f;
        denoiseMix.reset (sr, 0.03);
        denoiseMix.setCurrentAndTarget (0.0f);

        gateEnv = 0.0f; gateGain = 1.0f; gateHold = 0; gateIsOpen = true;

        band.type = dsp::Svf::bandpass;
        band.prepare (sr);
        band.setResonance (1.0f);
        essFreq = -1.0f;
        essEnv = 0.0f;

        for (auto& b : eq) b.reset();
        eqKey = { 1.0e9f, 0, 0, 0 };

        level.rms = true;
        level.prepare (sr);
        level.setAttack (60.0f);
        level.setRelease (400.0f);
        levelerDb = 0.0f;

        grDb = 0.0f;
        compMakeup.reset (sr, 0.03);

        dcBlock.highPass = true;
        dcBlock.prepare (sr);
        dcBlock.setCutoff (20.0f);

        preDelay.assign ((size_t) std::ceil (sr * 0.1) + 8, 0.0f);
        preDelayPos = 0;
        reverb.setSampleRate (sr);
        reverb.reset();
        reverbMix.reset (sr, 0.05);
        reverbMix.setCurrentAndTarget (0.0f);

        const auto delayLength = (size_t) std::ceil (sr * (maxDelayMs + 50) / 1000.0);
        delayLeft.assign (delayLength, 0.0f);
        delayRight.assign (delayLength, 0.0f);
        delayPos = 0;
        delayTime.reset (sr, 0.1);
        delayTime.setCurrentAndTarget ((float) (sr * 0.25));
        delayTone.prepare (sr);
        delayTone.setCutoff (4000.0f);
        delayToneR.prepare (sr);
        delayToneR.setCutoff (4000.0f);
        delayMix.reset (sr, 0.05);
        delayMix.setCurrentAndTarget (0.0f);

        look = std::max (1, cx::roundInt (sr * 0.0015));
        limL.assign ((size_t) look, 0.0f);
        limR.assign ((size_t) look, 0.0f);
        wanted.assign ((size_t) look + 1, 1.0f);
        lowest.assign ((size_t) look, 1.0f);
        limPos = wantedPos = lowestPos = 0;
        lowestSum = (double) look;
        limGain = 1.0f;
        first = true;
    }

    void processDsp (float* left, float* right, int n, const float* v) override
    {
        const auto sr = (float) sampleRate;
        if (first)
        {
            trimGain.setDecibelsNow (v[trim]);
            outputLinear.setCurrentAndTarget (cx::dbToGain (v[outGain]));
            first = false;
        }

        // --- Input: trim, low cut
        trimGain.setDecibels (v[trim]);
        trimGain.process (left, n);
        if (v[lcOn] >= 0.5f)
        {
            if (v[lcFreq] != lowCutFreq)
            {
                lowCutFreq = v[lcFreq];
                for (auto& f : lowCut) f.setCutoff (lowCutFreq);
            }
            for (int i = 0; i < n; ++i)
                left[i] = lowCut[1].process (lowCut[0].process (left[i]));
        }

        // --- Denoise: both run all the time (so their state is warm and the delay never changes), padded to the same
        // delay as the dry signal; the mode picks which one is heard
        denoiser.process (left, denoised.data(), n);
        spectral.process (left, classic.data(), n);
        denoiseMix.setTarget (v[dnOn] >= 0.5f ? v[dnAmt] * 0.01f : 0.0f);
        modeMix.setTarget (v[dnMode] >= 0.5f ? 1.0f : 0.0f);
        const auto delayed = (int) dryLine.size();
        for (int i = 0; i < n; ++i)
        {
            const auto waited = dryLine[(size_t) dryPos];
            dryLine[(size_t) dryPos] = left[i];
            dryPos = dryPos + 1 < delayed ? dryPos + 1 : 0;
            const auto ai = aiExtra.process (denoised[(size_t) i]), cl = classicExtra.process (classic[(size_t) i]);
            const auto cleaned = ai + (cl - ai) * modeMix.getNext();
            left[i] = waited + (cleaned - waited) * denoiseMix.getNext();
        }

        // --- Gate: opens above the threshold, closes (after a hold) to the range
        if (v[gtOn] >= 0.5f)
        {
            const auto openAt = cx::dbToGain (v[gtThr]), closeAt = openAt * 0.63f, floorGain = cx::dbToGain (v[gtRange]);
            const auto envRelease = std::exp (-1.0f / (0.03f * sr)), attack = std::exp (-1.0f / (0.002f * sr));
            const auto release = std::exp (-1.0f / (v[gtRel] * 0.001f * sr));
            const auto holdSamples = (int) (0.05f * sr);
            for (int i = 0; i < n; ++i)
            {
                gateEnv = std::max (std::abs (left[i]), gateEnv * envRelease);
                if (gateEnv > openAt)       { gateIsOpen = true; gateHold = holdSamples; }
                else if (gateEnv < closeAt) { if (gateHold > 0) --gateHold; else gateIsOpen = false; }
                const auto target = gateIsOpen ? 1.0f : floorGain;
                const auto c = target > gateGain ? attack : release;
                gateGain = target + c * (gateGain - target);
                left[i] *= gateGain;
            }
            gateOpen = gateIsOpen;
        }
        else
        {
            gateOpen = true;
            gateGain = 1.0f;
            gateIsOpen = true;
        }

        // --- De-esser: the band around the frequency is turned down when it gets louder than the threshold
        if (v[dsOn] >= 0.5f && v[dsAmt] > 0.0f)
        {
            if (v[dsFreq] != essFreq) { essFreq = v[dsFreq]; band.setCutoff (essFreq); }
            const auto attack = std::exp (-1.0f / (0.0003f * sr)), release = std::exp (-1.0f / (0.03f * sr));
            float worst = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const auto b = band.process (left[i]);
                const auto mag = std::abs (b);
                essEnv = mag > essEnv ? mag + attack * (essEnv - mag) : mag + release * (essEnv - mag);
                const auto over = cx::gainToDb (essEnv, -120.0f) - v[dsThr];
                const auto reduction = cx::clamp (0.0f, v[dsAmt], over * 0.75f);
                worst = std::max (worst, reduction);
                left[i] -= b * (1.0f - cx::dbToGain (-reduction));
            }
            if (worst > essReduction.load())
                essReduction.store (worst);
        }

        // --- Tone EQ: body (low shelf), mud (cut around 320 Hz), presence, air (high shelf)
        if (v[eqOn] >= 0.5f)
        {
            const std::array<float, 4> key { v[eqLow], v[eqMud], v[eqPres], v[eqAir] };
            if (key != eqKey)
            {
                eqKey = key;
                eq[0].makeLowShelf (sampleRate, 120.0, 0.71, cx::dbToGain (key[0]));
                eq[1].makePeak (sampleRate, 320.0, 1.0, cx::dbToGain (key[1]));
                eq[2].makePeak (sampleRate, 3200.0, 0.9, cx::dbToGain (key[2]));
                eq[3].makeHighShelf (sampleRate, 10000.0, 0.71, cx::dbToGain (key[3]));
            }
            for (auto& b : eq)
                b.process (left, n);
        }

        // --- Leveler: a slow gain that pulls the loudness toward a target, standing still in the pauses
        if (v[lvOn] >= 0.5f)
        {
            const auto reach = v[lvAmt] * 0.12f;   // up to +-12 dB
            const auto down = std::exp (-1.0f / (0.15f * sr)), up = std::exp (-1.0f / (0.6f * sr));
            for (int i = 0; i < n; ++i)
            {
                const auto db = cx::gainToDb (level.process (left[i]), -120.0f);
                if (db > -50.0f)
                {
                    const auto target = cx::clamp (-reach, reach, (-20.0f - db) * 0.8f);
                    const auto c = target < levelerDb ? down : up;
                    levelerDb = target + c * (levelerDb - target);
                }
                left[i] *= cx::dbToGain (levelerDb);
            }
        }
        else
            levelerDb = 0.0f;

        // --- Compressor: peak detector in dB, soft knee, makeup
        if (v[cpOn] >= 0.5f)
        {
            const auto slope = 1.0f - 1.0f / std::max (1.0f, v[cpRatio]);
            constexpr float knee = 6.0f;
            const auto attack = std::exp (-1.0f / (v[cpAtt] * 0.001f * sr)), release = std::exp (-1.0f / (v[cpRel] * 0.001f * sr));
            compMakeup.setTarget (v[cpMakeup]);
            float worst = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const auto over = cx::gainToDb (std::abs (left[i]), -120.0f) - v[cpThr];
                const auto reductionDb = over <= -knee / 2.0f ? 0.0f
                                       : over >= knee / 2.0f  ? over * slope
                                                              : slope * (over + knee / 2.0f) * (over + knee / 2.0f) / (2.0f * knee);
                const auto c = reductionDb > grDb ? attack : release;
                grDb = reductionDb + c * (grDb - reductionDb);
                worst = std::max (worst, grDb);
                left[i] *= cx::dbToGain (compMakeup.getNext() - grDb);
            }
            if (worst > compReduction.load())
                compReduction.store (worst);
        }
        else
            grDb = 0.0f;

        // --- Saturation: a soft clipper with a little asymmetry (even harmonics), mixed in parallel
        if (v[saOn] >= 0.5f && v[saDrive] > 0.0f && v[saMix] > 0.0f)
        {
            const auto d = v[saDrive] * 0.01f, g = 1.0f + 9.0f * d, bias = 0.15f * d, mix = v[saMix] * 0.01f;
            const auto offset = std::tanh (g * bias);
            for (int i = 0; i < n; ++i)
            {
                const auto y = dcBlock.process ((std::tanh (g * (left[i] + bias)) - offset) / g);
                left[i] += (y - left[i]) * mix;
            }
        }

        // --- Space: reverb (with pre-delay) and a ping-pong delay, added to the dry voice
        std::copy (left, left + n, right);
        if (v[rvOn] >= 0.5f)
        {
            const auto length = (int) preDelay.size();
            const auto delaySamples = std::min (length - 1, cx::roundInt (v[rvPre] * 0.001 * sampleRate));
            for (int i = 0; i < n; ++i)
            {
                preDelay[(size_t) preDelayPos] = left[i];
                const auto read = preDelayPos - delaySamples;
                wetL[(size_t) i] = wetR[(size_t) i] = preDelay[(size_t) (read < 0 ? read + length : read)];
                preDelayPos = preDelayPos + 1 < length ? preDelayPos + 1 : 0;
            }
            dsp::Reverb::Parameters p;
            p.roomSize = v[rvSize] * 0.01f;
            p.damping = v[rvDamp] * 0.01f;
            p.wetLevel = 1.0f / 3.0f;
            p.dryLevel = 0.0f;
            p.width = 1.0f;
            reverb.setParameters (p);
            reverb.processStereo (wetL.data(), wetR.data(), n);
            reverbMix.setTarget (v[rvMix] * 0.015f);
            for (int i = 0; i < n; ++i)
            {
                const auto m = reverbMix.getNext();
                left[i] += wetL[(size_t) i] * m;
                right[i] += wetR[(size_t) i] * m;
            }
        }
        if (v[dlOn] >= 0.5f)
        {
            const auto length = (int) delayLeft.size();
            const auto fb = v[dlFb] * 0.01f;
            delayTime.setTarget ((float) (v[dlTime] * 0.001 * sampleRate));
            delayMix.setTarget (v[dlMix] * 0.01f);
            for (int i = 0; i < n; ++i)
            {
                const auto t = delayTime.getNext();
                const auto readAt = (float) delayPos - t + (float) length;
                const auto i0 = (int) readAt;
                const auto frac = readAt - (float) i0;
                const auto a = i0 % length, b = (i0 + 1) % length;
                const auto yL = delayLeft[(size_t) a] + frac * (delayLeft[(size_t) b] - delayLeft[(size_t) a]);
                const auto yR = delayRight[(size_t) a] + frac * (delayRight[(size_t) b] - delayRight[(size_t) a]);
                delayLeft[(size_t) delayPos] = left[i] + delayTone.process (yR) * fb;
                delayRight[(size_t) delayPos] = delayToneR.process (yL);
                delayPos = delayPos + 1 < length ? delayPos + 1 : 0;
                const auto m = delayMix.getNext();
                left[i] += yL * m;
                right[i] += yR * m;
            }
        }
        else
            delayMix.setCurrentAndTarget (0.0f);

        // --- Output: gain, then the limiter (stereo linked, 1.5 ms lookahead); off, it only delays
        outputLinear.setTarget (cx::dbToGain (v[outGain]));
        for (int i = 0; i < n; ++i)
        {
            const auto g = outputLinear.getNext();
            left[i] *= g;
            right[i] *= g;
        }
        if (v[limOn] >= 0.5f)
        {
            const auto ceiling = cx::dbToGain (v[limCeil]);
            const auto releaseCoef = 1.0f - std::exp (-1.0f / (0.1f * sr));
            for (int i = 0; i < n; ++i)
            {
                const auto peak = std::max (std::abs (left[i]), std::abs (right[i]));
                wanted[(size_t) wantedPos] = peak > ceiling ? ceiling / peak : 1.0f;
                wantedPos = wantedPos + 1 < look + 1 ? wantedPos + 1 : 0;
                const auto low = *std::min_element (wanted.begin(), wanted.end());
                lowestSum += (double) low - (double) lowest[(size_t) lowestPos];
                lowest[(size_t) lowestPos] = low;
                lowestPos = lowestPos + 1 < look ? lowestPos + 1 : 0;
                limGain = std::min ((float) (lowestSum / look), limGain + (1.0f - limGain) * releaseCoef);
                const auto dl = limL[(size_t) limPos], dr = limR[(size_t) limPos];
                limL[(size_t) limPos] = left[i];
                limR[(size_t) limPos] = right[i];
                limPos = limPos + 1 < look ? limPos + 1 : 0;
                left[i] = dl * limGain;
                right[i] = dr * limGain;
            }
        }
        else
            for (int i = 0; i < n; ++i)
            {
                std::swap (left[i], limL[(size_t) limPos]);
                std::swap (right[i], limR[(size_t) limPos]);
                limPos = limPos + 1 < look ? limPos + 1 : 0;
            }

        // --- Output channel: Left or Right carries the sum of both sides, the other side is silent
        if (const auto side = (int) v[outCh]; side != 0)
            for (int i = 0; i < n; ++i)
            {
                const auto mono = 0.5f * (left[i] + right[i]);
                left[i] = side == 1 ? mono : 0.0f;
                right[i] = side == 2 ? mono : 0.0f;
            }
    }

private:
    // A delay of a fixed number of samples (0: passes through)
    struct Wait
    {
        void prepare (int n) { line.assign ((size_t) std::max (0, n), 0.0f); pos = 0; }
        float process (float x)
        {
            if (line.empty()) return x;
            std::swap (x, line[(size_t) pos]);
            pos = pos + 1 < (int) line.size() ? pos + 1 : 0;
            return x;
        }
        std::vector<float> line;
        int pos = 0;
    };

    Denoiser denoiser;
    SpectralDenoiser spectral;
    Wait aiExtra, classicExtra;
    dsp::Gain trimGain;
    dsp::Svf lowCut[2], band;
    dsp::Smoothed modeMix, denoiseMix, compMakeup, reverbMix, delayMix, delayTime, outputLinear;
    dsp::Biquad eq[4];
    dsp::Ballistics level;
    dsp::OnePole dcBlock, delayTone, delayToneR;
    dsp::Reverb reverb;

    std::vector<float> denoised, classic, dryLine, wetL, wetR, preDelay, delayLeft, delayRight, limL, limR, wanted, lowest;
    std::array<float, 4> eqKey {};
    int stripLatency = 1, dryPos = 0, preDelayPos = 0, delayPos = 0, look = 72, limPos = 0, wantedPos = 0, lowestPos = 0, gateHold = 0;
    float lowCutFreq = -1.0f, essFreq = -1.0f, essEnv = 0.0f, gateEnv = 0.0f, gateGain = 1.0f, levelerDb = 0.0f, grDb = 0.0f, limGain = 1.0f;
    double lowestSum = 0.0;
    bool gateIsOpen = true, first = true;
};
