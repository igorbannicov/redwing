#pragma once

#include "Model.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <string>
#include <vector>

namespace daw
{
// What the mix doctor measures on one signal (a track before its fader, or the master)
struct SignalMetrics
{
    static constexpr int numBands = 8;   // 20-60, 60-120, 120-250, 250-500, 500-2k, 2k-5k, 5k-10k, 10k-20k Hz
    bool silent = true;
    float peakDb = -120.0f;
    float lufs = -120.0f;           // integrated loudness (ITU-R BS.1770, gated); for a mono signal the one channel
    float crestDb = 0.0f;           // peak minus the loudest 400 ms block
    float correlation = 1.0f;       // left/right: +1 mono, 0 wide, -1 out of phase (1 for a mono signal)
    float dc = 0.0f;                // the average sample value
    int clippedRuns = 0;            // places where 3 or more samples in a row sit at full scale
    std::vector<float> clipTimes;   // where (seconds from the start), the first 200
    float share[numBands] {};       // the part of the energy (0..1) in each band
    static constexpr int numFine = 30;   // third-octave bands from 20 Hz to 20 kHz, for matching one spectrum to another
    float fine[numFine] {};         // the energy in each, in dB (arbitrary reference: only the shape counts)
    bool stereo = false;
};

SignalMetrics analyzeSignal (const juce::AudioBuffer<float>& audio, double sampleRate);

struct Finding
{
    enum class Severity { info, warning };
    // gain: change the track's fader by fixValue dB; masterGain: the master fader; eqCut: a bell on track fixTrack (fixFreq, fixValue dB, fixQ);
    // masterEq: the same on the master; markers: put markers at `times` (seconds from the start of the analysed part)
    enum class Fix { none, gain, masterGain, eqCut, masterEq, markers };
    Severity severity = Severity::info;
    int track = -1;                  // index into the analysed tracks, -1 for the master or the whole mix
    juce::String text;
    Fix fix = Fix::none;
    float fixValue = 0.0f;
    juce::String fixText;            // for the button, e.g. "Bass: -4.0 dB"
    int fixTrack = -1;
    float fixFreq = 1000.0f, fixQ = 1.0f;
    std::vector<float> times;
    juce::String markerName;
};

struct NamedSignal
{
    juce::String name;
    float faderDb = 0.0f;   // the track's fader, which the signal was measured before
    SignalMetrics metrics;
};

// Reads the measurements of the tracks and the master and writes what looks wrong, worst first
std::vector<Finding> diagnoseMix (const std::vector<NamedSignal>& tracks, const SignalMetrics& master);

// Where the faders should be (dB, one for each track, in the same order) to give the tracks a sensible balance of one mix at about
// -14 LUFS: low tracks as the reference, mid tracks a little above, bright ones below. Silent tracks keep their fader.
std::vector<float> autoBalance (const std::vector<NamedSignal>& tracks);

// What differs between the master and a reference song: its loudness and where the energy sits
std::vector<Finding> compareWithReference (const SignalMetrics& master, const SignalMetrics& reference);

const char* bandName (int band);
float fineCentre (int band);   // Hz

// The long-term spectrum as a curve of dB per third-octave band, with the average (40 Hz-14 kHz) taken out so that two songs of any
// loudness can be laid on top of each other
std::vector<float> spectrumCurve (const SignalMetrics&);

struct EqFit
{
    std::vector<EqBand> bands;   // bell filters that bring the mix's curve toward the reference's (up to 4, +-6 dB)
    float rmsBefore = 0.0f;      // the distance between the two curves (dB, rms over 40 Hz-14 kHz) now, and as the bells predict
    float rmsAfter = 0.0f;
};
EqFit fitEq (const SignalMetrics& mix, const SignalMetrics& reference);
float bandCentre (int band);
}
