#pragma once

#include "SynthVoice.h"

// Step lengths shared by the arpeggiator and the trance gate, in quarter notes
inline const std::pair<const char*, double> stepRates[] {
    { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 }
};

// Trance gate patterns, 16 steps each: x = open
inline const std::pair<const char*, const char*> gatePatterns[] {
    { "Straight", "xxxxxxxxxxxxxxxx" },
    { "Gallop",   "x-xxx-xxx-xxx-xx" },
    { "Offbeat",  "-x-x-x-x-x-x-x-x" },
    { "3-3-2",    "x--x--x-x--x--x-" },
    { "Stutter",  "xxxx--x-xx--x-x-" }
};

// Stereo block of the engine: two channel pointers and a length
struct Block
{
    float* ch[2];
    int num;
};

// Post-synth distortion. Drive and Clip run 4x oversampled; Crush aliases on purpose.
struct Distortion
{
    enum Type { off, drive, clip, crush };

    HalfBand stage1 { 47 }, stage2 { 23 };
    std::vector<float> x2[2], x4[2];
    float toneState[2] {}, held[2] {};
    float lastAmount = -1.0f;   // the amount glides from the previous block's value to this one's (no zipper)
    int holdCount = 0;
    float sampleRate = 48000.0f;

    void prepare (double sr, int maxBlock)
    {
        sampleRate = (float) sr;
        for (int ch = 0; ch < 2; ++ch)
        {
            x2[ch].assign ((size_t) maxBlock * 2, 0.0f);
            x4[ch].assign ((size_t) maxBlock * 4, 0.0f);
        }
        stage1.reset();
        stage2.reset();
    }

    // amount 0..1, tone 0..1 (dark..bright low-pass after the shaper)
    void process (Block& b, int type, float amount, float tone)
    {
        const auto num = b.num;
        if (type == off)
        {
            lastAmount = -1.0f;
            return;
        }

        const auto from = lastAmount < 0.0f ? amount : lastAmount;
        lastAmount = amount;

        if (type == crush)
        {
            int holdLen = 1;
            float levels = 1.0f, pre = 1.0f;

            for (int i = 0; i < num; ++i)
            {
                const auto a = from + (amount - from) * (float) i / (float) num;
                if (++holdCount >= holdLen)
                {
                    holdCount = 0;
                    levels = std::exp2 (15.0f - a * 12.0f);    // 16 bits down to 4
                    holdLen = 1 + (int) (a * a * 30.0f);       // sample rate down to ~1.5 kHz
                    pre = 1.0f + a * 3.0f;
                    for (int ch = 0; ch < 2; ++ch)
                        held[ch] = std::round (cx::clamp (-1.0f, 1.0f, b.ch[ch][i] * pre) * levels) / levels;
                }

                for (int ch = 0; ch < 2; ++ch)
                    b.ch[ch][i] = held[ch] / (1.0f + 2.0f * a);
            }
        }
        else if ((size_t) num * 4 <= x4[0].size())
        {
            const auto gain0 = cx::dbToGain (from * 36.0f), gain1 = cx::dbToGain (amount * 36.0f);
            const auto makeup0 = 1.0f / (1.0f + 2.0f * from), makeup1 = 1.0f / (1.0f + 2.0f * amount);
            const auto len = (float) (num * 4);

            for (int ch = 0; ch < 2; ++ch)
            {
                stage1.up (ch, b.ch[ch], x2[ch].data(), num);
                stage2.up (ch, x2[ch].data(), x4[ch].data(), num * 2);

                auto* d = x4[ch].data();
                for (int n = 0; n < num * 4; ++n)
                {
                    const auto f = (float) n / len;
                    const auto x = d[n] * (gain0 + (gain1 - gain0) * f);
                    d[n] = (type == drive ? std::tanh (x) : cx::clamp (-1.0f, 1.0f, x)) * (makeup0 + (makeup1 - makeup0) * f);
                }

                stage2.down (ch, x4[ch].data(), x2[ch].data(), num * 2);
                stage1.down (ch, x2[ch].data(), b.ch[ch], num);
            }
        }

        const auto cutoff = 800.0f * std::pow (25.0f, tone);   // 800 Hz .. 20 kHz
        const auto a = 1.0f - std::exp (-cx::twoPi * cutoff / sampleRate);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = b.ch[ch];
            for (int i = 0; i < num; ++i)
            {
                toneState[ch] += a * (d[i] - toneState[ch]);
                d[i] = toneState[ch];
            }
        }
    }
};

