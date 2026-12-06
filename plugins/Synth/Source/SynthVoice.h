#pragma once

#include "Params.h"
#include "Wavetables.h"
#include "Tuning.h"
#include "HalfBand.h"

// LFO lengths when synced to the tempo, in quarter notes
inline const std::pair<const char*, float> lfoDivisions[] {
    { "4 bars", 16.0f }, { "2 bars", 8.0f }, { "1 bar", 4.0f }, { "1/2", 2.0f }, { "1/4.", 1.5f }, { "1/4", 1.0f },
    { "1/4T", 2.0f / 3.0f }, { "1/8.", 0.75f }, { "1/8", 0.5f }, { "1/8T", 1.0f / 3.0f }, { "1/16", 0.25f }, { "1/32", 0.125f }
};
constexpr int defaultLfoDivision = 5;   // 1/4

// Modulation matrix: per-voice sources and destinations (index 0 = off; new entries only ever get appended)
enum ModSource { srcOff, srcLfo1, srcLfo2, srcFilterEnv, srcAmpEnv, srcVelocity, srcModWheel, srcAftertouch, srcKey, srcRandom,
                 srcMacro1, srcMacro2, srcMacro3, srcMacro4, srcModEnv, srcTimbre, numSources };
enum ModDest { dstOff, dstPitch, dstOsc1Pitch, dstOsc2Pitch, dstOsc1Level, dstOsc2Level, dstOsc1Pos, dstOsc2Pos, dstDetune, dstFm,
               dstSub, dstNoise, dstCutoff1, dstReso1, dstCutoff2, dstReso2, dstDrive, dstAmp, dstPan, dstLfo1Rate, dstLfo2Rate, numDests };

inline const char* modSourceNames[] { "Off", "LFO 1", "LFO 2", "Filter Env", "Amp Env", "Velocity", "Mod Wheel", "Aftertouch", "Key", "Random",
                                      "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Mod Env", "Timbre" };   // Timbre: CC 74 (MPE Y)
constexpr int numMacros = 4;
inline const char* modDestNames[] { "Off", "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Osc 1 Level", "Osc 2 Level", "Osc 1 WT Pos", "Osc 2 WT Pos",
                                    "Detune", "FM", "Sub", "Noise", "Cutoff 1", "Reso 1", "Cutoff 2", "Reso 2", "Drive", "Amp", "Pan",
                                    "LFO 1 Rate", "LFO 2 Rate" };
static_assert (std::size (modSourceNames) == numSources && std::size (modDestNames) == numDests);
constexpr int numModSlots = 8;

// Mod wheel, channel pressure and the tempo, kept by the synth so that every voice sees the current values.
// The newest voice also writes its mod sources here once per block, for the editor's live rings and wavetable display.
struct Controllers
{
    std::atomic<float> modWheel { 0.0f }, pressure { 0.0f }, timbre { 0.0f }, bpm { 120.0f };
    std::atomic<const Tuning*> tuning { nullptr };   // nullptr = 12-TET (the model owns the tuning)

    // A note's pitch in semitones from A4
    float noteSemis (int note) const
    {
        const auto* t = tuning.load (std::memory_order_acquire);
        return t != nullptr ? t->semis[note & 127] : (float) note - 69.0f;
    }

    mutable std::atomic<float> liveSource[numSources] {};
    mutable std::atomic<uint32_t> newestVoice { 0 }, liveTime { 0 };   // liveTime: ms counter of the last write

    // Value of a source in the newest voice, or nothing when no voice has played for a moment
    std::optional<float> live (int source) const
    {
        if (cx::millis() - liveTime.load (std::memory_order_relaxed) > 150)
            return {};
        return liveSource[source].load (std::memory_order_relaxed);
    }
};

// ADSR. As before the port, the parameters are re-read every block and the release then runs from the
// sustain level's slope (sustain / release time), not from the level the note was released at.
// Curve 0 = straight lines (as before); up to 1 the segments bend exponentially: the attack rises fast and eases into
// the top, decay and release fall fast and leave a long tail. A straight "lin" runs underneath and is bent on the way
// out; when the segment changes, lin is re-derived from the output, so the level never jumps.
class Envelope
{
public:
    void setSampleRate (double sr) { sampleRate = sr; }

    void setParameters (float a, float d, float s, float r, float curve = 0.0f)
    {
        sustain = s;
        releaseTime = r;
        power = 1.0f + 4.0f * cx::clamp (0.0f, 1.0f, curve);
        attackRate  = rate (1.0f, a);
        decayRate   = rate (1.0f - s, d);
        releaseRate = rate (s, r);

        if ((state == attack && attackRate <= 0.0f) || (state == decay && (decayRate <= 0.0f || lin <= sustain))
            || (state == release && releaseRate <= 0.0f))
            advance();
    }

    void noteOn()
    {
        if (attackRate > 0.0f)       { lin = 1.0f - std::pow (1.0f - out, 1.0f / power); state = attack; }   // from where it is
        else if (decayRate > 0.0f) { lin = 1.0f; state = decay; }
        else                       { lin = sustain; state = held; }
    }

    void noteOff()
    {
        if (state == idle)
            return;
        if (releaseTime > 0.0f)
        {
            lin = releaseFrom = out;
            releaseRate = (float) (lin / (releaseTime * sampleRate));
            state = release;
        }
        else
            reset();
    }

    void reset()           { lin = out = 0.0f; state = idle; }
    bool isActive() const  { return state != idle; }

    float next()
    {
        switch (state)
        {
            case attack:  lin += attackRate;  if (lin >= 1.0f)    { lin = 1.0f; advance(); } break;
            case decay:   lin -= decayRate;   if (lin <= sustain) { lin = sustain; advance(); } break;
            case held:    lin = sustain; break;
            case release: lin -= releaseRate; if (lin <= 0.0f) { advance(); return 0.0f; } break;
            default:      return 0.0f;
        }
        out = shaped();
        return out;
    }

private:
    enum State { idle, attack, decay, held, release };

    float rate (float distance, float seconds) const { return seconds > 0.0f ? (float) (distance / (seconds * sampleRate)) : -1.0f; }

