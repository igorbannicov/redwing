#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

// What the offline checks of the sample instruments share: counting failures, playing notes through a processor, WAVs
inline int failures = 0;

inline void expect (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    std::fflush (stdout);
    if (! ok)
        ++failures;
}

inline void writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::File& f)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
    if (auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

struct Note { double at, length; int key, vel; };

inline juce::AudioBuffer<float> render (juce::AudioProcessor& p, const std::vector<Note>& riff, double sr, double seconds)
{
    const int block = 512, total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    p.prepareToPlay (sr, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        juce::MidiBuffer midi;
        for (auto& note : riff)
        {
            const int on = (int) (note.at * sr), off = (int) ((note.at + note.length) * sr);
            if (on >= pos && on < pos + n)
                midi.addEvent (juce::MidiMessage::noteOn (1, note.key, (juce::uint8) note.vel), on - pos);
            if (off >= pos && off < pos + n)
                midi.addEvent (juce::MidiMessage::noteOff (1, note.key), off - pos);
        }
        juce::AudioBuffer<float> b (2, n);
        b.clear();
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

inline bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return false;
    return true;
}