// Rhythmic volume chopping locked to the song position (ppq = quarter notes)
struct TranceGate
{
    float env = 1.0f, smooth = 0.01f;

    void prepare (double sr) { smooth = 1.0f - std::exp (-1.0f / (0.002f * (float) sr)); env = 1.0f; }

    void process (Block& b, const char* pattern, float depth, double ppqStart, double ppqPerSample, double stepLen)
    {
        if (depth <= 0.0f)
        {
            env = 1.0f;
            return;
        }

        for (int i = 0; i < b.num; ++i)
        {
            const auto pos = (ppqStart + i * ppqPerSample) / stepLen;
            const auto whole = std::floor (pos);
            const auto step = (int) ((int64_t) whole & 15);
            const auto open = pattern[step] == 'x' && pos - whole < 0.7;   // each open step closes at 70 %

            env += ((open ? 1.0f : 1.0f - depth) - env) * smooth;
            b.ch[0][i] *= env;
            b.ch[1][i] *= env;
        }
    }
};

// Turns held notes into a stepped sequence. Steps fall on the song grid (ppq), the note length is in samples.
// A step pattern of up to 16 steps rides on top: each step is a rest, a note, an accented note or a tie
// (holds the previous note on), plus a per-step transpose. The pattern position follows the grid, so in a
// DAW step 1 lands on the bar; held notes advance only on steps that play a new note.
struct Arpeggiator
{
    enum Mode { up, down, upDown, random };
    enum Step { rest, note, accent, tie };
    static constexpr int maxSteps = 16;

    uint8_t velocity[128] {};       // notes the arp plays, 0 = not in the set (with Latch they stay after release)
    bool pressed[128] {};           // keys physically down
    int numHeld = 0, numPressed = 0, step = 0, sounding = -1, offIn = 0;
    int currentStep = 0;            // pattern step that played last, for the display
    cx::Random rnd;
    MidiList out;

    void prepare() { reset(); }
    void reset()   { sounding = -1; step = 0; }

    // Updates the notes from this block's MIDI; true if a new set just started (first key, or with Latch the first
    // key after all were released, which replaces the latched chord). Latch: released keys keep playing.
    bool track (const MidiList& midi, bool latch)
    {
        auto started = false;

        for (const auto& msg : midi)
        {
            const auto n = msg.data1 & 127;

            if (msg.isNoteOn())
            {
                if (numHeld == 0 || (latch && numPressed == 0))
                {
                    clearSet();
                    started = true;
                }
                numPressed += pressed[n] ? 0 : 1;
                pressed[n] = true;
                numHeld += velocity[n] == 0 ? 1 : 0;
                velocity[n] = msg.data2;
            }
            else if (msg.isNoteOff())
            {
                numPressed -= pressed[n] ? 1 : 0;
                pressed[n] = false;
                if (! latch)
                {
                    numHeld -= velocity[n] != 0 ? 1 : 0;
                    velocity[n] = 0;
                }
            }
            else if (msg.isAllNotesOff())
            {
                clearSet();
                std::fill (std::begin (pressed), std::end (pressed), false);
                numPressed = 0;
            }
        }

        // Latch switched off: drop the notes whose keys are up
        if (! latch)
            for (int n = 0; n < 128; ++n)
                if (velocity[n] != 0 && ! pressed[n])
                {
                    velocity[n] = 0;
                    --numHeld;
                }

        if (started)
            step = 0;

        return started;
    }

