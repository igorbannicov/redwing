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

    // The spectrogram: the level (dB, -100..0 in 0..255) of log spaced bands, frame after frame. Made on a background thread when a
    // view asks for it (MediaPool::needSpectrogram).
    static constexpr int specBands = 192;
    static constexpr double specLowHz = 30.0;
    std::atomic<int> specState { 0 };   // 0 not asked for, 1 being made, 2 ready
    int specHop = 512;
    void computeSpectrogram();
    double bandHz (int band) const;   // the centre of a band
    double hzHeight (double hz) const;   // where a pitch sits in the picture, 0 at the bottom, 1 at the top; below 0 or above 1: out of it
    float bandDb (juce::int64 frame, int band) const;
    juce::int64 specFrames() const { return (juce::int64) spec.size() / specBands; }
    // Draws the spectrogram of source samples [from, to) into the area: time across, pitch up (log), level as colour
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<int> area, double from, double to, float gain) const;

    const juce::File file;
    std::atomic<bool> ready { false };
    std::atomic<bool> failed { false };
    juce::AudioBuffer<float> data;
    double rate = 48000.0;
    juce::int64 length = 0;

    static constexpr int binSize = 64;

private:
    std::vector<float> binMin, binMax;
    std::vector<juce::uint8> spec;
    double bandTop() const { return juce::jmin (20000.0, 0.98 * rate * 0.5); }
};

class MediaPool
{
public:
    MediaPool();
    ~MediaPool();

    // Lets go of the audio that nothing uses any more (what is not in used and not held by the engine or a window)
    void trim (const std::set<juce::String>& used);

    // The file has been written again: the next get() reads it anew
    void forget (const juce::File& file) { items.erase (file.getFullPathName()); }

    // Returns the media for a file and starts loading it on first use
    std::shared_ptr<Media> get (const juce::File& file);
    // Starts making the spectrogram of loaded media (once); onLoaded is called when it is done
    void needSpectrogram (const std::shared_ptr<Media>&);
    juce::AudioFormatManager& formatManager() { return formats; }

    std::function<void()> onLoaded;   // message thread

private:
    juce::AudioFormatManager formats;
    juce::ThreadPool pool { 2 };
    std::map<juce::String, std::shared_ptr<Media>> items;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
}
