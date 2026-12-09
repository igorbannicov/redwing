#pragma once
// A reference track: a finished song loaded from a file, resampled to the host's rate and played in a loop instead of
// the master. Loading happens off the audio thread; the audio thread only ever try-locks.
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>
#include "Loudness.h"

namespace mst
{
class Reference
{
public:
    static constexpr double maxSeconds = 20 * 60;

    bool load(const juce::File& f, double sampleRate)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate < 8000.0 || reader->sampleRate > 384000.0   // a header can claim anything
            || (double) reader->lengthInSamples > maxSeconds * reader->sampleRate)
            return false;

        const int inLen = (int) reader->lengthInSamples;
        juce::AudioBuffer<float> in(2, inLen);
        reader->read(&in, 0, inLen, 0, true, true);   // a mono file fills both channels

        juce::AudioBuffer<float> out;
        const double ratio = reader->sampleRate / sampleRate;
        if (std::abs(ratio - 1.0) < 1e-9)
            out = std::move(in);
        else
        {
            out.setSize(2, std::max(1, (int) ((double) inLen / ratio)));
            for (int c = 0; c < 2; ++c)
            {
                juce::WindowedSincInterpolator resampler;
                resampler.process(ratio, in.getReadPointer(c), out.getWritePointer(c), out.getNumSamples(), inLen, 0);
            }
        }

        LoudnessMeter meter;
        meter.prepare(sampleRate);
        meter.process(out.getReadPointer(0), out.getReadPointer(1), out.getNumSamples());

        const juce::SpinLock::ScopedLockType sl(lock);
        loudness = meter.integrated();
        peak = out.getMagnitude(0, out.getNumSamples());
        data = std::move(out);
        rate = sampleRate;
        file = f;
        pos = 0;
        len = data.getNumSamples();
        return true;
    }

    // audio thread: replaces the block with the reference at the given loudness (as far as its peaks allow), or silence
    void play(float* l, float* r, int n, float targetLufs)
    {
        const juce::SpinLock::ScopedTryLockType sl(lock);
        const int total = sl.isLocked() ? data.getNumSamples() : 0;
        if (total == 0)
        {
            std::fill(l, l + n, 0.f);
            std::fill(r, r + n, 0.f);
            return;
        }

        float g = 1.f;
        if (targetLufs > -150.f && loudness > -150.f)
            g = std::pow(10.f, (targetLufs - loudness) / 20.f);
        if (peak > 0.f)
            g = std::min(g, std::max(1.f, 1.f / peak));

        int p = pos.load() % total;
        for (int i = 0; i < n; ++i)
        {
            l[i] = data.getSample(0, p) * g;
            r[i] = data.getSample(1, p) * g;
            if (++p == total) p = 0;
        }
        pos = p;
    }

    // message thread
    // a copy of the loudest stretch of the track, for the assistant to compare with
    void loudestPart(double seconds, std::vector<float>& l, std::vector<float>& r)
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        const int total = data.getNumSamples(), want = std::min(total, (int) (seconds * rate)), step = std::max(1, (int) rate);
        int best = 0;
        float bestRms = -1.f;
        for (int at = 0; at + want <= total && want > 0; at += step)
        {
            const float e = data.getRMSLevel(0, at, want) + data.getRMSLevel(1, at, want);
            if (e > bestRms) { bestRms = e; best = at; }
        }
        l.assign(data.getReadPointer(0) + best, data.getReadPointer(0) + best + want);
        r.assign(data.getReadPointer(1) + best, data.getReadPointer(1) + best + want);
    }

    juce::File getFile() const { return file; }
    double sampleRate() const { return rate; }
    bool loaded() const { return len.load() > 0; }
    double position() const { return len > 0 ? (double) pos.load() / len.load() : 0.0; }   // 0..1
    void seek(double fraction) { pos = (int) (std::clamp(fraction, 0.0, 0.999) * len.load()); }

private:
    juce::SpinLock lock;
    juce::AudioBuffer<float> data;
    juce::File file;
    double rate = 0;
    float loudness = lufsFloor, peak = 0.f;
    std::atomic<int> pos { 0 }, len { 0 };
};
}