    // Replaces the block's notes with the arpeggio; other MIDI passes through
    void process (MidiList& midi, int num, double ppqStart, double ppqPerSample, double stepLen,
                  int mode, int octaves, float length, const int* steps, const int* transpose, int numSteps)
    {
        out.clear();
        for (const auto& m : midi)
            if (! m.isNoteOn() && ! m.isNoteOff())
                out.add (m);

        auto k = std::ceil (ppqStart / stepLen - 1.0e-9);

        for (;;)
        {
            const auto boundary = (k * stepLen - ppqStart) / ppqPerSample;   // next step, in samples from block start

            if (sounding >= 0 && offIn <= boundary)
            {
                if (offIn >= num)
                    break;
                out.add (MidiEvent::noteOff (sounding, std::max (0, offIn)));
                sounding = -1;
                continue;
            }

            if (boundary >= num)
                break;

            const auto at = (int) boundary;
            const auto s = (int) ((((int64_t) k) % numSteps + numSteps) % numSteps);
            currentStep = s;
            k += 1.0;

            if (steps[s] == tie)
                continue;   // the previous note was given this step's length when it started

            if (sounding >= 0)
                out.add (MidiEvent::noteOff (sounding, at));
            sounding = -1;

            if (numHeld > 0 && steps[s] != rest)
            {
                int note = 0, vel = 0;
                pick (mode, octaves, note, vel);
                note = cx::clamp (0, 127, note + transpose[s]);
                vel = steps[s] == accent ? 127 : std::max (1, vel * 6 / 10);   // plain steps at 60 % velocity

                int ties = 0;
                while (ties < numSteps - 1 && steps[(s + ties + 1) % numSteps] == tie)
                    ++ties;

                out.add (MidiEvent::noteOn (note, vel, at));
                sounding = note;
                offIn = at + std::max (1, (int) ((ties + length) * stepLen / ppqPerSample));
            }
        }

        if (sounding >= 0)
            offIn -= num;

        midi.size = out.size;
        std::copy (out.events, out.events + out.size, midi.events);
    }

private:
    void clearSet()
    {
        std::fill (std::begin (velocity), std::end (velocity), (uint8_t) 0);
        numHeld = 0;
    }

    void pick (int mode, int octaves, int& note, int& vel)
    {
        int notes[128 * 3], vels[128 * 3], len = 0;

        for (int o = 0; o < octaves; ++o)
            for (int n = 0; n < 128 && n + 12 * o < 128; ++n)
                if (velocity[n] != 0)
                {
                    notes[len] = n + 12 * o;
                    vels[len++] = velocity[n];
                }

        int i = step % len;
        if (mode == down)
            i = len - 1 - i;
        else if (mode == upDown && len > 1)
        {
            const auto period = 2 * len - 2;
            i = step % period;
            if (i >= len)
                i = period - i;
        }
        else if (mode == random)
            i = rnd.nextInt (len);

        ++step;
        note = notes[i];
        vel = vels[i];
    }
};

// Chorus / flanger (a modulated delay; the flanger short with feedback) and a six-stage phaser
struct ModFx
{
    enum Type { chorus, flanger, phaser };

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        const auto len = (int) (0.05 * sr) + 4;   // 50 ms
        for (auto& line : lines)
            line.assign ((size_t) len, 0.0f);
        reset();
    }

    void process (Block& b, int type, float rate, float depth, float mix)
    {
        if (mix <= 0.0f)
            return;

        if (type != lastType)
        {
            reset();
            lastType = type;
        }

        if (type == phaser)
            processPhaser (b, rate, depth, mix);
        else
            processChorus (b, type == flanger, rate, depth, mix);
    }

