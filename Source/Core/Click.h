#pragma once

#include "Model.h"

namespace daw
{
// The tempo changes as the audio thread reads them
struct TempoMapRT
{
    struct Seg
    {
        juce::int64 startSample = 0;
        double bpm = 120.0, startPpq = 0.0;   // quarter notes from the start of the project at the segment's start
        int num = 4, den = 4;
        int firstBeat = 0;              // of its bar
        juce::uint32 accents = 0;       // beats inside the bar that begin a group (bit 1: the second beat)
        double polyPpq = 0.0;           // where the bars of the second time signature are counted from
    };
    std::vector<Seg> segs;   // never empty
    double sampleRate = 48000.0;
    int polyNum = 0, polyDen = 4;       // the second time signature; polyNum 0: none
    juce::uint32 polyAccents = 0;       // its beats that begin a group
};

std::shared_ptr<TempoMapRT> makeTempoMap (const Project&, double sampleRate);

// The metronome's sound: one voice for each time signature, so that beats of both that fall together are both heard
class ClickVoice
{
public:
    explicit ClickVoice (bool secondSignature = false) : second (secondSignature) {}

    // Adds the clicks that begin in pos..pos+n, and the rest of one that rings on, to the outputs. sound: 0 beep, 1 short click.
    // map null: only what rings on
    void render (const TempoMapRT* map, juce::int64 pos, int n, int sound, bool accentBars, float gain, float* const* out, int numOut);

private:
    bool nextBeat (const TempoMapRT& map, juce::int64 pos, int n, int& offset, int& beatInBar, juce::uint32& accents) const;

    bool second;
    int left = 0, total = 0;
    float freq = 0.0f, rate = 48000.0f;
};
}