    float shaped() const
    {
        if (power == 1.0f)
            return lin;
        switch (state)
        {
            case attack:  return 1.0f - std::pow (1.0f - lin, power);
            case decay:   return sustain < 1.0f ? sustain + (1.0f - sustain) * std::pow ((lin - sustain) / (1.0f - sustain), power) : lin;
            case release: return releaseFrom > 0.0f ? releaseFrom * std::pow (std::max (0.0f, lin) / releaseFrom, power) : 0.0f;
            default:      return lin;
        }
    }

    void advance()
    {
        if (state == attack)       state = decayRate > 0.0f ? decay : held;
        else if (state == decay)   state = held;
        else if (state == release) reset();
    }

    State state = idle;
    double sampleRate = 44100.0;
    float lin = 0.0f, out = 0.0f, sustain = 1.0f, releaseTime = 0.0f, releaseFrom = 0.0f, power = 1.0f;
    float attackRate = -1.0f, decayRate = -1.0f, releaseRate = -1.0f;
};

// Band-limited step correction for saw/square edges
inline float polyBlep (float t, float dt)
{
    if (t < dt)       { t /= dt;             return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

enum Wave { saw, square, triangle, sine, wavetable };

// The waveform without band-limiting (for the size of a hard-sync jump)
inline float naiveSample (int wave, float t)
{
    switch (wave)
    {
        case saw:      return 2.0f * t - 1.0f;
        case square:   return t < 0.5f ? 1.0f : -1.0f;
        case triangle: return 4.0f * std::abs (t - 0.5f) - 1.0f;
        default:       return std::sin (cx::twoPi * t);
    }
}

inline float oscSample (int wave, float t, float dt)
{
    switch (wave)
    {
        case saw:    return 2.0f * t - 1.0f - polyBlep (t, dt);
        case square:
        {
            auto t2 = t + 0.5f;
            if (t2 >= 1.0f) t2 -= 1.0f;
            return (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
        }
        case triangle: return 4.0f * std::abs (t - 0.5f) - 1.0f;
        default:       return std::sin (cx::twoPi * t);
    }
}

// Oscillator with up to 7 detuned, stereo-spread copies (supersaw)
struct UnisonOsc
{
    static constexpr int maxVoices = 7;

    float phase[maxVoices] {};
    float pending[maxVoices] {};   // second half of a hard-sync step correction, added to the next sample
    float ratio[maxVoices] {};
    float gainL[maxVoices] {}, gainR[maxVoices] {};
    int numVoices = 1;

    void reset (cx::Random& rnd)
    {
        for (auto& p : phase)
            p = rnd.nextFloat();
        std::fill (std::begin (pending), std::end (pending), 0.0f);
    }

    void setup (int voices, float detune, float spread)
    {
        numVoices = voices;
        const auto norm = 1.0f / std::sqrt ((float) voices);

        for (int i = 0; i < voices; ++i)
        {
            const auto pos = voices > 1 ? 2.0f * (float) i / (float) (voices - 1) - 1.0f : 0.0f;
            ratio[i] = std::exp2 (pos * detune * 100.0f / 1200.0f);

            const auto angle = (pos * spread + 1.0f) * cx::pi * 0.25f;
            gainL[i] = std::cos (angle) * cx::sqrt2 * norm;
            gainR[i] = std::sin (angle) * cx::sqrt2 * norm;
        }
    }

    // One sample of every copy. pm shifts the read phase (in cycles, for FM).
    // wrapAt (out, may be null): for copies that began a new cycle during this sample, the part of the sample after
    // that moment (0..1), otherwise -1. syncAt (in, may be null): the master's wrapAt — copy i restarts at that moment,
    // and the step this makes in the wave is smoothed over two samples (polyBLEP), so hard sync does not alias.
    void render (int wave, const Wavetable& table, float pos, float hz, float sampleRate, float pm,
                 float& l, float& r, float* wrapAt, const float* syncAt)
    {
        auto value = [&] (float t, float dt) { return wave == wavetable ? table.sample (pos, t, dt) : oscSample (wave, t, dt); };
        auto naive = [&] (float t)           { return wave == wavetable ? table.sample (pos, t, 0.0f) : naiveSample (wave, t); };
        auto wrap01 = [] (float t)           { return t - std::floor (t); };

        for (int i = 0; i < numVoices; ++i)
        {
            const auto dt = std::min (hz * ratio[i] / sampleRate, 0.45f);
            auto s = value (wrap01 (phase[i] + pm), dt) + pending[i];
            pending[i] = 0.0f;

            const auto before = phase[i];
            phase[i] += dt;
            const auto wrap = phase[i] >= 1.0f;
            if (wrap) phase[i] -= 1.0f;
            if (wrapAt != nullptr) wrapAt[i] = wrap ? phase[i] / dt : -1.0f;

            if (syncAt != nullptr && syncAt[i] >= 0.0f)
            {
                const auto after = std::min (syncAt[i], 1.0f);
                const auto jump = naive (wrap01 (pm)) - naive (wrap01 (before + dt * (1.0f - after) + pm));
                s += jump * after * after * 0.5f;
                phase[i] = after * dt;

                // Right after the restart oscSample already smooths its own edge at phase 0 (saw -2, square +2):
                // only the rest of the jump needs correcting on the next sample
                auto ownEdge = 0.0f;
                if (wrap01 (phase[i] + pm) < dt)
                    ownEdge = wave == saw ? -2.0f : (wave == square ? 2.0f : 0.0f);
                pending[i] = -(jump - ownEdge) * (1.0f - after) * (1.0f - after) * 0.5f;
            }

            l += s * gainL[i];
            r += s * gainR[i];
        }
    }
};

// Zero-delay-feedback filters, stereo: state variable (12 dB LP/HP/BP, notch, 24 dB HP as two stages)
// and a 4-pole ladder for the 24 dB low-pass
struct VoiceFilter
{
    enum Type { lp12, hp12, bp, lp24, hp24, notch };

    float s1[2] {}, s2[2] {}, t1[2] {}, t2[2] {}, ladder[2][4] {};
    float g = 0.0f, k = 2.0f, G = 0.0f, kLadder = 0.0f;

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            s1[ch] = s2[ch] = t1[ch] = t2[ch] = 0.0f;
            for (auto& s : ladder[ch]) s = 0.0f;
        }
    }

    void set (float cutoffHz, float sampleRate, float reso)
    {
        g = std::tan (cx::pi * cutoffHz / sampleRate);
        k = 2.0f - 1.96f * reso;
        G = g / (1.0f + g);
        kLadder = reso * 3.8f;
    }

    float process (int ch, float x, int type)
    {
        float lp, bpOut, hp;

        if (type == lp24)
        {
            // TPT one-poles in series with the feedback solved instantly (Zavalishin), level compensated for resonance
            auto* s = ladder[ch];
            const auto scale = 1.0f / (1.0f + g);
            const auto sigma = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) * scale;
            auto u = (x - kLadder * sigma) / (1.0f + kLadder * G * G * G * G);

            for (int i = 0; i < 4; ++i)
            {
                const auto v = (u - s[i]) * G;
                const auto y = v + s[i];
                s[i] = y + v;
                u = y;
            }
            return u * (1.0f + 0.5f * kLadder);
        }

        tick (s1[ch], s2[ch], x, k, lp, bpOut, hp);

        switch (type)
        {
            case lp12:  return lp;
            case hp12:  return hp;
            case bp:    return bpOut;
            case notch: return lp + hp;
            default:    tick (t1[ch], t2[ch], hp, cx::sqrt2, lp, bpOut, hp); return hp;   // hp24
        }
    }

private:
    void tick (float& a, float& b, float x, float damping, float& lp, float& bpOut, float& hp) const
    {
        hp = (x - (damping + g) * a - b) / (1.0f + g * (damping + g));
        const auto v1 = g * hp;
        bpOut = v1 + a;
        a = bpOut + v1;
        const auto v2 = g * bpOut;
        lp = v2 + b;
        b = lp + v2;
    }
};

