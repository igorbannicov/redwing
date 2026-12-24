#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace daw
{
// A WAV writer on a new file (24 bit, or 16 bit, or 32 bit floating point), or nullptr. A file named .flac gets a FLAC writer: 16 or 24 bit
inline std::unique_ptr<juce::AudioFormatWriter> makeAudioWriter (const juce::File& file, double sampleRate, int numChannels, int bits = 24)
{
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return nullptr;
    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    const bool isFlac = file.hasFileExtension ("flac");
    if (isFlac)
        bits = juce::jmin (bits, 24);
    auto options = juce::AudioFormatWriterOptions{}.withSampleRate (sampleRate).withNumChannels (numChannels).withBitsPerSample (bits);
    if (bits == 32)
        options = options.withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    return isFlac ? flac.createWriterFor (stream, options) : wav.createWriterFor (stream, options);
}

// An audio file held in memory (float), with a peak table for drawing. Loaded on a background thread.
class Media
{
public:
    explicit Media (const juce::File& f) : file (f) {}
    ~Media() { loadedBytes -= bytes; }

    // All the audio is kept in memory as 32 bit floats. A file that would take the total over the budget is refused (tooBig)
    // instead of running the computer out of memory.
    static inline std::atomic<juce::int64> loadedBytes { 0 };
    static constexpr juce::int64 budgetBytes = 6ll * 1024 * 1024 * 1024;
    juce::int64 bytes = 0;
    std::atomic<bool> tooBig { false };

    void load (juce::AudioFormatManager& formats);

    // Draws the waveform of source samples [from, to) into the area, one pixel column at a time
    void draw (juce::Graphics& g, juce::Rectangle<int> area, double from, double to, float gain) const;

    const juce::File file;
    std::atomic<bool> ready { false };
    std::atomic<bool> failed { false };
    juce::AudioBuffer<float> data;
    double rate = 48000.0;
    juce::int64 length = 0;

    static constexpr int binSize = 64;

private:
    std::vector<float> binMin, binMax;
};

class MediaPool
{
public:
    MediaPool();
    ~MediaPool();

    // Lets go of the audio that nothing uses any more (what is not in used and not held by the engine or a window)
    void trim (const std::set<juce::String>& used);

    // Returns the media for a file and starts loading it on first use
    std::shared_ptr<Media> get (const juce::File& file);
    juce::AudioFormatManager& formatManager() { return formats; }

    std::function<void()> onLoaded;   // message thread

private:
    juce::AudioFormatManager formats;
    juce::ThreadPool pool { 2 };
    std::map<juce::String, std::shared_ptr<Media>> items;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