private:
    void reset()
    {
        for (auto& line : lines)
            std::fill (line.begin(), line.end(), 0.0f);
        writePos = 0;
        lfoPhase = 0.0f;
        for (auto& ch : allpass)
            for (auto& s : ch) s = 0.0f;
        phaserFeedback[0] = phaserFeedback[1] = 0.0f;
        lastWet[0] = lastWet[1] = 0.0f;
    }

    // Delay sweeps around the centre by the depth; the right channel's LFO runs a quarter cycle ahead
    void processChorus (Block& b, bool flanger, float rate, float depth, float mix)
    {
        const auto centreMs = flanger ? 2.0f : 7.0f;
        const auto sweepMs = centreMs * 0.9f * (flanger ? depth : depth * 0.6f);
        const auto feedback = flanger ? 0.7f : 0.0f;
        const auto len = (int) lines[0].size();
        const auto inc = rate / sampleRate;

        for (int i = 0; i < b.num; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto phase = lfoPhase + (ch == 1 ? 0.25f : 0.0f);
                if (phase >= 1.0f) phase -= 1.0f;
                const auto delay = (centreMs + sweepMs * std::sin (cx::twoPi * phase)) * 0.001f * sampleRate;

                auto readPos = (float) writePos - std::max (1.0f, delay);
                if (readPos < 0.0f) readPos += (float) len;
                const auto i0 = (int) readPos;
                const auto i1 = i0 + 1 < len ? i0 + 1 : 0;
                const auto frac = readPos - (float) i0;
                auto& line = lines[ch];
                const auto wet = line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * frac;

                const auto dry = b.ch[ch][i];
                line[(size_t) writePos] = dry + wet * feedback;
                b.ch[ch][i] = dry * (1.0f - mix) + wet * mix;
            }

            if (++writePos >= len) writePos = 0;
            lfoPhase += inc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }

    // Six first-order all-passes swept around 1 kHz (two octaves either way at full depth), feedback 0.6
    void processPhaser (Block& b, float rate, float depth, float mix)
    {
        const auto inc = rate / sampleRate;

        for (int i = 0; i < b.num; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto phase = lfoPhase + (ch == 1 ? 0.25f : 0.0f);
                if (phase >= 1.0f) phase -= 1.0f;
                const auto hz = cx::clamp (20.0f, 0.45f * sampleRate, 1000.0f * std::exp2 (2.0f * depth * std::sin (cx::twoPi * phase)));
                const auto g = std::tan (cx::pi * hz / sampleRate);
                const auto a = (g - 1.0f) / (g + 1.0f);

                const auto dry = b.ch[ch][i];
                auto x = dry + 0.6f * phaserFeedback[ch];
                for (auto& s : allpass[ch])
                {
                    const auto y = a * x + s;
                    s = x - a * y;
                    x = y;
                }
                phaserFeedback[ch] = x;
                b.ch[ch][i] = dry * (1.0f - mix) + x * mix;
            }

            lfoPhase += inc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }

    float sampleRate = 48000.0f;
    std::vector<float> lines[2];
    int writePos = 0;
    float lfoPhase = 0.0f;
    float allpass[2][6] {};
    float phaserFeedback[2] {}, lastWet[2] {};
    int lastType = -1;
};

// Feedback delay network reverb: pre-delay, four diffusing all-passes, eight damped delay lines mixed by a
// Householder matrix. Decay = RT60 in seconds, damp 0..1 = bright..dark tail. Size scales the delay lines (0.5..1.5,
// room to hall), width narrows the wet stereo image (1 = as wide as it gets, 0 = mono).
struct FdnReverb
{
    static constexpr int numLines = 8, numDiffusers = 4;
    static constexpr float maxSize = 1.5f, maxPreDelay = 0.25f;

    struct Line
    {
        std::vector<float> buf;
        int pos = 0, length = 1;   // the part of buf in use

        void prepare (int capacity) { buf.assign ((size_t) std::max (1, capacity), 0.0f); pos = 0; length = (int) buf.size(); }
        void clear()                { std::fill (buf.begin(), buf.end(), 0.0f); }
        void setLength (int n)      { length = cx::clamp (1, (int) buf.size(), n); if (pos >= length) pos = 0; }
        float read() const          { return buf[(size_t) pos]; }
        float readBack (int d) const { auto i = pos - d; if (i < 0) i += (int) buf.size(); return buf[(size_t) i]; }   // d samples ago
        void write (float x)        { buf[(size_t) pos] = x; if (++pos >= length) pos = 0; }
    };

    Line lines[numLines], diffusers[numDiffusers], preDelay;
    float lineSamples[numLines] {};   // at size 1
    float damping[numLines] {};
    float sampleRate = 48000.0f, lastWet = 0.0f;
    bool silent = true;

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        const float lineMs[numLines] { 31.3f, 37.9f, 41.1f, 47.3f, 53.9f, 61.7f, 67.1f, 73.7f };
        const float diffMs[numDiffusers] { 4.7f, 3.6f, 12.7f, 9.3f };