class SynthVoice
{
public:
    SynthVoice (const float* paramValues, const Controllers& controllers, const UserTables& user)
        : v (paramValues), ctl (controllers), userTables (user)
    {
        noiseState = random.next() | 1u;
    }

    void setSampleRate (double sr) { sampleRate = sr; }
    double getSampleRate() const   { return sampleRate; }

    // The note this voice plays, -1 when free
    int getCurrentlyPlayingNote() const { return currentNote; }
    bool isVoiceActive() const          { return currentNote >= 0; }
    bool wasStartedBefore (const SynthVoice& other) const { return noteOnTime < other.noteOnTime; }

    // Held by the key / by the sustain pedal (set by the synth)
    bool keyDown = false, sustainHeld = false;
    uint32_t noteOnTime = 0;
    int channel = 1;   // MIDI channel of the note (MPE: each note has its own)

    // Free-running LFOs, one cycle for all voices (kept by the synth): phase in cycles at the start of the piece
    // being rendered and per voice sample
    struct LfoClock { double start[2] {}, inc[2] {}; };
    const LfoClock* lfoClock = nullptr;

    // MPE: the note's own pitch bend (semitones), pressure and timbre from its channel
    float noteBend = 0.0f, noteTimbre = 0.0f;
    bool mpeNote = false;

    void startNote (int note, float velocity, int pitchWheel)
    {
        currentNote = note;
        glideOffset = glideFrom >= 0.0f && v[Pid::glide] > 0.0f ? ctl.noteSemis ((int) glideFrom) - ctl.noteSemis (note) : 0.0f;
        glideFrom = -1.0f;
        noteNumber = note;
        noteVelocity = velocity;
        velGain = 1.0f - v[Pid::velocity] * (1.0f - velocity);
        noteRandom = random.nextFloat() * 2.0f - 1.0f;
        stamp = ++const_cast<Controllers&> (ctl).newestVoice;
        if (! mpeNote)
            polyPressure = 0.0f;
        pitchWheelMoved (pitchWheel);
        lfoAge = 0;

        // A voice that is still sounding (in release, or stolen) keeps its phases and filter, so it does not click
        if (! ampEnv.isActive())
        {
            osc[0].reset (random);
            osc[1].reset (random);
            subPhase = 0.0f;
            filter1.reset();
            filter2.reset();
            lfoPhase[0] = v[Pid::lfoPhase];
            lfoPhase[1] = v[Pid::lfo2Phase];
            lfoHeld[0] = random.nextFloat() * 2.0f - 1.0f;
            lfoHeld[1] = random.nextFloat() * 2.0f - 1.0f;
            smoothedCutoff = v[Pid::cutoff];
            smoothedCutoff2 = v[Pid::cutoff2];
            lastAmpEnv = 0.0f;
            snapSmoothing = true;
        }

        updateEnvelopes();
        ampEnv.noteOn();
        filtEnv.noteOn();
        modEnv.noteOn();
    }

