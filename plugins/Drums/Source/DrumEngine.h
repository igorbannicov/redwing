#pragma once

#include "DrumKit.h"

// Plays a DrumKit: MIDI note -> instrument -> one recorded hit chosen by velocity (with a little randomness, never
// the same hit twice in a row), every mic channel of the hit added to that mic's own buffer (the processor runs
// the mixer strips on them and sums them to the outputs). Hits ring out over each other like
// real drums; hits in a choke group (hi-hat) cut off the ones before. Real-time safe: no allocation after setKit.
class DrumEngine
{
public:
    static constexpr int maxVoices = 128, maxPerInstrument = 12, maxChannels = 32, maxInstruments = 256,
                         maxBuses = 9;

    // Per kit channel: stereo gains (level, pan, phase already in) and the output bus it goes to; and how loud
    // the mics not aimed at the hit drum (bleed) play.
    struct Mix
    {
        std::array<float, maxChannels> left {}, right {};
        std::array<int, maxChannels> bus {};
        float bleed = 1.0f;
    };

    void prepare (double newHostRate)
    {
        hostRate = newHostRate;
        reset();
    }

    void setKit (const DrumKit* newKit)
    {
        kit = newKit;
        reset();
    }

    const DrumKit* getKit() const { return kit; }

    void reset()
    {
        for (auto& v : voices)
            v.active = false;
        lastHit.fill (-1);
    }

    void noteOn (int note, float velocity)
    {
        if (kit == nullptr || note < 0 || note > 127)
            return;
        const auto instIndex = kit->noteToInstrument[(size_t) note];
        if (instIndex < 0 || instIndex >= maxInstruments)
            return;
        const auto& inst = kit->instruments[(size_t) instIndex];

        // A hi-hat hit stops the hi-hat that is still ringing
        if (! inst.group.empty())
            for (auto& v : voices)
                if (v.active && kit->instruments[(size_t) v.instrument].group == inst.group)
                    v.startFade (chokeSeconds * hostRate);

        // Keep the number of ringing copies of one drum bounded (fast double kick)
        int count = 0;
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.active && v.instrument == instIndex && v.fadeStep == 0.0f)
            {
                ++count;
                if (oldest == nullptr || v.age < oldest->age)
                    oldest = &v;
            }
        if (count >= maxPerInstrument && oldest != nullptr)
            oldest->startFade (stealSeconds * hostRate);

        Voice* voice = nullptr;
        for (auto& v : voices)
            if (! v.active)
            {
                voice = &v;
                break;
            }
        if (voice == nullptr)
            for (auto& v : voices)
                if (voice == nullptr || v.age < voice->age)
                    voice = &v;

        if (inst.velocityLayers)
        {
            startLayeredHit (*voice, instIndex, inst, velocity);
            return;
        }

        // Velocity picks a loudness between the softest and the hardest recorded hit (log scale), jittered. The
        // kit spans 30-40 dB from a tap to a full hit; a straight line put velocity 64 ~20 dB down, the curve
        // brings it to ~10 dB down and leaves the low velocities for ghost notes (DrumsRender --vel).
        const auto& hits = inst.hits;
        const auto lo = hits.front().logPower, hi = hits.back().logPower;
        const auto target = lo + std::pow (cx::clamp (0.0f, 1.0f, velocity), velocityCurve) * (hi - lo);
        // sum of three uniforms: a cheap bell curve, standard deviation 1
        const auto bell = 2.0f * (random.nextFloat() + random.nextFloat() + random.nextFloat() - 1.5f);
        const auto jittered = target + bell * jitter * (hi - lo);

        auto it = std::lower_bound (hits.begin(), hits.end(), jittered,
                                    [] (const DrumKit::Hit& h, float p) { return h.logPower < p; });
        auto pick = (int) std::distance (hits.begin(), it);
        if (pick > 0 && (pick == (int) hits.size()
                         || jittered - hits[(size_t) pick - 1].logPower < hits[(size_t) pick].logPower - jittered))
            --pick;

        auto& last = lastHit[(size_t) instIndex];
        if (pick == last && hits.size() > 1)
        {
            const auto below = pick - 1, above = pick + 1;
            if (below < 0)                              pick = above;
            else if (above >= (int) hits.size())        pick = below;
            else pick = jittered - hits[(size_t) below].logPower < hits[(size_t) above].logPower - jittered ? below : above;
        }
        last = pick;