        for (int i = 0; i < numLines; ++i)
        {
            lineSamples[i] = lineMs[i] * 0.001f * sampleRate;
            lines[i].prepare ((int) (lineSamples[i] * maxSize) + 1);
            lines[i].setLength ((int) lineSamples[i]);
        }
        for (int i = 0; i < numDiffusers; ++i) diffusers[i].prepare ((int) (diffMs[i] * 0.001f * sampleRate));
        preDelay.prepare ((int) (maxPreDelay * sampleRate) + 2);
        std::fill (std::begin (damping), std::end (damping), 0.0f);
        silent = true;
    }

    void process (Block& b, float decay, float damp, float mix, float preDelaySeconds = 0.012f, float size = 1.0f, float width = 1.0f)
    {
        if (mix <= 0.0f)
        {
            if (! silent)   // start clean when it is turned up again
            {
                for (auto& l : lines) l.clear();
                for (auto& d : diffusers) d.clear();
                preDelay.clear();
                std::fill (std::begin (damping), std::end (damping), 0.0f);
                silent = true;
            }
            return;
        }

        float gain[numLines];
        for (int i = 0; i < numLines; ++i)
        {
            lines[i].setLength ((int) (lineSamples[i] * cx::clamp (0.5f, maxSize, size)));
            gain[i] = std::pow (10.0f, -3.0f * (float) lines[i].length / (decay * sampleRate));
        }
        // Pre-delay: as before, the input written now comes back preDelay samples later (at least one)
        const auto pre = cx::clamp (1, (int) preDelay.buf.size() - 1, (int) (preDelaySeconds * sampleRate));
        const auto sideGain = cx::clamp (0.0f, 1.0f, width);

        const auto cutoff = 18000.0f * std::pow (0.06f, damp);   // 18 kHz .. ~1 kHz
        const auto a = std::exp (-cx::twoPi * cutoff / sampleRate);
        const auto wet = mix * 0.25f, wetFrom = silent ? 0.0f : lastWet;
        lastWet = wet;

        auto* left = b.ch[0];
        auto* right = b.ch[1];
        silent = false;

        for (int n = 0; n < b.num; ++n)
        {
            auto x = preDelay.readBack (pre);
            preDelay.write ((left[n] + right[n]) * 0.5f);

            for (auto& d : diffusers)   // Schroeder all-pass, g = 0.7
            {
                const auto delayed = d.read();
                const auto w = x + 0.7f * delayed;
                x = delayed - 0.7f * w;
                d.write (w);
            }

            float out[numLines], sum = 0.0f;
            for (int i = 0; i < numLines; ++i)
            {
                damping[i] = lines[i].read() * (1.0f - a) + damping[i] * a;
                out[i] = damping[i] * gain[i];
                sum += out[i];
            }

            // Input and the two outputs use different rows of a Hadamard sign pattern: equal energy, decorrelated
            float wl = 0.0f, wr = 0.0f;
            for (int i = 0; i < numLines; ++i)
            {
                lines[i].write ((i & 2 ? -x : x) + out[i] - sum * (2.0f / numLines));
                wl += i & 4 ? -out[i] : out[i];
                wr += i & 1 ? -out[i] : out[i];
            }

            if (sideGain < 1.0f)
            {
                const auto mid = (wl + wr) * 0.5f, side = (wl - wr) * 0.5f * sideGain;
                wl = mid + side;
                wr = mid - side;
            }
            const auto w = wetFrom + (wet - wetFrom) * (float) n / (float) b.num;
            left[n] += wl * w;
            right[n] += wr * w;
        }
    }
};

// Three-band EQ: low shelf 120 Hz, peak (frequency adjustable), high shelf 7 kHz; gains in dB
struct Eq3
{
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2] {}, z2[2] {};

        float process (int ch, float x)
        {
            const auto y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }

        void set (float n0, float n1, float n2, float d0, float d1, float d2)
        {
            b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
        }
    };

    Biquad bands[3];
    float sampleRate = 48000.0f;
    float current[4] { 0.0f, 0.0f, 1000.0f, 0.0f };   // low, mid, mid Hz, high as last used — they glide to the knobs

    void prepare (double sr) { sampleRate = (float) sr; for (auto& b : bands) b = {}; }

    void process (Block& b, float lowDb, float midDb, float midHz, float highDb)
    {
        const auto num = b.num;
        const float target[4] { lowDb, midDb, midHz, highDb };
        if (lowDb == 0.0f && midDb == 0.0f && highDb == 0.0f && current[0] == 0.0f && current[1] == 0.0f && current[3] == 0.0f)
        {
            current[2] = midHz;
            return;
        }

        for (int start = 0; start < num; start += 32)
        {
            const auto len = std::min (32, num - start);
            for (int k = 0; k < 4; ++k)   // ~10 ms to arrive; snap when close, so "all flat" can bypass again
            {
                current[k] += (target[k] - current[k]) * std::min (1.0f, (float) len / (0.01f * sampleRate));
                if (std::abs (target[k] - current[k]) < 0.01f)
                    current[k] = target[k];
            }
            setCoefficients (current[0], current[1], current[2], current[3]);

            for (int ch = 0; ch < 2; ++ch)
            {
                auto* d = b.ch[ch] + start;
                for (int i = 0; i < len; ++i)
                    d[i] = bands[2].process (ch, bands[1].process (ch, bands[0].process (ch, d[i])));
            }
        }
    }

