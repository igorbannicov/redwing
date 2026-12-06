#pragma once

#include "Effects.h"

// The latest output for the editor's scope, spectrum and level history. The audio thread writes, the editor's
// timers read the newest part; a torn read only spoils one frame of a picture.
struct OutputTap
{
    static constexpr int size = 1 << 15;          // mono samples, ~0.7 s at 48 kHz
    static constexpr int chunk = 256, numLevels = 1024;   // peak of every 256 samples, ~5 s at 48 kHz

    float samples[size] {};
    float levels[numLevels] {};
    std::atomic<int> written { 0 }, levelsWritten { 0 };
    std::atomic<double> sampleRate { 48000.0 };

    void push (const float* l, const float* r, int num)
    {
        auto w = written.load (std::memory_order_relaxed);
        for (int i = 0; i < num; ++i)
        {
            const auto x = (l[i] + r[i]) * 0.5f;
            samples[(w + i) & (size - 1)] = x;
            chunkPeak = std::max ({ chunkPeak, std::abs (l[i]), std::abs (r[i]) });
            if (++chunkFill == chunk)
            {
                const auto n = levelsWritten.load (std::memory_order_relaxed);
                levels[n % numLevels] = chunkPeak;
                levelsWritten.store (n + 1, std::memory_order_release);
                chunkPeak = 0.0f;
                chunkFill = 0;
            }
        }
        written.store (w + num, std::memory_order_release);
    }

    // The newest n samples (n <= size), oldest first
    void read (float* dest, int n) const
    {
        const auto w = written.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dest[i] = samples[(w - n + i) & (size - 1)];
    }

private:
    float chunkPeak = 0.0f;
    int chunkFill = 0;
};

// Song position from the host (or nothing, in the standalone app)
struct Transport
{
    bool hasTempo = false, playing = false;
    double bpm = 120.0, ppq = 0.0;
};

// Everything that makes sound: arp (MIDI) -> voices -> DIST -> GATE -> mod FX -> delay -> reverb -> EQ -> compressor ->
// master -> limiter.
// values[] holds every parameter in its own units (Pid order); the plugin fills it before each block.
class Engine
{
public:
    Engine();

    float values[Pid::count] {};

    void prepare (double sampleRate, int maxBlock);
    void process (float* left, float* right, int num, MidiList& midi, const Transport&);

    OutputTap tap;
    std::atomic<bool> tempoFromHost { false };    // the host sets the tempo, our Tempo is ignored
    std::atomic<int> arpPlayingStep { -1 };        // for the step grid, -1 = arp idle

    SynthVoices synth { values };
    const Controllers& getControllers() const { return synth.controllers; }
    double getSampleRate() const { return sampleRate; }

private:
    double sampleRate = 48000.0;
    Distortion distortion;
    TranceGate gate;
    ModFx modFx;
    FdnReverb reverb;
    Eq3 eq;
    Compressor compressor;
    Limiter limiter;
    float delayToneState[2] {};
    Arpeggiator arp;
    double internalPpq = 0.0;            // song position when the host gives none
    int lastVoiceMode = 0, lastArpOn = 0;
    std::vector<float> delayBuffer[2];
    int delayPos = 0;
    float delayTime = -1.0f, lastDelayMix = 0.0f, lastFeedback = 0.0f;   // in samples; glides on changes
    float masterGain = 1.0f, masterTarget = 1.0f, masterStep = 0.0f;
    int masterRamp = 0;
};
