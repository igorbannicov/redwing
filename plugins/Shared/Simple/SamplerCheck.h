#pragma once

#include "SamplerProcessor.h"
#include <cstdio>

namespace db
{
// The offline check of a sampler: the SFZ reader on a made-up library, then every installed library and preset played
// through the processor. Each plugin's Check.cpp brings its riff, and checks of its own if it has any.
int failures = 0;

void expect (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    std::fflush (stdout);
    if (! ok)
        ++failures;
}

void waitReady (SamplerProcessor& p)
{
    while (p.status() == SamplerProcessor::Status::loading)
        juce::Thread::sleep (50);
}

void writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::File& f)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
    if (auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

struct Note { double at, length; int key, vel; };

juce::AudioBuffer<float> render (SamplerProcessor& p, const std::vector<Note>& riff, double sr, double seconds)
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

bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return false;
    return true;
}

void checkReader (const juce::File& dir)
{
    // a tiny library: defines, an include, inheritance, random ranges, a controller condition, a keyswitch and a release trigger
    dir.getChildFile ("Samples").createDirectory();
    for (auto name : { "a.wav", "b.wav", "c.wav", "d.wav" })
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (dir.getChildFile ("Samples").getChildFile (name));
        auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (16));
        juce::AudioBuffer<float> b (1, 4410);
        b.clear();
        w->writeFromAudioSampleBuffer (b, 0, 4410);
    }
    dir.getChildFile ("map.sfz").replaceWithText ("<group> lokey=$LOW hikey=$LOW pitch_keycenter=$LOW\n<region> sample=Samples\\a.wav hirand=0.5\n<region> sample=Samples/b.wav lorand=0.5\n");
    dir.getChildFile ("t.sfz").replaceWithText (
        "// comment\n#define $LOW c2\n<control>\ndefault_path=\nset_cc7=90\n<global>\nvolume=-3 /* inline */\nsw_lokey=24 sw_hikey=26 sw_default=24\n"
        "<master> locc7=100\n<group> lokey=40 hikey=40\n<region> sample=Samples/c.wav\n"
        "<master> hicc7=100\n#include \"map.sfz\"\n<group> sw_last=25 key=e3 trigger=release rt_decay=5\n<region> sample=Samples/d.wav\n"
        "<region> sample=Samples/missing.wav\n");
    auto p = SfzParser::parse (dir.getChildFile ("t.sfz"), dir);
    expect (p.regions.size() == 3, "reader: 3 regions (the controller-excluded one and the missing sample are dropped), got " + juce::String (p.regions.size()));
    if (p.regions.size() == 3)
    {
        expect (p.regions[0].lokey == 36 && p.regions[0].keycenter == 36 && p.regions[0].hirand == 0.5f, "reader: $define and group inheritance");
        expect (p.regions[1].lorand == 0.5f && p.regions[1].volumeDb == -3.0f, "reader: random range and global volume");
        expect (p.regions[2].trigger == Region::release && p.regions[2].lokey == 52 && p.regions[2].swLast == 25 && p.regions[2].rtDecay == 5.0f, "reader: release trigger, key, sw_last");
    }
    expect (p.missing == 1 && p.swLokey == 24 && p.swHikey == 26 && p.swDefault == 24, "reader: missing count and keyswitch range");
    // a preset must not read outside its library: a path out of the folder, an absolute one and an #include out of it are refused
    auto lib = dir.getChildFile ("lib");
    lib.createDirectory();
    const auto absolute = dir.getChildFile ("Samples").getChildFile ("a.wav").getFullPathName();
    lib.getChildFile ("t2.sfz").replaceWithText ("<region> sample=../Samples/a.wav\n<region> sample=" + absolute + "\n#include \"../map.sfz\"\n");
    auto q = SfzParser::parse (lib.getChildFile ("t2.sfz"), lib);
    expect (q.regions.empty() && q.missing == 2, "reader: paths and includes outside the library folder are refused, got " + juce::String (q.regions.size()) + " regions");
    expect (sfzKey ("c4") == 60 && sfzKey ("f#3") == 54 && sfzKey ("c-1") == 0 && sfzKey ("48") == 48 && sfzKey ("bb2") == 46, "reader: key names");
}