private:
    void setCoefficients (float lowDb, float midDb, float midHz, float highDb)
    {
        // RBJ cookbook shelves (slope 1); high = true mirrors the low shelf formulas
        auto shelf = [this] (Biquad& b, float hz, float db, bool high)
        {
            const auto A = std::pow (10.0f, db / 40.0f), w = cx::twoPi * hz / sampleRate;
            const auto c = std::cos (w), sq = 2.0f * std::sqrt (A) * std::sin (w) / 2.0f * cx::sqrt2;
            const auto s = high ? -1.0f : 1.0f;
            b.set (A * ((A + 1) - s * (A - 1) * c + sq), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - sq),
                   (A + 1) + s * (A - 1) * c + sq, -s * 2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - sq);
        };
        shelf (bands[0], 120.0f, lowDb, false);
        shelf (bands[2], 7000.0f, highDb, true);

        const auto A = std::pow (10.0f, midDb / 40.0f), w = cx::twoPi * midHz / sampleRate;
        const auto al = std::sin (w) / (2.0f * 0.9f), c = std::cos (w);
        bands[1].set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
};

// Bus compressor after the EQ: stereo-linked peak detector, 6 dB soft knee, attack and release in seconds, makeup gain.
// Switching it on or off fades over 10 ms.
struct Compressor
{
    float envDb = -120.0f, sampleRate = 48000.0f, mix = 0.0f;

    void prepare (double sr) { sampleRate = (float) sr; envDb = -120.0f; mix = 0.0f; }

    void process (Block& b, bool on, float thresholdDb, float ratio, float attack, float release, float gainDb)
    {
        if (! on && mix == 0.0f)
        {
            envDb = -120.0f;
            return;
        }
        const auto att = std::exp (-1.0f / (std::max (0.0001f, attack) * sampleRate));
        const auto rel = std::exp (-1.0f / (std::max (0.001f, release) * sampleRate));
        const auto makeup = cx::dbToGain (gainDb), slope = 1.0f - 1.0f / std::max (1.0f, ratio);
        const auto fade = 1.0f / (0.01f * sampleRate);
        constexpr float knee = 6.0f;

        for (int n = 0; n < b.num; ++n)
        {
            const auto peak = std::max (std::abs (b.ch[0][n]), std::abs (b.ch[1][n]));
            const auto inDb = cx::gainToDb (peak, -120.0f);
            envDb = inDb > envDb ? att * envDb + (1.0f - att) * inDb : rel * envDb + (1.0f - rel) * inDb;

            // Gain reduction with a soft knee around the threshold
            const auto over = envDb - thresholdDb;
            const auto reduction = over <= -knee / 2 ? 0.0f
                                 : over >= knee / 2 ? over * slope
                                                    : slope * (over + knee / 2) * (over + knee / 2) / (2.0f * knee);
            const auto g = cx::dbToGain (-reduction) * makeup;

            mix = on ? std::min (1.0f, mix + fade) : std::max (0.0f, mix - fade);
            const auto k = 1.0f + (g - 1.0f) * mix;
            b.ch[0][n] *= k;
            b.ch[1][n] *= k;
        }
    }
};

// Safety limiter on the output: instant attack, 100 ms release, ceiling -0.3 dBFS
struct Limiter
{
    float gain = 1.0f, release = 0.0f;
    static constexpr float ceiling = 0.966f;

    void prepare (double sr) { release = 1.0f - std::exp (-1.0f / (0.1f * (float) sr)); gain = 1.0f; }

    void process (Block& b)
    {
        auto* l = b.ch[0];
        auto* r = b.ch[1];

        for (int i = 0; i < b.num; ++i)
        {
            const auto peak = std::max (std::abs (l[i]), std::abs (r[i]));
            const auto target = peak > ceiling ? ceiling / peak : 1.0f;
            gain = target < gain ? target : gain + (target - gain) * release;
            l[i] *= gain;
            r[i] *= gain;
        }
    }
};