    void stopNote (bool allowTailOff)
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            filtEnv.noteOff();
            modEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            filtEnv.reset();
            modEnv.reset();
            clearCurrentNote();
        }
    }

    // Mono modes: move a sounding voice to another note (gliding if asked and Glide is up); retrigger restarts the envelopes
    void monoNote (int note, float velocity, bool retrigger, bool slide)
    {
        glideOffset = slide && v[Pid::glide] > 0.0f ? glideOffset + ctl.noteSemis (noteNumber) - ctl.noteSemis (note) : 0.0f;
        noteNumber = note;
        currentNote = note;

        if (retrigger)
        {
            noteVelocity = velocity;
            velGain = 1.0f - v[Pid::velocity] * (1.0f - velocity);
            lfoAge = 0;
            ampEnv.noteOn();
            filtEnv.noteOn();
            modEnv.noteOn();
        }
    }

    bool isSounding() const          { return isVoiceActive() && ampEnv.isActive(); }
    void setGlideFrom (float pitch)  { glideFrom = pitch; }

    void pitchWheelMoved (int value)    { bend = (float) (value - 8192) / 8192.0f; }   // -1..1, times Bend Range
    void aftertouchChanged (int value)  { polyPressure = (float) value / 127.0f; }

    void render (float* outL, float* outR, int start, int num)
    {
        if (! isVoiceActive())
            return;

        updateEnvelopes();

        const auto sr = (float) sampleRate;
        float noteHz[2], level[2], detune[2], pos[2];
        int wave[2], unison[2];
        const Wavetable* table[2];

        for (int o = 0; o < 2; ++o)
        {
            level[o]  = v[Pid::osc (o, Pid::level)];
            wave[o]   = (int) v[Pid::osc (o, Pid::wave)];
            // The User index = the table loaded from a file for this oscillator (Classic if none)
            const auto index = (int) v[Pid::osc (o, Pid::table)];
            const auto* user = userTables.table[o].load (std::memory_order_acquire);
            table[o]  = index == Wavetables::userIndex ? (user != nullptr ? user : &Wavetables::get (0)) : &Wavetables::get (index);
            pos[o]    = v[Pid::osc (o, Pid::pos)];
            unison[o] = (int) v[Pid::osc (o, Pid::unison)];
            detune[o] = v[Pid::osc (o, Pid::detune)];
            const auto semis = ctl.noteSemis (noteNumber) + v[Pid::osc (o, Pid::oct)] * 12.0f + v[Pid::osc (o, Pid::semi)]
                             + v[Pid::osc (o, Pid::fine)] / 100.0f;
            noteHz[o] = 440.0f * std::exp2 (semis / 12.0f);
        }

        // Matrix slots that do something
        int slotSrc[numModSlots], slotDst[numModSlots], numSlots = 0;
        float slotAmt[numModSlots];
        bool used[numDests] {};
        for (int i = 0; i < numModSlots; ++i)
        {
            const auto s = (int) v[Pid::modSrc (i)], d = (int) v[Pid::modDst (i)];
            const auto a = v[Pid::modAmt (i)];
            if (s != srcOff && d != dstOff && a != 0.0f)
            {
                slotSrc[numSlots] = s;
                slotDst[numSlots] = d;
                slotAmt[numSlots++] = a;
                used[d] = true;
            }
        }

        const auto type1 = (int) v[Pid::filterType];
        const auto type2 = (int) v[Pid::filter2Type] - 1;   // -1 = off
        const auto parallel = v[Pid::filterRouting] >= 0.5f;
        const auto targetCutoff = v[Pid::cutoff], targetCutoff2 = v[Pid::cutoff2];
        const auto driveDb = v[Pid::drive];
        const auto envSemis = v[Pid::filterEnv] * 72.0f;
        const auto keySemis = v[Pid::keyTrack] * ((float) noteNumber - 60.0f);
        const int shape[2] { (int) v[Pid::lfoShape], (int) v[Pid::lfo2Shape] };
        float lfoInc[2], lfoFadeStep[2];
        bool lfoFree[2];
        const float lfoPhaseOffset[2] { v[Pid::lfoPhase], v[Pid::lfo2Phase] };
        for (int n = 0; n < 2; ++n)
        {
            lfoInc[n] = lfoHz (v, n, ctl.bpm.load (std::memory_order_relaxed)) / sr;
            lfoFree[n] = lfoClock != nullptr && v[n == 0 ? Pid::lfoMode : Pid::lfo2Mode] >= 0.5f;
            const auto delay = v[n == 0 ? Pid::lfoDelay : Pid::lfo2Delay];
            lfoFadeStep[n] = delay > 0.0f ? 1.0f / (delay * sr) : 0.0f;   // 0: no fade-in
        }
        const auto lfoToPitch = v[Pid::lfoTarget] >= 0.5f;
        const auto lfoCut = lfoToPitch ? 0.0f : v[Pid::lfoAmount] * 36.0f;   // up to +-3 octaves
        const auto lfoPit = lfoToPitch ? v[Pid::lfoAmount] * 2.0f : 0.0f;    // up to +-2 semitones
        const auto glideTime = v[Pid::glide];
        const auto glideCoeff = glideTime > 0.0f ? std::exp (-3.0f / (glideTime * sr)) : 0.0f;   // ~95 % there after Glide
        const auto syncOn = v[Pid::osc2Sync] >= 0.5f;
        const auto bendSemis = bend * v[Pid::bendRange] + noteBend;

        // Smoothed per sample (~5 ms), so turning these knobs or automating them does not step at block edges
        const float target[numSmoothed] { level[0], level[1], pos[0], pos[1], v[Pid::fmAmount], v[Pid::subLevel], v[Pid::noiseLevel],
                                          v[Pid::reso], v[Pid::reso2], cx::dbToGain (driveDb) };
        if (snapSmoothing)
            std::copy (std::begin (target), std::end (target), std::begin (smoothed));
        snapSmoothing = false;
        const auto smoothing = 1.0f - std::exp (-1.0f / (0.005f * sr));
        const auto spread = v[Pid::width];
        const auto subHz = 440.0f * std::exp2 ((ctl.noteSemis (noteNumber) - 12.0f) / 12.0f);

        float src[numSources] {};
        src[srcVelocity] = noteVelocity;
        src[srcModWheel] = ctl.modWheel.load (std::memory_order_relaxed);
        src[srcAftertouch] = mpeNote ? polyPressure : std::max (ctl.pressure.load (std::memory_order_relaxed), polyPressure);
        src[srcTimbre] = mpeNote ? noteTimbre : ctl.timbre.load (std::memory_order_relaxed);
        src[srcKey] = ((float) noteNumber - 60.0f) / 48.0f;
        src[srcRandom] = noteRandom;
        for (int m = 0; m < numMacros; ++m)
            src[srcMacro1 + m] = v[Pid::macro1 + m];

        for (int i = 0; i < num; ++i)
        {
            float lfo[2];
            for (int n = 0; n < 2; ++n)
            {
                if (lfoFree[n])
                {
                    // The shared cycle (rate modulation does not apply to it); S&H takes one value per cycle for all voices
                    const auto cycles = lfoClock->start[n] + lfoClock->inc[n] * i + lfoPhaseOffset[n];
                    const auto whole = std::floor (cycles);
                    lfo[n] = shape[n] == 4 ? cx::Random ((uint64_t) (whole + 1.0e9) * 2654435761ull + (uint64_t) n + 1).nextFloat() * 2.0f - 1.0f
                                           : lfoValue (shape[n], (float) (cycles - whole));
                }
                else
                    lfo[n] = shape[n] == 4 ? lfoHeld[n] : lfoValue (shape[n], lfoPhase[n]);
                if (lfoFadeStep[n] > 0.0f)
                    lfo[n] *= std::min (1.0f, (float) lfoAge * lfoFadeStep[n]);
            }
            ++lfoAge;

            const auto fe = filtEnv.next();
            src[srcLfo1] = lfo[0];
            src[srcLfo2] = lfo[1];
            src[srcFilterEnv] = fe;
            src[srcAmpEnv] = lastAmpEnv;
            src[srcModEnv] = modEnv.next();

            float mod[numDests] {};
            for (int s = 0; s < numSlots; ++s)
                mod[slotDst[s]] += slotAmt[s] * src[slotSrc[s]];

            for (int n = 0; n < 2; ++n)
            {
                if (lfoFree[n])
                    continue;
                const auto rateMod = mod[n == 0 ? dstLfo1Rate : dstLfo2Rate];
                lfoPhase[n] += rateMod != 0.0f ? lfoInc[n] * std::exp2 (rateMod * 4.0f) : lfoInc[n];
                if (lfoPhase[n] >= 1.0f)
                {
                    lfoPhase[n] -= std::floor (lfoPhase[n]);
                    lfoHeld[n] = random.nextFloat() * 2.0f - 1.0f;
                }
            }

            // Unison spread and detune are refreshed at control rate
            if (i % 32 == 0)
                for (int o = 0; o < 2; ++o)
                    osc[o].setup (unison[o], cx::clamp (0.0f, 1.0f, detune[o] + mod[dstDetune]), spread);

            for (int k = 0; k < numSmoothed; ++k)
                smoothed[k] += (target[k] - smoothed[k]) * smoothing;

            glideOffset *= glideCoeff;
            const auto pitchSemis = bendSemis + lfo[0] * lfoPit + glideOffset + mod[dstPitch] * 24.0f;
            const auto pitchMul = std::exp2 (pitchSemis / 12.0f);

            const auto fmAmt = cx::clamp (0.0f, 1.0f, smoothed[smFm] + mod[dstFm]);
            const float lvl[2] { cx::clamp (0.0f, 1.0f, smoothed[smLevel1] + mod[dstOsc1Level]),
                                 cx::clamp (0.0f, 1.0f, smoothed[smLevel2] + mod[dstOsc2Level]) };
            const float oscPos[2] { smoothed[smPos1] + mod[dstOsc1Pos], smoothed[smPos2] + mod[dstOsc2Pos] };
            const float oscPitch[2] { used[dstOsc1Pitch] ? std::exp2 (mod[dstOsc1Pitch] * 2.0f) : 1.0f,
                                      used[dstOsc2Pitch] ? std::exp2 (mod[dstOsc2Pitch] * 2.0f) : 1.0f };

            float l = 0.0f, r = 0.0f;
            float wrapAt[UnisonOsc::maxVoices];
            float osc1Mono = 0.0f;

            if (lvl[0] > 0.0f || fmAmt > 0.0f || syncOn)
            {
                float ol = 0.0f, orr = 0.0f;
                osc[0].render (wave[0], *table[0], oscPos[0], noteHz[0] * pitchMul * oscPitch[0], sr, 0.0f, ol, orr, wrapAt, nullptr);
                osc1Mono = (ol + orr) * 0.5f;
                for (int c = osc[0].numVoices; c < UnisonOsc::maxVoices; ++c)   // extra slave copies follow the master's copies
                    wrapAt[c] = wrapAt[c % osc[0].numVoices];
                l += ol * lvl[0];
                r += orr * lvl[0];
            }

            if (lvl[1] > 0.0f)
            {
                float ol = 0.0f, orr = 0.0f;
                osc[1].render (wave[1], *table[1], oscPos[1], noteHz[1] * pitchMul * oscPitch[1], sr, fmAmt * 2.0f * osc1Mono,
                               ol, orr, nullptr, syncOn ? wrapAt : nullptr);
                l += ol * lvl[1];
                r += orr * lvl[1];
            }

            const auto subLvl = cx::clamp (0.0f, 1.0f, smoothed[smSub] + mod[dstSub]);
            if (subLvl > 0.0f)
            {
                const auto s = std::sin (cx::twoPi * subPhase) * subLvl * 0.7f;
                l += s;
                r += s;
            }
            subPhase += subHz * pitchMul / sr;
            if (subPhase >= 1.0f) subPhase -= 1.0f;

            const auto noiseLvl = cx::clamp (0.0f, 1.0f, smoothed[smNoise] + mod[dstNoise]);
            if (noiseLvl > 0.0f)
            {
                l += whiteNoise() * noiseLvl * 0.5f;
                r += whiteNoise() * noiseLvl * 0.5f;
            }

            // Filters: envelope, key tracking and LFO 1 move both cutoffs
            smoothedCutoff += (targetCutoff - smoothedCutoff) * 0.002f;
            smoothedCutoff2 += (targetCutoff2 - smoothedCutoff2) * 0.002f;
            const auto semis = envSemis * fe + lfoCut * lfo[0] + keySemis;
            const auto fc = cx::clamp (20.0f, 0.45f * sr, smoothedCutoff * std::exp2 ((semis + mod[dstCutoff1] * 60.0f) / 12.0f));
            filter1.set (fc, sr, cx::clamp (0.0f, 1.0f, smoothed[smReso1] + mod[dstReso1]));

            auto driveGain = smoothed[smDrive];
            if (used[dstDrive])
                driveGain = cx::clamp (1.0f, 15.85f, driveGain * cx::dbToGain (mod[dstDrive] * 24.0f));   // 0..24 dB
            l = std::tanh (l * driveGain);
            r = std::tanh (r * driveGain);

            if (type2 < 0)
            {
                l = filter1.process (0, l, type1);
                r = filter1.process (1, r, type1);
            }
            else
            {
                const auto fc2 = cx::clamp (20.0f, 0.45f * sr, smoothedCutoff2 * std::exp2 ((semis + mod[dstCutoff2] * 60.0f) / 12.0f));
                filter2.set (fc2, sr, cx::clamp (0.0f, 1.0f, smoothed[smReso2] + mod[dstReso2]));

                if (parallel)
                {
                    l = (filter1.process (0, l, type1) + filter2.process (0, l, type2)) * 0.7f;
                    r = (filter1.process (1, r, type1) + filter2.process (1, r, type2)) * 0.7f;
                }
                else
                {
                    l = filter2.process (0, filter1.process (0, l, type1), type2);
                    r = filter2.process (1, filter1.process (1, r, type1), type2);
                }
            }

            lastAmpEnv = ampEnv.next();
            auto amp = lastAmpEnv * velGain * 0.25f;
            if (used[dstAmp])
                amp *= cx::clamp (0.0f, 2.0f, 1.0f + mod[dstAmp]);

            if (used[dstPan])
            {
                const auto pan = cx::clamp (-1.0f, 1.0f, mod[dstPan]);
                l *= std::min (1.0f, 1.0f - pan);
                r *= std::min (1.0f, 1.0f + pan);
            }

            outL[start + i] += l * amp;
            outR[start + i] += r * amp;

            if (! ampEnv.isActive())
            {
                clearCurrentNote();
                break;
            }
        }

        // The newest voice shows its mod sources in the editor
        if (stamp == ctl.newestVoice.load (std::memory_order_relaxed))
        {
            for (int s = 0; s < numSources; ++s)
                ctl.liveSource[s].store (src[s], std::memory_order_relaxed);
            ctl.liveTime.store (cx::millis(), std::memory_order_relaxed);
        }
    }

    // An LFO's rate in Hz: its Rate knob, or its length at the tempo when synced
    static float lfoHz (const float* v, int n, float bpm)
    {
        return v[n == 0 ? Pid::lfoSync : Pid::lfo2Sync] >= 0.5f
                   ? bpm / 60.0f / lfoDivisions[(size_t) v[n == 0 ? Pid::lfoDiv : Pid::lfo2Div]].second
                   : v[n == 0 ? Pid::lfoRate : Pid::lfo2Rate];
    }

