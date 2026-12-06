#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

// Decay: a worn-record / broken-tape effect. One Engine per plugin instance, stereo, sample by sample.
//   1. tone (one-pole low pass), 2. wow and flutter (short modulated delay), 3. glitch events on the result, 4. vinyl noise added on top.
// Glitch events are decided once per beat from hash(seed, beat number), so the same seed always gives the same glitches at the same
// places of the song, wherever playback starts. Sync off: an internal 120 BPM clock that runs from the start of playback.
namespace decay
{
constexpr int numTypes = 5;
enum Kind { none = 0, stutter, reverse, crush, stop, gate };

inline const char* kindName (int k)
{
    static const char* names[] = { "", "Stutter", "Reverse", "Bit crush", "Tape stop", "Gate" };
    return names[k < 0 || k > numTypes ? 0 : k];
}

struct Params
{
    float vinyl = 0, crackle = 0, warp = 0, glitch = 0, chaos = 0.5f, wow = 0, tone = 1, mix = 1, levelDb = 0;
    int seed = 1;
    bool sync = true;
    bool on[numTypes] = { true, true, true, true, true };
};

inline uint32_t hash32 (uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
inline float u01 (uint32_t h) { return (float) (h >> 8) * (1.0f / 16777216.0f); }

class Engine
{
public:
    // what the editor shows
    std::atomic<int> eventCount { 0 }, lastKind { 0 }, lastBeats100 { 0 }, active { 0 }, warpCount { 0 }, warpActive { 0 };

    static constexpr double baseDelay = 0.004;   // seconds: the wow delay's centre, also the plugin's latency

    void prepare (double rate)
    {
        sr = rate;
        ringSize = (int) (rate * 5.0);
        holdMax = (int) (rate * 3.3);
        dlySize = (int) (rate * 0.35) + 16;
        for (int c = 0; c < 2; ++c)
        {
            ring[c].assign ((size_t) ringSize, 0.0f);
            hold[c].assign ((size_t) holdMax, 0.0f);
            dly[c].assign ((size_t) dlySize, 0.0f);
        }
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (ring[c].begin(), ring[c].end(), 0.0f);
            std::fill (dly[c].begin(), dly[c].end(), 0.0f);
            lp[c] = 0.0f;
            hissLp[c] = hissHp[c] = rumA[c] = rumB[c] = rustLp[c] = 0.0f;
            for (auto& b : busLp[c]) b = 0.0f;
        }
        rw = dw = 0;
        state = pendingKind = none;
        pendingDelay = 0;
        w = 0.0f;
        lastSlot = INT64_MIN;
        ownPpq = 0.0;
        phWow = phFlut = drift = 0.0f;
        revPhase = 0.0;
        for (auto& t : ticks) t.rem = 0;
        noiseState = 0x1234567u;
        level = 1.0f;
        active = 0;
        warpOn = false; warpPos = warpLen = 0; warpDepth = 0.0f; warpActive = 0;
    }

    int latency() const { return (int) std::lround (baseDelay * sr); }

    // in place; ppq0 is the host's quarter-note position of the first sample (when `host`)
    void process (float* l, float* r, int n, const Params& p, double ppq0, double bpm, bool host)
    {
        const bool useHost = host && p.sync;
        bpm = useHost ? std::clamp (bpm, 40.0, 240.0) : 120.0;
        const double spb = sr * 60.0 / bpm;
        const double ppqStep = bpm / 60.0 / sr;
        double ppq = useHost ? ppq0 : ownPpq;
        const double ownStep = 120.0 / 60.0 / sr;

        const float toneHz = 2500.0f * std::pow (8.0f, p.tone);
        const float lpCoef = p.tone >= 0.999f ? 1.0f : 1.0f - std::exp (-6.2831853f * toneHz / (float) sr);
        const float gainTarget = std::pow (10.0f, p.levelDb / 20.0f);
        const float wowAmt = p.wow;
        const float hissAmp = std::pow (p.vinyl, 1.5f) * 0.003f;
        const float rumAmp = std::pow (p.vinyl, 1.5f) * 0.6f;
        const float crk = p.crackle;
        const double tickRate = std::pow (crk, 1.5f) * 45.0 / sr;
        const double popRate = crk * 0.28 / sr;
        const float hpC = 1.0f - std::exp (-6.2831853f * 900.0f / (float) sr), lpC = 1.0f - std::exp (-6.2831853f * 14000.0f / (float) sr);
        const float rustAmp = std::pow (p.vinyl, 1.5f) * 0.12f;
        const float rustC = 1.0f - std::exp (-6.2831853f * 300.0f / (float) sr);
        const float busC = 1.0f - std::exp (-6.2831853f * 13000.0f / (float) sr);
        const float rumC = 1.0f - std::exp (-6.2831853f * 45.0f / (float) sr);
        const float driftC = 6.2831853f * 0.4f / (float) sr;

        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            float x[2];
            for (int c = 0; c < 2; ++c)
            {
                lp[c] += lpCoef * (ch[c][i] - lp[c]);
                x[c] = lp[c];
            }

            // wow and flutter
            phWow += 6.2831853f * 0.55f / (float) sr;  if (phWow > 6.2831853f) phWow -= 6.2831853f;
            phFlut += 6.2831853f * 5.9f / (float) sr;  if (phFlut > 6.2831853f) phFlut -= 6.2831853f;
            driftState += driftC * (noise() - driftState);
            drift = std::clamp (driftState * 60.0f, -1.0f, 1.0f);
            const float mod = wowAmt * (0.65f * std::sin (phWow) + 0.2f * std::sin (phFlut) + 0.15f * drift);
            const float delay = (float) (baseDelay * sr) * (1.0f + 0.85f * mod) + warpLag();
            float y[2];
            for (int c = 0; c < 2; ++c)
            {
                dly[c][(size_t) dw] = x[c];
                float rp = (float) dw - delay;
                if (rp < 0) rp += (float) dlySize;
                if (rp >= (float) dlySize) rp -= (float) dlySize;   // a tiny negative rp plus the size rounds up to the size
                const int i0 = (int) rp;
                const float fr = rp - (float) i0;
                const int i1 = i0 + 1 >= dlySize ? 0 : i0 + 1;
                y[c] = dly[c][(size_t) i0] * (1.0f - fr) + dly[c][(size_t) i1] * fr;
            }
            if (++dw >= dlySize) dw = 0;

            for (int c = 0; c < 2; ++c)
                ring[c][(size_t) rw] = y[c];
            if (++rw >= ringSize) rw = 0;

            // when does an event start
            const auto slot = (int64_t) std::floor (ppq);
            if (slot != lastSlot)
            {
                lastSlot = slot;
                decide (slot, p, spb);
                decideWarp (slot, p, spb);
            }
            if (warpOn && ++warpPos >= warpLen)
            {
                warpOn = false;
                warpActive = 0;
            }
            ppq += useHost ? ppqStep : ownStep;
            if (pendingKind != none && pendingDelay-- <= 0)
                startEvent (spb);

            float g[2] = { y[0], y[1] };
            if (state != none)
            {
                runEvent (y, g, spb);
                if (++evPos >= evLen)
                {
                    state = none;
                    active = 0;
                }
            }
            w += ((state != none ? 1.0f : 0.0f) - w) * 0.03f;
            float o[2];
            for (int c = 0; c < 2; ++c)
                o[c] = y[c] + w * p.mix * (g[c] - y[c]);

            // vinyl
            float v[2] = { 0, 0 };
            if (hissAmp > 0)
                for (int c = 0; c < 2; ++c)
                {
                    const float nn = noise();
                    hissHp[c] += hpC * (nn - hissHp[c]);
                    hissLp[c] += lpC * ((nn - hissHp[c]) - hissLp[c]);
                    rumA[c] += rumC * (noise() - rumA[c]);
                    rumB[c] += rumC * (rumA[c] - rumB[c]);
                    rustLp[c] += rustC * (noise() - rustLp[c]);
                    v[c] += hissLp[c] * hissAmp + rumB[c] * rumAmp * (1.0f + 0.4f * std::sin (revPhaseF())) + rustLp[c] * rustAmp;
                }
            if (crk > 0)
            {
                if (rand01() < tickRate)
                    addTick (false);
                if (rand01() < popRate)
                    addTick (true);
                revPhase += 1.0 / (sr * 1.8);
                if (revPhase >= 1.0)
                {
                    revPhase -= 1.0;
                    if (crk > 0.15f)
                        addTick (false, 0.05f * crk);
                }
                for (auto& t : ticks)
                {
                    if (t.rem <= 0) continue;
                    float s = t.pop ? std::sin (t.ph) * t.env : noise() * t.env;
                    t.ph += t.freq;
                    float th = t.pop ? std::sin (t.thPh) * t.thEnv * 0.5f : 0.0f;
                    t.thPh += 6.2831853f * 60.0f / (float) sr;
                    t.thEnv *= t.thDecay;
                    t.env *= t.decay;
                    --t.rem;
                    v[0] += (s * t.panL + th) * t.amp;
                    v[1] += (s * t.panR + th) * t.amp;
                }
            }
            level += (gainTarget - level) * 0.002f;
            for (int c = 0; c < 2; ++c)
            {
                // a worn record has almost nothing above ~10 kHz: roll the whole noise bus off
                for (auto& b : busLp[c])
                {
                    b += busC * (v[c] - b);
                    v[c] = b;
                }
                ch[c][i] = (o[c] + v[c]) * level;
            }
        }
        if (! useHost)
            ownPpq = ppq;
    }

private:
    struct Tick
    {
        float amp = 0, env = 0, decay = 0, ph = 0, freq = 0, thPh = 0, thEnv = 0, thDecay = 0, panL = 1, panR = 1;
        int rem = 0;
        bool pop = false;
    };

