#pragma once

#include "SampleLibrary.h"
#include <algorithm>
#include <array>
#include <cmath>

// Plays a Bank: every note starts the regions of its key that fit the velocity, the random number, the round-robin position and
// the keyswitch; a note-off lets go of the note and starts the release-trigger regions (string noise).
namespace db
{
class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        allOff();
    }

    // The bank must stay alive while it is set here (the owner frees an old bank only after this has been called with the next one)
    void setBank (const Bank* b)
    {
        allOff();
        bank = b;
        counter.fill (0);
        releaseCounter.fill (0);
        currentSwitch = -1;
        if (bank != nullptr && bank->swLokey >= 0)
            currentSwitch = bank->swDefault >= 0 ? bank->swDefault : bank->swLokey;
    }

    void allOff()
    {
        for (auto& v : voices)
            v.active = false;
        held.fill (false);
        sustained.fill (false);
    }

    void pitchBend (float semitones) { bendTarget = semitones; }

    void noteOn (int note, int vel)
    {
        if (bank == nullptr || note < 0 || note > 127)
            return;
        if (bank->swLokey >= 0 && note >= bank->swLokey && note <= bank->swHikey)
        {
            currentSwitch = note;
            return;
        }

        const bool first = std::none_of (held.begin(), held.end(), [] (bool b) { return b; });
        const float rnd = random.nextFloat();
        const int position = counter[(size_t) note]++;
        noteVelocity[(size_t) note] = vel;
        noteStart[(size_t) note] = clock;
        held[(size_t) note] = true;
        sustained[(size_t) note] = false;

        for (int index : bank->attackByKey[(size_t) note])
        {
            auto& x = bank->regions[(size_t) index];
            if (! fits (x.region, vel, rnd, position, first))
                continue;
            start (x, note, note, velocityGain (x.region, vel), 1.0f);
        }
    }

    bool loops = true;   // false: loop points in the SFZ are ignored

    // The sustain pedal: while it is down a note-off does not let go of the note, the pedal does
    void sustain (bool down)
    {
        pedal = down;
        if (down)
            return;
        for (int note = 0; note < 128; ++note)
            if (sustained[(size_t) note])
            {
                sustained[(size_t) note] = false;
                letGo (note);
            }
    }

    void noteOff (int note)
    {
        if (bank == nullptr || note < 0 || note > 127 || ! held[(size_t) note])
            return;
        held[(size_t) note] = false;
        if (pedal)
            sustained[(size_t) note] = true;
        else
            letGo (note);
    }

private:
    void letGo (int note)
    {
        for (auto& v : voices)
            if (v.active && v.note == note && ! v.releasing)
                v.release (v.releaseSeconds, sr);

        if (bank->releaseByKey[(size_t) note].empty())
            return;
        const float rnd = random.nextFloat();
        const int position = releaseCounter[(size_t) note]++;
        const double heldSeconds = (double) (clock - noteStart[(size_t) note]) / sr;
        for (int index : bank->releaseByKey[(size_t) note])
        {
            auto& x = bank->regions[(size_t) index];
            if (! fits (x.region, noteVelocity[(size_t) note], rnd, position, false))
                continue;
            // the library's rt_decay: dB lost for every second the note was held
            const float decay = juce::Decibels::decibelsToGain ((float) (-x.region.rtDecay * heldSeconds));
            start (x, note, -1, velocityGain (x.region, noteVelocity[(size_t) note]), decay);
        }
    }

public:
    // Adds n samples to left and right
    void render (float* left, float* right, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            bend += (bendTarget - bend) * 0.01f;
            const double ratio = std::exp2 ((double) bend / 12.0);
            float l = 0.0f, r = 0.0f;
            for (auto& v : voices)
                if (v.active)
                    v.next (ratio, l, r);
            left[i] += l;
            right[i] += r;
            ++clock;
        }
    }