private:
    static float lfoValue (int shape, float t)
    {
        switch (shape)
        {
            case 0:  return std::sin (cx::twoPi * t);
            case 1:  return 4.0f * std::abs (t - 0.5f) - 1.0f;
            case 2:  return 2.0f * t - 1.0f;
            default: return t < 0.5f ? 1.0f : -1.0f;
        }
    }

    float whiteNoise()
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        return (float) noiseState * (2.0f / 4294967295.0f) - 1.0f;
    }

    void updateEnvelopes()
    {
        for (auto* e : { &ampEnv, &filtEnv, &modEnv })
            e->setSampleRate (sampleRate);
        ampEnv.setParameters (v[Pid::aAttack], v[Pid::aDecay], v[Pid::aSustain], v[Pid::aRelease], v[Pid::aCurve]);
        filtEnv.setParameters (v[Pid::fAttack], v[Pid::fDecay], v[Pid::fSustain], v[Pid::fRelease], v[Pid::fCurve]);
        modEnv.setParameters (v[Pid::mAttack], v[Pid::mDecay], v[Pid::mSustain], v[Pid::mRelease], v[Pid::mCurve]);
    }

    void clearCurrentNote() { currentNote = -1; keyDown = sustainHeld = false; }

    const float* v;
    const Controllers& ctl;
    uint32_t stamp = 0;   // order of the last startNote among all voices
    const UserTables& userTables;
    double sampleRate = 44100.0;
    int currentNote = -1;

    UnisonOsc osc[2];
    VoiceFilter filter1, filter2;
    Envelope ampEnv, filtEnv, modEnv;
    cx::Random random;
    uint32_t lfoAge = 0;   // samples since the note started, for the LFO delay

    int noteNumber = 60;
    float velGain = 1.0f, noteVelocity = 1.0f, noteRandom = 0.0f, polyPressure = 0.0f, bend = 0.0f;
    float lfoPhase[2] {}, lfoHeld[2] {}, subPhase = 0.0f, lastAmpEnv = 0.0f;
    float smoothedCutoff = 1000.0f, smoothedCutoff2 = 1000.0f;
    float glideOffset = 0.0f, glideFrom = -1.0f;   // semitones from noteNumber; glide start for the next note

    enum { smLevel1, smLevel2, smPos1, smPos2, smFm, smSub, smNoise, smReso1, smReso2, smDrive, numSmoothed };
    float smoothed[numSmoothed] {};
    bool snapSmoothing = true;   // a fresh note starts at the knob values instead of gliding to them
    uint32_t noiseState = 1;
};