    float revPhaseF() const { return (float) (revPhase * 6.2831853); }
    uint32_t rnd() { noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5; return noiseState; }
    float rand01() { return (float) (rnd() >> 8) * (1.0f / 16777216.0f); }
    float noise() { return rand01() * 2.0f - 1.0f; }

    void addTick (bool pop, float fixedAmp = 0.0f)
    {
        for (auto& t : ticks)
            if (t.rem <= 0)
            {
                const float side = rand01();
                t.panL = 0.4f + 0.6f * side;
                t.panR = 0.4f + 0.6f * (1.0f - side);
                if (rnd() & 1) { t.panL = -t.panL; t.panR = -t.panR; }
                t.pop = pop;
                if (pop)
                {
                    t.amp = 0.03f + 0.17f * rand01();
                    t.freq = 6.2831853f * (900.0f + 1600.0f * rand01()) / (float) sr;
                    t.rem = (int) (sr * 0.009);
                    t.decay = std::exp (-1.0f / (float) (sr * 0.0009));
                    t.thEnv = 1.0f;
                    t.thDecay = std::exp (-1.0f / (float) (sr * 0.0052));
                }
                else
                {
                    const float e = -std::log (std::max (1e-4f, rand01()));
                    t.amp = fixedAmp > 0 ? fixedAmp : std::min (0.5f, 0.012f + 0.1f * std::pow (e, 1.5f));
                    const int len = 6 + (int) (rnd() % 40);
                    t.rem = len;
                    t.decay = std::exp (-4.0f / (float) len);
                    t.thEnv = 0; t.thDecay = 0;
                }
                t.env = 1.0f;
                t.ph = t.thPh = 0.0f;
                return;
            }
    }