private:
    struct Voice
    {
        const Sample* sample = nullptr;
        double position = 0.0, increment = 1.0;
        float gainL = 0.0f, gainR = 0.0f, attack = 0.0f, attackStep = 1.0f, level = 1.0f, levelStep = 0.0f, releaseSeconds = 0.1f;
        bool active = false, releasing = false;
        int note = -1, offBy = 0;
        int64_t age = 0;
        double loopStart = -1.0, loopEnd = -1.0;   // frames, -1 = no loop

        void release (double seconds, double sampleRate)
        {
            releasing = true;
            levelStep = (float) (1.0 / (std::max (0.005, seconds) * sampleRate));
        }

        void frame (double pos, float& a, float& b) const
        {
            const auto i = (int64_t) pos;
            const float f = (float) (pos - (double) i);
            if (sample->channels == 2)
            {
                const auto* d = sample->data.data() + 2 * i;
                a = ((float) d[0] * (1.0f - f) + (float) d[2] * f) * (1.0f / 32768.0f);
                b = ((float) d[1] * (1.0f - f) + (float) d[3] * f) * (1.0f / 32768.0f);
            }
            else
            {
                const auto* d = sample->data.data() + i;
                a = b = ((float) d[0] * (1.0f - f) + (float) d[1] * f) * (1.0f / 32768.0f);
            }
        }

        void next (double bendRatio, float& l, float& r)
        {
            if (loopEnd > 0.0 && position >= loopEnd)
                position -= loopEnd - loopStart;
            const auto i = (int64_t) position;
            if (i >= sample->frames - 1)
            {
                active = false;
                return;
            }
            float a, b;
            frame (position, a, b);
            if (loopEnd > 0.0)
            {
                // the last few hundred frames before the loop end fade into the same stretch one loop earlier, so the jump back is seamless
                const double len = loopEnd - loopStart, zone = std::min (512.0, len * 0.5), into = position - (loopEnd - zone);
                if (into > 0.0 && position - len >= 0.0)
                {
                    float c, d;
                    frame (position - len, c, d);
                    const float w = (float) (into / zone);
                    a += (c - a) * w;
                    b += (d - b) * w;
                }
            }
            position += increment * bendRatio;
            ++age;
            attack = std::min (1.0f, attack + attackStep);
            if (releasing)
            {
                level -= levelStep;
                if (level <= 0.0f)
                {
                    active = false;
                    return;
                }
            }
            const float g = attack * level;
            l += a * gainL * g;
            r += b * gainR * g;
        }
    };

    bool fits (const Region& r, int vel, float rnd, int position, bool first) const
    {
        if (vel < r.lovel || vel > r.hivel)
            return false;
        if (rnd < r.lorand || (rnd >= r.hirand && r.hirand < 1.0f))
            return false;
        if (r.seqLength > 1 && r.seqPosition != position % r.seqLength + 1)
            return false;
        if (r.swLast >= 0 && r.swLast != currentSwitch)
            return false;
        return r.trigger != Region::first || first;
    }

    // Inside a velocity layer the sound gets a little louder with the velocity; a lone layer follows the velocity more
    static float velocityGain (const Region& r, int vel)
    {
        if (r.hivel - r.lovel < 127)
            return 0.7f + 0.3f * (float) (vel - r.lovel) / (float) std::max (1, r.hivel - r.lovel);
        return 0.3f + 0.7f * (float) vel / 127.0f;
    }

    void start (const Bank::R& x, int note, int voiceNote, float velGain, float extraGain)
    {
        for (auto& v : voices)   // a note of group g cuts the voices that are "off by" g
            if (x.region.group != 0 && v.active && ! v.releasing && v.offBy == x.region.group)
                v.release (0.03, sr);

        Voice* slot = nullptr;
        for (auto& v : voices)
            if (! v.active)
            {
                slot = &v;
                break;
            }
        if (slot == nullptr)
            slot = &*std::max_element (voices.begin(), voices.end(), [] (auto& a, auto& b) { return a.age < b.age; });

        *slot = Voice();
        slot->sample = x.sample.get();
        slot->increment = x.ratio * std::exp2 ((double) (note - x.region.keycenter) / 12.0) / sr;
        const float g = x.gain * velGain * extraGain;
        slot->gainL = g * x.panL;
        slot->gainR = g * x.panR;
        slot->attackStep = (float) (1.0 / (std::max (0.001, (double) x.region.attackTime) * sr));
        slot->releaseSeconds = x.region.releaseTime;
        slot->note = voiceNote;
        slot->offBy = x.region.offBy;
        if (loops && x.region.loopEnd > 0 && x.region.loopEnd < x.sample->frames - 1)
        {
            slot->loopStart = (double) x.region.loopStart;
            slot->loopEnd = (double) x.region.loopEnd;
        }
        slot->active = true;
    }

    double sr = 44100.0;
    const Bank* bank = nullptr;
    std::array<Voice, 64> voices;
    std::array<bool, 128> held {}, sustained {};
    bool pedal = false;
    std::array<int, 128> counter {}, releaseCounter {}, noteVelocity {};
    std::array<int64_t, 128> noteStart {};
    int64_t clock = 0;
    int currentSwitch = -1;
    float bend = 0.0f, bendTarget = 0.0f;
    juce::Random random;
};
}