// MIDI as the engine sees it: a 3-byte message at a sample offset in the block
struct MidiEvent
{
    int offset = 0;
    uint8_t status = 0, data1 = 0, data2 = 0;

    int type() const     { return status & 0xf0; }
    int channel() const  { return (status & 0x0f) + 1; }
    bool isNoteOn() const  { return type() == 0x90 && data2 > 0; }
    bool isNoteOff() const { return type() == 0x80 || (type() == 0x90 && data2 == 0); }
    bool isController() const { return type() == 0xb0; }
    bool isAllNotesOff() const { return isController() && data1 == 123; }
    bool isAllSoundOff() const { return isController() && data1 == 120; }

    static MidiEvent noteOn (int note, int velocity, int offset)  { return { offset, 0x90, (uint8_t) note, (uint8_t) velocity }; }
    static MidiEvent noteOff (int note, int offset)               { return { offset, 0x80, (uint8_t) note, 0 }; }
};

// Fixed-size list of events for one block (no allocation on the audio thread)
struct MidiList
{
    static constexpr int capacity = 2048;
    MidiEvent events[capacity];
    int size = 0;

    void clear() { size = 0; }
    void add (const MidiEvent& e)
    {
        if (size == capacity)
            return;
        // Keep the list ordered by time; equal times stay in arrival order
        int at = size;
        while (at > 0 && events[at - 1].offset > e.offset)
        {
            events[at] = events[at - 1];
            --at;
        }
        events[at] = e;
        ++size;
    }
    const MidiEvent* begin() const { return events; }
    const MidiEvent* end() const   { return events + size; }
};

// Voice allocation. Poly as usual (sustain pedal, stealing the oldest released voice first, then the oldest note
// that is neither the lowest nor the highest held one); Mono and Legato play voice 0 with last-note priority.
// Mono retriggers the envelopes on every new key, Legato only when no other key is held.
// Voices: how many Poly may use (up to 32). A stolen voice isn't cut: it moves to the new note from where its envelope is.
// Quality High renders the voices at twice the rate and brings them down through a half-band filter (less aliasing
// from FM, sync and resonant filters). MPE (lower zone): channel 1 is the master channel, every other channel is a
// note of its own with its own pitch bend (48 semitones), pressure and timbre (CC 74).
class SynthVoices
{
public:
    enum Mode { poly, mono, legato };
    static constexpr int maxVoices = 32;
    static constexpr int mpeBendRange = 48;