    // a slowdown: the music falls behind (the wow delay grows, pitch drops), then catches up (pitch rises) and is back in time
    float warpLag() const
    {
        if (! warpOn)
            return 0.0f;
        const float u = (float) warpPos / (float) warpLen;
        if (u < 0.65f)
        {
            const float s = std::sin (1.5707963f * u / 0.65f);
            return warpDepth * s * s;
        }
        const float c = std::cos (1.5707963f * (u - 0.65f) / 0.35f);
        return warpDepth * c * c;
    }

    void decideWarp (int64_t slot, const Params& p, double spb)
    {
        if (p.warp <= 0.001f || warpOn)
            return;
        const uint32_t h = hash32 ((uint32_t) p.seed ^ 0xA5A5A5u, (uint32_t) slot);
        if (u01 (h) >= std::pow (p.warp, 1.5f) * 0.35f)
            return;
        static const float lens[] = { 0.2f, 0.3f, 0.45f };
        warpLen = std::clamp ((int) (lens[hash32 (h, 1) % 3] * spb), 1500, (int) (sr * 1.2));
        const float r = 0.1f + 0.25f * p.warp * (0.5f + 0.5f * u01 (hash32 (h, 2)));   // steepest slope of the slowdown: speed 1 - r
        warpDepth = r * 0.65f * (float) warpLen / 1.5707963f;
        warpPos = 0;
        warpOn = true;
        warpActive = 1;
        warpCount++;
    }