        voice->active = true;
        voice->instrument = instIndex;
        voice->hit = &hits[(size_t) pick];
        voice->pos = 0.0;
        // The chosen hit may be a bit louder or softer than asked for; correct by up to 3 dB. `power` is an
        // energy, so half its log is the amplitude ratio.
        voice->gain = std::exp (cx::clamp (-0.35f, 0.35f, 0.5f * (target - voice->hit->logPower)));
        voice->fade = 1.0f;
        voice->fadeStep = 0.0f;
        voice->age = ++ageCounter;
    }

    // Adds the voices to one mono buffer per kit channel (from sample start, n samples): the recording times the
    // bleed for mics not aimed at the hit drum. A channel the mixer silences (both gains 0) is skipped.
    void render (float* const* channels, int start, int n, const Mix& mix)
    {
        if (kit == nullptr)
            return;

        const auto numChannels = std::min (maxChannels, kit->numChannels());
        const auto step = kit->sampleRate / hostRate;

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            const auto& hit = *v.hit;
            const auto& inst = kit->instruments[(size_t) v.instrument];

            for (int done = 0; done < n && v.active;)
            {
                const auto chunk = std::min (chunkSize, n - done);

                // Envelope (only moves while choked) and read positions for this chunk
                int len = 0;
                for (; len < chunk; ++len)
                {
                    if (v.pos >= hit.length - 1 || v.fade <= 0.0f)
                    {
                        v.active = false;
                        break;
                    }
                    env[len] = v.gain * v.fade;
                    index[len] = (int) v.pos;
                    frac[len] = (float) (v.pos - index[len]);
                    v.pos += step;
                    if (v.fadeStep > 0.0f)
                        v.fade -= v.fadeStep;
                }

                for (int c = 0; c < numChannels; ++c)
                {
                    const auto channelLength = hit.channelLength[(size_t) c];
                    if (channelLength == 0)
                        continue;
                    const auto scale = hit.scale[(size_t) c];
                    const auto g = scale * (inst.main[(size_t) c] ? 1.0f : mix.bleed);
                    if (g == 0.0f || (mix.left[(size_t) c] == 0.0f && mix.right[(size_t) c] == 0.0f))
                        continue;

                    const auto* src = hit.data.data() + hit.offset[(size_t) c];
                    const auto* low = hit.low.empty() ? nullptr : hit.low.data() + hit.offset[(size_t) c];
                    auto* d = channels[c] + start + done;

                    // This channel may end before the hit does
                    auto count = len;
                    while (count > 0 && index[count - 1] >= channelLength)
                        --count;

                    if (low != nullptr && step == 1.0)
                        for (int i = 0; i < count; ++i)
                            d[i] += ((float) src[index[i]] + (float) low[index[i]] / 256.0f) * env[i] * g;
                    else if (low != nullptr)
                        for (int i = 0; i < count; ++i)
                            d[i] += hermite ([=] (int k) { return (float) src[k] + (float) low[k] / 256.0f; }, channelLength, index[i], frac[i]) * env[i] * g;
                    else if (step == 1.0)
                        for (int i = 0; i < count; ++i)
                            d[i] += src[index[i]] * env[i] * g;
                    else
                        for (int i = 0; i < count; ++i)
                            d[i] += hermite ([=] (int k) { return (float) src[k]; }, channelLength, index[i], frac[i]) * env[i] * g;
                }

                done += chunk;
            }
        }
    }

    // Exponent of the velocity -> loudness curve: 1 = straight across the kit's range, lower = louder mid hits
    void setVelocityCurve (float exponent) { velocityCurve = exponent; }

    int activeVoices() const
    {
        int n = 0;
        for (auto& v : voices)
            n += v.active ? 1 : 0;
        return n;
    }

private:
    struct Voice
    {
        bool active = false;
        int instrument = 0;
        const DrumKit::Hit* hit = nullptr;
        double pos = 0.0;
        float gain = 1.0f, fade = 1.0f, fadeStep = 0.0f;
        uint64_t age = 0;

        void startFade (double samples)
        {
            if (fadeStep == 0.0f)
                fadeStep = (float) (1.0 / std::max (1.0, samples));
        }
    };

    // SFZ kits: a random hit among those written for this velocity, never the same one twice (the kit's round robin),
    // with SFZ's velocity gain. The velocity curve parameter still shapes it: its default leaves the kit as written.
    void startLayeredHit (Voice& voice, int instIndex, const DrumKit::Instrument& inst, float velocity)
    {
        const auto v = std::pow (cx::clamp (0.0f, 1.0f, velocity), velocityCurve / 0.6f);
        const auto vel = cx::clamp (1, 127, (int) std::lround (v * 127.0f));
        const auto& hits = inst.hits;
        auto& last = lastHit[(size_t) instIndex];

        int count = 0, pick = -1, nearest = 0, nearestDistance = 1000;
        for (int i = 0; i < (int) hits.size(); ++i)
        {
            const auto& h = hits[(size_t) i];
            const auto distance = vel < h.loVel ? h.loVel - vel : vel > h.hiVel ? vel - h.hiVel : 0;
            if (distance < nearestDistance)
            {
                nearest = i;
                nearestDistance = distance;
            }
            if (distance == 0 && i != last && random.nextInt (++count) == 0)   // each candidate equally likely
                pick = i;
        }
        if (pick < 0)
            pick = nearest;
        last = pick;

        voice.active = true;
        voice.instrument = instIndex;
        voice.hit = &hits[(size_t) pick];
        voice.pos = 0.0;
        const auto x = (float) vel / 127.0f;
        const auto curve = voice.hit->velTop > 0 ? std::min (1.0f, (float) vel / (float) voice.hit->velTop) : x * x;
        voice.gain = 1.0f - inst.ampVeltrack * (1.0f - curve);
        voice.fade = 1.0f;
        voice.fadeStep = 0.0f;
        voice.age = ++ageCounter;
    }

    template <typename Sample>
    static float hermite (Sample&& sample, int length, int i, float t)
    {
        auto at = [&] (int k) { return k >= 0 && k < length ? sample (k) : 0.0f; };
        const auto xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const auto c1 = 0.5f * (x1 - xm1);
        const auto c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const auto c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    static constexpr int chunkSize = 64;
    static constexpr double chokeSeconds = 0.03, stealSeconds = 0.01;
    static constexpr float jitter = 0.03f;   // spread of the hit choice, fraction of the kit's loudness range
    float velocityCurve = 0.6f;

    const DrumKit* kit = nullptr;
    double hostRate = 48000.0;
    std::array<Voice, maxVoices> voices;
    std::array<int, maxInstruments> lastHit {};
    uint64_t ageCounter = 0;
    cx::Random random;

    float env[chunkSize] {}, frac[chunkSize] {};
    int index[chunkSize] {};
};