int runCheck (int argc, char** argv, const std::vector<Note>& riff, const char* installHint, void (*extra) (const juce::File&) = nullptr)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::File outDir = juce::File::getCurrentWorkingDirectory();
    juce::String downloadId;
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--download" && i + 1 < argc)
            downloadId = argv[++i];
        else
            outDir = juce::File (argv[i]);
    }
    outDir.createDirectory();
    const double sr = 48000.0;

    auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String (spec::name).toLowerCase() + "-check");
    scratch.deleteRecursively();
    checkReader (scratch);
    if (extra != nullptr)
        extra (scratch);

    if (downloadId.isNotEmpty())
    {
        const CatalogEntry* entry = nullptr;
        for (auto& e : catalog())
            if (downloadId == e.id)
                entry = &e;
        expect (entry != nullptr, "download: " + downloadId + " is in the catalog");
        if (entry != nullptr)
        {
            auto root = scratch.getChildFile ("downloaded");
            Downloader d;
            d.start (root, *entry);
            while (d.busy())
                juce::Thread::sleep (200);
            expect (d.lastError().isEmpty(), "download: no error " + d.lastError());
            auto libs = scanLibraries (root);
            expect (libs.size() == 1 && libs[0].id == downloadId && ! libs[0].presets.empty(), "download: unpacked and found with " + juce::String (libs.empty() ? 0 : (int) libs[0].presets.size()) + " presets");
            expect (! root.getChildFile ("." + downloadId + ".zip").exists() && ! root.getChildFile ("." + downloadId + ".part").exists(), "download: no leftovers");
        }
    }

    SamplerProcessor p;
    waitReady (p);
    const auto libs = p.libraries();
    std::printf ("libraries folder %s: %d libraries\n", p.librariesRoot().getFullPathName().toRawUTF8(), (int) libs.size());
    expect (! libs.empty(), juce::String ("at least one library is installed (") + installHint + ")");

    for (auto& lib : libs)
    {
        int audible = 0;
        for (auto& preset : lib.presets)
        {
            const auto rel = preset.file.getRelativePathFrom (p.librariesRoot().getChildFile (lib.id)).replace ("\\", "/");
            p.select (lib.id, rel);
            waitReady (p);
            auto audio = render (p, riff, sr, 4.5);
            const float peak = audio.getMagnitude (0, audio.getNumSamples());
            const juce::String name = lib.id + " / " + preset.name;
            const bool ok = p.status() == SamplerProcessor::Status::ready && finite (audio) && peak <= 1.0f;
            expect (ok, name + ": " + juce::String (p.loadedMegabytes()) + " MB, " + juce::String (p.missingSamples()) + " missing, peak "
                            + (peak > 0.0f ? juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB" : juce::String ("silent")));
            if (peak > 0.01f)
            {
                ++audible;
                auto f = outDir.getChildFile (lib.id + ".wav");
                if (! f.exists())
                    writeWav (audio, sr, f);
            }
        }
        expect (audible > 0, lib.id + ": at least one preset plays the riff (" + juce::String (audible) + " of " + juce::String ((int) lib.presets.size()) + ")");
    }

    // The choice survives a state round trip
    if (! libs.empty())
    {
        p.select (libs.back().id, {});
        juce::MemoryBlock state;
        p.getStateInformation (state);
        p.select (libs.front().id, {});
        p.setStateInformation (state.getData(), (int) state.getSize());
        expect (p.selectedLibrary() == libs.back().id, "state round trip keeps the library");
    }

    std::printf (failures == 0 ? "\nALL OK\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
}