    void decide (int64_t slot, const Params& p, double spb)
    {
        if (p.glitch <= 0.001f || state != none || pendingKind != none)
            return;
        int enabled[numTypes], cnt = 0;
        for (int k = 0; k < numTypes; ++k)
            if (p.on[k]) enabled[cnt++] = k + 1;
        if (cnt == 0)
            return;
        const uint32_t h = hash32 ((uint32_t) p.seed, (uint32_t) slot);
        if (u01 (h) >= std::pow (p.glitch, 1.5f) * 0.6f)
            return;
        const uint32_t h2 = hash32 (h, 1), h3 = hash32 (h, 2), h4 = hash32 (h, 3);
        evSeed = hash32 (h, 4);
        pendingKind = enabled[h2 % (uint32_t) cnt];
        static const float durOpts[] = { 0.5f, 0.25f, 1.0f, 0.75f, 1.5f, 2.0f };
        const int k = 1 + (int) (p.chaos * 5.99f);
        evBeats = durOpts[h3 % (uint32_t) k];
        const float offset = p.chaos > 0.2f ? std::floor (u01 (h4) * p.chaos * 4.0f) * 0.25f : 0.0f;
        pendingDelay = (int) (offset * spb);
        evChaos = p.chaos;
    }

    void startEvent (double spb)
    {
        state = pendingKind;
        pendingKind = none;
        evLen = std::clamp ((int) (evBeats * spb), 256, holdMax - 8);
        evPos = 0;
        const uint32_t h6 = hash32 (evSeed, 7);
        auto back = [this] (int k) { int i = rw - 1 - k; while (i < 0) i += ringSize; return i; };
        switch (state)
        {
            case stutter:
            {
                static const float sl[] = { 0.25f, 0.125f, 0.5f, 1.0f / 6.0f };
                holdLen = std::clamp ((int) (sl[evSeed % (uint32_t) (1 + (int) (evChaos * 3.99f))] * spb), 96, holdMax - 8);
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < holdLen; ++k)
                        hold[c][(size_t) k] = ring[c][(size_t) back (holdLen - 1 - k)];
                stutterCrush = evChaos > 0.4f && u01 (h6) > 0.6f;
                break;
            }
            case reverse:
                holdLen = evLen;
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < holdLen; ++k)
                        hold[c][(size_t) k] = ring[c][(size_t) back (k)];
                break;
            case crush:
                bits = 3 + (int) (u01 (evSeed) * (1.0f + evChaos * 4.0f));
                down = 2 + (int) (u01 (h6) * (4.0f + evChaos * 20.0f));
                downCount = 0;
                break;
            case stop:
                rposF = (double) back (0);
                break;
            case gate:
                pattern = (int) (evSeed & 0xFF);
                if (pattern == 0xFF) pattern ^= 0x24;
                gateGain = 1.0f;
                break;
            default: break;
        }
        eventCount++;
        lastKind = state;
        lastBeats100 = (int) std::lround (evBeats * 100.0f);
        active = 1;
    }

    void runEvent (const float* y, float* g, double spb)
    {
        const float t = (float) evPos / (float) evLen;
        switch (state)
        {
            case stutter:
            {
                const int pos = evPos % holdLen;
                const float f = std::min ({ 1.0f, (float) (pos + 1) / 24.0f, (float) (holdLen - pos) / 24.0f });
                for (int c = 0; c < 2; ++c)
                {
                    g[c] = hold[c][(size_t) pos] * f;
                    if (stutterCrush) g[c] = std::round (g[c] * 32.0f) / 32.0f;
                }
                break;
            }
            case reverse:
            {
                const float f = std::min (1.0f, std::min ((float) (evPos + 1) / 128.0f, (float) (evLen - evPos) / 400.0f));
                for (int c = 0; c < 2; ++c)
                    g[c] = hold[c][(size_t) evPos] * f;
                break;
            }
            case crush:
            {
                const float q = (float) (1 << (bits - 1));
                if (downCount++ % down == 0)
                    for (int c = 0; c < 2; ++c)
                        held[c] = std::round (y[c] * q) / q;
                for (int c = 0; c < 2; ++c) g[c] = held[c];
                break;
            }
            case stop:
            {
                const float speed = std::pow (1.0f - t, 1.5f);
                rposF += speed;
                double rp = rposF;
                while (rp >= ringSize) rp -= ringSize;
                const int i0 = (int) rp;
                const float fr = (float) (rp - i0);
                const int i1 = i0 + 1 >= ringSize ? 0 : i0 + 1;
                const float f = std::sqrt (std::max (0.0f, 1.0f - t));
                for (int c = 0; c < 2; ++c)
                    g[c] = (ring[c][(size_t) i0] * (1.0f - fr) + ring[c][(size_t) i1] * fr) * f;
                break;
            }
            case gate:
            {
                const int step = (int) (std::fmod ((double) evPos, spb) / (spb / 8.0)) & 7;
                gateGain += ((((pattern >> step) & 1) ? 1.0f : 0.0f) - gateGain) * 0.03f;
                for (int c = 0; c < 2; ++c) g[c] = y[c] * gateGain;
                break;
            }
            default: break;
        }
    }

    double sr = 48000.0;
    int ringSize = 1, holdMax = 1, dlySize = 1, rw = 0, dw = 0;
    std::vector<float> ring[2], hold[2], dly[2];
    float lp[2] {}, held[2] {};
    float phWow = 0, phFlut = 0, driftState = 0, drift = 0, w = 0, level = 1.0f;
    int64_t lastSlot = INT64_MIN;
    double ownPpq = 0.0, revPhase = 0.0, rposF = 0.0;

    int state = none, pendingKind = none, pendingDelay = 0, evLen = 0, evPos = 0, holdLen = 1, bits = 6, down = 4, downCount = 0, pattern = 0;
    float evBeats = 0.5f, evChaos = 0.5f, gateGain = 1.0f;
    uint32_t evSeed = 0, noiseState = 0x1234567u;
    bool stutterCrush = false, warpOn = false;
    int warpPos = 0, warpLen = 0;
    float warpDepth = 0.0f;

    float hissLp[2] {}, hissHp[2] {}, rumA[2] {}, rumB[2] {}, rustLp[2] {}, busLp[2][2] {};
    Tick ticks[24];
};
}