    explicit SynthVoices (const float* paramValues) : v (paramValues)
    {
        for (int i = 0; i < maxVoices; ++i)
        {
            voices.push_back (std::make_unique<SynthVoice> (paramValues, controllers, userTables));
            voices.back()->lfoClock = &lfoClock;
        }
    }

    Controllers controllers;
    UserTables userTables;

    void prepare (double sr, int maxBlock)
    {
        baseRate = sr;
        for (auto& b : wide)
            b.assign ((size_t) maxBlock * 2, 0.0f);
        down.reset();
        highQuality = v[Pid::quality] >= 0.5f;
        setVoiceRate();
        lfoRunning[0] = lfoRunning[1] = 0.0;
    }

    // Song position for LFOs that are free and synced (quarter notes at the block's start and per sample)
    void setSongPosition (double ppqStart, double ppqPerSample) { ppq = ppqStart; ppqStep = ppqPerSample; }

    // Renders the block, handling every event at its sample position
    void render (float* l, float* r, const MidiList& midi, int num)
    {
        // Quality changed: the voices start over at the other rate
        if (const auto hq = v[Pid::quality] >= 0.5f; hq != highQuality)
        {
            highQuality = hq;
            allNotesOff (false);
            down.reset();
            setVoiceRate();
        }

        const auto factor = highQuality && (size_t) num * 2 <= wide[0].size() ? 2 : 1;
        if (factor == 1)
        {
            renderAt (l, r, midi, num, 1);
            return;
        }
        std::fill (wide[0].begin(), wide[0].begin() + num * 2, 0.0f);
        std::fill (wide[1].begin(), wide[1].begin() + num * 2, 0.0f);
        renderAt (wide[0].data(), wide[1].data(), midi, num * 2, 2);
        down.down (0, wide[0].data(), l, num);
        down.down (1, wide[1].data(), r, num);
    }

    void allNotesOff (bool allowTailOff)
    {
        numHeld = 0;
        for (auto& voice : voices)
            if (voice->isVoiceActive())
                voice->stopNote (allowTailOff);
        sustainDown = false;
    }

private:
    void setVoiceRate()
    {
        for (auto& voice : voices)
            voice->setSampleRate (baseRate * (highQuality ? 2.0 : 1.0));
    }

    // factor: voice samples per output sample (event offsets and the song position are scaled by it)
    void renderAt (float* l, float* r, const MidiList& midi, int num, int factor)
    {
        rate = factor;
        int pos = 0;
        for (const auto& e : midi)
        {
            const auto at = cx::clamp (0, num, e.offset * factor);
            if (at > pos)
            {
                renderVoices (l, r, pos, at - pos);
                pos = at;
            }
            handle (e);
        }
        if (pos < num)
            renderVoices (l, r, pos, num - pos);
    }

    void renderVoices (float* l, float* r, int start, int num)
    {
        // Voices over the Voices setting finish their notes and stay free
        const auto allowed = cx::clamp (1, maxVoices, (int) v[Pid::voices]);
        for (int i = allowed; i < maxVoices; ++i)
            if (voices[(size_t) i]->keyDown || voices[(size_t) i]->sustainHeld)
            {
                voices[(size_t) i]->keyDown = voices[(size_t) i]->sustainHeld = false;
                voices[(size_t) i]->stopNote (true);
            }

        // The free LFOs' shared cycle for this piece: on the song position when synced, otherwise running on
        const auto voiceRate = baseRate * rate;
        const auto bpm = controllers.bpm.load (std::memory_order_relaxed);
        for (int n = 0; n < 2; ++n)
        {
            const auto hz = SynthVoice::lfoHz (v, n, bpm);
            lfoClock.inc[n] = hz / voiceRate;
            if (v[n == 0 ? Pid::lfoSync : Pid::lfo2Sync] >= 0.5f)
                lfoClock.start[n] = (ppq + ppqStep * start / rate) / lfoDivisions[(size_t) v[n == 0 ? Pid::lfoDiv : Pid::lfo2Div]].second;
            else
            {
                lfoClock.start[n] = lfoRunning[n];
                lfoRunning[n] += lfoClock.inc[n] * num;
                lfoRunning[n] -= std::floor (lfoRunning[n]);
            }
        }

        for (auto& voice : voices)
            voice->render (l, r, start, num);
    }

    bool mpe() const { return v[Pid::mpe] >= 0.5f; }
    bool memberChannel (int channel) const { return mpe() && channel != 1; }   // MPE: a channel of its own notes

    void handle (const MidiEvent& e)
    {
        const auto ch = e.channel();
        if (e.isNoteOn())
            noteOn (e.data1, (float) e.data2 / 127.0f, ch);
        else if (e.isNoteOff())
            noteOff (e.data1, ch);
        else if (e.isAllNotesOff())
            allNotesOff (true);
        else if (e.isAllSoundOff())
            allNotesOff (false);
        else if (e.type() == 0xe0)
        {
            const auto value = e.data1 | (e.data2 << 7);
            if (memberChannel (ch))
            {
                channelBend[ch - 1] = (float) (value - 8192) / 8192.0f * mpeBendRange;
                for (auto& voice : voices)
                    if (voice->mpeNote && voice->channel == ch)
                        voice->noteBend = channelBend[ch - 1];
                return;
            }
            pitchWheel = value;
            for (auto& voice : voices)
                voice->pitchWheelMoved (pitchWheel);
        }
        else if (e.type() == 0xa0)
        {
            for (auto& voice : voices)
                if (voice->getCurrentlyPlayingNote() == e.data1 && (! memberChannel (ch) || voice->channel == ch))
                    voice->aftertouchChanged (e.data2);
        }
        else if (e.type() == 0xd0)
        {
            if (memberChannel (ch))
            {
                channelPressure[ch - 1] = e.data1;
                for (auto& voice : voices)
                    if (voice->mpeNote && voice->channel == ch)
                        voice->aftertouchChanged (e.data1);
            }
            else
                controllers.pressure.store ((float) e.data1 / 127.0f, std::memory_order_relaxed);
        }
        else if (e.isController())
        {
            if (e.data1 == 74)
            {
                const auto t = (float) e.data2 / 127.0f;
                if (memberChannel (ch))
                {
                    channelTimbre[ch - 1] = t;
                    for (auto& voice : voices)
                        if (voice->mpeNote && voice->channel == ch)
                            voice->noteTimbre = t;
                }
                else
                    controllers.timbre.store (t, std::memory_order_relaxed);
            }
            else if (e.data1 == 1)
                controllers.modWheel.store ((float) e.data2 / 127.0f, std::memory_order_relaxed);
            else if (e.data1 == 64)
                sustainPedal (e.data2 >= 64);
        }
    }

