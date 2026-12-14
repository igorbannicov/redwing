// Offline check of Piano: the SFZ reader on a made-up library, then every installed library and preset played through the processor
// (finite, level, which presets are silent), and with --download <id> a real download into a temporary folder. Writes one riff per
// library to <out dir>. Prints ALL OK.
//   PianoCheck [out dir] [--download id]
#include "SamplerCheck.h"

using namespace db;

namespace
{
// A blues piano riff in E
const std::vector<Note> riff = { { 0.0, 0.8, 52, 100 }, { 0.0, 0.8, 56, 90 }, { 0.0, 0.8, 59, 90 }, { 0.0, 0.8, 62, 90 },
                                 { 1.0, 0.4, 64, 95 }, { 1.5, 0.4, 67, 100 }, { 2.0, 0.4, 69, 100 }, { 2.5, 0.4, 67, 90 },
                                 { 3.0, 1.2, 76, 110 }, { 3.0, 1.2, 40, 100 } };

// A looped region keeps sounding while the key is held; the sustain pedal holds a released note until it comes up
void checkLoopAndPedal (const juce::File& dir)
{
    const auto lib = dir.getChildFile ("loop");
    lib.createDirectory();
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (lib.getChildFile ("sine.wav"));
        auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (16));
        juce::AudioBuffer<float> b (1, 4410);
        for (int i = 0; i < 4410; ++i)
            b.setSample (0, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 441.0f * (float) i / 44100.0f));
        w->writeFromAudioSampleBuffer (b, 0, 4410);
    }
    lib.getChildFile ("once.sfz").replaceWithText ("<region> sample=sine.wav pitch_keycenter=60 ampeg_release=0.05\n");
    lib.getChildFile ("loop.sfz").replaceWithText ("<region> sample=sine.wav pitch_keycenter=60 ampeg_release=0.05 loop_mode=loop_continuous loop_start=1000 loop_end=3000\n");
    const auto parsed = SfzParser::parse (lib.getChildFile ("loop.sfz"), lib);
    expect (parsed.regions.size() == 1 && parsed.regions[0].loopStart == 1000 && parsed.regions[0].loopEnd == 3000, "reader: loop_mode, loop_start, loop_end");

    const std::atomic<bool> noCancel { false };
    auto energy = [] (const std::vector<float>& v, double from, double to)
    {
        double e = 0.0;
        for (int i = (int) (from * 44100.0); i < (int) (to * 44100.0); ++i)
            e += (double) v[(size_t) i] * (double) v[(size_t) i];
        return std::sqrt (e / ((to - from) * 44100.0));
    };
    auto play = [&] (const char* preset, bool pedal)
    {
        auto bank = loadBank (lib.getChildFile (preset), lib, noCancel);
        Engine e;
        e.prepare (44100.0);
        e.setBank (bank.get());
        std::vector<float> l (44100 * 2, 0.0f), r (44100 * 2, 0.0f);
        if (pedal)
            e.sustain (true);
        e.noteOn (60, 100);
        e.render (l.data(), r.data(), 22050);
        e.noteOff (60);
        e.render (l.data() + 22050, r.data() + 22050, 22050);
        if (pedal)
            e.sustain (false);
        e.render (l.data() + 44100, r.data() + 44100, 44100);
        return l;
    };
    const auto once = play ("once.sfz", false), looped = play ("loop.sfz", false), held = play ("loop.sfz", true);
    expect (energy (once, 0.3, 0.5) < 0.001, "loop: a sample without a loop ends");
    expect (energy (looped, 0.3, 0.5) > 0.2, "loop: a looped sample goes on while the key is held");
    expect (energy (looped, 0.6, 1.0) < 0.001, "loop: and stops after the key is let go");
    expect (energy (held, 0.6, 1.0) > 0.2, "pedal: the note goes on after the key is let go");
    expect (energy (held, 1.3, 2.0) < 0.001, "pedal: and stops when the pedal comes up");
    float peak = 0.0f;
    for (auto v : looped)
        peak = std::max (peak, std::abs (v));
    expect (peak < 0.6f && peak > 0.05f, "loop: no spikes at the loop point (peak " + juce::String (peak, 2) + ")");
}
}

int main (int argc, char** argv)
{
    return runCheck (argc, argv, riff, "press Get samples in the plugin", checkLoopAndPedal);
}