    void noteOn (int note, float velocity, int ch)
    {
        if ((int) v[Pid::voiceMode] == poly)
        {
            // A note still ringing (sustain pedal) is stopped before it starts again; in MPE only on its own channel
            const auto member = memberChannel (ch);
            for (auto& voice : voices)
                if (voice->getCurrentlyPlayingNote() == note && (! member || voice->channel == ch))
                    voice->stopNote (true);

            auto& voice = *findVoice (note);
            voice.channel = ch;
            voice.mpeNote = member;
            voice.noteBend = member ? channelBend[ch - 1] : 0.0f;
            voice.noteTimbre = member ? channelTimbre[ch - 1] : 0.0f;
            if (member)
                voice.aftertouchChanged (channelPressure[ch - 1]);
            startVoice (voice, note, velocity);
            return;
        }

        auto& voice = *voices[0];
        voice.channel = ch;
        voice.mpeNote = false;   // mono and legato play one line: the global bend and pressure
        voice.noteBend = 0.0f;
        const auto keysWereHeld = numHeld > 0;
        removeHeld (note);
        if (numHeld == maxHeld)
            removeHeld (held[0]);
        held[numHeld++] = note;

        const auto isMono = (int) v[Pid::voiceMode] == mono;
        if (voice.isSounding())
            voice.monoNote (note, velocity, isMono || ! keysWereHeld, isMono || keysWereHeld);
        else
        {
            voice.setGlideFrom (isMono ? lastPitch : -1.0f);
            startVoice (voice, note, velocity);
        }

        lastPitch = (float) note;
    }

    void noteOff (int note, int ch)
    {
        if ((int) v[Pid::voiceMode] == poly)
        {
            const auto member = memberChannel (ch);
            for (auto& voice : voices)
                if (voice->getCurrentlyPlayingNote() == note && voice->keyDown && (! member || voice->channel == ch))
                {
                    voice->keyDown = false;
                    if (sustainDown)
                        voice->sustainHeld = true;
                    else
                        voice->stopNote (true);
                }
            return;
        }

        auto& voice = *voices[0];
        const auto wasTop = numHeld > 0 && held[numHeld - 1] == note;
        removeHeld (note);

        if (wasTop && voice.isSounding())
        {
            if (numHeld > 0)
                voice.monoNote (held[numHeld - 1], 1.0f, false, true);   // back to the previous key
            else
            {
                voice.keyDown = false;
                voice.stopNote (true);
            }
        }
    }

    void sustainPedal (bool pressed)
    {
        sustainDown = pressed;
        if (! pressed)
            for (auto& voice : voices)
                if (voice->sustainHeld && voice->isVoiceActive())
                {
                    voice->sustainHeld = false;
                    voice->stopNote (true);
                }
    }

    void startVoice (SynthVoice& voice, int note, float velocity)
    {
        // A stolen voice keeps sounding: startNote moves it to the new note and its envelopes rise from where they are
        voice.keyDown = true;
        voice.sustainHeld = false;
        voice.noteOnTime = ++noteCounter;
        voice.startNote (note, velocity, pitchWheel);
    }

    // A free voice among the allowed ones, else the one to steal
    SynthVoice* findVoice (int note)
    {
        const auto allowed = cx::clamp (1, maxVoices, (int) v[Pid::voices]);
        const auto first = voices.begin(), last = voices.begin() + allowed;
        for (auto it = first; it != last; ++it)
            if (! (*it)->isVoiceActive())
                return it->get();

        // Released voices (in their tail) go first, the oldest of them
        SynthVoice* oldestReleased = nullptr;
        for (auto it = first; it != last; ++it)
            if (! (*it)->keyDown && (oldestReleased == nullptr || (*it)->wasStartedBefore (*oldestReleased)))
                oldestReleased = it->get();
        if (oldestReleased != nullptr)
            return oldestReleased;

        // All held: keep the lowest and the highest note, take the oldest of the others
        SynthVoice* low = nullptr, * high = nullptr;
        for (auto it = first; it != last; ++it)
        {
            const auto n = (*it)->getCurrentlyPlayingNote();
            if (low == nullptr || n < low->getCurrentlyPlayingNote())   low = it->get();
            if (high == nullptr || n > high->getCurrentlyPlayingNote()) high = it->get();
        }
        SynthVoice* oldest = nullptr;
        for (auto it = first; it != last; ++it)
            if (it->get() != low && it->get() != high && (oldest == nullptr || (*it)->wasStartedBefore (*oldest)))
                oldest = it->get();
        (void) note;
        return oldest != nullptr ? oldest : voices[0].get();
    }

    void removeHeld (int note)
    {
        auto* end = std::remove (held, held + numHeld, note);
        numHeld = (int) (end - held);
    }

    static constexpr int maxHeld = 16;
    const float* v;
    std::vector<std::unique_ptr<SynthVoice>> voices;
    int held[maxHeld] {}, numHeld = 0;
    float lastPitch = -1.0f;
    int pitchWheel = 8192;
    bool sustainDown = false;
    uint32_t noteCounter = 0;

    double baseRate = 48000.0, ppq = 0.0, ppqStep = 0.0, lfoRunning[2] {};
    int rate = 1;   // voice samples per output sample in the block being rendered
    bool highQuality = false;
    std::vector<float> wide[2];   // the voices at twice the rate
    HalfBand down { 47 };
    SynthVoice::LfoClock lfoClock;
    float channelBend[16] {}, channelTimbre[16] {};
    int channelPressure[16] {};
};
