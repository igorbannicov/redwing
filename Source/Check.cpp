#include "Check.h"
#include "Api/Api.h"
#include "Core/AudioToMidi.h"
#include "Core/Chords.h"
#include "Core/Engine.h"
#include "Core/Glue.h"
#include "Core/GraphRunner.h"
#include "Core/MixAnalysis.h"
#include "Core/Gpif.h"
#include "Core/Notation.h"
#include "Core/TroubleSpot.h"
#include "Ui/Shortcuts.h"
#include "Ui/Theme.h"
#include "Ui/Timeline.h"
#include "Core/Mp3.h"
#include "Core/StemSeparation.h"
#include "Core/Stretch.h"
#include "Core/TempoDetect.h"
#include "Core/PitchTrack.h"
#include "Core/PluginScan.h"

#include <thread>

namespace daw
{
namespace
{
struct Reporter
{
    juce::String log;
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        log << (ok ? "ok    " : "FAIL  ") << what << "\n";
        if (! ok)
            ++failures;
    }
};

// Writes a mono sine wave file
juce::File makeSine (const juce::File& folder, double rate, double seconds, double freq, float amp, const juce::String& name = "sine.wav")
{
    folder.createDirectory();
    auto file = folder.getChildFile (name);
    file.deleteFile();
    auto writer = makeAudioWriter (file, rate, 1);
    juce::AudioBuffer<float> b (1, (int) (rate * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (0, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / rate));
    writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return file;
}

struct Rendered
{
    juce::AudioBuffer<float> data;
    double rate = 48000.0;

    float peak (int ch, double from, double to) const
    {
        const int a = juce::jmax (0, (int) (from * rate)), b = juce::jmin (data.getNumSamples(), (int) (to * rate));
        return b > a ? data.getMagnitude (ch, a, b - a) : 0.0f;
    }

    int zeroCrossings (double from, double to) const
    {
        const int a = (int) (from * rate), b = (int) (to * rate);
        int n = 0;
        auto* p = data.getReadPointer (0);
        for (int i = a + 1; i < b; ++i)
            if ((p[i - 1] < 0.0f) != (p[i] < 0.0f))
                ++n;
        return n;
    }
};

bool read (const juce::File& f, juce::AudioFormatManager& fm, Rendered& out)
{
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr)
        return false;
    out.rate = r->sampleRate;
    out.data.setSize (2, (int) r->lengthInSamples);
    r->read (&out.data, 0, (int) r->lengthInSamples, 0, true, true);
    return true;
}

bool waitForMedia (MediaPool& pool, const juce::File& file)
{
    auto m = pool.get (file);
    for (int i = 0; i < 500 && ! m->ready && ! m->failed; ++i)
        juce::Thread::sleep (10);
    return m->ready;
}

// One HTTP POST to the remote control; the whole answer (head and body)
juce::String httpPost (int port, const juce::String& token, const juce::String& body, const juce::String& host = {})
{
    juce::StreamingSocket s;
    if (! s.connect ("127.0.0.1", port, 5000))
        return "connect failed";
    const auto request = "POST /call HTTP/1.1\r\nHost: " + (host.isNotEmpty() ? host : "127.0.0.1:" + juce::String (port)) + "\r\n"
                         + (token.isNotEmpty() ? "Authorization: Bearer " + token + "\r\n" : juce::String())
                         + "Content-Type: application/json\r\nContent-Length: " + juce::String ((int) body.getNumBytesAsUTF8())
                         + "\r\nConnection: close\r\n\r\n" + body;
    s.write (request.toRawUTF8(), (int) request.getNumBytesAsUTF8());
    juce::MemoryBlock in;
    char buffer[4096];
    while (s.waitUntilReady (true, 20000))
    {
        const int n = s.read (buffer, (int) sizeof (buffer), false);
        if (n <= 0)
            break;
        in.append (buffer, (size_t) n);
    }
    return juce::String::fromUTF8 ((const char*) in.getData(), (int) in.getSize());
}
}

// An audio device that is only a piece of cable: what the engine sends out comes back on the inputs a while later
class LoopDevice : public juce::AudioIODevice, private juce::Thread
{
public:
    LoopDevice (juce::AudioIODeviceCallback& c, int delaySamples) : AudioIODevice ("Loop", "Loop"), Thread ("Loop device"), callback (c), delay (delaySamples)
    {
        callback.audioDeviceAboutToStart (this);
        startThread();
    }

    ~LoopDevice() override
    {
        stopThread (3000);
        callback.audioDeviceStopped();
    }

    juce::StringArray getOutputChannelNames() override { return { "1", "2", "3", "4" }; }
    juce::StringArray getInputChannelNames() override { return { "1", "2", "3", "4" }; }
    juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
    int getDefaultBufferSize() override { return 512; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
    void close() override {}
    bool isOpen() override { return true; }
    void start (juce::AudioIODeviceCallback*) override {}
    void stop() override {}
    bool isPlaying() override { return true; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 512; }
    double getCurrentSampleRate() override { return 48000.0; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return 15; }
    juce::BigInteger getActiveInputChannels() const override { return 15; }
    int getOutputLatencyInSamples() override { return 100; }
    int getInputLatencyInSamples() override { return 156; }

private:
    void run() override
    {
        juce::AudioBuffer<float> in (4, 512), out (4, 512), line (4, delay + 512);   // line: what is on its way
        line.clear();
        while (! threadShouldExit())
        {
            for (int ch = 0; ch < 4; ++ch)
                in.copyFrom (ch, 0, line, ch, 0, 512);
            callback.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 4, out.getArrayOfWritePointers(), 4, 512, {});
            for (int ch = 0; ch < 4; ++ch)
            {
                auto* l = line.getWritePointer (ch);
                std::copy (l + 512, l + delay + 512, l);
                std::copy (out.getReadPointer (ch), out.getReadPointer (ch) + 512, l + delay);
            }
            sleep (2);   // about five times as fast as a real one
        }
    }

    juce::AudioIODeviceCallback& callback;
    int delay;
};

int runChecks (const juce::File& logFile)
{
    Reporter rep;
    const auto work = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DawCheck");
    work.deleteRecursively();

    juce::AudioPluginFormatManager plugins;
    MediaPool pool;
    Project project;
    project.reset (work);
    Engine engine (project, plugins, pool);

    const auto sine = makeSine (work.getChildFile ("Media"), 44100.0, 2.0, 1000.0, 0.5f);   // 44.1 kHz on purpose: the engine runs at 48 kHz
    rep.check (waitForMedia (pool, sine), "media loads");

    auto& a = project.addTrack();
    Clip c;
    c.file = sine;
    c.name = "sine";
    c.start = 1.0;
    c.length = 1.0;
    c.offset = 0.5;
    a.clips.push_back (c);
    project.sendClips();

    Rendered r;
    const auto out = work.getChildFile ("out.wav");
    auto res = engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    rep.check (res.ok && read (out, pool.formatManager(), r), "render writes a file");
    rep.check (std::abs (r.data.getNumSamples() - 3 * 48000) <= 512, "render length is 3 s");
    rep.check (r.peak (0, 0.0, 0.99) < 1.0e-4f, "silent before the clip");
    rep.check (r.peak (0, 2.01, 2.99) < 1.0e-4f, "silent after the clip");
    rep.check (std::abs (r.peak (0, 1.1, 1.9) - 0.5f) < 0.02f, "clip plays at unity gain (peak " + juce::String (r.peak (0, 1.1, 1.9), 3) + ")");
    rep.check (r.peak (0, 1.1, 1.9) == r.peak (1, 1.1, 1.9), "mono clip is centred");
    const int zc = r.zeroCrossings (1.2, 1.7);
    rep.check (std::abs (zc - 1000) <= 4, "resampled 44.1 kHz file keeps its pitch (" + juce::String (zc) + " crossings in 0.5 s)");
    rep.check (r.peak (0, 1.0, 1.0005) < 0.2f, "clip starts with a fade-in");

    {   // safety fuse: a track past the limit is muted before anything of it gets out; renders are not touched
        float peak = 0.0f;
        auto play = [&]
        {
            juce::AudioBuffer<float> out (2, 512);
            engine.setPosition (1.2);
            engine.togglePlay();
            engine.audioDeviceIOCallbackWithContext (nullptr, 0, out.getArrayOfWritePointers(), 2, 512, {});
            engine.togglePlay();
            peak = out.getMagnitude (0, 512);
        };
        engine.setFuse (true, -12.0f);   // the clip plays at -6 dB
        play();
        engine.pollFuses();
        rep.check (peak == 0.0f && a.mute, "safety fuse: a loud track is silent at once and gets muted");
        engine.renderToFile (out, 0.0, 3.0, 0.0, {});
        read (out, pool.formatManager(), r);
        a.mute = false;
        project.sendMix();
        engine.renderToFile (out, 0.0, 3.0, 0.0, {});
        read (out, pool.formatManager(), r);
        rep.check (std::abs (r.peak (0, 1.1, 1.9) - 0.5f) < 0.02f, "safety fuse: a render is not muted");
        engine.setFuse (false, 0.0f);
        play();
        rep.check (peak > 0.1f && ! a.mute, "safety fuse: off lets the track through");
    }

    {   // a clip pulled out past the end of its file repeats the file (loop source)
        auto& b = project.addTrack();
        const auto bId = b.id;
        Clip looped;
        looped.file = sine;
        looped.start = 0.0;
        looped.offset = 1.5;   // 0.5 s of the 2 s file are left
        looped.length = 0.9;
        b.clips.push_back (looped);
        project.sendClips();
        engine.renderToFile (out, 0.0, 3.0, 0.0, {});
        read (out, pool.formatManager(), r);
        rep.check (r.peak (0, 0.6, 0.85) < 1.0e-4f, "a clip longer than its file is silent past the end of the file");
        project.tracks.back()->clips.back().loopLength = 2.0;
        project.sendClips();
        engine.renderToFile (out, 0.0, 3.0, 0.0, {});
        read (out, pool.formatManager(), r);
        rep.check (std::abs (r.peak (0, 0.6, 0.85) - 0.5f) < 0.02f, "with loopLength the file starts again past its end");
        {   // the repeat is seamless: no sample is dropped where the file starts again. A steady file shows a dropped sample as a 0
            const auto dcFile = work.getChildFile ("Media").getChildFile ("dc.wav");
            {
                auto writer = makeAudioWriter (dcFile, 44100.0, 1);
                juce::AudioBuffer<float> dc (1, 44100);
                dc.clear();
                for (int i = 0; i < dc.getNumSamples(); ++i)
                    dc.setSample (0, i, 0.5f);
                writer->writeFromAudioSampleBuffer (dc, 0, dc.getNumSamples());
            }
            waitForMedia (pool, dcFile);
            auto& d = project.addTrack();
            const auto dId = d.id;
            Clip steady;
            steady.file = dcFile;
            steady.offset = 0.5;   // the file starts again at 0.5 s
            steady.length = 0.9;
            steady.loopLength = 1.0;
            d.clips.push_back (steady);
            project.sendClips();
            engine.renderToFile (out, 0.0, 1.0, 0.0, {});
            Rendered looped2;
            read (out, pool.formatManager(), looped2);
            int zeros = 0;
            for (int i = (int) (0.05 * looped2.rate); i < (int) (0.85 * looped2.rate); ++i)
                zeros += looped2.data.getSample (0, i) == 0.0f ? 1 : 0;
            rep.check (zeros == 0, "a looped clip drops no sample where the file starts again (" + juce::String (zeros) + " samples missing)");
            project.removeTrack (dId);
        }
        project.removeTrack (bId);

        Clip pattern;   // MIDI: the notes of the first bar repeat to fill the clip, and bakeLoop makes them real
        pattern.type = Clip::Type::midi;
        pattern.length = 4.0;
        pattern.loopLength = 1.0;
        pattern.notes = { { 0.0, 0.25, 36, 100 }, { 0.5, 0.25, 38, 100 } };
        pattern.cc = { { 0.25, 1, 64 } };
        rep.check (pattern.repeatedNotes().size() == 6 && pattern.repeatedCc().size() == 3 && std::abs (pattern.repeatedNotes().back().start - 3.5) < 1.0e-9,
                   "a looping MIDI clip repeats its notes and controllers to its end");
        pattern.bakeLoop();
        rep.check (pattern.notes.size() == 8 && pattern.cc.size() == 4 && pattern.loopLength == 0.0 && pattern.repeatedNotes().empty(), "bakeLoop turns the repeats into notes");
        project.sendClips();
    }

    // render options: part of the project, other sample rates and bit depths
    for (auto [rate, bits] : { std::pair<double, int> { 96000.0, 16 }, { 44100.0, 32 } })
    {
        const auto file = work.getChildFile ("fmt-" + juce::String (bits) + ".wav");
        const auto part = engine.renderToFile (file, 1.0, 2.0, 0.0, {}, { rate, bits });
        std::unique_ptr<juce::AudioFormatReader> reader (pool.formatManager().createReaderFor (file));
        rep.check (part.ok && reader != nullptr && std::abs (reader->sampleRate - rate) < 1.0 && (int) reader->bitsPerSample == bits
                       && std::abs ((double) reader->lengthInSamples - rate) <= 600.0,
                   "render of 1 s at " + juce::String (rate) + " Hz, " + juce::String (bits) + " bit");
    }

    // FLAC: the same samples as the WAV of the same depth, in a smaller file; 32 bit becomes 24
    for (int bits : { 24, 32 })
    {
        const auto wavFile = work.getChildFile ("flac-ref.wav"), flacFile = work.getChildFile ("out.flac");
        engine.renderToFile (wavFile, 0.0, 3.0, 0.0, {}, { 48000.0, 24 });
        const auto done = engine.renderToFile (flacFile, 0.0, 3.0, 0.0, {}, { 48000.0, bits });
        std::unique_ptr<juce::AudioFormatReader> a24 (pool.formatManager().createReaderFor (wavFile)), b (pool.formatManager().createReaderFor (flacFile));
        bool same = done.ok && a24 != nullptr && b != nullptr && b->getFormatName().containsIgnoreCase ("flac") && b->bitsPerSample == 24
                    && b->numChannels == 2 && b->lengthInSamples == a24->lengthInSamples;
        if (same)
        {
            const int n = (int) b->lengthInSamples;
            juce::AudioBuffer<float> x (2, n), y (2, n);
            a24->read (&x, 0, n, 0, true, true);
            b->read (&y, 0, n, 0, true, true);
            same = x.getMagnitude (0, n) > 0.1f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n && same; ++i)
                    same = std::abs (x.getSample (ch, i) - y.getSample (ch, i)) < 1.0e-7f;
        }
        rep.check (same && flacFile.getSize() < wavFile.getSize(), "flac render (" + juce::String (bits) + " bit asked) has the samples of the 24 bit wav");
    }
    {
        const auto file = work.getChildFile ("out16.flac");
        const auto done = engine.renderToFile (file, 0.0, 1.0, 0.0, {}, { 44100.0, 16 });
        std::unique_ptr<juce::AudioFormatReader> reader (pool.formatManager().createReaderFor (file));
        rep.check (done.ok && reader != nullptr && reader->bitsPerSample == 16 && std::abs (reader->sampleRate - 44100.0) < 1.0, "flac render at 44.1 kHz, 16 bit");
    }

    a.volumeDb = -6.0f;
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (std::abs (r.peak (0, 1.1, 1.9) - 0.25f) < 0.02f, "volume -6 dB halves the level");

    a.volumeDb = 0.0f;
    a.pan = -1.0f;
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (r.peak (0, 1.1, 1.9) > 0.45f && r.peak (1, 1.1, 1.9) < 1.0e-4f, "pan left silences the right channel");

    a.pan = 0.0f;
    a.eq = { { 1000.0f, -12.0f, 1.0f } };
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (std::abs (r.peak (0, 1.3, 1.9) - 0.5f * 0.251f) < 0.02f, "a -12 dB bell at 1 kHz cuts a 1 kHz tone to a quarter (peak " + juce::String (r.peak (0, 1.3, 1.9), 3) + ")");
    a.eq.clear();
    project.sendMix();

    // undo of the mix values, when the checkpoint asks for them
    project.checkpoint (false, true);
    a.volumeDb = -9.0f;
    a.eq = { { 500.0f, -3.0f, 1.0f } };
    project.masterDb = -3.0f;
    project.sendMix();
    project.undo();
    rep.check (a.volumeDb == 0.0f && a.eq.empty() && project.masterDb == 0.0f, "undo brings back the faders and EQ cuts of a mix checkpoint");
    project.redo();
    rep.check (a.volumeDb == -9.0f && project.masterDb == -3.0f, "redo does it again");
    project.undo();

    a.mute = true;
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (r.peak (0, 0.0, 3.0) < 1.0e-4f, "mute silences the track");

    a.mute = false;
    auto& b = project.addTrack();
    Clip c2 = c;
    c2.id = juce::Uuid();
    c2.start = 0.0;
    b.clips.push_back (c2);
    project.sendClips();
    b.solo = true;
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (r.peak (0, 0.1, 0.9) > 0.45f && r.peak (0, 1.1, 1.9) < 1.0e-4f, "solo plays only the soloed track");

    b.solo = false;
    project.sendMix();
    engine.renderToFile (out, 0.0, 3.0, 0.0, {});
    read (out, pool.formatManager(), r);
    rep.check (r.peak (0, 0.1, 0.9) > 0.45f && r.peak (0, 1.1, 1.9) > 0.45f, "both tracks play without solo");

    // undo and redo of a routing checkpoint: output, sends and the master's own sends
    {
        const auto outBefore = a.out.kind;
        const auto sendsBefore = a.sends.size();
        const auto masterBefore = project.masterSends.size();
        project.checkpoint (false, false, false, true);
        a.out = {};
        a.out.kind = outBefore == Output::Kind::none ? Output::Kind::master : Output::Kind::none;
        Send extra;
        extra.to = Send::To::master;
        a.sends.push_back (extra);
        Send onDevice;
        onDevice.to = Send::To::hardware;
        project.masterSends.push_back (onDevice);
        project.sendStructure();
        rep.check (project.undo() && a.out.kind == outBefore && a.sends.size() == sendsBefore && project.masterSends.size() == masterBefore,
                   "undo brings back the output, the sends and the master's sends");
        rep.check (project.redo() && a.out.kind != outBefore && a.sends.size() == sendsBefore + 1 && project.masterSends.size() == masterBefore + 1,
                   "and redo puts them again");
        project.undo();
    }

    // several recording inputs on one track: saved with the session and part of the routing undo
    {
        project.checkpoint (false, false, false, true);
        a.moreInputs = { { 2, false }, { 4, true } };
        project.save();
        Project again;
        again.load (project.projectFile());
        rep.check (again.tracks[0]->moreInputs.size() == 2 && again.tracks[0]->moreInputs[0].channel == 2 && ! again.tracks[0]->moreInputs[0].stereo
                       && again.tracks[0]->moreInputs[1].channel == 4 && again.tracks[0]->moreInputs[1].stereo,
                   "further recording inputs of a track save and load");
        rep.check (project.undo() && a.moreInputs.empty(), "undo takes the further inputs away");
        rep.check (project.redo() && a.moreInputs.size() == 2, "and redo brings them back");
        project.undo();
    }

    {   // the master plays on a track, and several inputs of a track are summed into the take and the monitor
        const auto dir = work.getChildFile ("MasterFeed");
        Project p2;
        dir.createDirectory();
        p2.reset (dir);
        Engine e2 (p2, plugins, pool);
        const auto srcId = p2.addTrack().id, monId = p2.addTrack().id, busId = p2.addTrack().id;
        auto& src = *p2.findTrack (srcId);
        src.clips.push_back (c);
        p2.sendClips();
        const auto file = dir.getChildFile ("feed.wav");
        auto level = [&]
        {
            p2.sendStructure();
            const bool written = e2.renderToFile (file, 0.0, 3.0, 0.0, {}).ok && read (file, pool.formatManager(), r);
            return written ? r.peak (0, 1.1, 1.9) : -1.0f;
        };
        Send feed;
        feed.dest = monId;
        rep.check (p2.feedFromMaster (feed) && p2.findTrack (monId)->out.kind == Output::Kind::none && std::abs (level() - 0.5f) < 0.02f,
                   "the master plays on a track, which is taken off the master");
        rep.check (! p2.canRoute (monId, Project::masterTrackId()) && ! p2.routeOutput (monId, juce::Uuid::null()) && ! p2.feedFromMaster (feed),
                   "that track cannot go back into the master, and the cable is not doubled");
        p2.findTrack (monId)->out.kind = Output::Kind::hardware;
        rep.check (std::abs (level() - 1.0f) < 0.02f, "the track fed by the master plays on its own output");
        src.solo = true;
        p2.sendMix();
        rep.check (std::abs (level() - 1.0f) < 0.02f, "soloing a track keeps the master's feed audible");
        src.solo = false;
        p2.sendMix();
        src.out.kind = Output::Kind::track;
        src.out.track = busId;
        Send other;
        other.dest = srcId;
        rep.check (! p2.canFeedFromMaster (srcId, false), "a track that plays into the master through a bus cannot be fed by it");
        src.out = {};
        p2.findTrack (monId)->out = {};   // as when a bus is deleted and its tracks fall back to the master
        rep.check (std::abs (level() - 0.5f) < 0.02f, "a master feed that would loop stays silent");
        p2.findTrack (monId)->out.kind = Output::Kind::none;
        p2.save();
        Project again;
        again.load (p2.projectFile());
        rep.check (again.masterSends.size() == 1 && again.masterSends[0].to == Send::To::track && again.masterSends[0].dest == monId,
                   "a master send to a track saves and loads");
        p2.removeTrack (monId);
        rep.check (p2.masterSends.empty() && p2.undo() && p2.masterSends.size() == 1, "deleting the track takes the master send along, undo brings both back");

        // recording and monitoring of three inputs on one track, fed straight into the audio callback
        p2.masterSends.clear();
        p2.removeTrack (monId);
        p2.removeTrack (busId);
        auto& in = *p2.findTrack (srcId);
        in.clips.clear();
        in.armed = true;
        in.inputChannel = 0;
        in.moreInputs = { { 2, false }, { 2, true } };   // a mono one and the pair 3 + 4
        p2.monitor = true;
        p2.countInBars = 0;
        p2.sendStructure();
        p2.sendClips();
        p2.sendMix();
        e2.setPosition (0.0);

        const float levels[4] = { 0.05f, 0.9f, 0.1f, 0.2f };
        juce::AudioBuffer<float> input (4, 512), output (2, 512);
        for (int ch = 0; ch < 4; ++ch)
            juce::FloatVectorOperations::fill (input.getWritePointer (ch), levels[ch], 512);
        const bool started = e2.startRecording();
        for (int i = 0; i < 20; ++i)
            e2.audioDeviceIOCallbackWithContext (input.getArrayOfReadPointers(), 4, output.getArrayOfWritePointers(), 2, 512, {});
        const float heardL = output.getSample (0, 511), heardR = output.getSample (1, 511);
        e2.stop();
        // left: in 1 + in 3 + in 3; right: in 1 + in 3 + in 4
        const float wantL = 0.05f + 0.1f + 0.1f, wantR = 0.05f + 0.1f + 0.2f;
        rep.check (std::abs (heardL - wantL) < 0.005f && std::abs (heardR - wantR) < 0.005f,
                   "the monitor sums the inputs of a track (" + juce::String (heardL, 3) + " / " + juce::String (heardR, 3) + ")");
        const bool took = started && in.clips.size() == 1 && read (in.clips[0].file, pool.formatManager(), r) && r.data.getNumSamples() == 20 * 512;
        rep.check (took && std::abs (r.data.getSample (0, 5000) - wantL) < 0.005f && std::abs (r.data.getSample (1, 5000) - wantR) < 0.005f,
                   "and so does the recorded take");

        // punch in/out: only the stretch 0.05 s .. 0.10 s is recorded, it replaces what was under it, the rest of the old take stays
        const double sr2 = e2.getSampleRate();
        p2.punchOn = true;
        p2.punchStart = 0.05;
        p2.punchEnd = 0.10;
        e2.setPosition (0.0);
        const bool punchStarted = e2.startRecording();
        for (int i = 0; i < (int) std::ceil (0.3 * sr2 / 512.0); ++i)
            e2.audioDeviceIOCallbackWithContext (input.getArrayOfReadPointers(), 4, output.getArrayOfWritePointers(), 2, 512, {});
        e2.stop();
        p2.punchOn = false;
        std::vector<const Clip*> pieces;
        for (auto& c : in.clips)
            pieces.push_back (&c);
        std::sort (pieces.begin(), pieces.end(), [] (auto* x, auto* y) { return x->start < y->start; });
        const bool three = punchStarted && pieces.size() == 3;
        rep.check (three && std::abs (pieces[0]->end() - 0.05) < 0.002 && std::abs (pieces[1]->start - 0.05) < 0.002 && std::abs (pieces[1]->length - 0.05) < 0.002
                       && std::abs (pieces[2]->start - 0.10) < 0.002,
                   "a punch records only between its in and out and cuts the old take round it");
        rep.check (three && read (pieces[1]->file, pool.formatManager(), r) && std::abs (r.data.getNumSamples() - 0.05 * sr2) < sr2 * 0.002
                       && std::abs (r.data.getSample (0, 500) - wantL) < 0.005f,
                   "the punched piece holds the input");
    }

    // routing: through a bus, sends (post and pre fader), solo, device outputs, save/load, deleting the bus
    {
        auto& bus = project.addTrack();
        const auto busId = bus.id;
        b.mute = true;   // only track a plays: 0.5 from 1 s to 2 s
        auto render = [&]
        {
            engine.renderToFile (out, 0.0, 3.0, 0.0, {});
            read (out, pool.formatManager(), r);
            return r.peak (0, 1.1, 1.9);
        };
        auto near = [] (float v, float want) { return std::abs (v - want) < 0.02f; };

        a.out.kind = Output::Kind::track;
        a.out.track = busId;
        bus.volumeDb = -6.0f;
        project.sendStructure();
        rep.check (near (render(), 0.25f), "a track plays through a bus (bus fader -6 dB halves it)");
        rep.check (! project.canRoute (busId, a.id) && project.canRoute (a.id, busId), "a routing loop is refused");

        bus.volumeDb = 0.0f;
        a.out = {};
        Send send;
        send.dest = busId;
        send.db = -6.0f;
        a.sends.push_back (send);
        project.sendStructure();
        rep.check (near (render(), 0.75f), "post-fader send adds the bus to the direct sound");
        a.volumeDb = -6.0f;
        project.sendMix();
        rep.check (near (render(), 0.375f), "post-fader send follows the track fader");
        a.sends[0].preFader = true;
        project.sendStructure();
        rep.check (near (render(), 0.5f), "pre-fader send ignores the track fader");
        a.sends[0].mute = true;
        project.sendMix();
        rep.check (near (render(), 0.25f), "a muted send is silent");
        a.sends[0].mute = false;
        a.volumeDb = 0.0f;
        project.sendMix();

        project.save();
        Project again;
        again.load (project.projectFile());
        rep.check (again.tracks[0]->sends.size() == 1 && again.tracks[0]->sends[0].dest == busId && again.tracks[0]->sends[0].preFader
                       && std::abs (again.tracks[0]->sends[0].db + 6.0f) < 1.0e-4f,
                   "sends save and load");

        a.sends.clear();
        a.out.kind = Output::Kind::track;
        a.out.track = busId;
        a.solo = true;
        project.sendStructure();
        rep.check (near (render(), 0.5f), "soloing a track keeps the bus it plays through audible");
        a.solo = false;
        project.sendMix();

        engine.setNumOutputs (4);
        a.out = {};
        a.out.kind = Output::Kind::hardware;
        a.out.channel = 2;
        project.sendStructure();
        rep.check (render() < 1.0e-4f, "a track on another device output is not in the master mix");
        project.masterOut = 2;
        project.sendStructure();
        rep.check (near (render(), 0.5f), "the master can play on another device output pair");
        a.out = {};
        project.sendStructure();
        rep.check (near (render(), 0.5f), "the master mix is rendered from its own channels");

        // more routes: sends to device outputs (stereo, mono), no main output, the master on a second pair.
        // The render writes the master's own pair, so the master is moved to the pair that is looked at.
        auto pairPeak = [&] (int ch)
        {
            engine.renderToFile (out, 0.0, 3.0, 0.0, {});
            read (out, pool.formatManager(), r);
            return r.peak (ch, 1.1, 1.9);
        };
        project.masterOut = 0;
        a.out.kind = Output::Kind::none;
        Send hw;
        hw.to = Send::To::hardware;
        hw.toChannel = 2;
        a.sends.push_back (hw);
        project.sendStructure();
        rep.check (pairPeak (0) < 1.0e-4f && pairPeak (1) < 1.0e-4f, "a send to device outputs 3+4 is not in the master mix");
        project.masterOut = 2;
        project.sendStructure();
        rep.check (near (pairPeak (0), 0.5f) && near (pairPeak (1), 0.5f), "a send plays on device outputs while the main output is none");
        a.sends[0].mono = 1;
        a.sends[0].toChannel = 3;
        project.sendStructure();
        rep.check (pairPeak (0) < 1.0e-4f && near (pairPeak (1), 0.5f), "a mono send plays on one device output");
        project.save();
        {
            Project again;
            again.load (project.projectFile());
            rep.check (again.tracks[0]->out.kind == Output::Kind::none && again.tracks[0]->sends.size() == 1
                           && again.tracks[0]->sends[0].to == Send::To::hardware && again.tracks[0]->sends[0].toChannel == 3 && again.tracks[0]->sends[0].mono == 1,
                       "a send to a device output saves and loads");
        }
        a.sends.clear();
        a.out = {};
        Send ms;
        ms.to = Send::To::hardware;
        ms.toChannel = 2;
        project.masterSends.push_back (ms);
        project.sendStructure();
        rep.check (near (pairPeak (0), 1.0f), "the master also plays through a send of its own (summed here with the main output)");
        project.masterSends.clear();
        project.masterOut = 2;
        project.sendStructure();

        a.out.kind = Output::Kind::track;
        a.out.track = busId;
        project.masterOut = 0;
        engine.setNumOutputs (2);
        project.removeTrack (busId);
        rep.check (a.out.kind == Output::Kind::master, "deleting a bus sends its tracks back to the master");
        b.mute = false;
        project.sendMix();

        // folders: tracks inside play through the folder, can be hidden, solo with it, and move up when it is deleted
        auto& folder = project.addTrack();
        const auto folderId = folder.id;
        project.setFolder (b.id, folderId);
        rep.check (project.tracks.size() == 3 && project.tracks[1]->id == folderId && project.tracks[2]->id == b.id
                       && b.parent == folderId && b.out.kind == Output::Kind::track && b.out.track == folderId,
                   "a track moved into a folder follows it and plays through it");
        rep.check (project.isFolder (folderId) && project.depth (b) == 1 && ! project.isFolder (b.id), "folder and depth are known");
        folder.volumeDb = -6.0f;
        project.sendMix();
        render();
        rep.check (near (r.peak (0, 0.1, 0.9), 0.25f) && near (r.peak (0, 1.1, 1.9), 0.5f), "the folder fader scales the tracks inside, not the others");
        folder.solo = true;
        folder.volumeDb = 0.0f;
        project.sendMix();
        render();
        rep.check (near (r.peak (0, 0.1, 0.9), 0.5f) && r.peak (0, 1.1, 1.9) < 1.0e-4f, "soloing a folder solos the tracks inside it");
        folder.solo = false;
        project.sendMix();
        folder.collapsed = true;
        rep.check (project.visibleCount() == 2 && project.visibleRow (2) == -1 && project.visibleRow (1) == 1 && project.trackAtRow (1) == 1,
                   "a closed folder hides the tracks inside");
        folder.collapsed = false;
        project.save();
        Project again2;
        again2.load (project.projectFile());
        rep.check (again2.tracks.size() == 3 && again2.tracks[2]->parent == folderId, "folders save and load");
        project.removeTrack (folderId);
        rep.check (project.tracks.size() == 2 && project.tracks[1]->id == b.id && b.parent.isNull() && b.out.kind == Output::Kind::master,
                   "deleting a folder moves the tracks inside it up");

        {
            const auto x = project.addTrack().id, y = project.addTrack().id;
            PluginSlot first, second;
            first.desc.name = "first";
            second.desc.name = "second";
            project.findTrack (x)->plugins = { first, second };
            Envelope env;
            env.target = "plugin:" + first.id.toString() + ":0";
            project.findTrack (x)->envelopes.push_back (env);
            engine.movePlugin (x, first.id, y, -1, false);
            auto* tx = project.findTrack (x);
            auto* ty = project.findTrack (y);
            rep.check (tx->plugins.size() == 1 && ty->plugins.size() == 1 && ty->plugins[0].id == first.id && tx->envelopes.empty() && ty->envelopes.size() == 1,
                       "a plugin moves to another track with its envelopes");
            engine.movePlugin (x, second.id, y, 0, true);
            rep.check (tx->plugins.size() == 1 && ty->plugins.size() == 2 && ty->plugins[0].desc.name == "second" && ty->plugins[0].id != second.id,
                       "a copied plugin is a new one at the place it was dropped");
            engine.movePlugin (y, first.id, y, 0, false);
            rep.check (ty->plugins[0].id == first.id, "a plugin can be dragged up its own chain");
            engine.moveChain (y, x, false);
            rep.check (ty->plugins.empty() && tx->plugins.size() == 3 && tx->envelopes.size() == 1, "the FX button carries the whole chain");
            rep.check (project.undo() && project.findTrack (y)->plugins.size() == 2 && project.findTrack (x)->plugins.size() == 1 && project.findTrack (y)->envelopes.size() == 1,
                       "and one undo brings it back");
            rep.check (project.redo() && project.findTrack (x)->plugins.size() == 3 && project.findTrack (y)->plugins.empty(), "and redo moves it again");
            project.undo();
            for (int i = 0; i < 3; ++i)
                project.undo();
            project.removeTrack (x);
            project.removeTrack (y);
        }

        const auto before = project.tracks.size();
        auto& kit = project.addDrumKit();
        rep.check (project.tracks.size() == before + 9 && project.isFolder (kit.id) && project.tracks.back()->name == "Overhead R"
                       && project.tracks.back()->out.track == kit.id && project.tracks.back()->pan > 0.0f,
                   "a drum kit is a folder with eight tracks playing through it");
        rep.check (project.undo() && project.tracks.size() == before, "undo removes the whole drum kit at once");
        const auto kitId = project.addDrumKit().id;
        project.removeTrack (kitId, true);
        rep.check (project.tracks.size() == before, "deleting a folder with its tracks removes them all");
        rep.check (project.undo() && project.tracks.size() == before + 9, "and one undo brings them back");
        project.undo();
        auto& fed = project.addOutputTrack (a.id, 2, "Out 3");
        const auto fedId = fed.id;
        rep.check (fed.fedBy == a.id && fed.fedBus == 2 && ! project.canRoute (fedId, a.id), "a track for an instrument output cannot feed back");
        project.undo();
        project.checkpoint();
        project.addSend (a.id, b.id);
        rep.check (project.setOutputFeed (b.id, a.id, 1) && b.fedBy == a.id && a.sends.empty() && ! project.setOutputFeed (a.id, b.id, 1),
                   "an existing track takes an instrument output in place of the send, without a loop");
        project.undo();
        project.undo();
        project.checkpoint();
        project.setFolder (b.id, a.id);
        rep.check (project.undo() && b.parent.isNull() && b.out.kind == Output::Kind::master, "undo takes a track out of the folder it was moved into");

        // what drag and drop does: place a track next to another, into a folder, and route by dropping
        auto& c3 = project.addTrack();
        const auto c3Id = c3.id;
        project.moveBeside (c3Id, a.id, false);
        rep.check (project.tracks[0]->id == c3Id && project.tracks[1]->id == a.id, "a track can be dropped before another");
        project.moveBeside (c3Id, b.id, true);
        rep.check (project.tracks[1]->id == b.id && project.tracks[2]->id == c3Id, "a track can be dropped after another");
        project.setFolder (c3Id, a.id);
        project.moveBeside (b.id, c3Id, false);
        rep.check (project.tracks[0]->id == a.id && project.tracks[1]->id == b.id && project.tracks[2]->id == c3Id
                       && b.parent == a.id && c3.parent == a.id,
                   "dropping beside a track in a folder puts the track in that folder");
        project.moveBeside (a.id, c3Id, true);
        rep.check (project.tracks[0]->id == a.id && a.parent.isNull(), "a folder cannot be dropped into itself");
        project.setFolder (b.id, juce::Uuid::null());
        project.removeTrack (c3Id);
        rep.check (project.tracks.size() == 2 && project.tracks[0]->id == a.id && b.parent.isNull() && b.out.kind == Output::Kind::master,
                   "dropping out of a folder returns the track to the master");

        rep.check (project.addSend (a.id, b.id) && ! project.addSend (a.id, b.id) && ! project.addSend (b.id, a.id),
                   "dropping a send: made once, and not when it would loop");
        a.sends.clear();
        rep.check (project.routeOutput (a.id, b.id) && a.out.track == b.id && ! project.routeOutput (b.id, a.id)
                       && project.routeOutput (a.id, juce::Uuid::null()) && a.out.kind == Output::Kind::master,
                   "dropping an output: to a track, refused when it would loop, and to the master");

        // a damaged project file must not break the track list
        auto damaged = project.toVar();
        auto* list = damaged["tracks"].getArray();
        list->getReference (0).getDynamicObject()->setProperty ("parent", b.id.toString());
        list->getReference (1).getDynamicObject()->setProperty ("parent", a.id.toString());
        Project loopy;
        rep.check (loopy.fromVar (damaged) && loopy.tracks.size() == 2 && loopy.depth (*loopy.tracks[0]) + loopy.depth (*loopy.tracks[1]) <= 1,
                   "a folder loop in a project file is broken on load");
        list->getReference (0).getDynamicObject()->setProperty ("parent", juce::Uuid().toString());
        list->getReference (1).getDynamicObject()->setProperty ("parent", a.id.toString());
        Project orphan;
        rep.check (orphan.fromVar (damaged) && orphan.tracks.size() == 2 && orphan.tracks[0]->parent.isNull() && orphan.tracks[1]->parent == a.id,
                   "a missing folder in a project file is dropped on load");
    }

    // undo restores the arrangement
    project.checkpoint();
    a.clips.clear();
    project.sendClips();
    rep.check (project.undo() && a.clips.size() == 1, "undo brings the clip back");
    rep.check (project.redo() && a.clips.empty(), "redo removes it again");
    project.undo();

    // deleting a track can be undone: it comes back in place with its clips and settings
    {
        a.volumeDb = -3.0f;
        a.pan = 0.25f;
        project.sendMix();
        const auto victim = a.id;
        const auto count = project.tracks.size();
        const auto clipCount = a.clips.size();
        project.removeTrack (victim);
        rep.check (project.tracks.size() == count - 1 && project.findTrack (victim) == nullptr, "a track can be deleted");
        rep.check (project.undo() && project.tracks.size() == count && project.tracks[0]->id == victim, "undo brings the deleted track back in place");
        auto* back = project.findTrack (victim);
        rep.check (back != nullptr && back->clips.size() == clipCount && back->volumeDb == -3.0f && back->pan == 0.25f,
                   "the restored track keeps its clips, volume and pan");
        rep.check (project.redo() && project.findTrack (victim) == nullptr, "redo deletes it again");
        project.undo();
        project.tracks[0]->volumeDb = 0.0f;
        project.tracks[0]->pan = 0.0f;
        project.sendMix();

        const auto before = project.tracks.size();
        project.addTrack();
        rep.check (project.undo() && project.tracks.size() == before, "undo removes a track that was just added");
    }

    // takes of a clip survive a round trip
    project.tracks[0]->clips[0].takes.push_back ({ sine, 0.25, { { 0.5, 0.75 } } });
    project.tracks[0]->clips[0].stretch = { { 0.9, 1.0 }, { 1.2, 1.5 } };
    // save and load
    project.save();
    Project loaded;
    rep.check (loaded.load (project.projectFile()) && loaded.tracks.size() == 2 && loaded.tracks[0]->clips.size() == 1
                   && std::abs (loaded.tracks[0]->clips[0].offset - 0.5) < 1.0e-9,
               "project saves and loads");
    rep.check (loaded.tracks[0]->clips[0].takes.size() == 1 && loaded.tracks[0]->clips[0].takes[0].file == sine
                   && std::abs (loaded.tracks[0]->clips[0].takes[0].offset - 0.25) < 1.0e-9
                   && loaded.tracks[0]->clips[0].takes[0].stretch.size() == 1 && loaded.tracks[0]->clips[0].stretch.size() == 2
                   && std::abs (loaded.tracks[0]->clips[0].stretch[1].pos - 1.5) < 1.0e-9,
               "takes and stretch markers of a clip save and load");
    project.tracks[0]->clips[0].stretch.clear();   // the sound is rendered later by the app, not by this check

    {
        Project steps;
        Project::undoDepth = 3;
        for (int i = 0; i < 6; ++i)
            steps.checkpoint();
        int undone = 0;
        while (steps.undo())
            ++undone;
        Project::undoDepth = 100;
        rep.check (undone == 3, "the undo depth is the one chosen in the options");
    }
    Project::backupIntervalSeconds = 0.0;   // every save makes a backup in this test
    // MIDI clip survives a round trip
    auto& m = project.addTrack();
    Clip mc;
    mc.type = Clip::Type::midi;
    mc.start = 0.0;
    mc.length = 2.0;
    mc.notes.push_back ({ 0.5, 0.25, 64, 90 });
    m.clips.push_back (mc);
    project.save();
    Project loaded2;
    loaded2.load (project.projectFile());
    rep.check (loaded2.tracks.size() == 3 && loaded2.tracks[2]->clips.size() == 1 && loaded2.tracks[2]->clips[0].notes.size() == 1
                   && loaded2.tracks[2]->clips[0].notes[0].note == 64,
               "MIDI clip saves and loads");
    m.clips[0].cc = { { 0.5, 1, 100 }, { 1.0, CcEvent::pitchBend, 12000 } };
    project.save();
    Project loaded3;
    loaded3.load (project.projectFile());
    rep.check (loaded3.tracks[2]->clips[0].cc.size() == 2 && loaded3.tracks[2]->clips[0].cc[1].controller == CcEvent::pitchBend
                   && loaded3.tracks[2]->clips[0].cc[1].value == 12000 && loaded3.tracks[2]->clips[0].notes.size() == 1,
               "MIDI controllers and pitch bend save and load");
    m.clips[0].cc.clear();
    project.save();

    // an unsaved session lives in /tmp; Save as and Rename take the media along
    {
        const auto oldRoot = Project::sessionsRoot();
        Project::sessionsRoot() = work.getChildFile ("Named");
        Project p;
        rep.check (p.isUntitled(), "a new session is unsaved, under " + Project::unsavedRoot().getFullPathName());
        const auto temp = p.folder;
        p.mediaFolder().createDirectory();
        const auto wav = p.mediaFolder().getChildFile ("a.wav");
        wav.replaceWithText ("x");
        Clip clip;
        clip.file = wav;
        p.addTrack().clips.push_back (clip);
        p.checkpoint();
        const auto song = Project::sessionsRoot().getChildFile ("Song");
        auto follows = [&] (const juce::File& dir)
        {
            Project again;
            return p.folder == dir && p.tracks[0]->clips[0].file == dir.getChildFile ("Media/a.wav")
                && again.load (p.projectFile()) && again.tracks[0]->clips[0].file.existsAsFile();
        };
        rep.check (p.saveAs (song) && ! p.isUntitled() && follows (song), "save as moves the media paths");
        rep.check (p.rename ("Other") && follows (Project::sessionsRoot().getChildFile ("Other")), "renaming keeps the media");
        rep.check (p.undo() && p.tracks[0]->clips[0].file.existsAsFile(), "undo after renaming still finds the media");
        Project taken;
        rep.check (! taken.saveAs (p.folder), "save as refuses a folder with something in it");
        temp.deleteRecursively();
        Project::sessionsRoot() = oldRoot;
    }

    // one-file package with the media inside
    {
        const auto oldRoot = Project::sessionsRoot();
        Project::sessionsRoot() = work.getChildFile ("Unpacked");
        const auto pkg = work.getChildFile ("pack.redwingz");
        const auto error = project.savePackage (pkg);
        const auto unpacked = Project::unpackPackage (pkg);
        Project fromPackage;
        rep.check (error.isEmpty() && unpacked.existsAsFile() && fromPackage.load (unpacked) && fromPackage.tracks.size() == project.tracks.size()
                       && fromPackage.tracks[0]->clips[0].file.existsAsFile() && fromPackage.tracks[0]->clips[0].file.isAChildOf (unpacked.getParentDirectory()),
                   "a package unpacks into a session with its media");
        Project::sessionsRoot() = oldRoot;
    }
    const auto backups = work.getChildFile ("Backups").findChildFiles (juce::File::findFiles, false, "*.redwing");
    rep.check (! backups.isEmpty(), "saving keeps backups of the previous session file (" + juce::String (backups.size()) + ")");
    if (! backups.isEmpty())
    {
        Project fromBackup;
        rep.check (fromBackup.load (backups[0]) && fromBackup.folder == work && ! fromBackup.tracks.empty(), "a backup opens into its own session folder");
    }

    // Plugin scan and VST3 hosting: scan our plugins' builds, load its Compressor on a track and render through it
    plugins.addFormat (new juce::VST3PluginFormat());
    juce::KnownPluginList known;
    engine.setKnownPlugins (&known);
    juce::StringArray failed;
    // Redwing is built into Builds/, the plugins into Builds/VST3
    const auto ours = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("VST3");
    if (! ours.isDirectory())
        rep.log << "skip  no plugin build found, scanning and hosting not checked\n";
    else
    {
        const int added = scanForPlugins (plugins, known, { ours.getFullPathName() }, work.getChildFile ("pedal.txt"), {}, failed);
        rep.check (added > 5, "plugin scan finds the VST3 plugins in a folder (" + juce::String (added) + " found, " + juce::String (failed.size()) + " failed)");

        juce::PluginDescription compressor;
        for (auto& d : known.getTypes())
            if (d.name == "Compressor")
                compressor = d;
        rep.check (compressor.name == "Compressor", "scan result contains the Compressor");

        project.undo();
        auto& hostTrack = *project.tracks[0];
        hostTrack.volumeDb = 0.0f;
        hostTrack.mute = false;
        project.tracks[1]->mute = true;
        project.sendMix();
        engine.addPlugin (hostTrack.id, compressor);
        for (int i = 0; i < 300 && engine.getPluginInstance (hostTrack.plugins[0].id) == nullptr; ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        auto* instance = engine.getPluginInstance (hostTrack.plugins[0].id);
        rep.check (instance != nullptr, "VST3 loads: " + compressor.name);
        if (instance != nullptr)
        {
            engine.renderToFile (out, 0.0, 3.0, 0.0, {});
            read (out, pool.formatManager(), r);
            rep.check (r.peak (0, 1.1, 1.9) > 0.01f, "audio passes through the plugin (peak " + juce::String (r.peak (0, 1.1, 1.9), 3) + ")");
            engine.syncPluginStates();
            rep.check (hostTrack.plugins[0].state.getSize() > 0, "plugin state is captured for saving");
            engine.removePlugin (hostTrack.id, hostTrack.plugins[0].id);
            rep.check (hostTrack.plugins.empty(), "plugin removed");

            // an LFO on a plugin's parameter switches within a few dozen samples: the plugin runs in pieces
            juce::PluginDescription utility;
            for (auto& d : known.getTypes())
                if (d.name == "Utility")
                    utility = d;
            engine.addPlugin (hostTrack.id, utility);
            for (int i = 0; i < 300 && engine.getPluginInstance (hostTrack.plugins[0].id) == nullptr; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            if (engine.getPluginInstance (hostTrack.plugins[0].id) != nullptr)
            {
                Modulator gainLfo;
                gainLfo.target = "plugin:" + hostTrack.plugins[0].id.toString() + ":0";
                gainLfo.name = "Utility: Gain";
                gainLfo.shape = 3;
                gainLfo.rate = 1.0;
                gainLfo.depth = 0.25;
                gainLfo.center = 0.5;
                hostTrack.modulators.push_back (gainLfo);
                project.sendAutomation();
                // the plugin smooths its gain over 20 ms, so the edge is found by how far it moves when the LFO is shifted by 100 samples
                const auto fall = [&] (double phase)
                {
                    hostTrack.modulators[0].phase = phase;
                    project.sendAutomation();
                    Rendered swing;
                    engine.renderToFile (out, 1.0, 2.0, 0.0, {});   // the track plays from a second on; the square wave switches at 1.5
                    read (out, pool.formatManager(), swing);
                    const float loud = swing.peak (0, 0.1, 0.3);
                    const int half = (int) std::llround (0.5 * swing.rate), window = (int) (swing.rate / 1000.0 * 1.2);
                    for (int i = half - 400; i < half + 6000; ++i)   // where the level starts to fall
                        if (swing.data.getMagnitude (0, i, window) < 0.97f * loud)
                            return i;
                    return -1;
                };
                const int first = fall (0.0), second = fall (100.0 / 48000.0);
                rep.check (first > 0 && second > 0 && std::abs ((first - second) - 100) <= 40,
                           "an LFO on a plugin parameter moves with the sample position, not the block: 100 samples earlier came " + juce::String (first - second) + " earlier");
                hostTrack.modulators.clear();
                project.sendAutomation();
                engine.removePlugin (hostTrack.id, hostTrack.plugins[0].id);
            }
            else
                rep.check (false, "VST3 loads: Utility for the LFO");

            // a plugin that changes its latency while loaded: the engine lines the graph up again
            juce::PluginDescription pitch;
            for (auto& d : known.getTypes())
                if (d.name == "Pitch Correction")
                    pitch = d;
            // a render starts on time whatever latency the plugins have, for the mix and for one track (freeze, bounce)
            Engine::RenderFormat alone;
            alone.tapTrack = hostTrack.id;
            Rendered dryMix, dryTrack;
            engine.renderToFile (out, 0.0, 3.0, 0.0, {});
            read (out, pool.formatManager(), dryMix);
            engine.renderToFile (out, 0.0, 3.0, 0.0, {}, alone);
            read (out, pool.formatManager(), dryTrack);
            const auto difference = [&r] (const Rendered& dry)   // the worst sample of r against dry
            {
                if (r.data.getNumSamples() != dry.data.getNumSamples())
                    return 1.0f;
                float worst = 0.0f;
                for (int i = 0; i < r.data.getNumSamples(); ++i)
                    worst = juce::jmax (worst, std::abs (r.data.getSample (0, i) - dry.data.getSample (0, i)));
                return worst;
            };

            engine.addPlugin (hostTrack.id, pitch);
            for (int i = 0; i < 300 && engine.getPluginInstance (hostTrack.plugins[0].id) == nullptr; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            if (auto* corrector = engine.getPluginInstance (hostTrack.plugins[0].id))
            {
                for (auto* p : corrector->getParameters())
                    if (p->getName (100) == "Amount")
                        p->setValueNotifyingHost (0.0f);   // only delays
                engine.renderToFile (out, 0.0, 3.0, 0.0, {});
                read (out, pool.formatManager(), r);
                rep.check (difference (dryMix) < 1.0e-3f, "a render takes out the plugins' latency (difference " + juce::String (difference (dryMix), 4) + ")");
                engine.renderToFile (out, 0.0, 3.0, 0.0, {}, alone);
                read (out, pool.formatManager(), r);
                rep.check (difference (dryTrack) < 1.0e-3f, "a render of one track takes out its latency (difference " + juce::String (difference (dryTrack), 4) + ")");

                engine.renderToFile (out, 0.0, 1.0, 0.0, {});
                const auto before = engine.getGraphLatency();
                for (auto* p : corrector->getParameters())
                    if (p->getName (100) == "Voice")
                        p->setValueNotifyingHost (1.0f);   // Soprano
                engine.renderToFile (out, 0.0, 1.0, 0.0, {});
                for (int i = 0; i < 100 && engine.getGraphLatency() == before; ++i)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                const auto after = engine.getGraphLatency();
                rep.check (before > 0 && after < before / 2, "a plugin's new latency reaches the engine (" + juce::String (before) + " -> " + juce::String (after) + " samples)");
                engine.removePlugin (hostTrack.id, hostTrack.plugins[0].id);
            }
            else
                rep.check (false, "VST3 loads: Pitch Correction");

            // a sidechain send reaches the sidechain input of a plugin (ours have a mono one: both sides of the send meet there)
            juce::PluginDescription lowPass;
            for (auto& d : known.getTypes())
                if (d.name == "Low Pass")
                    lowPass = d;
            engine.addPlugin (hostTrack.id, lowPass);
            for (int i = 0; i < 300 && engine.getPluginInstance (hostTrack.plugins[0].id) == nullptr; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            const int before = engine.connectionsInto (hostTrack.plugins[0].id);
            Send side;
            side.dest = hostTrack.id;
            side.toChannel = 2;
            project.tracks[1]->sends.push_back (side);
            project.sendStructure();
            rep.check (engine.connectionsInto (hostTrack.plugins[0].id) == before + 2, "a sidechain send is wired into the plugin's sidechain input");
            project.tracks[1]->sends.clear();
            project.sendStructure();
            rep.check (engine.connectionsInto (hostTrack.plugins[0].id) == before, "removing the sidechain send unwires it");

            // ... and the Compressor there hears it: with the other track on its sidechain it turns this one down
            engine.addPlugin (hostTrack.id, compressor);
            for (int i = 0; i < 300 && engine.getPluginInstance (hostTrack.plugins.back().id) == nullptr; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            if (auto* ducker = engine.getPluginInstance (hostTrack.plugins.back().id))
            {
                for (auto* p : ducker->getParameters())
                    for (auto& [name, value] : { std::pair<const char*, float> { "Power", 1.0f }, { "Mode", 1.0f }, { "Sidechain", 1.0f }, { "Threshold", 0.0f }, { "Ratio", 1.0f } })
                        if (p->getName (100) == name)
                            p->setValueNotifyingHost (value);   // normalised: -60 dB, infinity to one
                Rendered open, ducked;
                engine.renderToFile (out, 0.0, 3.0, 0.0, {});
                read (out, pool.formatManager(), open);
                const auto wasOut = project.tracks[1]->out;
                project.tracks[1]->mute = false;   // muted, it sends nothing; it plays into the sidechain only
                project.tracks[1]->out.kind = Output::Kind::none;
                auto& keyStart = project.tracks[1]->clips[0].start;
                const auto wasStart = keyStart;
                keyStart = hostTrack.clips[0].start;   // both sound at the same time
                project.sendClips();
                project.tracks[1]->sends.push_back (side);
                project.sendStructure();
                engine.renderToFile (out, 0.0, 3.0, 0.0, {});
                read (out, pool.formatManager(), ducked);
                float loud[2] {}, quiet[2] {};
                for (int ch = 0; ch < 2; ++ch)
                {
                    loud[ch] = open.peak (ch, 1.4, 1.9);
                    quiet[ch] = ducked.peak (ch, 1.4, 1.9);
                }
                rep.check (loud[0] > 0.01f && loud[1] > 0.01f && quiet[0] < loud[0] * 0.3f && quiet[1] < loud[1] * 0.3f,
                           "a sidechain send ducks a track through the Compressor (left " + juce::String (loud[0], 3) + " -> " + juce::String (quiet[0], 3)
                               + ", right " + juce::String (loud[1], 3) + " -> " + juce::String (quiet[1], 3) + ")");
                keyStart = wasStart;
                project.sendClips();
                project.tracks[1]->out = wasOut;
                project.tracks[1]->mute = true;
                project.tracks[1]->sends.clear();
                project.sendStructure();

                // Lookahead is latency: the engine lines the graph up, so the sound is still on time
                for (auto* p : ducker->getParameters())
                    for (auto& [name, value] : { std::pair<const char*, float> { "Ratio", 0.0f }, { "Lookahead", 1.0f } })
                        if (p->getName (100) == name)
                            p->setValueNotifyingHost (value);   // 1:1 (nothing is taken away), 10 ms
                const auto before = engine.getGraphLatency();
                engine.renderToFile (out, 0.0, 1.0, 0.0, {});
                for (int i = 0; i < 100 && engine.getGraphLatency() == before; ++i)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                Rendered ahead;
                engine.renderToFile (out, 0.0, 3.0, 0.0, {});
                read (out, pool.formatManager(), ahead);
                float worst = ahead.data.getNumSamples() == open.data.getNumSamples() ? 0.0f : 1.0f;
                for (int i = 0; i < juce::jmin (ahead.data.getNumSamples(), open.data.getNumSamples()); ++i)
                    for (int ch = 0; ch < 2; ++ch)
                        worst = juce::jmax (worst, std::abs (ahead.data.getSample (ch, i) - open.data.getSample (ch, i)));
                rep.check (engine.getGraphLatency() >= before + 400 && worst < 1.0e-3f,
                           "the Compressor's lookahead reaches the engine (" + juce::String (before) + " -> " + juce::String (engine.getGraphLatency())
                               + " samples) and a render stays on time (difference " + juce::String (worst, 4) + ")");
            }
            else
                rep.check (false, "VST3 loads: Compressor for the sidechain");
            engine.removePlugin (hostTrack.id, hostTrack.plugins.back().id);

            // a send of an instrument's extra output (Aux) is wired from that output
            juce::PluginDescription drums;
            for (auto& d : known.getTypes())
                if (d.name == "Drums")
                    drums = d;
            auto& kitTrack = *project.tracks[1];
            engine.addPlugin (kitTrack.id, drums);
            for (int i = 0; i < 300 && engine.getPluginInstance (kitTrack.plugins[0].id) == nullptr; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            const int unfed = engine.connectionsInto (hostTrack.plugins[0].id);
            Send aux;
            aux.dest = hostTrack.id;
            aux.srcBus = 1;
            kitTrack.sends.push_back (aux);
            project.sendStructure();
            rep.check (! engine.extraOutputs (kitTrack.id).isEmpty() && engine.connectionsInto (hostTrack.plugins[0].id) == unfed + 2,
                       "a send of an instrument's Aux output is wired into the destination track");
            kitTrack.sends.clear();
            project.sendStructure();
            rep.check (engine.connectionsInto (hostTrack.plugins[0].id) == unfed, "removing it unwires it");
            engine.removePlugin (kitTrack.id, kitTrack.plugins[0].id);
            engine.removePlugin (hostTrack.id, hostTrack.plugins[0].id);

            // the same plugin on the master channel
            engine.addPlugin (Project::masterTrackId(), compressor);
            for (int i = 0; i < 300 && (project.masterTrack.plugins.empty() || engine.getPluginInstance (project.masterTrack.plugins[0].id) == nullptr); ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            rep.check (! project.masterTrack.plugins.empty() && engine.getPluginInstance (project.masterTrack.plugins[0].id) != nullptr, "a plugin loads on the master channel");
            engine.renderToFile (out, 0.0, 3.0, 0.0, {});
            read (out, pool.formatManager(), r);
            rep.check (r.peak (0, 1.1, 1.9) > 0.01f, "audio passes through the master's plugin (peak " + juce::String (r.peak (0, 1.1, 1.9), 3) + ")");
            const auto saved = project.save();
            rep.check (saved, "project with a master plugin saves");
            engine.removePlugin (Project::masterTrackId(), project.masterTrack.plugins[0].id);
            rep.check (project.masterTrack.plugins.empty(), "master plugin removed");
        }
    }

    // Two overlapping takes on one track crossfade over the overlap (equal power)
    {
        auto& xf = project.addTrack();
        xf.solo = true;
        Clip first;
        first.file = sine;
        first.name = "take 1";
        first.start = 0.0;
        first.length = 1.8;
        first.offset = 0.0;
        Clip second = first;
        second.id = juce::Uuid();
        second.name = "take 2";
        second.start = 1.5;
        second.length = 0.5;
        second.offset = 1.5;   // same source position as the first take: they are in phase
        xf.clips.push_back (first);
        xf.clips.push_back (second);
        project.sendClips();
        project.sendMix();

        engine.renderToFile (out, 0.0, 3.0, 0.0, {});
        read (out, pool.formatManager(), r);
        rep.check (std::abs (r.peak (0, 1.0, 1.45) - 0.5f) < 0.02f, "first take plays alone before the overlap");
        rep.check (std::abs (r.peak (0, 1.5, 1.5015) - 0.5f) < 0.03f, "the overlap starts with the first take only (peak " + juce::String (r.peak (0, 1.5, 1.5015), 3) + ")");
        rep.check (std::abs (r.peak (0, 1.7985, 1.8) - 0.5f) < 0.05f, "the overlap ends with the second take only (peak " + juce::String (r.peak (0, 1.7985, 1.8), 3) + ")");
        const float mid = r.peak (0, 1.645, 1.655);
        rep.check (mid > 0.55f && mid < 0.75f, "equal-power crossfade in the middle (peak " + juce::String (mid, 3) + ")");
        rep.check (std::abs (r.peak (0, 1.85, 1.95) - 0.5f) < 0.02f, "second take plays alone after the overlap");
        xf.solo = false;
        project.sendMix();
    }

    // Fade shapes and the low-pass fade
    {
        auto& ft = project.addTrack();
        ft.solo = true;
        project.sendMix();
        const auto high = makeSine (work.getChildFile ("Media"), 48000.0, 2.0, 8000.0, 0.5f, "high.wav");
        waitForMedia (pool, high);

        // the spectrogram of a 1 kHz sine, then of an 8 kHz one: the loudest band follows the pitch and reads about -6 dB (amplitude 0.5)
        {
            auto loudest = [&] (const juce::File& f, double& db, double& hz, double& quiet)
            {
                auto media = std::make_shared<Media> (f);
                media->load (pool.formatManager());
                media->computeSpectrogram();
                const auto frame = media->specFrames() / 2;
                int best = 0;
                for (int b = 0; b < Media::specBands; ++b)
                    if (media->bandDb (frame, b) > media->bandDb (frame, best))
                        best = b;
                db = media->bandDb (frame, best);
                hz = media->bandHz (best);
                quiet = media->bandDb (frame, juce::jlimit (0, Media::specBands - 1, best + (best > 100 ? -60 : 60)));
                return media->specState == 2 && media->specFrames() > 100;
            };
            {   // a file that claims an absurd sample rate gets no spectrogram, and nothing is read out of range
                Media odd (sine);
                odd.load (pool.formatManager());
                bool safe = odd.ready;
                for (const double claimed : { 0.0, -5.0, 1.0, 10.0, 100.0, 3000.0, 1.0e9, std::numeric_limits<double>::infinity(), std::nan ("") })
                {
                    odd.rate = claimed;
                    odd.specState = 1;
                    odd.computeSpectrogram();
                    safe = safe && odd.specState != 1 && (odd.specState == 3 || odd.specFrames() > 0);
                }
                rep.check (safe, "spectrogram: a file with an absurd sample rate is refused, not read out of range");
            }
            double db1 = 0, hz1 = 0, q1 = 0, db8 = 0, hz8 = 0, q8 = 0;
            const bool ok1 = loudest (sine, db1, hz1, q1), ok8 = loudest (high, db8, hz8, q8);
            rep.check (ok1 && ok8 && std::abs (hz1 - 1000.0) < 80.0 && std::abs (hz8 - 8000.0) < 500.0 && db1 > -9.0 && db1 < -3.0 && db8 > -9.0 && db8 < -3.0
                           && q1 < db1 - 40.0 && q8 < db8 - 40.0,
                       "spectrogram: a sine shows in its band at the right level (" + juce::String (hz1, 0) + " Hz " + juce::String (db1, 1) + " dB, "
                           + juce::String (hz8, 0) + " Hz " + juce::String (db8, 1) + " dB)");
        }

        auto render = [&] (const juce::File& file, int shape, bool lowPass)
        {
            Clip fc;
            fc.file = file;
            fc.start = 0.0;
            fc.length = 2.0;
            fc.fadeIn = 1.0;
            fc.fadeInShape = shape;
            fc.fadeInLowPass = lowPass;
            ft.clips.clear();
            ft.clips.push_back (fc);
            project.sendClips();
            engine.renderToFile (out, 0.0, 2.0, 0.0, {});
            read (out, pool.formatManager(), r);
            return r.peak (0, 0.495, 0.505);
        };

        const float linear = render (sine, 0, false);
        rep.check (std::abs (linear - 0.25f) < 0.03f, "a linear fade-in is at half level in the middle (" + juce::String (linear, 3) + ")");
        const float slow = render (sine, 4, false);
        rep.check (std::abs (slow - 0.0625f) < 0.02f, "the slow-start shape is much lower in the middle (" + juce::String (slow, 3) + ")");
        const float fast = render (sine, 2, false);
        rep.check (fast > 0.4f, "the fast-start shape is already loud in the middle (" + juce::String (fast, 3) + ")");

        const float open = render (high, 0, false);
        const float closed = render (high, 0, true);
        rep.check (open > 0.2f && closed < open * 0.4f && closed > 0.01f,
                   "a low-pass fade takes the highs out first (8 kHz at the middle: " + juce::String (open, 3) + " -> " + juce::String (closed, 3) + ")");
        ft.solo = false;
        project.sendMix();
    }

    // Time signature: a 6/8 bar is six eighth notes; the saved session remembers it
    {
        project.bpm = 120.0;
        project.timeSigNum = 6;
        project.timeSigDen = 8;
        rep.check (std::abs (project.secondsPerBeat() - 0.25) < 1.0e-9 && std::abs (project.secondsPerBar() - 1.5) < 1.0e-9,
                   "at 120 bpm a 6/8 beat is 0.25 s and a bar 1.5 s");
        project.save();
        Project again;
        again.load (project.projectFile());
        rep.check (again.timeSigNum == 6 && again.timeSigDen == 8, "the time signature is saved with the session");
        project.timeSigNum = project.timeSigDen = 4;
        rep.check (std::abs (project.secondsPerBar() - 2.0) < 1.0e-9, "a 4/4 bar is 2 s at 120 bpm");

        // a tempo change after two bars: 60 bpm in 3/4 (a bar of 3 s)
        project.tempoMarkers = { { 4.0, 60.0, 3, 4 } };
        const auto segs = project.tempoSegments();
        rep.check (segs.size() == 2 && segs[1].firstBar == 2 && std::abs (segs[0].end - 4.0) < 1.0e-9, "a tempo change starts a new segment at the right bar");
        rep.check (std::abs (project.tempoAt (3.9).secondsPerBar() - 2.0) < 1.0e-9 && std::abs (project.tempoAt (4.0).secondsPerBar() - 3.0) < 1.0e-9,
                   "the tempo at a time comes from the change before it");
        project.save();
        Project withTempo;
        withTempo.load (project.projectFile());
        rep.check (withTempo.tempoMarkers.size() == 1 && std::abs (withTempo.tempoMarkers[0].bpm - 60.0) < 1.0e-9 && withTempo.tempoMarkers[0].num == 3,
                   "tempo changes are saved with the session");
        project.tempoMarkers.clear();

        // markers and regions are saved, and undo brings them back
        project.markers = { { juce::Uuid(), 2.0, 0.0, "Verse" }, { juce::Uuid(), 4.0, 8.0, "Chorus" } };
        project.save();
        Project withMarks;
        withMarks.load (project.projectFile());
        rep.check (withMarks.markers.size() == 2 && withMarks.markers[0].name == "Verse" && ! withMarks.markers[0].isRegion()
                       && withMarks.markers[1].isRegion() && std::abs (withMarks.markers[1].end - 8.0) < 1.0e-9,
                   "markers and regions are saved with the session");
        project.checkpoint();
        project.markers.clear();
        project.undo();
        rep.check (project.markers.size() == 2, "undo brings the markers back");
        project.markers.clear();
    }

    // A tempo change that clips follow: 120 -> 60 bpm from 2 s on doubles what comes after
    {
        Project tp;
        tp.reset (work.getChildFile ("Follow"));
        auto& ft = tp.addTrack();
        Clip a, b;
        a.type = b.type = Clip::Type::midi;
        a.start = 1.0; a.length = 2.0;                       // across the change point
        b.start = 4.0; b.length = 1.0; b.notes.push_back ({ 0.5, 0.25, 60, 100 });
        ft.clips = { a, b };
        tp.tempoMarkers = { { 6.0, 100.0, 4, 4 } };
        tp.checkpoint();
        tp.followTempo (2.0, 6.0, 2.0, false);
        rep.check (std::abs (ft.clips[0].length - 3.0) < 1.0e-9 && std::abs (ft.clips[1].start - 6.0) < 1.0e-9
                       && std::abs (ft.clips[1].length - 2.0) < 1.0e-9 && std::abs (ft.clips[1].notes[0].start - 1.0) < 1.0e-9
                       && std::abs (tp.tempoMarkers[0].time - 10.0) < 1.0e-9,
                   "clips and later tempo changes move with a slower tempo");
        tp.undo();
        rep.check (std::abs (tp.tracks[0]->clips[1].start - 4.0) < 1.0e-9 && std::abs (tp.tempoMarkers[0].time - 6.0) < 1.0e-9,
                   "undo brings the clips and the tempo map back");

        Clip audio;
        audio.type = Clip::Type::audio;
        audio.start = 2.0; audio.length = 2.0;
        audio.takes.push_back ({ {}, 5.0, {}, 0.0 });
        Clip midi;
        midi.type = Clip::Type::midi;
        midi.start = 4.0; midi.length = 2.0;
        midi.cc = { { 1.0, 1, 100 } };
        tp.tracks[0]->clips = { audio, midi };
        tp.tempoMarkers.clear();
        tp.bpm = 120.0;
        Envelope curve;
        curve.target = "volume";
        curve.points = { { 3.0, -6.0, 0 } };
        tp.tracks[0]->envelopes = { curve };
        tp.markers = { { {}, 2.0, 3.0, "region" } };
        tp.setStartTempo (60.0);
        rep.check (std::abs (tp.tracks[0]->envelopes[0].points[0].time - 6.0) < 1.0e-9 && std::abs (tp.markers[0].time - 4.0) < 1.0e-9
                       && std::abs (tp.markers[0].end - 6.0) < 1.0e-9,
                   "automation points and markers move with the tempo");
        auto& slow = tp.tracks[0]->clips;
        rep.check (std::abs (slow[0].start - 4.0) < 1.0e-9 && std::abs (slow[0].length - 4.0) < 1.0e-9 && std::abs (slow[0].sourceAt (4.0) - 2.0) < 1.0e-9
                       && slow[0].takes[0].stretch.size() == 1 && std::abs (slow[0].takes[0].stretch[0].src - 7.0) < 1.0e-9
                       && std::abs (slow[0].takes[0].stretch[0].pos - 4.0) < 1.0e-9 && std::abs (slow[1].cc[0].time - 2.0) < 1.0e-9,
                   "the toolbar tempo stretches clips, their takes and MIDI controllers");
        rep.check (tp.undo() && std::abs (tp.bpm - 120.0) < 1.0e-9 && std::abs (tp.tracks[0]->clips[0].length - 2.0) < 1.0e-9
                       && tp.tracks[0]->clips[0].takes[0].stretch.empty()
                       && std::abs (tp.tracks[0]->envelopes[0].points[0].time - 3.0) < 1.0e-9 && std::abs (tp.markers[0].end - 3.0) < 1.0e-9,
                   "and one undo brings the old tempo back");
    }

    // Stretch markers: the timing follows the markers, the pitch stays
    {
        const double rate = 48000.0;
        juce::AudioBuffer<float> tone (1, (int) (rate * 4.0));
        for (int i = 0; i < tone.getNumSamples(); ++i)
            tone.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / rate));

        Clip sc;
        sc.length = 3.0;
        const auto plain = stretchRender (tone, rate, sc);
        float maxDiff = 0.0f;
        for (int i = 2000; i < (int) (2.9 * rate); ++i)
            maxDiff = juce::jmax (maxDiff, std::abs (plain.getSample (0, i) - tone.getSample (0, i)));
        rep.check (plain.getNumSamples() == 144000 && maxDiff < 0.02f, "a clip without markers renders as it is (largest difference " + juce::String (maxDiff, 4) + ")");

        sc.length = 4.0;
        sc.stretch = { { 2.0, 3.0 } };   // the first 2 s of the file play over 3 s
        const auto slow = stretchRender (tone, rate, sc);
        int crossings = 0;
        float peak = 0.0f;
        for (int i = (int) (0.5 * rate) + 1; i < (int) (2.5 * rate); ++i)
        {
            crossings += (slow.getSample (0, i - 1) < 0.0f) != (slow.getSample (0, i) < 0.0f) ? 1 : 0;
            peak = juce::jmax (peak, std::abs (slow.getSample (0, i)));
        }
        rep.check (slow.getNumSamples() == 192000 && std::abs (crossings - 4000) < 120 && peak > 0.45f && peak < 0.56f,
                   "a stretched section keeps its pitch and level (" + juce::String (crossings) + " zero crossings in 2 s, peak " + juce::String (peak, 3) + ")");
        rep.check (std::abs (sc.sourceAt (1.5) - 1.0) < 1.0e-9 && std::abs (sc.sourceAt (3.5) - 2.5) < 1.0e-9, "the markers map clip time to file time");

        // pitch: an octave up doubles the frequency and keeps the length
        Clip pc;
        pc.length = 3.0;
        pc.pitch = 12.0;
        const auto up = stretchRender (tone, rate, pc);
        int upCrossings = 0;
        for (int i = (int) (0.5 * rate) + 1; i < (int) (1.5 * rate); ++i)
            upCrossings += (up.getSample (0, i - 1) < 0.0f) != (up.getSample (0, i) < 0.0f) ? 1 : 0;
        rep.check (up.getNumSamples() == 144000 && std::abs (upCrossings - 4000) < 150, "pitch +12 semitones doubles the frequency (" + juce::String (upCrossings) + " zero crossings in 1 s)");

        // pitch tracking: three notes of a voice-like sound (harmonics, 440 and 330 Hz steady, then 220 Hz with vibrato) around silence
        {
            juce::AudioBuffer<float> mel (1, (int) (rate * 2.0));
            mel.clear();
            double phase = 0.0;
            auto sing = [&] (double t0, double t1, double hz, double vibratoCents)
            {
                for (int i = (int) (t0 * rate); i < (int) (t1 * rate); ++i)
                {
                    const double t = (double) i / rate;
                    const double f = hz * std::pow (2.0, vibratoCents * std::sin (juce::MathConstants<double>::twoPi * 5.0 * t) / 1200.0);
                    phase += juce::MathConstants<double>::twoPi * f / rate;
                    float v = 0.0f;
                    for (int h = 1; h <= 6; ++h)
                        v += (float) std::sin (phase * h) / (float) h;
                    mel.setSample (0, i, 0.3f * v);
                }
            };
            sing (0.1, 0.6, 440.0, 0.0);
            sing (0.6, 1.1, 329.63, 0.0);
            sing (1.4, 2.0, 220.0, 30.0);
            const auto notes = splitNotes (trackPitch (mel, rate, 0.0, 2.0));
            const bool three = notes.size() == 3;
            rep.check (three && std::abs (notes[0].midi - 69.0f) < 0.15f && std::abs (notes[1].midi - 64.0f) < 0.15f && std::abs (notes[2].midi - 57.0f) < 0.3f
                           && std::abs (notes[0].start - 0.12) < 0.06 && std::abs (notes[1].start - 0.6) < 0.06 && std::abs (notes[2].start - 1.42) < 0.06,
                       "pitch tracking finds three notes (" + juce::String ((int) notes.size()) + " found"
                           + (three ? ", " + juce::String (notes[0].midi, 2) + " " + juce::String (notes[1].midi, 2) + " " + juce::String (notes[2].midi, 2) : juce::String()) + ")");
            // the same melody with breath noise, and with no energy at the fundamental: the notes are still found
            {
                juce::Random rnd (7);
                juce::AudioBuffer<float> noisy (mel), hollow (1, mel.getNumSamples());
                for (int i = 0; i < noisy.getNumSamples(); ++i)
                    noisy.setSample (0, i, mel.getSample (0, i) + 0.04f * (rnd.nextFloat() * 2.0f - 1.0f));
                hollow.clear();
                double hp = 0.0;
                for (int i = (int) (0.1 * rate); i < (int) (1.1 * rate); ++i)   // 440 Hz then 330 Hz, harmonics 2..6 only
                {
                    const double hz = i < (int) (0.6 * rate) ? 440.0 : 329.63;
                    hp += juce::MathConstants<double>::twoPi * hz / rate;
                    float v = 0.0f;
                    for (int h = 2; h <= 6; ++h)
                        v += (float) std::sin (hp * h) / (float) h;
                    hollow.setSample (0, i, 0.3f * v);
                }
                const auto nn = splitNotes (trackPitch (noisy, rate, 0.0, 2.0)), hn = splitNotes (trackPitch (hollow, rate, 0.0, 2.0));
                rep.check (nn.size() == 3 && std::abs (nn[0].midi - 69.0f) < 0.3f && std::abs (nn[1].midi - 64.0f) < 0.3f && std::abs (nn[2].midi - 57.0f) < 0.4f
                               && hn.size() == 2 && std::abs (hn[0].midi - 69.0f) < 0.3f && std::abs (hn[1].midi - 64.0f) < 0.3f,
                           "pitch tracking survives breath noise (" + juce::String ((int) nn.size()) + " notes) and a missing fundamental ("
                               + juce::String ((int) hn.size()) + " notes" + (hn.empty() ? juce::String() : ", " + juce::String (hn[0].midi, 2)) + ")");
            }
            if (three)
            {
                Clip ec;
                ec.length = 2.0;
                ec.edits.push_back ({ notes[1].start, notes[1].end, notes[1].midi, 2.0 });
                const auto edited = stretchRender (mel, rate, ec);
                const auto after = splitNotes (trackPitch (edited, rate, 0.0, 2.0));
                const bool kept = after.size() == 3;
                rep.check (kept && edited.getNumSamples() == mel.getNumSamples() && std::abs (after[0].midi - 69.0f) < 0.15f && std::abs (after[1].midi - 66.0f) < 0.2f
                               && std::abs (after[2].midi - 57.0f) < 0.3f,
                           "moving one note by two semitones leaves the others alone (" + juce::String ((int) after.size()) + " notes"
                               + (kept ? ", " + juce::String (after[0].midi, 2) + " " + juce::String (after[1].midi, 2) + " " + juce::String (after[2].midi, 2) : juce::String()) + ")");

                // gain, delete and vibrato of single notes
                auto rms = [&] (const juce::AudioBuffer<float>& b, double t0, double t1)
                {
                    double sum = 0.0;
                    const int i0 = (int) (t0 * rate), i1 = (int) (t1 * rate);
                    for (int i = i0; i < i1; ++i)
                        sum += (double) b.getSample (0, i) * b.getSample (0, i);
                    return std::sqrt (sum / (i1 - i0));
                };
                auto spread = [&] (const juce::AudioBuffer<float>& b)   // the pitch wobble inside the third note, in semitones
                {
                    float lo = 200.0f, hi = 0.0f;
                    for (auto& f : trackPitch (b, rate, 1.5, 1.95))
                        if (f.voiced)
                        {
                            lo = juce::jmin (lo, f.midi);
                            hi = juce::jmax (hi, f.midi);
                        }
                    return hi - lo;
                };
                Clip gc;
                gc.length = 2.0;
                gc.edits = editsOf (notes);
                gc.edits[0].gainDb = -6.0;
                gc.edits[1].deleted = true;
                gc.edits[2].vibrato = 0.0;
                const auto mixed = stretchRender (mel, rate, gc);
                const double ratio = rms (mixed, 0.2, 0.55) / rms (mel, 0.2, 0.55);
                const double wobbleBefore = spread (mel), wobbleAfter = spread (mixed);
                rep.check (mixed.getNumSamples() == mel.getNumSamples() && std::abs (ratio - 0.5) < 0.06 && rms (mixed, 0.7, 1.0) < 0.01 * rms (mel, 0.7, 1.0)
                               && wobbleAfter < 0.5 * wobbleBefore,
                           "a note can be softer, deleted or have its vibrato taken out (level " + juce::String (ratio, 2) + " of the original, pitch wobble "
                               + juce::String (wobbleBefore, 2) + " -> " + juce::String (wobbleAfter, 2) + " semitones)");

                // cutting and joining
                auto cut = editsOf (notes);
                const auto allFrames = trackPitch (mel, rate, 0.0, 2.0);
                const bool split = splitEdit (cut, 0, 0.35, allFrames) && cut.size() == 4 && std::abs (cut[0].end - 0.35) < 1.0e-9 && std::abs (cut[1].start - 0.35) < 1.0e-9;
                joinEdits (cut, 0, 1, allFrames);
                rep.check (split && cut.size() == 3 && std::abs (cut[0].end - notes[0].end) < 1.0e-9 && ! splitEdit (cut, 0, notes[0].start + 0.01, allFrames),
                           "a note can be cut in two and joined again, and not cut too close to its edge");

                // bounds and time of a note
                auto bounds = editsOf (notes);
                splitEdit (bounds, 0, 0.35, allFrames);   // two notes that touch at 0.35
                const bool moved = setNoteBounds (bounds, 1, 0.4, bounds[1].end, allFrames);
                auto far = bounds;
                setNoteBounds (far, 1, 5.0, far[1].end, allFrames);
                const bool stops = far[1].start > far[1].end - 0.0301 && far[1].start < far[1].end - 0.0299;   // it stops 30 ms before its own end
                // a note cut out does not block its neighbour: the neighbour can grow over the gap, which swallows the cut note
                auto gap = editsOf (notes);
                gap[1].deleted = true;
                const double want = gap[1].end + 0.05;
                const bool grew = setNoteBounds (gap, 0, gap[0].start, want, allFrames) && std::abs (gap[0].end - want) < 1.0e-9 && gap.size() == 2;
                rep.check (grew, "a neighbour can grow over a note that was cut out");
                Clip tc;
                tc.length = 2.0;
                tc.edits = editsOf (notes);
                const bool timed = timeNote (tc, 1, 0.5, 1.2);
                rep.check (moved && std::abs (bounds[0].end - 0.4) < 1.0e-9 && std::abs (bounds[1].start - 0.4) < 1.0e-9 && stops
                               && timed && std::abs (tc.posAt (notes[1].start) - 0.5) < 1.0e-6 && std::abs (tc.posAt (notes[1].end) - 1.2) < 1.0e-6
                               && std::abs (tc.sourceAt (1.2) - notes[1].end) < 1.0e-6,
                           "a note's edge can be dragged (its neighbour follows) and a note can be moved in time with stretch markers");

                // glide: the second note (+3 semitones) rises into its pitch over 100 ms instead of jumping
                Clip lc;
                lc.length = 2.0;
                lc.edits = editsOf (notes);
                lc.edits[1].semitones = 3.0;
                lc.edits[1].glide = 0.1;
                const auto glided = stretchRender (mel, rate, lc);
                auto pitchAt = [&] (const juce::AudioBuffer<float>& b, double t)   // the tracked pitch nearest to a time
                {
                    float best = 0.0f;
                    double gap = 1.0e9;
                    for (auto& f : trackPitch (b, rate, 0.0, (double) b.getNumSamples() / rate))
                        if (f.voiced && std::abs (f.time - t) < gap)
                        {
                            gap = std::abs (f.time - t);
                            best = f.midi;
                        }
                    return best;
                };
                const float early = pitchAt (glided, 0.64), late = pitchAt (glided, 1.0);
                rep.check (early > 63.5f && early < 66.0f && std::abs (late - 67.0f) < 0.3f,
                           "a note can glide into its pitch (" + juce::String (early, 2) + " just after the start, " + juce::String (late, 2) + " later)");

                // an edit that reaches past the end of the recording (a damaged session) renders without reading outside it
                Clip oc;
                oc.length = 2.0;
                oc.edits = editsOf (notes);
                oc.edits.back().end = 50.0;
                oc.edits.back().tremolo = 0.0;
                oc.edits.back().vibrato = 0.0;
                rep.check (stretchRender (mel, rate, oc).getNumSamples() == mel.getNumSamples(), "a note edit past the end of the recording is cut to it");

                // a hostile marker (source frame 1 mapped far away) and a huge offset render without trouble
                Clip hc;
                hc.length = 2.0;
                hc.stretch.push_back ({ 1.0 / rate, 1.9 });
                rep.check (stretchRender (mel, rate, hc).getNumSamples() == mel.getNumSamples(), "a marker with an extreme stretch ratio is ignored");
                Clip hc2;
                hc2.length = 2.0;
                hc2.offset = 1.0e12;
                rep.check (stretchRender (mel, rate, hc2).getNumSamples() == mel.getNumSamples(), "a clip with a huge offset renders silence");

                // tremolo and drift of a plain tone: a 5 Hz level wobble and a slow half-semitone rise
                juce::AudioBuffer<float> wob (1, (int) (rate * 1.2));
                double wp = 0.0;
                for (int i = 0; i < wob.getNumSamples(); ++i)
                {
                    const double t = (double) i / rate;
                    wp += juce::MathConstants<double>::twoPi * 220.0 * std::pow (2.0, 0.5 * t / 1.2 / 12.0) / rate;
                    wob.setSample (0, i, (float) (0.3 * (1.0 + 0.4 * std::sin (juce::MathConstants<double>::twoPi * 5.0 * t)) * (std::sin (wp) + 0.5 * std::sin (2.0 * wp))));
                }
                const auto wnotes = splitNotes (trackPitch (wob, rate, 0.0, 1.2));
                Clip wc;
                wc.length = 1.2;
                wc.edits = editsOf (wnotes);
                rep.check (wnotes.size() == 1, "one steady note is found in the tremolo test tone (" + juce::String ((int) wnotes.size()) + ")");
                if (wnotes.size() == 1)
                {
                    auto levelSpread = [&] (const juce::AudioBuffer<float>& b)   // largest over smallest 20 ms level, in the middle of the note
                    {
                        float lo = 1.0e9f, hi = 0.0f;
                        for (double t = 0.3; t < 0.9; t += 0.02)
                        {
                            const float r = (float) rms (b, t, t + 0.02);
                            lo = juce::jmin (lo, r);
                            hi = juce::jmax (hi, r);
                        }
                        return hi / lo;
                    };
                    auto slope = [&] (const juce::AudioBuffer<float>& b) { return pitchAt (b, 0.9) - pitchAt (b, 0.3); };
                    wc.edits[0].tremolo = 0.0;
                    const auto flatLevel = stretchRender (wob, rate, wc);
                    wc.edits[0].tremolo = 1.0;
                    wc.edits[0].drift = 1.0;
                    const auto flatPitch = stretchRender (wob, rate, wc);
                    rep.check (levelSpread (flatLevel) < 0.6f * levelSpread (wob) && std::abs (slope (flatPitch)) < 0.5f * std::abs (slope (wob)),
                               "tremolo 0 levels the loudness (" + juce::String (levelSpread (wob), 2) + " -> " + juce::String (levelSpread (flatLevel), 2)
                                   + "), drift 1 takes out the slow pitch rise (" + juce::String (slope (wob), 2) + " -> " + juce::String (slope (flatPitch), 2) + " semitones)");
                }
            }
        }

        // ripple editing pulls the later clips back
        {
            Project rp;
            rp.reset (work.getChildFile ("Ripple"));
            auto& rt = rp.addTrack();
            Clip a, b;
            a.start = 0.0; a.length = 2.0;
            b.start = 3.0; b.length = 1.0;
            rt.clips = { a, b };
            rp.rippleMode = 1;
            rp.ripple (rt.id, 2.0, -2.0, { a.id });
            rep.check (std::abs (rt.clips[0].start) < 1.0e-9 && std::abs (rt.clips[1].start - 1.0) < 1.0e-9, "ripple editing moves the later clips of the track");
            rp.rippleMode = 0;
            rp.ripple (rt.id, 0.0, 5.0);
            rep.check (std::abs (rt.clips[1].start - 1.0) < 1.0e-9, "no ripple when it is off");
        }
        {
            Clip cut = sc;
            cut.start = 5.0;
            cut.trimStart (1.5);   // the clip loses its first 1.5 s: it now starts 1 s into the file, with the marker 1.5 s later
            rep.check (std::abs (cut.offset - 1.0) < 1.0e-9 && cut.stretch.size() == 1 && std::abs (cut.stretch[0].pos - 1.5) < 1.0e-9
                           && std::abs (cut.start - 6.5) < 1.0e-9 && std::abs (cut.length - 2.5) < 1.0e-9,
                       "cutting the start of a stretched clip keeps its markers in place");
        }

        // the engine plays the rendered copy of a clip with markers: a burst at 1 s, marker 1 s -> 2 s, lands at 2 s
        {
            Project p2;
            p2.reset (work.getChildFile ("Stretched"));
            Engine e2 (p2, plugins, pool);
            juce::AudioBuffer<float> burst (1, (int) (rate * 3.0));
            burst.clear();
            for (int i = (int) rate; i < (int) (1.2 * rate); ++i)
                burst.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / rate));
            const auto burstFile = work.getChildFile ("Stretched").getChildFile ("Media").getChildFile ("burst.wav");
            burstFile.getParentDirectory().createDirectory();
            {
                auto w = makeAudioWriter (burstFile, rate, 1);
                w->writeFromAudioSampleBuffer (burst, 0, burst.getNumSamples());
            }
            auto& tr = p2.addTrack();
            Clip bc;
            bc.file = burstFile;
            bc.name = "burst";
            bc.length = 3.0;
            bc.stretch = { { 1.0, 2.0 } };
            tr.clips.push_back (bc);
            waitForMedia (pool, burstFile);
            const auto cache = p2.stretchFile (bc);
            cache.getParentDirectory().createDirectory();
            {
                auto w = makeAudioWriter (cache, rate, 1);
                const auto st = stretchRender (burst, rate, bc);
                w->writeFromAudioSampleBuffer (st, 0, st.getNumSamples());
            }
            waitForMedia (pool, cache);
            p2.sendClips();
            Rendered played;
            const auto playedFile = work.getChildFile ("stretched-out.wav");
            const auto ok = e2.renderToFile (playedFile, 0.0, 3.0, 0.0, {});
            rep.check (ok.ok && read (playedFile, pool.formatManager(), played) && played.peak (0, 0.0, 1.9) < 0.01f && played.peak (0, 2.0, 2.2) > 0.4f,
                       "the engine plays the rendered copy of a clip with stretch markers");
        }

        // automation: a volume envelope that drops to silence at 1 s (and the values between points)
        {
            Envelope env;
            env.target = "volume";
            env.points = { { 0.0, 0.0, 1 }, { 1.0, -60.0, 0 }, { 2.0, 0.0, 2 }, { 3.0, 12.0, 0 } };
            rep.check (std::abs (env.valueAt (0.5)) < 1.0e-9 && std::abs (env.valueAt (1.5) + 30.0) < 1.0e-9 && std::abs (env.valueAt (2.5) - 6.0) < 1.0e-9
                           && std::abs (env.valueAt (9.0) - 12.0) < 1.0e-9,
                       "envelope values: square, straight and smooth segments");

            Project p3;
            p3.reset (work.getChildFile ("Automated"));
            Engine e3 (p3, plugins, pool);
            auto& at = p3.addTrack();
            Clip ac;
            ac.file = sine;
            ac.length = 2.0;
            at.clips.push_back (ac);
            Envelope ve;
            ve.target = "volume";
            ve.points = { { 0.0, 0.0, 1 }, { 1.0, -60.0, 0 } };
            at.envelopes.push_back (ve);
            p3.sendClips();
            p3.sendAutomation();
            Rendered auto3;
            const auto autoFile = work.getChildFile ("automated-out.wav");
            const auto okA = e3.renderToFile (autoFile, 0.0, 2.0, 0.0, {});
            rep.check (okA.ok && read (autoFile, pool.formatManager(), auto3) && auto3.peak (0, 0.1, 0.9) > 0.4f && auto3.peak (0, 1.1, 1.9) < 0.01f,
                       "a volume envelope shapes the rendered track");

            // Trim/Read adds the envelope to the fader; Read (and Touch, Latch, Write) uses the envelope instead of it
            at.envelopes[0].points = { { 0.0, 0.0, 0 } };   // 0 dB all along
            at.volumeDb = -20.0f;
            p3.sendMix();
            p3.sendAutomation();
            Rendered trim, absolute;
            e3.renderToFile (work.getChildFile ("trim.wav"), 0.0, 1.0, 0.0, {});
            read (work.getChildFile ("trim.wav"), pool.formatManager(), trim);
            at.autoMode = 1;
            p3.sendAutomation();
            e3.renderToFile (work.getChildFile ("absolute.wav"), 0.0, 1.0, 0.0, {});
            read (work.getChildFile ("absolute.wav"), pool.formatManager(), absolute);
            rep.check (trim.peak (0, 0.2, 0.8) < 0.1f && absolute.peak (0, 0.2, 0.8) > 0.4f,
                       "Read mode uses the envelope instead of the fader (" + juce::String (trim.peak (0, 0.2, 0.8), 3) + " with the fader, "
                           + juce::String (absolute.peak (0, 0.2, 0.8), 3) + " without)");
        }

        // LFO: the waves, a volume LFO on a rendered track (in seconds and in beats), and the saved copy
        {
            Modulator m;
            m.target = "pan";
            m.depth = 1.0;
            m.shape = 0;
            bool waves = std::abs (m.wave (0.25) - 1.0) < 1.0e-9 && std::abs (m.wave (0.75) + 1.0) < 1.0e-9 && std::abs (m.wave (0.0)) < 1.0e-9;
            m.shape = 1;
            waves = waves && std::abs (m.wave (0.25) - 1.0) < 1.0e-9 && std::abs (m.wave (0.5)) < 1.0e-9 && std::abs (m.wave (0.75) + 1.0) < 1.0e-9;
            m.shape = 2;
            waves = waves && std::abs (m.wave (0.0) + 1.0) < 1.0e-9 && std::abs (m.wave (0.5)) < 1.0e-9;
            m.shape = 3;
            waves = waves && m.wave (0.25) == 1.0 && m.wave (0.75) == -1.0;
            m.shape = 4;
            waves = waves && m.wave (2.5) == m.wave (2.9) && m.wave (2.5) != m.wave (3.5) && std::abs (m.wave (7.1)) <= 1.0;
            m.shape = 0;
            m.phase = 0.25;
            waves = waves && std::abs (m.wave (0.0) - 1.0) < 1.0e-9;
            rep.check (waves, "LFO waves: sine, triangle, saw, square, random steps and the phase");

            Project p5;
            p5.reset (work.getChildFile ("Lfo"));
            Engine e5 (p5, plugins, pool);
            auto& lt = p5.addTrack();
            Clip lc;
            lc.file = sine;
            lc.length = 2.0;
            lt.clips.push_back (lc);
            Modulator vol;
            vol.target = "volume";
            vol.name = "Volume";
            vol.shape = 3;
            vol.rate = 1.0;
            vol.depth = 6.0;
            lt.modulators.push_back (vol);
            p5.sendClips();
            p5.sendAutomation();
            Rendered lfo;
            const auto lfoFile = work.getChildFile ("lfo-out.wav");
            const auto okL = e5.renderToFile (lfoFile, 0.0, 2.0, 0.0, {});
            rep.check (okL.ok && read (lfoFile, pool.formatManager(), lfo) && lfo.peak (0, 0.1, 0.4) > 3.0f * lfo.peak (0, 0.6, 0.9) && lfo.peak (0, 1.1, 1.4) > 3.0f * lfo.peak (0, 1.6, 1.9),
                       "a square LFO on the volume swings the rendered track by 12 dB, cycle after cycle");

            lt.modulators[0].sync = true;   // one beat a cycle: a quarter of a second at 120 BPM
            lt.modulators[0].rate = 1.0;
            lt.modulators[0].depth = 6.0;   // as before
            p5.sendAutomation();
            Rendered beats;
            e5.renderToFile (work.getChildFile ("lfo-beats.wav"), 0.0, 1.0, 0.0, {});
            read (work.getChildFile ("lfo-beats.wav"), pool.formatManager(), beats);
            const double beat = 60.0 / p5.bpm;
            rep.check (beats.peak (0, 0.1 * beat, 0.4 * beat) > 3.0f * beats.peak (0, 0.6 * beat, 0.9 * beat) && beats.peak (0, 1.1 * beat, 1.4 * beat) > 3.0f * beats.peak (0, 1.6 * beat, 1.9 * beat),
                       "an LFO that follows the tempo runs one cycle a beat");

            // sample accuracy: a 1 Hz square wave on the volume switches at half a second, not at the next block (blocks are 512 samples)
            lt.modulators[0].sync = false;
            lt.modulators[0].rate = 1.0;
            lt.modulators[0].depth = 12.0;
            lt.modulators[0].phase = 0.0;
            p5.sendAutomation();
            Rendered edge;
            e5.renderToFile (work.getChildFile ("lfo-edge.wav"), 0.0, 1.0, 0.0, {});
            read (work.getChildFile ("lfo-edge.wav"), pool.formatManager(), edge);
            const int half = (int) std::llround (0.5 * edge.rate);
            int found = -1;
            for (int i = half - 600; i < half + 600 && found < 0; ++i)
                if (edge.data.getMagnitude (0, i, (int) (edge.rate / 1000.0 * 1.2)) < 0.3f * edge.data.getMagnitude (0, half - 400, 64) && i > half - 200)
                    found = i;
            rep.check (found >= half - 10 && found <= half + 100,
                       "an LFO switches within 100 samples of where it should (found at " + juce::String (found - half) + " samples from the half second)");

            // another track's loudness moves a control: a track that plays for the first half second ducks the volume of a second one
            {
                Project p6;
                p6.reset (work.getChildFile ("Follow"));
                Engine e6 (p6, plugins, pool);
                auto& loud = p6.addTrack();
                auto& follower = p6.addTrack();
                Clip c1;
                c1.file = sine;
                c1.length = 0.5;
                loud.clips.push_back (c1);
                loud.out.kind = Output::Kind::none;
                Clip c2;
                c2.file = sine;
                c2.length = 1.5;
                follower.clips.push_back (c2);
                Modulator duck;
                duck.target = "volume";
                duck.name = "Volume";
                duck.source = loud.id.toString();
                duck.invert = true;
                duck.depth = 24.0;
                duck.attack = 1.0;
                duck.release = 1.0;
                follower.modulators.push_back (duck);
                p6.sendStructure();
                p6.sendClips();
                p6.sendAutomation();
                Rendered ducked;
                const auto duckFile = work.getChildFile ("duck.wav");
                e6.renderToFile (duckFile, 0.0, 1.0, 0.0, {});
                read (duckFile, pool.formatManager(), ducked);
                rep.check (ducked.peak (0, 0.1, 0.4) * 8.0f < ducked.peak (0, 0.7, 0.95),
                           "a track's loudness ducks another: " + juce::String (ducked.peak (0, 0.1, 0.4), 3) + " while it plays, " + juce::String (ducked.peak (0, 0.7, 0.95), 3) + " after");

                follower.modulators[0].invert = false;
                follower.modulators[0].depth = 0.0;   // no depth: no effect at all
                p6.sendAutomation();
                Rendered plain;
                e6.renderToFile (work.getChildFile ("duck-off.wav"), 0.0, 1.0, 0.0, {});
                read (work.getChildFile ("duck-off.wav"), pool.formatManager(), plain);
                rep.check (std::abs (plain.peak (0, 0.1, 0.4) - plain.peak (0, 0.7, 0.95)) < 0.02f, "a follower with no depth changes nothing");
            }

            lt.modulators[0].on = false;
            p5.sendAutomation();
            Rendered off;
            e5.renderToFile (work.getChildFile ("lfo-off.wav"), 0.0, 1.0, 0.0, {});
            read (work.getChildFile ("lfo-off.wav"), pool.formatManager(), off);
            rep.check (std::abs (off.peak (0, 0.1, 0.4) - off.peak (0, 0.6, 0.9)) < 0.02f, "an LFO that is off changes nothing");

            lt.modulators[0].on = true;
            lt.modulators[0].shape = 2;
            lt.modulators[0].rate = 3.0;
            lt.modulators.push_back (vol);
            lt.modulators.back().target = "plugin:x:7";
            lt.modulators.back().center = 0.3;
            lt.modulators.back().source = "0123456789abcdef0123456789abcdef";
            lt.modulators.back().invert = true;
            lt.modulators.back().attack = 25.0;
            lt.modulators.back().release = 400.0;
            p5.save();
            Project again5;
            again5.load (p5.projectFile());
            auto& lt2 = *again5.tracks[0];
            rep.check (lt2.modulators.size() == 2 && ! lt2.modulators[0].sync && lt2.modulators[0].shape == 2 && lt2.modulators[0].rate == 3.0 && lt2.modulators[0].depth == 12.0
                           && lt2.modulators[1].target == "plugin:x:7" && std::abs (lt2.modulators[1].center - 0.3) < 1.0e-9
                           && lt2.modulators[1].source == "0123456789abcdef0123456789abcdef" && lt2.modulators[1].invert && lt2.modulators[1].attack == 25.0 && lt2.modulators[1].release == 400.0,
                       "LFOs are saved with the session");
        }

        // freeze: the track before its fader is rendered to a file, which then plays in place of the clips
        {
            Project p4;
            p4.reset (work.getChildFile ("Frozen"));
            Engine e4 (p4, plugins, pool);
            auto& ft = p4.addTrack();
            Clip fc;
            fc.file = sine;
            fc.length = 2.0;
            ft.clips.push_back (fc);
            ft.volumeDb = -20.0f;
            p4.sendClips();
            p4.sendMix();
            Engine::RenderFormat fmt;
            fmt.bits = 32;
            fmt.tapTrack = ft.id;
            const auto frozenFile = work.getChildFile ("frozen.wav");
            const auto tapped = e4.renderToFile (frozenFile, 0.0, 2.0, 0.0, {}, fmt);
            Rendered pre, post;
            read (frozenFile, pool.formatManager(), pre);
            ft.frozen = true;
            ft.frozenFile = frozenFile;
            ft.frozenLength = 2.0;
            ft.clips.clear();   // the clips are not needed to play it
            p4.sendStructure();
            p4.sendClips();
            waitForMedia (pool, frozenFile);
            e4.renderToFile (work.getChildFile ("frozen-out.wav"), 0.0, 2.0, 0.0, {});
            read (work.getChildFile ("frozen-out.wav"), pool.formatManager(), post);
            rep.check (tapped.ok && pre.peak (0, 0.2, 1.8) > 0.4f && post.peak (0, 0.2, 1.8) > 0.04f && post.peak (0, 0.2, 1.8) < 0.06f,
                       "a frozen track is rendered before its fader and plays from the file (" + juce::String (pre.peak (0, 0.2, 1.8), 3)
                           + " frozen, " + juce::String (post.peak (0, 0.2, 1.8), 3) + " played through the fader)");
        }

        // plugin delay compensation: a path with a plugin that reports latency stays aligned with the direct path (JUCE's graph)
        {
            struct Delayed : juce::AudioProcessor
            {
                Delayed() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::mono()).withOutput ("Out", juce::AudioChannelSet::mono()))
                {
                    setLatencySamples (200);
                }
                const juce::String getName() const override { return "Delayed"; }
                void prepareToPlay (double, int) override { line.assign (200, 0.0f); pos = 0; }
                void releaseResources() override {}
                void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
                {
                    auto* d = b.getWritePointer (0);
                    for (int i = 0; i < b.getNumSamples(); ++i)
                    {
                        std::swap (d[i], line[(size_t) pos]);
                        pos = (pos + 1) % (int) line.size();
                    }
                }
                double getTailLengthSeconds() const override { return 0.0; }
                bool acceptsMidi() const override { return false; }
                bool producesMidi() const override { return false; }
                juce::AudioProcessorEditor* createEditor() override { return nullptr; }
                bool hasEditor() const override { return false; }
                int getNumPrograms() override { return 1; }
                int getCurrentProgram() override { return 0; }
                void setCurrentProgram (int) override {}
                const juce::String getProgramName (int) override { return {}; }
                void changeProgramName (int, const juce::String&) override {}
                void getStateInformation (juce::MemoryBlock&) override {}
                void setStateInformation (const void*, int) override {}
                std::vector<float> line;
                int pos = 0;
            };
            struct Source : Delayed
            {
                Source() { setLatencySamples (0); }
                void prepareToPlay (double, int) override {}
                void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.clear(); b.setSample (0, 0, 1.0f); }   // an impulse in every block's first sample
            };
            juce::AudioProcessorGraph graph;
            graph.setPlayConfigDetails (0, 1, 48000.0, 480);
            auto in = graph.addNode (std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor> (juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));
            auto src = graph.addNode (std::make_unique<Source>());
            auto del = graph.addNode (std::make_unique<Delayed>());
            graph.addConnection ({ { src->nodeID, 0 }, { in->nodeID, 0 } });     // direct
            graph.addConnection ({ { src->nodeID, 0 }, { del->nodeID, 0 } });    // through the delay
            graph.addConnection ({ { del->nodeID, 0 }, { in->nodeID, 0 } });
            graph.prepareToPlay (48000.0, 480);
            juce::AudioBuffer<float> block (1, 480);
            juce::MidiBuffer midi;
            int peaks = 0;
            for (int b = 0; b < 4; ++b)
            {
                block.clear();
                graph.processBlock (block, midi);
                for (int i = 0; i < 480; ++i)
                    if (std::abs (block.getSample (0, i)) > 1.5f)   // both impulses on the same sample add up to 2
                        ++peaks;
            }
            rep.check (peaks >= 2, "the graph delays the direct path to match a plugin with latency (" + juce::String (peaks) + " aligned impulses)");

            // the engine's own runner gives the same sound as the graph, on several cores: sixteen busy tracks into one output
            struct Busy : Delayed
            {
                Busy (int s, int w) : seed (s), work (w) { setLatencySamples (s % 3 == 0 ? 200 : 0); }
                void prepareToPlay (double, int) override { line.assign (200, 0.0f); pos = 0; random.setSeed (seed + 1); }
                void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
                {
                    if (seed >= 0 && work == 0)   // a source: noise
                        for (int i = 0; i < b.getNumSamples(); ++i)
                            b.setSample (0, i, random.nextFloat() * 0.05f);
                    float z = 0.0f;
                    for (int k = 0; k < work; ++k)
                        for (int i = 0; i < b.getNumSamples(); ++i)
                            b.setSample (0, i, z = b.getSample (0, i) * 0.99f + z * 0.01f);
                    if (getLatencySamples() > 0)
                        Delayed::processBlock (b, m);
                }
                int seed, work;
                juce::Random random;
            };
            const auto run = [] (int helpers, std::vector<float>& sound)   // helpers -2: the graph itself
            {
                juce::AudioProcessorGraph wide;
                wide.setPlayConfigDetails (0, 1, 48000.0, 480);
                auto end = wide.addNode (std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor> (juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));
                for (int t = 0; t < 16; ++t)
                {
                    auto a = wide.addNode (std::make_unique<Busy> (t, 0));
                    auto b = wide.addNode (std::make_unique<Busy> (t, 100));
                    wide.addConnection ({ { a->nodeID, 0 }, { b->nodeID, 0 } });
                    wide.addConnection ({ { b->nodeID, 0 }, { end->nodeID, 0 } });
                }
                wide.prepareToPlay (48000.0, 480);
                GraphRunner runner (helpers);
                runner.update (wide, 480, nullptr);
                juce::AudioBuffer<float> out (1, 480);
                juce::MidiBuffer none;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (int block = 0; block < 200; ++block)
                {
                    out.clear();
                    if (helpers == -2)
                        wide.processBlock (out, none);
                    else
                        runner.process (out, 0, false);
                    sound.insert (sound.end(), out.getReadPointer (0), out.getReadPointer (0) + 480);
                }
                return juce::Time::getMillisecondCounterHiRes() - start;
            };
            std::vector<float> byGraph, alone, together;
            run (-2, byGraph);
            const double one = run (0, alone), many = run (-1, together);
            const auto apart = [&byGraph] (const std::vector<float>& other)
            {
                float worst = other.size() == byGraph.size() ? 0.0f : 1.0f;
                for (size_t i = 0; i < juce::jmin (byGraph.size(), other.size()); ++i)
                    worst = juce::jmax (worst, std::abs (byGraph[i] - other[i]));
                return worst;
            };
            rep.check (apart (alone) < 1.0e-5f && apart (together) < 1.0e-5f, "tracks on several cores sound as the graph does (one thread "
                       + juce::String (one, 0) + " ms, several " + juce::String (many, 0) + " ms)");
        }

        // drum hits a little off the beat go to the grid (120 bpm: a beat is 0.5 s)
        juce::AudioBuffer<float> hits (1, (int) (rate * 5.0));
        hits.clear();
        juce::Random random (7);
        const double jitter[] { 0.02, -0.025, 0.015, -0.01, 0.03, -0.02, 0.01 };
        for (int k = 1; k <= 7; ++k)
            for (int i = 0; i < (int) (0.03 * rate); ++i)
            {
                const auto at = (int) ((0.5 * k + jitter[k - 1]) * rate) + i;
                hits.setSample (0, at, 0.8f * (random.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) i / (0.006f * (float) rate)));
            }
        Clip dc;
        dc.length = 4.5;
        const auto onsets = detectOnsets (hits, rate, 0.0, dc.length);
        int found = 0;
        for (int k = 1; k <= 7; ++k)
            for (auto& o : onsets)
                if (std::abs (o.time - (0.5 * k + jitter[k - 1])) < 0.015)
                {
                    ++found;
                    break;
                }
        rep.check (found >= 6 && (int) onsets.size() <= 9, "drum hits are found (" + juce::String (found) + " of 7, " + juce::String ((int) onsets.size()) + " onsets)");
        project.bpm = 120.0;
        const auto markers = autoStretchMarkers (project, dc, onsets, 0.0, dc.length);
        bool onGrid = ! markers.empty();
        for (auto& m : markers)
            onGrid = onGrid && std::abs (m.pos - std::round (m.pos / 0.5) * 0.5) < 1.0e-6;
        rep.check (markers.size() >= 5 && onGrid, "auto stretch puts the hits on the beats (" + juce::String ((int) markers.size()) + " markers)");

        // only a part of the clip: markers appear inside it only
        const auto part = autoStretchMarkers (project, dc, onsets, 1.9, 3.6);
        bool inside = part.size() >= 2;
        for (auto& m : part)
            inside = inside && m.pos >= 1.9 && m.pos <= 3.6;
        rep.check (inside, "auto stretch of a selected part marks only that part (" + juce::String ((int) part.size()) + " markers)");
        // Smart Tempo: a pattern at 100 bpm (quarter notes with eighths between), starting a little after the start of the file
        {
            juce::AudioBuffer<float> groove (1, (int) (rate * 20.0));
            groove.clear();
            juce::Random r2 (11);
            const double beat = 0.6, first = 0.37;
            for (int k = 0; k < 64; ++k)
                for (int half = 0; half < 2; ++half)
                {
                    const double t = first + beat * k + beat * 0.5 * half;
                    const float level = half == 0 ? (k % 4 == 0 ? 0.9f : 0.6f) : 0.3f;
                    for (int i = 0; i < (int) (0.03 * rate) && (int) (t * rate) + i < groove.getNumSamples(); ++i)
                        groove.setSample (0, (int) (t * rate) + i, level * (r2.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) i / (0.006f * (float) rate)));
                }
            const auto tempo = detectTempo (groove, rate, 0.0, 20.0);
            rep.check (tempo.ok && std::abs (tempo.bpm - 100.0) < 0.5, "Smart Tempo finds 100 bpm (" + juce::String (tempo.bpm, 2) + ")");
            rep.check (tempo.ok && std::abs (tempo.beats.front() - first) < 0.03, "Smart Tempo finds the first beat (" + juce::String (tempo.ok ? tempo.beats.front() : -1.0, 3) + " s)");
        }
        Clip warped;
        warped.length = 4.0;
        warped.stretch = { { 2.0, 3.0 } };
        rep.check (std::abs (warped.posAt (warped.sourceAt (1.7)) - 1.7) < 1.0e-9 && std::abs (warped.posAt (warped.sourceAt (3.4)) - 3.4) < 1.0e-9,
                   "the position of a sound is the inverse of the sound at a position");
    }

    // Heal splits and glue
    {
        auto& gt = project.addTrack();
        gt.solo = true;
        project.sendMix();
        Clip left;
        left.file = sine;
        left.name = "piece";
        left.start = 0.0;
        left.length = 1.0;
        left.offset = 0.0;
        Clip right = left;
        right.id = juce::Uuid();
        right.start = 1.0;
        right.offset = 1.0;
        gt.clips = { left, right };
        project.sendClips();

        const auto healed = healSplits (project, { left.id, right.id });
        rep.check (healed == 1 && gt.clips.size() == 1 && std::abs (gt.clips[0].length - 2.0) < 1.0e-6 && std::abs (gt.clips[0].offset) < 1.0e-9,
                   "heal splits joins two touching pieces of one recording");
        rep.check (project.undo() && gt.clips.size() == 2, "healing is one undo step");

        // pieces that do not match are left alone
        right.offset = 0.5;
        gt.clips = { left, right };
        rep.check (healSplits (project, { left.id, right.id }) == 0 && gt.clips.size() == 2, "pieces that do not continue each other are not healed");

        // glue: two clips with a gap and different gains become one rendered clip that sounds the same
        Clip g1 = left;
        g1.start = 0.2;
        g1.length = 0.8;
        g1.offset = 0.2;
        Clip g2 = left;
        g2.id = juce::Uuid();
        g2.start = 1.5;
        g2.length = 0.4;
        g2.offset = 1.5;
        g2.gain = 0.5f;
        gt.clips = { g1, g2 };
        project.sendClips();
        engine.renderToFile (out, 0.0, 2.0, 0.0, {});
        read (out, pool.formatManager(), r);
        const float before1 = r.peak (0, 0.3, 0.9), beforeGap = r.peak (0, 1.1, 1.4), before2 = r.peak (0, 1.55, 1.85);

        auto glued = glueClips (project, engine, { g1.id, g2.id });
        rep.check (glued.error.isEmpty() && glued.glued == 2 && gt.clips.size() == 1, "glue replaces the clips with one");
        if (gt.clips.size() == 1)
        {
            auto& gc = gt.clips[0];
            rep.check (std::abs (gc.start - 0.2) < 1.0e-6 && std::abs (gc.length - 1.7) < 1.0e-6 && gc.file.existsAsFile(), "the glued clip spans both and has its own file");
            pool.get (gc.file);
            waitForMedia (pool, gc.file);
            project.sendClips();
            engine.renderToFile (out, 0.0, 2.0, 0.0, {});
            read (out, pool.formatManager(), r);
            rep.check (std::abs (r.peak (0, 0.3, 0.9) - before1) < 0.01f && r.peak (0, 1.1, 1.4) <= beforeGap + 0.001f && std::abs (r.peak (0, 1.55, 1.85) - before2) < 0.01f,
                       "the glued clip sounds like the original (" + juce::String (r.peak (0, 0.3, 0.9), 3) + ", gap " + juce::String (r.peak (0, 1.1, 1.4), 3) + ", " + juce::String (r.peak (0, 1.55, 1.85), 3) + ")");
        }
        rep.check (project.undo() && gt.clips.size() == 2, "glue is one undo step");

        // notation: the notes of a clip written as a score
        {
            Project np;
            np.bpm = 120.0;   // a beat is half a second
            auto clipOf = [] (std::vector<std::tuple<double, double, int>> beats)   // (start beat, length in beats, note)
            {
                Clip c;
                c.type = Clip::Type::midi;
                c.start = 0.0;
                c.length = 60.0;
                for (auto& [s, l, n] : beats)
                    c.notes.push_back ({ s * 0.5, l * 0.5, n, 100 });
                return c;
            };
            auto filled = [] (const notation::Score& sc)
            {
                for (auto& bar : sc.bars)
                    for (auto& staff : bar.staff)
                    {
                        int sum = 0;
                        for (auto& e : staff)
                            sum += e.length;
                        if (sum != bar.num * notation::wholeTick / bar.den)
                            return false;
                    }
                return true;
            };
            const auto a = notation::build (np, clipOf ({ { 0, 1, 72 }, { 1, .5, 74 }, { 1.5, .5, 76 }, { 2, 1.5, 77 }, { 3.5, .5, 79 } }));
            const auto& t = a.bars.empty() ? std::vector<notation::Event>() : a.bars[0].staff[0];
            rep.check (a.bars.size() == 1 && t.size() == 5 && t[0].type == 2 && t[1].type == 3 && t[3].type == 2 && t[3].dots == 1 && t[4].onset == 168 && filled (a),
                       "score: quarter, eighths and a dotted quarter are written with their own values and fill the bar");
            rep.check (! a.bars.empty() && a.bars[0].staff[1].size() == 1 && a.bars[0].staff[1][0].wholeBar, "score: an empty staff gets a whole-bar rest");
            const auto tie = notation::build (np, clipOf ({ { 1, 2, 60 }, { 3, 1.5, 62 } }));
            rep.check (tie.bars.size() == 2 && filled (tie) && tie.bars[0].staff[0].size() >= 3 && tie.bars[0].staff[0][1].heads[0].tie && tie.bars[0].staff[0][1].type == 2 && tie.bars[0].staff[0][2].type == 2,
                       "score: a half note that starts on the second beat is written as two tied quarters");
            const auto tri = notation::build (np, clipOf ({ { 0, 1.0 / 3, 72 }, { 1.0 / 3, 1.0 / 3, 74 }, { 2.0 / 3, 1.0 / 3, 76 }, { 1, 1, 77 } }));
            rep.check (! tri.bars.empty() && tri.bars[0].staff[0].size() >= 4 && tri.bars[0].staff[0][0].tuplet != 0 && tri.bars[0].staff[0][0].tuplet == tri.bars[0].staff[0][2].tuplet
                           && tri.bars[0].staff[0][0].type == 3 && tri.bars[0].staff[0][3].tuplet == 0 && filled (tri),
                       "score: three notes in a beat are an eighth-note triplet");
            const auto sharps = notation::build (np, clipOf ({ { 0, 1, 74 }, { 1, 1, 78 }, { 2, 1, 73 }, { 3, 1, 81 } }));   // D F# C# A
            rep.check (sharps.fifths == 2 && ! sharps.bars.empty() && sharps.bars[0].staff[0][1].heads[0].accidental == 0 && sharps.bars[0].staff[0][2].heads[0].accidental == 0,
                       "score: D major gets two sharps in the key signature and no accidentals on F and C sharp");
            const auto flats = notation::build (np, clipOf ({ { 0, 1, 70 }, { 1, 1, 75 }, { 2, 1, 65 }, { 3, 1, 68 } }));   // Bb Eb F Ab
            rep.check (flats.fifths == -3 && ! flats.bars.empty() && flats.bars[0].staff[0][0].heads[0].accidental == 0, "score: three flats for Bb, Eb and Ab");
            const auto acc = notation::build (np, clipOf ({ { 0, 1, 60 }, { 1, 1, 61 }, { 2, 1, 61 }, { 3, 1, 60 }, { 4, 1, 62 }, { 5, 1, 64 }, { 6, 1, 65 }, { 7, 1, 67 } }));   // C C# C# C, then D E F G: the sharp once, the natural after it
            rep.check (! acc.bars.empty() && acc.bars[0].staff[0][1].heads[0].accidental != 0 && acc.bars[0].staff[0][2].heads[0].accidental == 0 && acc.bars[0].staff[0][3].heads[0].accidental == 9,
                       "score: an accidental stays for the rest of its bar and is cancelled by a natural (key " + juce::String (acc.fifths) + ", accidentals "
                           + (acc.bars.empty() ? juce::String() : juce::String (acc.bars[0].staff[0][1].heads[0].accidental) + " " + juce::String (acc.bars[0].staff[0][2].heads[0].accidental) + " " + juce::String (acc.bars[0].staff[0][3].heads[0].accidental)) + ")");
            Project sixEight;
            sixEight.bpm = 120.0;
            sixEight.timeSigNum = 6;
            sixEight.timeSigDen = 8;
            Clip e8 = clipOf ({});
            for (int i = 0; i < 6; ++i)
                e8.notes.push_back ({ i * 0.25, 0.25, 72, 100 });   // an eighth is a quarter of a second at 120 bpm with the beat on the eighth
            const auto six = notation::build (sixEight, e8);
            const auto& s6 = six.bars.empty() ? std::vector<notation::Event>() : six.bars[0].staff[0];
            rep.check (s6.size() == 6 && filled (six) && s6[0].beam != 0 && s6[0].beam == s6[2].beam && s6[3].beam == s6[5].beam && s6[0].beam != s6[3].beam,
                       "score: six eighths in 6/8 are beamed in two groups of three");
            // odd meters: 7/8 counts 2+2+3, 5/4 counts 3+2
            {
                Project seven;
                seven.bpm = 120.0;
                seven.timeSigNum = 7;
                seven.timeSigDen = 8;
                Clip c7 = clipOf ({});
                for (int i = 0; i < 7; ++i)
                    c7.notes.push_back ({ i * 0.25, 0.25, 72, 100 });
                const auto sc7 = notation::build (seven, c7);
                const auto& e7 = sc7.bars.empty() ? std::vector<notation::Event>() : sc7.bars[0].staff[0];
                rep.check (e7.size() == 7 && filled (sc7) && e7[0].beam == e7[1].beam && e7[2].beam == e7[3].beam && e7[4].beam == e7[6].beam
                               && e7[0].beam != e7[2].beam && e7[2].beam != e7[4].beam,
                           "score: seven eighths in 7/8 are beamed 2+2+3");
                Clip half7 = clipOf ({});   // a quarter-note long note from the second eighth would cross the groups: it is split with a tie
                half7.notes.push_back ({ 0.25, 0.5, 72, 100 });
                half7.notes.push_back ({ 0.75, 1.0, 74, 100 });
                const auto sh7 = notation::build (seven, half7);
                rep.check (filled (sh7) && ! sh7.bars.empty() && sh7.bars[0].staff[0].size() >= 4, "score: values do not run over the groups of 7/8");
                Project five;
                five.bpm = 120.0;
                five.timeSigNum = 5;
                five.timeSigDen = 4;
                Clip c5 = clipOf ({});
                for (int i = 0; i < 5; ++i)
                    c5.notes.push_back ({ i * 0.5, 0.5, 72, 100 });
                c5.notes.push_back ({ 2.5, 1.0, 60, 100 });   // a half note: starts on the beat after the three-group, ends in the next bar
                const auto sc5 = notation::build (five, c5);
                rep.check (sc5.bars.size() == 2 && filled (sc5) && sc5.bars[0].num == 5 && sc5.bars[0].staff[0].size() == 5,
                           "score: 5/4 holds five quarter notes in a bar");
            }

            // a change of time signature and tempo in the middle of a clip
            {
                Project change;
                change.bpm = 120.0;
                change.tempoMarkers.push_back ({ 4.0, 90.0, 3, 4 });   // from bar 3 on: 3/4 at 90 bpm
                Clip cc = clipOf ({});
                for (int i = 0; i < 8; ++i)   // bars 1-2: a quarter on each beat
                    cc.notes.push_back ({ i * 0.5, 0.5, 72, 100 });
                for (int i = 0; i < 6; ++i)   // 3/4 at 90 bpm: a beat is 2/3 of a second
                    cc.notes.push_back ({ 4.0 + i * (60.0 / 90.0), 60.0 / 90.0, 74, 100 });
                const auto sc = notation::build (change, cc);
                rep.check (sc.bars.size() == 4 && sc.bars[0].num == 4 && sc.bars[1].num == 4 && sc.bars[2].num == 3 && sc.bars[3].num == 3 && filled (sc)
                               && sc.bars[2].showSignature && ! sc.bars[1].showSignature && sc.bars[2].number == 3 && sc.bars[3].number == 4
                               && sc.bars[2].staff[0].size() == 3 && sc.bars[3].staff[0].size() == 3 && std::abs (sc.bars[2].start - 4.0) < 1.0e-6,
                           "score: a time signature and tempo change in the middle of the clip starts new bars with the new signature");
            }

            // thirty-seconds
            {
                Clip fast = clipOf ({});   // a beat: four sixteenths, then a beat of eight thirty-seconds
                for (int i = 0; i < 4; ++i)
                    fast.notes.push_back ({ i * 0.125, 0.125, 72, 100 });
                for (int i = 0; i < 8; ++i)
                    fast.notes.push_back ({ 0.5 + i * 0.0625, 0.0625, 74, 100 });
                fast.notes.push_back ({ 1.0, 1.0, 76, 100 });
                const auto sf = notation::build (np, fast);
                const auto& ev = sf.bars.empty() ? std::vector<notation::Event>() : sf.bars[0].staff[0];
                rep.check (ev.size() >= 13 && ev[0].type == 4 && ev[3].type == 4 && ev[4].type == 5 && ev[11].type == 5 && ev[0].beam != ev[4].beam && filled (sf),
                           "score: fast notes are written as thirty-seconds where the sixteenths do not fit");
            }

            Clip wild = clipOf ({ { 0, 1, 72 } });   // notes at absurd places (a broken file or script) are left out, not allocated for
            wild.notes.push_back ({ 1.0e12, 1.0, 60, 100 });
            wild.notes.push_back ({ std::numeric_limits<double>::infinity(), 1.0, 60, 100 });
            const auto wildScore = notation::build (np, wild);
            rep.check (wildScore.bars.size() == 1 && filled (wildScore), "score: notes at absurd times are ignored");
            Clip mess = clipOf ({});
            juce::Random rnd (11);
            for (int i = 0; i < 80; ++i)
                mess.notes.push_back ({ rnd.nextDouble() * 18.0, 0.04 + rnd.nextDouble() * 1.5, 40 + rnd.nextInt (50), 90 });
            const auto messy = notation::build (np, mess);
            rep.check (filled (messy) && ! messy.bars.empty(), "score: random notes still fill every bar of both staves exactly");
        }

        // two MIDI clips merge
        Clip m1;
        m1.type = Clip::Type::midi;
        m1.name = "m";
        m1.start = 0.0;
        m1.length = 1.0;
        m1.notes.push_back ({ 0.5, 0.25, 60, 90 });
        Clip m2 = m1;
        m2.id = juce::Uuid();
        m2.start = 2.0;
        m2.notes = { { 0.25, 0.25, 64, 100 } };
        gt.clips = { m1, m2 };
        auto merged = glueClips (project, engine, { m1.id, m2.id });
        rep.check (merged.glued == 2 && gt.clips.size() == 1 && gt.clips[0].notes.size() == 2 && std::abs (gt.clips[0].length - 3.0) < 1.0e-6
                       && std::abs (gt.clips[0].notes[1].start - 2.25) < 1.0e-6,
                   "gluing MIDI clips merges their notes at the right times");
        gt.solo = false;
        project.sendMix();
    }

    // Key bindings: Reaper's defaults, rebinding steals a key from its old owner, changes persist
    {
        using KP = juce::KeyPress;
        const auto ctrlMod = juce::ModifierKeys (juce::ModifierKeys::ctrlModifier);
        const auto shiftMod = juce::ModifierKeys (juce::ModifierKeys::shiftModifier);
        juce::PropertiesFile::Options options;
        options.applicationName = "DawCheck";
        options.filenameSuffix = ".settings";
        options.folderName = work.getFullPathName();
        juce::PropertiesFile settings (work.getChildFile ("keys.settings"), options);

        Shortcuts keys;
        keys.load (&settings);
        rep.check (keys.find (KP (KP::spaceKey)) == miPlayPause && keys.find (KP ('Z', ctrlMod, 0)) == miUndo, "default keys: Space pauses, Ctrl+Z undoes");
        rep.check (keys.find (KP ('Z', ctrlMod.withFlags (juce::ModifierKeys::shiftModifier), 0)) == miRedo && keys.find (KP ('R', ctrlMod, 0)) == miRecord && keys.find (KP ('R', juce::ModifierKeys(), 0)) == miLoop,
                   "default keys: Ctrl+Shift+Z redoes, Ctrl+R records, R repeats");
        rep.check (keys.find (KP ('=', shiftMod, '+')) == miZoomIn, "a shifted '+' finds the zoom-in command");

        keys.assign (miSplit, KP ('Q', juce::ModifierKeys(), 0), true);
        rep.check (keys.find (KP ('Q', juce::ModifierKeys(), 0)) == miSplit && ! keys.find (KP ('S', juce::ModifierKeys(), 0)), "a command can be moved to another key");
        keys.assign (miSplit, KP ('X', ctrlMod, 0), false);
        rep.check (keys.find (KP ('X', ctrlMod, 0)) == miSplit && keys.keysFor (miCut).empty(), "taking a key from another command unbinds it there");

        Shortcuts again;
        again.load (&settings);
        rep.check (again.find (KP ('X', ctrlMod, 0)) == miSplit && again.find (KP ('Q', juce::ModifierKeys(), 0)) == miSplit && again.keysFor (miCut).empty(),
                   "changed keys are remembered");

        again.resetAll();
        Shortcuts third;
        third.load (&settings);
        rep.check (third.find (KP ('S', juce::ModifierKeys(), 0)) == miSplit && third.find (KP ('X', ctrlMod, 0)) == miCut, "reset all brings the defaults back");
    }

    // Audio to MIDI: A3 from 0.5 s to 1.5 s, then E4 from 1.5 s to 2.5 s
    {
        const double rate = 44100.0;
        juce::AudioBuffer<float> tones (1, (int) (rate * 3.0));
        tones.clear();
        for (int i = 0; i < tones.getNumSamples(); ++i)
        {
            const double t = i / rate;
            const double f = t >= 0.5 && t < 1.5 ? 220.0 : t >= 1.5 && t < 2.5 ? 329.63 : 0.0;
            if (f > 0.0)
                tones.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * f * t));
        }
        juce::String error;
        const auto notes = audioToMidi (tones, 0, tones.getNumSamples(), rate, error);
        rep.check (error.isEmpty(), "audio to MIDI runs " + error);
        auto find = [&] (int n) { return std::find_if (notes.begin(), notes.end(), [n] (auto& d) { return d.note == n; }); };
        const auto a = find (57), e = find (64);
        rep.check (a != notes.end() && std::abs (a->start - 0.5) < 0.1 && std::abs (a->length - 1.0) < 0.25,
                   "audio to MIDI finds A3 at 0.5 s for 1 s (" + juce::String (notes.size()) + " notes)");
        rep.check (e != notes.end() && std::abs (e->start - 1.5) < 0.1 && std::abs (e->length - 1.0) < 0.25, "audio to MIDI finds E4 at 1.5 s for 1 s");
    }

    // A folder's chevron goes through half height both ways
    {
        Track f;
        juce::String seen;
        for (int i = 0; i < 5; ++i)
        {
            f.clickFold();
            seen << (f.halfFolded ? "half " : f.collapsed ? "closed " : "open ");
        }
        rep.check (seen == "half closed half open half ", "folder folds in two steps: " + seen);
    }

    // Chords: a progression of one chord per second, then the same through Basic Pitch from sine tones
    {
        const std::vector<std::vector<int>> progression { { 48, 52, 55 }, { 45, 48, 52 }, { 41, 45, 48 }, { 43, 47, 50, 53 }, { 40, 47, 52 }, { 52, 55, 60 } };
        const juce::StringArray expected { "C", "Am", "F", "G7", "E5", "C/E" };
        std::vector<DetectedNote> notes;
        std::vector<double> beats;
        for (size_t i = 0; i < progression.size(); ++i)
        {
            for (int n : progression[i])
                notes.push_back ({ (double) i, 1.0, n, 100 });
            beats.push_back ((double) i);
        }
        beats.push_back ((double) progression.size());
        auto names = [] (const std::vector<Chord>& chords)
        {
            juce::StringArray list;
            for (auto& c : chords)
                list.add (c.name);
            return list;
        };
        const auto exact = names (chordsFromNotes (notes, beats));
        rep.check (exact == expected, "chords from notes: " + exact.joinIntoString (" "));

        const double rate = 44100.0;
        juce::AudioBuffer<float> tones (1, (int) (rate * 4.0));
        tones.clear();
        for (int i = 0; i < tones.getNumSamples(); ++i)
        {
            const double t = i / rate;
            for (int n : progression[(size_t) t])
                tones.addSample (0, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz (n + 12) * t));
        }
        juce::String error;
        const auto heard = names (chordsFromNotes (audioToMidi (tones, 0, tones.getNumSamples(), rate, error), { 0.0, 1.0, 2.0, 3.0, 4.0 }));
        rep.check (error.isEmpty() && heard == juce::StringArray { "C", "Am", "F", "G7" }, "chords from audio: " + heard.joinIntoString (" ") + error);

        // stored in the source's seconds: they stay with the sound when the clip is trimmed, and go with their take
        Project pr;
        Clip c;
        c.file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("a.wav");
        c.start = 2.0;
        c.length = 4.0;
        c.chords = { { c.file, 0.0, 2.0, "C" }, { c.file, 2.0, 4.0, "Am" } };
        c.trimStart (3.0);
        const auto left = clipChords (pr, c);
        rep.check (left.size() == 1 && left[0].name == "Am" && left[0].start == 0.0 && std::abs (left[0].end - 1.0) < 1.0e-6, "chords follow a trimmed clip");
        c.file = c.file.getSiblingFile ("b.wav");
        rep.check (clipChords (pr, c).empty(), "chords of another take are not shown");

        auto text = [&] (const Clip& clip)
        {
            juce::String s;
            for (auto& ch : clipChords (pr, clip))
                s << ch.name << " " << juce::String (ch.start, 1) << "-" << juce::String (ch.end, 1) << ";";
            return s;
        };
        Clip m;
        m.type = Clip::Type::midi;
        m.length = 4.0;
        m.showChords = true;
        for (int n : { 60, 64, 67 })
            m.notes.push_back ({ 0.0, 4.0, n, 100 });
        setChord (pr, m, 0.0, "Cadd9");
        setChord (pr, m, 2.0, "G");
        rep.check (! m.showChords && text (m) == "Cadd9 0.0-2.0;G 2.0-4.0;", "a chord renamed and one added by hand: " + text (m));
        setChord (pr, m, 0.0, {});
        rep.check (text (m) == "G 2.0-4.0;", "a chord removed by hand: " + text (m));
    }

    // Stem separation: the stems of a mix add up to the mix (needs the model, which is a download)
    if (! stemModel (false).installed())
        rep.log << "skip  the stem model is not downloaded, stem separation not checked\n";
    else
    {
        const double rate = 44100.0;
        juce::AudioBuffer<float> mix (2, (int) (rate * 12.0));
        juce::Random rng (7);
        for (int i = 0; i < mix.getNumSamples(); ++i)
        {
            const double t = i / rate;
            const float bass = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 55.0 * t);
            const float lead = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * (440.0 + 20.0 * std::sin (t * 5.0)) * t);
            const float hit = std::fmod (t, 0.5) < 0.05 ? 0.4f * (rng.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-std::fmod (t, 0.5) * 60.0) : 0.0f;
            mix.setSample (0, i, bass + lead + hit);
            mix.setSample (1, i, bass + 0.8f * lead + hit);
        }
        if (const auto path = juce::SystemStats::getEnvironmentVariable ("DAW_STEM_TEST_FILE", {}); path.isNotEmpty())   // real music, when given
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            if (std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (path))); reader != nullptr && reader->sampleRate == rate)
            {
                mix.setSize (2, (int) reader->lengthInSamples);
                reader->read (&mix, 0, mix.getNumSamples(), 0, true, true);
            }
        }
        Stems stems;
        const auto began = juce::Time::getMillisecondCounterHiRes();
        const auto error = separateStems (stemModel (false), mix, 0, mix.getNumSamples(), rate, stems);
        rep.log << "info  stem separation of " << juce::String (mix.getNumSamples() / rate, 0) << " s took " << juce::String ((juce::Time::getMillisecondCounterHiRes() - began) / 1000.0, 1) << " s\n";
        rep.check (error.isEmpty() && stems.audio.size() == 4, "stem separation runs " + error);
        if (error.isEmpty() && stems.audio.size() == 4)
        {
            double err = 0.0, ref = 0.0;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < mix.getNumSamples(); ++i)
                {
                    float sum = 0.0f;
                    for (auto& s : stems.audio)
                        sum += s.getSample (c, i);
                    const double d = sum - mix.getSample (c, i);
                    err += d * d;
                    ref += (double) mix.getSample (c, i) * mix.getSample (c, i);
                }
            const double snr = 10.0 * std::log10 (ref / juce::jmax (err, 1.0e-12));
            rep.check (snr > 15.0, "the stems add up to the mix (" + juce::String (snr, 1) + " dB)");
        }
    }

    // Mix doctor: loudness, clipping, phase, and what it says about a mix
    {
        const double rate = 48000.0;
        auto tone = [&] (double freq, float amp, float rightSign = 1.0f, int seconds = 6)
        {
            juce::AudioBuffer<float> b (2, (int) (rate * seconds));
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / rate);
                b.setSample (0, i, v);
                b.setSample (1, i, rightSign * v);
            }
            return b;
        };
        const auto a = analyzeSignal (tone (1000.0, 0.1f), rate);
        rep.check (std::abs (a.lufs + 20.0f) < 0.6f, "mix doctor: a 0.1 stereo sine at 1 kHz is about -20 LUFS (" + juce::String (a.lufs, 2) + ")");
        rep.check (std::abs (a.peakDb + 20.0f) < 0.1f && a.clippedRuns == 0 && a.correlation > 0.99f, "mix doctor: peak -20 dB, no clipping, mono");
        rep.check (a.share[4] > 0.95f, "mix doctor: 1 kHz lands in the 500 Hz-2 kHz band");
        rep.check (analyzeSignal (tone (1000.0, 0.1f, -1.0f), rate).correlation < -0.99f, "mix doctor: opposite phase gives correlation -1");
        auto loud = tone (1000.0, 2.0f);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < loud.getNumSamples(); ++i)
                loud.setSample (c, i, juce::jlimit (-1.0f, 1.0f, loud.getSample (c, i)));
        rep.check (analyzeSignal (loud, rate).clippedRuns >= 1, "mix doctor: a hard-clipped sine is found clipping");

        {
            // Trouble Spot: two tracks clash at 240 Hz from 4 to 5 s of a 12 s song with a steady tone at 1 kHz
            auto mix = tone (1000.0, 0.1f, 1.0f, 12), bass = tone (235.0, 0.2f, 1.0f, 12), guitar = tone (245.0, 0.1f, 1.0f, 12);
            for (int c = 0; c < 2; ++c)
                for (auto* b : { &bass, &guitar })
                    mix.addFrom (c, (int) (4.0 * rate), *b, c, (int) (4.0 * rate), (int) rate);
            const auto peaks = troubleSpot::find (mix, rate, 4.0, 5.0);
            rep.check (! peaks.empty() && std::abs (troubleSpot::centre (peaks[0].band) - 240.0f) < 30.0f,
                       "trouble spot: the clash at 240 Hz is what sticks out (" + juce::String (peaks.empty() ? 0.0f : troubleSpot::centre (peaks[0].band), 0) + " Hz)");
            auto part = [&] (const juce::AudioBuffer<float>& b) { return troubleSpot::spectrum (b, rate, (int) (4.0 * rate), (int) rate); };
            const auto shares = troubleSpot::shares ({ part (bass), part (guitar), part (tone (1000.0, 0.1f, 1.0f, 12)) }, peaks.empty() ? 0 : peaks[0].band);
            rep.check (shares[0] > 0.7f && shares[1] > 0.1f && shares[2] < 0.01f,
                       "trouble spot: most of it is the bass, some the guitar (" + juce::String (shares[0], 2) + " / " + juce::String (shares[1], 2) + ")");
            const auto alone = troubleSpot::bandOnly (mix, rate, 240.0f);
            const auto kept = troubleSpot::spectrum (alone, rate, (int) (4.0 * rate), (int) rate), was = troubleSpot::spectrum (mix, rate, (int) (4.0 * rate), (int) rate);
            rep.check (kept[11] + kept[12] > 0.5 * (was[11] + was[12]) && kept[24] < 0.001 * was[24], "trouble spot: hearing the band alone keeps 240 Hz and drops 1 kHz");
            const auto elsewhere = troubleSpot::find (mix, rate, 8.0, 9.0);
            rep.check (std::none_of (elsewhere.begin(), elsewhere.end(), [] (auto& p) { return std::abs (troubleSpot::centre (p.band) - 240.0f) < 30.0f; }),
                       "trouble spot: and not where they are silent");
        }

        std::vector<NamedSignal> tracks;
        tracks.push_back ({ "Kick", 0.0f, analyzeSignal (tone (80.0, 0.3f), rate) });
        tracks.push_back ({ "Bass", 0.0f, analyzeSignal (tone (90.0, 0.3f), rate) });
        tracks.push_back ({ "Lead", 0.0f, analyzeSignal (tone (1000.0, 0.3f), rate) });
        tracks.push_back ({ "Pad", 0.0f, analyzeSignal (tone (2000.0, 0.3f), rate) });
        tracks.push_back ({ "Ghost", 0.0f, analyzeSignal (tone (1500.0, 0.005f), rate) });
        tracks.push_back ({ "Shout", 0.0f, analyzeSignal (tone (3000.0, 0.9f), rate) });
        const auto findings = diagnoseMix (tracks, analyzeSignal (tone (1000.0, 0.3f), rate));
        auto has = [&] (const juce::String& text) { return std::any_of (findings.begin(), findings.end(), [&] (auto& f) { return f.text.contains (text); }); };
        rep.check (has ("Kick and Bass"), "mix doctor: the kick and the bass masking each other are found");
        rep.check (has ("Ghost is far quieter"), "mix doctor: a track far under the rest is found");
        rep.check (has ("Shout sticks out"), "mix doctor: a track far above the rest is found");
        rep.check (std::any_of (findings.begin(), findings.end(), [] (auto& f) { return f.text.startsWith ("Ghost") && f.fix == Finding::Fix::gain && f.fixValue > 0.0f; }),
                   "mix doctor: the quiet track gets a gain fix upwards");
        rep.check (std::any_of (findings.begin(), findings.end(), [] (auto& f) { return f.fix == Finding::Fix::eqCut && f.fixValue < 0.0f && f.fixFreq > 60.0f && f.fixFreq < 120.0f; }),
                   "mix doctor: the masking of kick and bass gets an EQ cut in their band");
        rep.check (analyzeSignal (loud, rate).clipTimes.size() >= 1 && analyzeSignal (loud, rate).clipTimes.front() < 0.01f, "mix doctor: the clipped places are timed");

        const auto faders = autoBalance (tracks);
        float sumPower = 0.0f;
        for (size_t i = 0; i < tracks.size(); ++i)
            if (! tracks[i].metrics.silent)
                sumPower += std::pow (10.0f, (tracks[i].metrics.lufs + faders[i]) / 10.0f);
        rep.check (std::abs (-0.691f + 10.0f * std::log10 (sumPower) - (-14.0f - 0.0f)) < 6.0f && faders[4] > 5.9f && faders[5] < -5.0f,
                   "mix doctor: auto-balance brings the quiet track up (limit +6), the loud one down, and the sum near -14 LUFS (" + juce::String (-0.691f + 10.0f * std::log10 (sumPower), 1) + ", faders "
                       + juce::String (faders[4], 1) + " / " + juce::String (faders[5], 1) + ")");
        auto chord = [&] (float lowAmp)   // a tone in the middle of every third-octave band from 40 Hz up; the one at 90 Hz has lowAmp
        {
            juce::AudioBuffer<float> sum (2, (int) (rate * 6.0));
            sum.clear();
            for (int k = 3; k <= 28; ++k)
            {
                auto t = tone ((double) fineCentre (k) * 1.003, k == 6 ? lowAmp : 0.02f);
                for (int c = 0; c < 2; ++c)
                    sum.addFrom (c, 0, t, c, 0, sum.getNumSamples());
            }
            return analyzeSignal (sum, rate);
        };
        const auto fit = fitEq (chord (0.05f), chord (0.02f));
        rep.check (! fit.bands.empty() && fit.bands.front().gainDb < -3.0f && fit.bands.front().freq > 70.0f && fit.bands.front().freq < 115.0f && fit.rmsAfter < fit.rmsBefore * 0.6f,
                   "mix doctor: matching a mix with too much at 100 Hz gives a cut there (" + juce::String (fit.bands.empty() ? 0.0f : fit.bands.front().gainDb, 1) + " dB at "
                       + juce::String (fit.bands.empty() ? 0.0f : fit.bands.front().freq, 0) + " Hz, distance " + juce::String (fit.rmsBefore, 1) + " -> " + juce::String (fit.rmsAfter, 1) + ")");
        rep.check (fitEq (chord (0.02f), chord (0.02f)).bands.empty(), "mix doctor: two equal spectra need no EQ");
        const auto against = compareWithReference (analyzeSignal (tone (1000.0, 0.3f), rate), analyzeSignal (tone (80.0, 0.1f), rate));
        rep.check (std::any_of (against.begin(), against.end(), [] (auto& f) { return f.fix == Finding::Fix::masterEq; })
                       && std::any_of (against.begin(), against.end(), [] (auto& f) { return f.fix == Finding::Fix::masterGain && f.fixValue < 0.0f; }),
                   "mix doctor: a reference with another balance and level gives a master EQ and a gain fix");
    }

    // MP3 export through ffmpeg
    if (findFfmpeg() == juce::File())
        rep.log << "skip  ffmpeg not installed, mp3 export not checked\n";
    else
    {
        const auto mp3 = work.getChildFile ("out.mp3");
        const auto error = encodeMp3 (out, mp3);
        rep.check (error.isEmpty() && mp3.getSize() > 10000, "mp3 export works " + error);
    }

    // Our plugins loaded in this process follow the theme through DAW_DARK
    for (const bool on : { true, false })
    {
        theme::setDark (on);
        rep.check (juce::SystemStats::getEnvironmentVariable ("DAW_DARK", {}) == (on ? "1" : "0"),
                   juce::String ("theme: the plugins are told it is ") + (on ? "dark" : "light"));
    }

    // The remote control: the methods, the errors, the HTTP door and its secret
    // the click: its own outputs, accents inside the bar
    {
        Project p;
        p.reset (work.getChildFile ("click"));
        p.bpm = 120.0;
        p.timeSigNum = 7;
        p.timeSigDen = 8;
        p.clickGroups = "3+2, 2+2+3";
        rep.check (p.accentMask (7) == 0b0010100u && p.accentMask (5) == 0b01000u && p.accentMask (4) == 0, "accents: the group that fills the bar is taken");
        p.clickOut = 2;
        p.metronome = true;
        Engine e (p, plugins, pool);
        e.setNumOutputs (4);
        p.sendStructure();
        p.sendSettings();
        const double sr = e.getSampleRate();
        Rendered click;
        click.rate = sr;
        click.data.setSize (2, (int) (2.0 * sr) / 512 * 512);
        juce::AudioBuffer<float> o (4, 512);
        float inMix = 0.0f;
        e.setPosition (0.0);
        e.togglePlay();
        for (int at = 0; at < click.data.getNumSamples(); at += 512)
        {
            e.audioDeviceIOCallbackWithContext (nullptr, 0, o.getArrayOfWritePointers(), 4, 512, {});
            inMix = juce::jmax (inMix, o.getMagnitude (0, 0, 512), o.getMagnitude (1, 0, 512));
            for (int ch = 0; ch < 2; ++ch)
                click.data.copyFrom (ch, at, o, 2 + ch, 0, 512);
        }
        e.stop();
        const double beat = p.tempoAt (0.0).secondsPerBeat();
        auto pitch = [&] (int b) { return click.zeroCrossings (b * beat + 0.0005, b * beat + 0.0105); };
        rep.check (inMix == 0.0f && click.peak (0, 0.0, 0.1) > 0.05f && click.peak (1, 0.0, 0.1) > 0.05f, "click: only on the outputs of its own");
        rep.check (pitch (0) > pitch (2) && pitch (2) > pitch (1) && pitch (4) == pitch (2) && pitch (3) == pitch (1) && pitch (5) == pitch (1) && pitch (7) == pitch (0),
                   "click: 2+2+3 is heard in 7/8 (" + juce::String (pitch (0)) + ", " + juce::String (pitch (1)) + ", " + juce::String (pitch (2)) + ")");
    }

    // 4/4 over 7/8: the metronome plays both, and every beat is heard wherever the blocks fall
    {
        Project p;
        p.reset (work.getChildFile ("polyclick"));
        p.bpm = 133.7;
        p.timeSigNum = 7;
        p.timeSigDen = 8;
        p.polyNum = 4;
        p.polyDen = 4;
        const double sr = 48000.0;
        auto starts = [&] (const TempoMapRT& map, bool second, double from, double seconds, int step)   // the samples clicks begin at, with their pitch
        {
            std::vector<std::pair<juce::int64, int>> found;
            ClickVoice voice (second);
            const auto first = (juce::int64) std::llround (from * sr);
            juce::AudioBuffer<float> b (1, (int) (seconds * sr) / step * step);
            b.clear();
            for (int at = 0; at < b.getNumSamples(); at += step)
            {
                float* out[] { b.getWritePointer (0, at) };
                voice.render (&map, first + at, step, 1, true, 1.0f, out, 1);
            }
            const auto* d = b.getReadPointer (0);
            for (int i = 1, quiet = 1000; i + 480 < b.getNumSamples(); ++i, ++quiet)
                if (d[i] != 0.0f)
                {
                    if (quiet > 100)
                    {
                        int crossings = 0;
                        for (int k = i + 1; k < i + 480; ++k)
                            crossings += (d[k] > 0.0f) != (d[k - 1] > 0.0f) ? 1 : 0;
                        found.push_back ({ first + i - 1, crossings });   // a sine begins at nought
                    }
                    quiet = 0;
                }
            return found;
        };
        const auto map = makeTempoMap (p, sr);
        const double eighth = 60.0 / 133.7 / 2.0;
        auto exact = [&] (const std::vector<std::pair<juce::int64, int>>& clicks, double beat, int bar)
        {
            bool ok = (int) clicks.size() >= (int) (59.0 / beat);
            for (size_t i = 0; ok && i < clicks.size(); ++i)
                ok = clicks[i].first == std::llround ((double) i * beat * sr) && (clicks[i].second > clicks[1].second) == ((int) i % bar == 0);
            return ok;
        };
        rep.check (exact (starts (*map, false, 0.0, 60.0, 64), eighth, 7) && exact (starts (*map, false, 0.0, 60.0, 512), eighth, 7), "click: no beat is lost, the bar of 7/8 is accented");
        rep.check (exact (starts (*map, true, 0.0, 60.0, 64), eighth * 2.0, 4), "click: the second signature counts its own bars");

        // accents of the second signature, and different ones for the same signature in two parts of the song
        {
            Project a;
            a.reset (work.getChildFile ("accents"));
            a.bpm = 120.0;
            a.timeSigNum = 7;
            a.timeSigDen = 8;
            a.polyNum = 5;
            a.polyDen = 8;
            a.clickGroups = "2+2+3";
            a.clickPolyGroups = "4+4, 3+2";
            a.tempoMarkers = { { 1.75 * 2, 120.0, 7, 8, false, "3+2+2" }, { 1.75 * 4, 120.0, 7, 8 }, { 1.75 * 6, 120.0, 7, 8, false, "7" } };
            auto pattern = [&] (bool second, double from, int beats)   // 2 the bar, 1 a group, 0 the rest
            {
                const auto c = starts (*makeTempoMap (a, sr), second, from, beats * 0.25 + 0.02, 64);
                juce::String s;
                for (int i = 0; i < juce::jmin (beats, (int) c.size()); ++i)
                    s << (c[(size_t) i].second > (second ? 34 : 64) ? 2 : c[(size_t) i].second > (second ? 28 : 54) ? 1 : 0);
                return s;
            };
            const auto parts = pattern (false, 0.0, 14) + " " + pattern (false, 3.5, 7) + " " + pattern (false, 7.0, 7) + " " + pattern (false, 10.5, 7);
            rep.check (parts == "20101002010100 2001010 2010100 2000000", "accents: a tempo change brings its own, an empty one goes back to the metronome's (" + parts + ")");
            const auto poly = pattern (true, 0.0, 10);
            rep.check (poly == "2001020010", "accents: the second signature has its own (" + poly + ")");
            a.startGroups = "3+4";
            rep.check (pattern (false, 0.0, 7) == "2001000", "accents: the start of the project has its own too");
            a.checkpoint();
            a.startGroups = "1+6";
            a.tempoMarkers.clear();
            rep.check (a.undo() && a.startGroups == "3+4" && a.tempoMarkers.size() == 3 && a.tempoMarkers[0].groups == "3+2+2", "accents: undo");
            a.save();
            Project b;
            rep.check (b.load (a.projectFile()) && b.startGroups == "3+4" && b.clickPolyGroups == a.clickPolyGroups && b.tempoMarkers.size() == 3 && b.tempoMarkers[0].groups == "3+2+2"
                           && b.tempoMarkers[1].groups.isEmpty(),
                       "accents: saved with the session");
            rep.check (a.glideTempo (1.75 * 2, 1.75 * 4, 90.0, 0) && a.tempoAt (1.75 * 2 + 0.6).groups == "3+2+2" && a.tempoAt (30.0).groups == "7", "accents: a gradual change keeps them");
        }

        // through a gradual change the second signature goes on counting, then starts again
        const double bar = eighth * 7.0;
        rep.check (p.glideTempo (bar * 2.0, bar * 10.0, 90.0, 0), "click: a gradual change to try");
        const auto glide = makeTempoMap (p, sr);
        const auto segs = p.tempoSegments();
        const double to = segs.back().start;
        auto quarters = [&] (double s)   // from the start of the gradual change
        {
            double q = 0.0;
            for (auto& g : segs)
                if (g.start >= bar * 2.0 - 1.0e-6)
                    q += juce::jmax (0.0, juce::jmin (s, g.end) - g.start) * g.bpm / 60.0;
            return q;
        };
        const auto inside = starts (*glide, true, bar * 2.0, to - bar * 2.0 + 4.0, 64);
        bool counted = ! inside.empty();
        int n = 0, after = 0;
        for (auto& [sample, pitch] : inside)
        {
            const double t = (double) sample / sr;
            if (t < to - 0.001)
                counted = counted && std::abs (quarters (t) - n++) < 1.0e-3;
            else
                counted = counted && std::abs (t - to - after++ * 60.0 / 90.0) < 1.0e-3;
        }
        rep.check (counted && n == (int) std::ceil (quarters (to) - 1.0e-6) && after >= 5, "click: the second signature through a gradual change (" + juce::String (n) + ", " + juce::String (after) + ")");

        // in the engine it is a switch, and the count goes to the click's outputs
        auto play = [&]
        {
            Engine e (p, plugins, pool);
            p.sendStructure();
            p.sendSettings();
            juce::AudioBuffer<float> o (2, 512);
            e.setPosition (0.0);
            e.togglePlay();
            juce::AudioBuffer<float> heard (1, 90 * 512);
            for (int i = 0; i < 90; ++i)
            {
                e.audioDeviceIOCallbackWithContext (nullptr, 0, o.getArrayOfWritePointers(), 2, 512, {});
                heard.copyFrom (0, i * 512, o, 0, 0, 512);
            }
            e.stop();
            return heard;
        };
        p.metronome = true;
        auto rest = play();
        p.clickPoly = true;
        const auto both = play();
        const bool heardOne = rest.getMagnitude (0, rest.getNumSamples()) > 0.05f;
        ClickVoice alone (true);
        const auto own = makeTempoMap (p, Engine (p, plugins, pool).getSampleRate());
        for (int at = 0; at < rest.getNumSamples(); at += 512)   // the first signature and this together must be what was played
        {
            float* out[] { rest.getWritePointer (0, at) };
            alone.render (own.get(), at, 512, p.clickSound, p.clickAccent, juce::Decibels::decibelsToGain (p.clickDb), out, 1);
        }
        float off = 0.0f;
        for (int i = 0; i < rest.getNumSamples(); ++i)
            off = juce::jmax (off, std::abs (rest.getSample (0, i) - both.getSample (0, i)));
        rep.check (heardOne && off < 1.0e-5f, "click: the second signature is heard when it is switched on");
        p.save();
        Project q;
        rep.check (q.load (p.projectFile()) && q.clickPoly, "click: the switch is saved");
    }

    // a gradual tempo change
    {
        Project p;
        p.reset (work.getChildFile ("glide"));
        p.bpm = 120.0;
        auto& t = p.addTrack();
        Clip midi;
        midi.type = Clip::Type::midi;
        midi.start = 2.0;
        midi.length = 12.0;
        for (int b = 0; b < 24; ++b)
        {
            Note n;
            n.start = b * 0.5;
            n.length = 0.25;
            midi.notes.push_back (n);
        }
        t.clips.push_back (midi);
        Clip audio;
        audio.type = Clip::Type::audio;
        audio.file = sine;
        audio.start = 3.0;
        audio.length = 2.0;
        t.clips.push_back (audio);
        const auto barAt = [&] (double s) { const auto g = p.tempoAt (s); return (double) g.firstBar + (g.firstBeat + (s - g.start) / g.secondsPerBeat()) / g.num; };
        const bool done = p.glideTempo (2.0, 10.0, 60.0, 2);
        const auto segs = p.tempoSegments();
        bool falling = true, whole = true;
        for (size_t i = 1; i < segs.size(); ++i)
        {
            falling = falling && segs[i].bpm <= segs[i - 1].bpm + 1.0e-9;
            whole = whole && std::abs (segs[i].start - segs[i - 1].end) < 1.0e-9;
        }
        rep.check (done && segs.size() >= 17 && falling && whole && std::abs (segs.back().bpm - 60.0) < 1.0e-9, "gradual tempo: a step every beat, down to the new tempo");
        const double to = segs.back().start;
        rep.check (to > 12.0 && to < 18.0 && std::abs (barAt (to + 1.0e-7) - barAt (2.0) - 4.0) < 1.0e-4, "gradual tempo: four bars stay four bars (" + juce::String (to, 3) + " s)");
        bool onBeats = true;
        for (auto& n : t.clips[0].notes)
        {
            const double beats = barAt (t.clips[0].start + n.start + 1.0e-7) * 4.0;
            onBeats = onBeats && std::abs (beats - std::round (beats)) < 1.0e-3;
        }
        const auto& stretched = t.clips[1];
        bool rising = ! stretched.stretch.empty();
        for (size_t i = 1; i < stretched.stretch.size(); ++i)
            rising = rising && stretched.stretch[i].pos > stretched.stretch[i - 1].pos && stretched.stretch[i].src > stretched.stretch[i - 1].src;
        rep.check (onBeats, "gradual tempo: the notes stay on their beats");
        rep.check (rising && stretched.length > 2.0 && std::abs (barAt (stretched.start + 1.0e-7) * 4.0 - barAt (2.0) * 4.0 - 2.0) < 1.0e-3 && std::abs (stretched.stretch.back().src - 2.0) < 0.03,
                   "gradual tempo: the audio is stretched along");
        rep.check (std::abs (p.nearestBarLine (to + 0.1) - to) < 1.0e-6, "gradual tempo: bar lines are found after it");
        p.clickGroups = "1+3";
        p.clickOut = 4;
        t.editGroup = 3;
        p.save();
        Project q;
        rep.check (q.load (p.projectFile()) && q.tempoSegments().size() == segs.size() && std::abs (q.tempoSegments().back().start - to) < 1.0e-6 && q.clickGroups == "1+3" && q.clickOut == 4
                       && q.tracks[0]->editGroup == 3,
                   "gradual tempo, click and edit group come back from the file");
        rep.check (p.undo() && p.tempoSegments().size() == 1 && std::abs (p.tracks[0]->clips[1].length - 2.0) < 1.0e-9 && p.tracks[0]->clips[1].stretch.empty(), "gradual tempo: one undo takes all of it back");
    }

    // a hardware insert: out on 3/4, back on 3/4 through a cable that takes 700 samples; the other track waits for it
    {
        juce::AudioPluginFormatManager own;
        own.addFormat (new HardwareInsertFormat());
        Project p;
        p.reset (work.getChildFile ("insert"));
        Engine e (p, own, pool);
        juce::String said;
        e.onInsertMeasured = [&] (const juce::String& text) { said = text; };
        for (float pan : { -1.0f, 1.0f })
        {
            auto& t = p.addTrack();
            t.pan = pan;
            Clip c;
            c.type = Clip::Type::audio;
            c.file = sine;
            c.start = 0.2;
            c.length = 1.0;
            t.clips.push_back (c);
        }
        p.sendStructure();
        p.sendClips();
        p.sendMix();
        const auto file = work.getChildFile ("insert.wav");
        auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        auto same = [&] (Rendered& x)   // the biggest difference between the track with the insert and the one without
        {
            float worst = 0.0f;
            for (int i = 0; i < x.data.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (x.data.getSample (0, i) - x.data.getSample (1, i)));
            return worst;
        };
        e.addPlugin (p.tracks[0]->id, HardwareInsert::description());
        const auto slot = p.tracks[0]->plugins[0].id;
        for (int i = 0; i < 100 && e.getPluginInstance (slot) == nullptr; ++i)
            wait (20);
        rep.check (e.renderToFile (file, 0.0, 1.5, 0.0, {}).ok && read (file, pool.formatManager(), r) && same (r) < 0.001f && r.peak (0, 0.3, 1.0) > 0.45f,
                   "hardware insert: with nothing chosen the sound goes past");
        {
            LoopDevice device (e, 700);
            auto* insert = e.getPluginInstance (slot);
            rep.check (insert != nullptr, "hardware insert: loads like a plugin");
            if (insert != nullptr)
            {
                auto& params = insert->getParameters();
                auto choose = [&] (int index, const juce::String& text) { params[index]->setValueNotifyingHost (params[index]->getValueForText (text)); };
                choose (0, "3/4");
                choose (1, "3/4");
                wait (300);
                rep.check (insert->getLatencySamples() == 256, "hardware insert: starts with the latency the device reports (" + juce::String (insert->getLatencySamples()) + ")");
                params[5]->setValueNotifyingHost (1.0f);
                for (int i = 0; i < 200 && said.isEmpty(); ++i)
                    wait (20);
                wait (300);
                // the loop hands a block back one block later at the earliest: 512 more than the cable
                rep.check (insert->getLatencySamples() == 700 + 512 && params[5]->getValue() < 0.5f, "hardware insert: measures the way there and back (" + juce::String (insert->getLatencySamples()) + ")");
                auto result = std::make_shared<Engine::RenderResult>();
                e.setPosition (0.7);
                std::atomic<bool> finished { false };
                std::thread render ([&] { *result = e.renderToFile (file, 0.0, 1.5, 0.0, {}); finished = true; });   // as the app does: not on the message thread
                while (! finished)
                    wait (20);
                render.join();
                const bool got = result->ok && read (file, pool.formatManager(), r);
                rep.check (got && r.data.getNumSamples() == (int) (1.5 * r.rate) && same (r) < 0.001f && r.peak (0, 0.3, 1.0) > 0.45f && r.peak (0, 0.0, 0.19) < 0.001f,
                           "hardware insert: a render goes through it in time with the rest (" + juce::String (got ? same (r) : -1.0f, 4) + ") " + result->error);
                rep.check (std::abs (e.getPositionSeconds() - 0.7) < 1.0e-3, "hardware insert: the play position is back after the render");
                Engine::RenderFormat format;
                format.tapTrack = p.tracks[0]->id;
                rep.check (e.renderToFile (file, 0.0, 1.5, 0.0, {}, format).ok && read (file, pool.formatManager(), r) && r.peak (0, 0.3, 1.0) > 0.45f && r.peak (0, 0.0, 0.19) < 0.001f,
                           "hardware insert: one track is rendered through it, for freezing");
                rep.check (! e.renderToFile (file, 0.0, 1.5, 0.0, [] (float) { return false; }).ok && ! file.exists(), "hardware insert: its render can be cancelled");
                e.setFuse (true, -20.0f);
                const auto loud = e.renderToFile (file, 0.0, 1.5, 0.0, {});
                rep.check (! loud.ok && loud.error.isNotEmpty() && ! file.exists(), "hardware insert: a render that the safety fuse silenced is not passed off as good");
                e.setFuse (false, 0.0f);
                juce::MemoryBlock state;
                insert->getStateInformation (state);
                HardwareInsert copy;
                copy.setStateInformation (state.getData(), (int) state.getSize());
                rep.check (copy.chosen() && std::abs (copy.getParameters()[4]->getValue() - params[4]->getValue()) < 1.0e-6f, "hardware insert: keeps its settings");
            }
        }
        const auto refused = e.renderToFile (file, 0.0, 1.5, 0.0, {});
        rep.check (! refused.ok && refused.error.isNotEmpty() && ! file.exists(), "hardware insert: without the device the render says why it cannot run");
        e.setBypassed (p.tracks[0]->plugins[0].id, true);
        wait (100);
        rep.check (e.renderToFile (file, 0.0, 1.5, 0.0, {}).ok && read (file, pool.formatManager(), r) && same (r) < 0.001f, "hardware insert: bypassed it is not in the way");
    }

    {
        using apijson::Obj;
        const auto dir = work.getChildFile ("api");
        dir.createDirectory();
#if JUCE_WINDOWS
        _putenv_s ("DAW_SETTINGS_DIR", dir.getChildFile ("settings").getFullPathName().toRawUTF8());   // its own settings, not the user's
#else
        setenv ("DAW_SETTINGS_DIR", dir.getChildFile ("settings").getFullPathName().toRawUTF8(), 1);
#endif
        Project::sessionsRoot() = dir.getChildFile ("sessions");
        const auto apiSine = makeSine (dir, 44100.0, 2.0, 1000.0, 0.5f);
        {
            AppState state;
            state.engine->deviceManager.closeAudioDevice();   // the checks never make a sound on the real device: the MIDI control one plays a loud tone
            Api api (state, {});
            auto call = [&] (const char* method, juce::var params = {}) { return api.call (method, params); };
            auto fails = [&] (const char* method, juce::var params)
            {
                try { api.call (method, params); }
                catch (const ApiError&) { return true; }
                return false;
            };
            call ("session.new");
            rep.check (call ("api.methods").size() > 100, "api: lists its methods");

            call ("track.add", Obj().set ("name", "Scrap"));
            call ("session.save");
            const auto scrap = state.project.folder;
            state.discardUntitled();
            rep.check (! scrap.exists() && state.project.tracks.empty() && state.project.isUntitled(), "discarding an unsaved session deletes it");
            call ("track.add", Obj().set ("name", "Scrap"));
            call ("session.save");
            const auto temp = state.project.folder;
            call ("session.saveAs", Obj().set ("name", "Kept"));
            rep.check (! temp.exists() && state.project.folder.getFileName() == "Kept" && state.project.projectFile().existsAsFile(),
                       "api: session.saveAs takes the session out of /tmp");
            call ("session.new");

            // the razor area: only the part inside it is edited
            {
                for (auto* name : { "A", "B", "C" })
                    call ("track.add", Obj().set ("name", name));
                auto& tracks = state.project.tracks;
                const auto fill = [&]
                {
                    for (size_t i = 0; i < 3; ++i)
                    {
                        Clip c;
                        c.type = i == 1 ? Clip::Type::midi : Clip::Type::audio;
                        c.start = 1.0;
                        c.length = 4.0;
                        if (i == 1)
                            for (int n = 0; n < 4; ++n)
                                c.notes.push_back ({ n + 0.25, 0.5, 60 + n, 100 });
                        else
                            c.file = apiSine;
                        tracks[i]->clips = { c };
                    }
                };
                // the clips of a track as "start-end" in the order of time
                const auto at = [&] (size_t i)
                {
                    std::vector<std::pair<double, double>> parts;
                    for (auto& c : tracks[i]->clips)
                        parts.push_back ({ c.start, c.end() });
                    std::sort (parts.begin(), parts.end());
                    juce::StringArray text;
                    for (auto& [a, b] : parts)
                        text.add (juce::String (a, 2) + "-" + juce::String (b, 2));
                    return text.joinIntoString (" ");
                };
                const auto area = [&] (double from, double to, juce::Array<juce::var> names) { return call ("razor.set", Obj().set ("start", from).set ("end", to).set ("tracks", names)); };
                const auto says = [&] (const juce::String& what, size_t i, const juce::String& expected) { rep.check (at (i) == expected, "razor: " + what + " (" + at (i) + ")"); };

                fill();
                area (2.0, 3.0, { "A", "B" });
                call ("razor.move", Obj().set ("by", 4.0));
                says ("audio moves out of the middle", 0, "1.00-2.00 3.00-5.00 6.00-7.00");
                says ("MIDI moves along", 1, "1.00-2.00 3.00-5.00 6.00-7.00");
                says ("other tracks stay", 2, "1.00-5.00");
                double offset = -1.0;
                int pitch = 0;
                for (auto& c : tracks[0]->clips)
                    if (c.start > 5.5)
                        offset = c.offset;
                for (auto& c : tracks[1]->clips)
                    if (c.start > 5.5 && c.notes.size() == 1)
                        pitch = c.notes[0].note;
                rep.check (std::abs (offset - 1.0) < 1.0e-6 && pitch == 61, "razor: the moved part keeps its own sound and notes");
                call ("edit.undo");
                rep.check (at (0) == "1.00-5.00" && at (1) == "1.00-5.00", "razor: a move is one undo");

                area (2.0, 3.0, { "A" });
                call ("razor.move", Obj().set ("by", 0.5).set ("copy", true));
                says ("a copy replaces what is under it, its own source too", 0, "1.00-2.50 2.50-3.50 3.50-5.00");
                call ("edit.undo");
                area (1.0, 2.0, { "A" });
                call ("razor.move", Obj().set ("by", 2.0).set ("rows", 2));
                says ("the source track gives the part away", 0, "2.00-5.00");
                says ("another track takes it in place of its own", 2, "1.00-3.00 3.00-4.00 4.00-5.00");
                call ("edit.undo");

                area (1.005, 4.995, { "A" });
                call ("razor.delete");
                says ("no slivers are left at the edges", 0, "");
                call ("edit.undo");
                area (2.0, 3.0, { "A" });
                state.project.rippleMode = 1;
                call ("razor.delete");
                state.project.rippleMode = 0;
                says ("delete with ripple closes the gap", 0, "1.00-2.00 2.00-4.00");
                call ("edit.undo");
                area (2.0, 3.0, { "A" });
                call ("razor.split");
                says ("split cuts at both edges", 0, "1.00-2.00 2.00-3.00 3.00-5.00");
                call ("edit.undo");

                area (0.5, 2.0, { "A", "B" });
                call ("razor.copy");
                call ("clip.paste", Obj().set ("at", 10.0));
                says ("paste keeps the silence at the start", 0, "1.00-5.00 10.50-11.50");
                says ("paste goes to every track", 1, "1.00-5.00 10.50-11.50");
                call ("edit.undo");
                call ("clip.paste", Obj().set ("at", 2.0));
                says ("paste replaces, the silence too", 0, "1.00-2.00 2.50-3.50 3.50-5.00");
                call ("edit.undo");

                tracks[1]->clips[0].loopLength = 1.0;
                tracks[1]->clips[0].notes = { { 0.25, 0.5, 60, 100 } };
                area (3.0, 4.0, { "B" });
                call ("razor.move", Obj().set ("by", 5.0));
                bool looped = tracks[1]->clips.size() == 3;
                for (auto& c : tracks[1]->clips)
                    looped = looped && ! c.notes.empty();
                rep.check (looped, "razor: a part of a looped MIDI clip keeps its repeats");
                call ("edit.undo");

                Take take;
                take.file = apiSine;
                take.offset = 0.25;
                tracks[0]->clips[0].takes = { take };
                area (2.0, 3.0, { "A" });
                call ("razor.move", Obj().set ("by", 6.0));
                bool takes = false;
                for (auto& c : tracks[0]->clips)
                    takes = takes || (c.start > 7.5 && c.takes.size() == 1 && std::abs (c.takes[0].offset - 1.25) < 1.0e-6);
                rep.check (takes, "razor: the takes are cut at the same place");
                call ("edit.undo");

                tracks[0]->editGroup = tracks[2]->editGroup = 1;
                rep.check (area (2.0, 3.0, { "A" })["tracks"].size() == 2, "razor: the area covers the whole edit group");
                tracks[2]->frozen = true;
                rep.check (area (2.0, 3.0, { "A" })["tracks"].size() == 1, "razor: a frozen track is left out");
                call ("session.new");
                rep.check (! state.hasRazor(), "razor: a new session has no area");
            }

            if (const auto built = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("VST3"); built.isDirectory())
            {
                juce::StringArray scanFailed;
                scanForPlugins (state.formats, state.knownPlugins, { built.getFullPathName() }, work.getChildFile ("pedal.txt"), {}, scanFailed);
                for (auto& d : state.knownPlugins.getTypes())   // an installed copy has the same name: the ones just built are meant
                    if (! juce::File (d.fileOrIdentifier).isAChildOf (built))
                        state.knownPlugins.removeType (d);

                // a session may come from anyone: a plugin loads only from the scanned list, never from the path in the file
                {
                    call ("session.new");
                    call ("track.add", Obj().set ("name", "Foreign"));
                    const auto clip = call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", "Foreign"))["id"].toString();
                    auto& engine = *state.engine;
                    juce::PluginDescription utility;
                    for (auto& d : state.knownPlugins.getTypes())
                        if (d.name == "Utility")
                            utility = d;
                    const auto slots = [&]
                    {
                        std::vector<PluginSlot> all;
                        state.project.eachChain ([&] (auto& chain) { all.insert (all.end(), chain.begin(), chain.end()); });
                        return all;
                    };
                    const auto put = [&] (const juce::PluginDescription& desc)   // on the master, the track and the clip, as a session file does
                    {
                        PluginSlot s;
                        s.desc = desc;
                        s.state.append ("kept", 4);
                        for (auto* chain : { &state.project.masterTrack.plugins, &state.project.tracks[0]->plugins, &state.project.tracks[0]->clips[0].plugins })
                        {
                            s.id = juce::Uuid();
                            *chain = { s };
                        }
                        state.project.sendStructure();
                    };
                    const auto wait = [&]
                    {
                        for (int i = 0; i < 300 && ! [&] { auto a = slots(); return std::all_of (a.begin(), a.end(), [&] (auto& s) { return engine.getPluginInstance (s.id) != nullptr || engine.pluginFailed (s.id); }); }(); ++i)
                            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                    };
                    const auto loaded = [&] { auto a = slots(); return std::count_if (a.begin(), a.end(), [&] (auto& s) { return engine.getPluginInstance (s.id) != nullptr; }); };
                    const auto missing = [&] { auto a = slots(); return std::count_if (a.begin(), a.end(), [&] (auto& s) { return engine.pluginFailed (s.id); }); };

                    state.knownPlugins.removeType (utility);
                    put (utility);   // a real plugin at a real path, but not scanned
                    wait();
                    engine.syncPluginStates();
                    const auto after = slots();
                    rep.check (after.size() == 3 && loaded() == 0 && missing() == 3, "plugins: one that was not scanned does not load on a track, the master or a clip");
                    rep.check (std::all_of (after.begin(), after.end(), [] (auto& s) { return s.state.getSize() == 4; }), "plugins: a missing one keeps its settings");

                    state.knownPlugins.addType (utility);
                    engine.retryPlugins();
                    wait();
                    rep.check (loaded() == 3 && missing() == 0, "plugins: the missing ones load once they are scanned");

                    auto elsewhere = utility;
                    elsewhere.fileOrIdentifier = work.getChildFile ("Elsewhere.vst3").getFullPathName();
                    put (elsewhere);
                    wait();
                    const auto pick = engine.scanned (elsewhere);
                    rep.check (loaded() == 3 && pick && pick->fileOrIdentifier == utility.fileOrIdentifier, "plugins: the path comes from the scan, not from the session");

                    state.knownPlugins.removeType (utility);
                    waitForMedia (state.media, apiSine);
                    call ("clip.glue", Obj().set ("clips", juce::Array<juce::var> { clip }));
                    const auto& left = state.project.tracks[0]->clips;
                    Rendered glued;
                    read (left[0].file, state.media.formatManager(), glued);
                    rep.check (left.size() == 1 && left[0].plugins.empty() && glued.peak (0, 0.2, 0.8) > 0.05f, "plugins: glue passes the sound through one that was not scanned");
                    state.knownPlugins.addType (utility);

                    put (HardwareInsert::description());
                    wait();
                    const auto& onClip = state.project.tracks[0]->clips[0].plugins;
                    rep.check (onClip.size() == 1 && engine.pluginFailed (onClip[0].id) && engine.getPluginInstance (state.project.tracks[0]->plugins[0].id) != nullptr,
                               "plugins: a session cannot put a hardware insert on a clip");
                    call ("session.new");
                }

                // subprojects: tracks in a session of their own, one clip in the song
                {
                    const auto says = [&] (bool ok, const juce::String& what) { rep.check (ok, "subprojects: " + what); };
                    auto& pr = state.project;
                    auto& engine = *state.engine;
                    call ("session.new");
                    const auto add = [&] (const char* name, double at)
                    {
                        call ("track.add", Obj().set ("name", name));
                        call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", name).set ("at", at));
                    };
                    add ("One", 2.0);
                    add ("Two", 3.0);
                    add ("Stays", 0.0);
                    call ("track.set", Obj().set ("track", "One").set ("volumeDb", -6.0).set ("pan", -0.5));
                    call ("track.set", Obj().set ("track", "Two").set ("volumeDb", -9.0).set ("pan", 0.7));
                    call ("track.set", Obj().set ("track", "master").set ("volumeDb", -3.0));
                    call ("plugin.setParam", Obj().set ("slot", call ("plugin.add", Obj().set ("track", "One").set ("plugin", "Utility"))["id"]).set ("param", "Gain").set ("value", 0.4));
                    const juce::Array<juce::var> both { "One", "Two" };
                    says (fails ("subproject.create", Obj().set ("tracks", both).set ("name", "Pair")), "a song that was never saved is refused");
                    call ("session.saveAs", Obj().set ("name", "SubSong"));

                    const auto wait = [&]
                    {
                        for (int i = 0; i < 300 && engine.pluginsLoading(); ++i)
                            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                        for (auto& t : pr.tracks)
                            for (auto& c : t->clips)
                                waitForMedia (state.media, c.file);
                    };
                    const auto render = [&]
                    {
                        wait();
                        Rendered x;
                        const auto wav = work.getChildFile ("sub.wav");
                        engine.renderToFile (wav, 0.0, 0.1, 0.0, {});   // the faders settle
                        engine.renderToFile (wav, 0.0, 12.0, 0.0, {});
                        read (wav, state.media.formatManager(), x);
                        return x;
                    };
                    const auto worst = [] (const Rendered& a, const Rendered& b)
                    {
                        float most = a.data.getNumSamples() == b.data.getNumSamples() && a.data.getNumSamples() > 0 ? 0.0f : 1.0f;
                        for (int ch = 0; ch < 2; ++ch)
                            for (int i = 0; i < juce::jmin (a.data.getNumSamples(), b.data.getNumSamples()); ++i)
                                most = juce::jmax (most, std::abs (a.data.getSample (ch, i) - b.data.getSample (ch, i)));
                        return most;
                    };

                    call ("send.add", Obj().set ("track", "Two").set ("to", "Stays"));
                    const auto cut = call ("subproject.create", Obj().set ("tracks", both).set ("dryRun", true))["cut"];
                    says (cut.size() == 1 && cut[0].toString().startsWith ("Two") && cut[0].toString().endsWith ("Stays") && pr.tracks.size() == 3, "a send to a track that stays is listed");
                    call ("edit.undo");

                    const auto before = render();
                    const auto made = call ("subproject.create", Obj().set ("tracks", both).set ("name", "Pair"));
                    const juce::Uuid clipId (made["clip"].toString());
                    const auto folder = pr.subprojectsFolder().getChildFile ("Pair");
                    const auto wav = folder.getChildFile ("render.wav");
                    const auto after = render();
                    says (pr.tracks.size() == 2 && pr.tracks[0]->name == "Pair" && made["cut"].size() == 0 && before.peak (0, 2.1, 2.9) > 0.01f && worst (before, after) < 1.0e-4f,
                          "the song sounds the same (difference " + juce::String (worst (before, after), 6) + ")");
                    call ("edit.undo");
                    says (pr.tracks.size() == 3 && worst (before, render()) < 1.0e-5f, "undo brings the tracks back");
                    call ("edit.redo");
                    says (pr.tracks.size() == 2 && pr.findClip (clipId) != nullptr && pr.tracks[0]->clips.size() == 1, "redo moves them again");
                    if (auto* whole = pr.findClip (clipId); whole != nullptr)
                    {
                        Clip part = *whole;   // a second use, trimmed on both sides
                        part.renew();
                        part.start = 8.0;
                        part.offset += 0.5;
                        part.length = 1.0;
                        pr.tracks[0]->clips.push_back (part);
                        pr.sendClips();
                    }
                    const auto position = [&] { return std::round (engine.getPositionSeconds() * 100.0) / 100.0; };
                    const auto open = [&] { call ("subproject.open", Obj().set ("clip", clipId.toString())); };

                    engine.setPosition (2.5);
                    open();
                    const auto song = pr.parentSession();
                    says (pr.folder == folder && pr.tracks.size() == 2 && position() == 2.5 && song.getParentDirectory().getFileName() == "SubSong", "it opens in place of the song, at the same bar");
                    call ("session.save");
                    says (folder.getChildFile ("session.redwing").loadFileAsString().contains ("../../Media/") || ! pr.tracks[0]->clips[0].file.isAChildOf (song.getParentDirectory()), "it shares the song's media");
                    says (! state.recentSessions().contains (pr.projectFile().getFullPathName()), "it is not among the recent sessions");
                    says (fails ("session.saveAs", Obj().set ("name", "Elsewhere")) && fails ("session.rename", Obj().set ("name", "Elsewhere"))
                              && fails ("session.package", Obj().set ("file", work.getChildFile ("x.redwingz").getFullPathName()))
                              && fails ("subproject.create", Obj().set ("track", "One").set ("name", "Inner")), "Save as, rename, the package and nesting are refused inside");
                    wait();
                    auto written = wav.getFileIdentifier();
                    says (call ("subproject.close")["warning"].toString().isEmpty() && pr.projectFile() == song && position() == 2.5 && wav.getFileIdentifier() == written, "back without a change renders nothing");
                    says (worst (before, render()) > 0.001f && fails ("subproject.create", Obj().set ("track", "Pair").set ("name", "Inner")), "a subproject cannot be moved into another");

                    open();
                    call ("track.set", Obj().set ("track", "One").set ("mute", true));
                    call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", "Two").set ("at", 1.0));
                    call ("subproject.close");
                    {
                        const auto& clips = pr.tracks[0]->clips;
                        const auto now = render();
                        says (clips.size() == 2 && std::abs (clips[0].start - 1.0) < 0.001 && std::abs (clips[0].offset - 1.0) < 0.001 && std::abs (clips[1].start - 8.0) < 0.001 && std::abs (clips[1].length - 1.0) < 0.001,
                              "after an edit the whole clip grows, the trimmed one stays");
                        // "Stays" plays until 2.0, only the subproject after it
                        const float right = now.peak (1, 3.2, 3.8), left = now.peak (0, 3.2, 3.8);
                        says (right > 0.01f && left < right && now.peak (1, 8.1, 8.4) > 0.01f && std::abs (now.peak (0, 2.1, 2.9) - before.peak (0, 2.1, 2.9)) > 0.01f, "both clips play the new sound");
                    }

                    // a render that fails: the song keeps the old sound
                    written = wav.getFileIdentifier();
                    const auto blocked = folder.getChildFile ("render-new.wav");
                    blocked.getChildFile ("full").createDirectory();
                    open();
                    call ("track.set", Obj().set ("track", "One").set ("mute", false));
                    says (call ("subproject.close")["warning"].toString().isNotEmpty() && pr.projectFile() == song && wav.getFileIdentifier() == written, "a failed render keeps the old sound");
                    blocked.deleteRecursively();
                    juce::String told;
                    const auto oldNotify = state.notify;
                    state.notify = [&] (const juce::String& text) { told << text; };
                    call ("session.open", Obj().set ("file", song.getFullPathName()));
                    says (told.contains ("Pair"), "opening the song tells that it is out of date");
                    open();
                    call ("subproject.close");
                    told.clear();
                    call ("session.open", Obj().set ("file", song.getFullPathName()));
                    says (wav.getFileIdentifier() != written && ! told.contains ("Pair"), "the next way back renders it");
                    state.notify = oldNotify;

                    open();
                    for (auto& t : pr.tracks)
                        t->clips.clear();
                    pr.sendClips();
                    says (call ("subproject.close")["warning"].toString().isNotEmpty() && pr.projectFile() == song, "an empty one keeps the old sound");

                    const auto now = render();
                    call ("session.saveAs", Obj().set ("name", "SubSong copy"));
                    says (pr.tracks[0]->clips[0].file.isAChildOf (pr.folder) && pr.subprojectOf (pr.tracks[0]->clips[0]).existsAsFile() && worst (now, render()) < 1.0e-5f, "Save as takes it along");
                    const auto package = work.getChildFile ("Packed.redwingz");
                    call ("session.package", Obj().set ("file", package.getFullPathName()));
                    call ("session.open", Obj().set ("file", package.getFullPathName()));
                    const auto session = pr.subprojectOf (pr.tracks[0]->clips[0]);
                    says (session.isAChildOf (pr.folder) && session.existsAsFile() && worst (now, render()) < 1.0e-5f, "the one-file package takes it along");
                    call ("subproject.open", Obj().set ("clip", pr.tracks[0]->clips[0].id.toString()));
                    says (pr.tracks.size() == 2 && pr.parentSession().existsAsFile(), "it opens from the unpacked song");
                    call ("session.new");
                }

                // the plugins of a clip: only its own sound goes through them, and they sleep while it does not play
                {
                    call ("session.new");
                    call ("track.add", Obj().set ("name", "ClipFx"));
                    const auto fxId = call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", "ClipFx").set ("at", 2.0))["id"].toString();
                    auto& track = *state.project.tracks[0];
                    auto& engine = *state.engine;
                    const juce::Uuid clipId (fxId);
                    {
                        auto& c = *state.project.findClip (clipId);
                        c.start = 2.0;
                        c.length = 1.0;
                        Clip plain = c;
                        plain.renew();
                        plain.start = 5.0;
                        track.clips.push_back (plain);
                        state.project.sendClips();
                    }
                    const auto plainId = track.clips[1].id;
                    {   // the FX button that shows while the mouse is over a clip
                        TimelineView view (state);
                        view.setSize (1000, 300);
                        const auto openEditor = state.openPluginEditor;
                        juce::Uuid opened = juce::Uuid::null();
                        state.openPluginEditor = [&] (const juce::Uuid& owner, const juce::Uuid&) { opened = owner; };
                        const auto mouse = [&] (float x, float y, int buttons)
                        {
                            const auto now = juce::Time::getCurrentTime();
                            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { x, y }, juce::ModifierKeys (buttons), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                     &view, &view, now, { x, y }, now, 1, false);
                        };
                        const auto picture = [&] { return view.createComponentSnapshot (view.getLocalBounds()); };
                        const auto differ = [] (const juce::Image& one, const juce::Image& two, juce::Rectangle<int> area)
                        {
                            for (int y = area.getY(); y < area.getBottom(); ++y)
                                for (int x = area.getX(); x < area.getRight(); ++x)
                                    if (one.getPixelAt (x, y) != two.getPixelAt (x, y))
                                        return true;
                            return false;
                        };
                        const float x = view.xAtTime (2.0) + 29.0f, y = (float) TimelineView::rulerHeight + 12.0f;
                        const juce::Rectangle<int> spot ((int) x - 11, (int) y - 8, 22, 16);
                        const auto away = picture();
                        view.mouseMove (mouse (x + 30.0f, y + 20.0f, 0));
                        const auto over = picture();
                        view.mouseMove (mouse (x, y, 0));
                        const auto onButton = picture();
                        view.mouseDown (mouse (x, y, juce::ModifierKeys::leftButtonModifier));
                        const bool clicked = opened == clipId;
                        view.mouseExit (mouse (x, y, 0));
                        rep.check (differ (away, over, spot) && differ (over, onButton, spot) && ! differ (away, picture(), spot), "clip plugins: the FX button shows only under the mouse");
                        opened = juce::Uuid::null();
                        view.mouseDown (mouse (x + 30.0f, y + 20.0f, juce::ModifierKeys::leftButtonModifier));
                        rep.check (clicked && opened.isNull(), "clip plugins: a click on the button opens the clip's chain, a click beside it does not");
                        state.openPluginEditor = openEditor;
                    }
                    const auto wav = work.getChildFile ("clipfx.wav");
                    const auto render = [&]
                    {
                        Rendered x;
                        engine.renderToFile (wav, 0.0, 16.0, 0.0, {});
                        read (wav, state.media.formatManager(), x);
                        return x;
                    };
                    const auto worst = [] (const Rendered& a, const Rendered& b)
                    {
                        float most = a.data.getNumSamples() == b.data.getNumSamples() ? 0.0f : 1.0f;
                        for (int i = 0; i < juce::jmin (a.data.getNumSamples(), b.data.getNumSamples()); ++i)
                            most = juce::jmax (most, std::abs (a.data.getSample (0, i) - b.data.getSample (0, i)));
                        return most;
                    };
                    const auto add = [&] (const char* name) { return call ("plugin.add", Obj().set ("clip", fxId).set ("plugin", name))["id"].toString(); };
                    const auto set = [&] (const juce::String& slot, const char* param, double value) { call ("plugin.setParam", Obj().set ("slot", slot).set ("param", param).set ("value", value)); };
                    const auto settle = [&] (const Clip& c)
                    {
                        for (int i = 0; i < 300 && ! std::all_of (c.plugins.begin(), c.plugins.end(), [&] (auto& s) { return engine.getPluginInstance (s.id) != nullptr; }); ++i)
                            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                    };
                    const auto ran = [&] { auto* s = engine.clipSleep (clipId); return s != nullptr ? s->blocksRun.load() : 0; };
                    const auto says = [&] (bool ok, const juce::String& what) { rep.check (ok, "clip plugins: " + what); };

                    const auto dry = render();
                    set (add ("Pitch Correction"), "Amount", 0.0);   // only delays
                    const auto late = render();
                    says (dry.peak (0, 2.2, 2.8) > 0.05f && worst (dry, late) < 1.0e-3f, "their latency is lined up (difference " + juce::String (worst (dry, late), 5) + ")");
                    call ("edit.undo");
                    says (track.clips[0].plugins.empty() && worst (dry, render()) < 1.0e-6f, "adding one is an undo step");

                    const auto gainSlot = add ("Utility");
                    set (gainSlot, "Gain", 0.0);   // -24 dB
                    const int before = ran();
                    const auto quiet = render();
                    const double awake = (ran() - before) * 512.0 / 48000.0;
                    says (quiet.peak (0, 2.2, 2.8) < dry.peak (0, 2.2, 2.8) * 0.1f && std::abs (quiet.peak (0, 5.2, 5.8) - dry.peak (0, 5.2, 5.8)) < 1.0e-4f,
                          "only the clip that has them is changed");
                    says (awake > 1.0 && awake < 4.6, "they run while the clip plays and 3 s more, then sleep (" + juce::String (awake, 2) + " s of 16)");

                    call ("clip.split", Obj().set ("time", 2.5).set ("clips", juce::Array<juce::var> { fxId }));
                    bool own = track.clips.size() == 3;
                    for (auto& c : track.clips)
                        if (c.id != plainId)
                        {
                            settle (c);
                            own = own && c.plugins.size() == 1 && engine.getPluginInstance (c.plugins[0].id) != nullptr;
                        }
                    own = own && track.clips[0].plugins[0].id != track.clips[2].plugins[0].id;
                    const auto halves = render();
                    says (own && halves.peak (0, 2.6, 2.9) < dry.peak (0, 2.2, 2.8) * 0.1f, "a split gives each piece its own, set the same");
                    call ("clip.heal", Obj().set ("clips", juce::Array<juce::var> { fxId, track.clips[2].id.toString() }));
                    says (track.clips.size() == 2 && state.project.findClip (clipId)->plugins.size() == 1, "pieces with the same plugins heal");

                    call ("clip.delete", Obj().set ("clips", juce::Array<juce::var> { fxId }));
                    says (engine.getPluginInstance (juce::Uuid (gainSlot)) == nullptr, "they go with the clip");
                    call ("edit.undo");
                    settle (*state.project.findClip (clipId));
                    says (worst (quiet, render()) < 1.0e-3f, "and come back with their settings");

                    call ("track.add", Obj().set ("name", "Other"));
                    call ("track.set", Obj().set ("track", "Other").set ("volumeDb", 0.0));
                    state.project.checkpoint();
                    state.project.moveClipToTrack (clipId, state.project.tracks[1]->id);
                    state.project.sendClips();
                    says (engine.getPluginInstance (juce::Uuid (gainSlot)) != nullptr && worst (quiet, render()) < 1.0e-3f, "they go along to another track");
                    call ("edit.undo");

                    Project copy;
                    copy.folder = state.project.folder;
                    engine.syncPluginStates();
                    says (copy.fromVar (state.project.toVar()) && copy.findClip (clipId) != nullptr && copy.findClip (clipId)->plugins.size() == 1
                              && copy.findClip (clipId)->plugins[0].state == state.project.findClip (clipId)->plugins[0].state, "the session file keeps them");
                    says (! engine.canHost (clipId, HardwareInsert::description()) && engine.canHost (track.id, HardwareInsert::description()), "no hardware insert on a clip");
                    call ("plugin.remove", Obj().set ("slot", gainSlot));

                    set (add ("Delay"), "Power", 1.0);
                    const auto echoes = render();
                    says (dry.peak (0, 3.2, 3.8) < 1.0e-4f && echoes.peak (0, 3.2, 3.8) > 0.005f, "the tail rings on after the clip (peak " + juce::String (echoes.peak (0, 3.2, 3.8), 3) + ")");
                    call ("track.freeze", Obj().set ("track", "ClipFx"));
                    waitForMedia (state.media, track.frozenFile);
                    state.project.sendClips();
                    render();   // whatever was still ringing is over after this
                    const int frozenAt = ran();
                    const auto frozen = render();
                    says (track.frozen && std::abs (frozen.peak (0, 3.2, 3.8) - echoes.peak (0, 3.2, 3.8)) < 0.005f && ran() - frozenAt < 4, "a freeze has them, and then they sleep (peak " + juce::String (frozen.peak (0, 3.2, 3.8), 3) + ", " + juce::String (ran() - frozenAt) + " blocks)");
                    call ("track.unfreeze", Obj().set ("track", "ClipFx"));
                    call ("clip.delete", Obj().set ("clips", juce::Array<juce::var> { plainId.toString() }));
                    const auto alone = render();
                    call ("clip.glue", Obj().set ("clips", juce::Array<juce::var> { fxId }));
                    waitForMedia (state.media, track.clips[0].file);
                    state.project.sendClips();
                    const auto glued = render();
                    float glueDifference = alone.data.getNumSamples() == glued.data.getNumSamples() ? 0.0f : 1.0f;
                    double glueAt = 0.0;
                    for (int i = (int) (2.004 * 48000.0); i < juce::jmin (alone.data.getNumSamples(), glued.data.getNumSamples()); ++i)   // after the new clip's own 3 ms fade
                        if (const float d = std::abs (alone.data.getSample (0, i) - glued.data.getSample (0, i)); d > glueDifference)
                        {
                            glueDifference = d;
                            glueAt = i / 48000.0;
                        }
                    says (track.clips.size() == 1 && track.clips[0].plugins.empty() && track.clips[0].length > 1.3 && glueDifference < 0.01f,
                          "glue puts them and their tail into the file (difference " + juce::String (glueDifference, 4) + " at " + juce::String (glueAt, 4) + " s)");
                    call ("session.new");
                }
            }

            // an edit group: what is done to one microphone is done to all of them
            {
                call ("session.new");
                juce::Array<juce::var> ids;
                for (const char* name : { "Kick", "Snare", "Bass" })
                {
                    call ("track.add", Obj().set ("name", name));
                    ids.add (call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", name))["id"]);
                    ids.getReference (ids.size() - 1) = state.project.tracks.back()->clips[0].id.toString();
                }
                call ("track.set", Obj().set ("track", "Kick").set ("editGroup", 1));
                call ("track.set", Obj().set ("track", "Snare").set ("editGroup", 1));
                auto& tracks = state.project.tracks;
                const auto only = [&] (const juce::var& id) { return juce::var (juce::Array<juce::var> { id }); };
                call ("clip.split", Obj().set ("time", 1.0).set ("clips", only (ids[0])));
                rep.check (tracks[0]->clips.size() == 2 && tracks[1]->clips.size() == 2 && tracks[2]->clips.size() == 1, "edit group: a cut goes through the group and no further");
                state.select (tracks[0]->clips[1].id, false);
                rep.check (state.selectedClips.size() == 2, "edit group: a click selects the clip on every track of the group");
                call ("edit.undo");
                rep.check (tracks[0]->clips.size() == 1 && tracks[1]->clips.size() == 1, "edit group: one undo");
                for (int i = 0; i < 2; ++i)
                {
                    auto& c = tracks[(size_t) i]->clips[0];
                    Take take;
                    take.file = c.file;
                    take.offset = 0.25 * (i + 1);
                    c.takes = { take };
                }
                call ("clip.useTake", Obj().set ("clip", ids[0]).set ("take", 0).set ("from", 0.5).set ("to", 1.0));
                bool comped = true;
                for (int i = 0; i < 2; ++i)
                {
                    auto& clips = tracks[(size_t) i]->clips;
                    int swapped = 0;
                    for (auto& c : clips)
                        if (std::abs (c.start - 0.5) < 1.0e-6)
                            swapped += std::abs (c.offset - (0.25 * (i + 1) + 0.5)) < 1.0e-6 ? 1 : 0;
                    comped = comped && clips.size() == 3 && swapped == 1;
                }
                rep.check (comped && tracks[2]->clips.size() == 1, "edit group: a range of a take is taken on every track");

                // two microphones that hear different drums, a little off the grid: both are cut and stretched at the hits of either
                const auto hits = [&] (const juce::String& name, std::vector<double> times)
                {
                    const auto file = dir.getChildFile (name);
                    file.deleteFile();
                    juce::AudioBuffer<float> b (1, 4 * 44100);
                    b.clear();
                    for (double at : times)
                        for (int i = 0; i < 4410; ++i)
                            b.setSample (0, (int) (at * 44100.0) + i, 0.8f * std::exp (-(float) i / 600.0f) * (float) std::sin (0.05 * i));
                    makeAudioWriter (file, 44100.0, 1)->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                    return file;
                };
                call ("session.new");
                const juce::File mics[] { hits ("kick.wav", { 0.02, 1.03, 2.02, 3.03 }), hits ("snare.wav", { 0.53, 1.52, 2.53, 3.52 }) };
                for (int i = 0; i < 2; ++i)
                {
                    const juce::String name = i == 0 ? "Kick" : "Snare";
                    call ("track.add", Obj().set ("name", name));
                    call ("track.set", Obj().set ("track", name).set ("editGroup", 1));
                    call ("clip.importAudio", Obj().set ("file", mics[i].getFullPathName()).set ("track", name));
                    waitForMedia (state.media, mics[i]);
                }
                const auto first = [&] { return only (tracks[0]->clips[0].id.toString()); };
                call ("clip.autoStretch", Obj().set ("clips", first()));
                const auto &a = tracks[0]->clips[0].stretch, &b = tracks[1]->clips[0].stretch;
                rep.check (a.size() >= 4 && a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), [] (auto& x, auto& y) { return x.src == y.src && x.pos == y.pos; }),
                           "edit group: auto stretch puts the same markers on every microphone (" + juce::String ((int) a.size()) + ", " + juce::String ((int) b.size()) + ")");
                call ("edit.undo");
                call ("clip.splitTransients", Obj().set ("clips", first()));
                bool sameCuts = tracks[0]->clips.size() == tracks[1]->clips.size();
                for (size_t i = 0; sameCuts && i < tracks[0]->clips.size(); ++i)
                    sameCuts = std::abs (tracks[0]->clips[i].start - tracks[1]->clips[i].start) < 1.0e-9;
                rep.check (sameCuts && tracks[0]->clips.size() >= 8, "edit group: the hits of all microphones cut all of them (" + juce::String ((int) tracks[0]->clips.size()) + ")");
            }

            call ("session.new");
            {
                call ("project.set", Obj().set ("bpm", 120).set ("timeSigNum", 3).set ("timeSigDen", 4));
                const auto made = call ("track.addClick", Obj().set ("from", 1.0).set ("to", 3.0));
                auto& t = *state.project.tracks.back();
                Rendered wav;
                rep.check (made["name"].toString() == "Click" && t.clips.size() == 1 && std::abs (t.clips[0].start - 1.0) < 1.0e-9 && std::abs (t.clips[0].length - 2.0) < 1.0e-9
                               && t.clips[0].file.isAChildOf (state.project.mediaFolder()) && read (t.clips[0].file, state.media.formatManager(), wav)
                               && wav.peak (0, 0.0, 0.02) > 0.3f && wav.peak (0, 0.1, 0.45) == 0.0f && wav.peak (0, 0.5, 0.52) > 0.3f,
                           "click track: an audio clip with a click on each beat of the range");
                // the beat at 1.0 s is the third of a bar of 3/4, the next one starts a bar
                rep.check (wav.zeroCrossings (0.5005, 0.5105) > wav.zeroCrossings (0.0005, 0.0105), "click track: the bars are those of the project");
                call ("edit.undo");
                rep.check (state.project.tracks.empty(), "click track: one undo");
                call ("track.addClick");
                rep.check (std::abs (state.project.length() - 300.0) < 0.01, "click track: five minutes in an empty project");
                state.project.tracks.back()->clips[0].start = 1.0e9;
                rep.check (state.addClickTrack (0.0, 0.0) == nullptr && state.project.tracks.size() == 1, "click track: a clip far away does not fill the disk");
                call ("session.new");
            }
            const auto track = call ("track.add", Obj().set ("name", "Guitar"));
            rep.check (track["name"].toString() == "Guitar" && state.project.tracks.size() == 1, "api: track.add");
            const auto renamed = call ("session.rename", Obj().set ("name", "My Song"));
            rep.check (renamed["name"].toString() == "My Song" && state.project.folder.getFileName() == "My Song"
                           && state.project.projectFile().existsAsFile(), "api: session.rename moves the folder and saves it");
            const auto clip = call ("clip.importAudio", Obj().set ("file", apiSine.getFullPathName()).set ("track", "Guitar"));
            rep.check (std::abs ((double) clip["length"] - 2.0) < 0.01, "api: clip.importAudio waits for the audio and reports its length");
            const auto cut = call ("clip.split", Obj().set ("time", 1.0));
            rep.check (cut["clips"].size() == 1 && state.project.tracks[0]->clips.size() == 2, "api: clip.split cuts at the time");
            call ("clip.set", Obj().set ("clip", cut["clips"][0]["id"]).set ("gainDb", -6.0));

            const auto mixFile = dir.getChildFile ("mix.wav");
            call ("render", Obj().set ("file", mixFile.getFullPathName()));
            const auto whole = call ("file.analyze", Obj().set ("file", mixFile.getFullPathName()));
            const auto quiet = call ("file.analyze", Obj().set ("file", mixFile.getFullPathName()).set ("start", 1.2).set ("end", 1.9));
            rep.check (std::abs ((double) whole["peakDb"] + 6.02) < 0.5 && std::abs ((double) quiet["peakDb"] + 12.04) < 0.5,
                       "api: render and file.analyze agree with the gain set (" + juce::String ((double) whole["peakDb"], 2) + " dB, then "
                           + juce::String ((double) quiet["peakDb"], 2) + " dB)");

            const auto flacMix = dir.getChildFile ("mix.flac");
            call ("render", Obj().set ("file", flacMix.getFullPathName()));
            rep.check (std::abs ((double) call ("file.analyze", Obj().set ("file", flacMix.getFullPathName()))["peakDb"] - (double) whole["peakDb"]) < 0.01, "api: render to .flac");

            const auto midi = call ("midi.addClip", Obj().set ("track", call ("track.add", Obj().set ("name", "Keys").set ("type", "midi"))["id"])
                                                        .set ("notes", juce::Array<juce::var> { juce::var (Obj().set ("note", "C4").set ("length", 0.5)),
                                                                                                 juce::var (Obj().set ("note", 64).set ("start", 0.5)) }));
            const auto notes = call ("midi.notes.get", Obj().set ("clip", midi["id"]));
            rep.check (notes.size() == 2 && (int) notes[0]["note"] == 60 && (int) notes[1]["note"] == 64, "api: midi notes by name and number");
            call ("midi.transpose", Obj().set ("clip", midi["id"]).set ("semitones", 12));
            rep.check ((int) call ("midi.notes.get", Obj().set ("clip", midi["id"]))[0]["note"] == 72, "api: midi.transpose");

            // tab: strings and frets, and a Guitar Pro 7/8 file out and in again
            {
                const auto guitar = call ("track.add", Obj().set ("name", "Riff").set ("type", "midi"));
                juce::Array<juce::var> riff;
                auto addNote = [&] (int note, double start, double length)
                { riff.add (juce::var (Obj().set ("note", note).set ("start", start * 0.5).set ("length", length * 0.5))); };
                addNote (40, 0, 1); addNote (64, 1, 1); addNote (47, 2, 0.5); addNote (59, 2.5, 0.5);   // open low E, open high E, B on the A string (2), B open
                addNote (52, 4, 2); addNote (55, 4, 2); addNote (59, 4, 2);                             // a chord: E on D string 2, G open ... in a span of a few frets
                addNote (79, 6, 1);                                                                     // G5: fret 15 on the high E string, nothing lower
                const auto riffClip = call ("midi.addClip", Obj().set ("track", guitar["id"]).set ("start", 20.0).set ("notes", riff));
                const auto gpFile = dir.getChildFile ("riff.gp");
                call ("clip.exportGuitarPro", Obj().set ("file", gpFile.getFullPathName()).set ("clips", juce::Array<juce::var> { riffClip["id"] }));
                juce::ZipFile gz (gpFile);
                const auto gpif = musicxml::zipEntryText (gz, "Content/score.gpif");
                rep.check (gz.getIndexOfFileName ("VERSION") >= 0 && juce::XmlDocument::parse (gpif) != nullptr && gpif.contains ("<GPIF>") && gpif.contains ("<Pitches>40 45 50 55 59 64</Pitches>"),
                           "guitar pro: the .gp file is a zip with a well-formed score.gpif and the tuning");
                const auto gpBack = call ("clip.importGuitarPro", Obj().set ("file", gpFile.getFullPathName()).set ("at", 100.0));
                bool gpSame = gpBack.size() == 1;
                if (gpSame)
                {
                    const auto got = call ("midi.notes.get", Obj().set ("clip", gpBack[0]["clips"][0]["id"]));
                    gpSame = got.size() == riff.size();
                    for (int i = 0; gpSame && i < riff.size(); ++i)
                    {
                        bool found = false;
                        for (int j = 0; j < got.size(); ++j)
                            found = found || ((int) got[j]["note"] == (int) riff[i]["note"] && std::abs ((double) got[j]["start"] - (double) riff[i]["start"]) < 0.01
                                              && std::abs ((double) got[j]["length"] - (double) riff[i]["length"]) < 0.01);
                        gpSame = found;
                    }
                }
                rep.check (gpSame, "guitar pro: the notes come back with the same pitch, start and length");
                {
                    // the effects out and in again
                    auto* riffPtr = state.project.findClip (juce::Uuid (riffClip["id"].toString()));
                    for (auto& n : riffPtr->notes)
                    {
                        if (n.note == 40)
                        {
                            n.fx.flags = NoteFx::vibrato;
                            n.fx.bendCount = 3;
                            n.fx.bendPos[1] = 6;
                            n.fx.bendVal[1] = 4;
                            n.fx.bendPos[2] = 12;
                        }
                        if (n.note == 64)
                            n.fx.flags = NoteFx::slideShift | NoteFx::letRing;
                        if (n.note == 59 && n.start < 3.0)
                            n.fx.flags = NoteFx::palmMute | NoteFx::accent;
                        if (n.note == 47)
                            n.fx.flags = NoteFx::dead;
                        if (n.note == 79)
                            n.fx.flags = NoteFx::ghost | NoteFx::harmonic;
                        if (n.note == 79)
                            n.fx.harmonicKind = NoteFx::natural;
                    }
                    const auto fxFile = dir.getChildFile ("riff-fx.gp");
                    call ("clip.exportGuitarPro", Obj().set ("file", fxFile.getFullPathName()).set ("clips", juce::Array<juce::var> { riffClip["id"] }));
                    const auto fxBack = call ("clip.importGuitarPro", Obj().set ("file", fxFile.getFullPathName()).set ("at", 200.0));
                    bool fxOk = fxBack.size() == 1;
                    if (fxOk)
                    {
                        auto* c = state.project.findClip (juce::Uuid (fxBack[0]["clips"][0]["id"].toString()));
                        auto of = [&] (int note) -> const NoteFx* { for (auto& n : c->notes) if (n.note == note) return &n.fx; return nullptr; };
                        auto f40 = of (40), f64 = of (64), f47 = of (47), f79 = of (79);
                        fxOk = f40 && f64 && f47 && f79 && f40->has (NoteFx::vibrato) && f40->bendCount == 3 && f40->bendVal[1] == 4 && f64->has (NoteFx::slideShift | NoteFx::letRing)
                               && f47->has (NoteFx::dead) && f79->has (NoteFx::ghost | NoteFx::harmonic) && f79->harmonicKind == NoteFx::natural;
                    }
                    rep.check (fxOk, "guitar pro: bends, slides, vibrato, muted and ghost notes and harmonics are written and read back");
                }

                // the fingering: open strings where they are, a low note on the low strings, a chord in a small span, a note kept from a file
                const auto shown = notation::build (state.project, *state.project.findClip (juce::Uuid (riffClip["id"].toString())), true);
                auto fingered = shown;
                tab::finger (fingered, tab::presets().front().pitches);
                const auto& ev = fingered.bars.empty() ? std::vector<notation::Event>() : fingered.bars[0].staff[0];
                rep.check (ev.size() >= 4 && ev[0].heads[0].string == 1 && ev[0].heads[0].fret == 0 && ev[1].heads[0].string == 6 && ev[1].heads[0].fret == 0
                               && ev[2].heads[0].midi == 47 && ev[2].heads[0].fret <= 2,
                           "tab: open strings are used and the notes stay near the hand (" + [&] { juce::String d; for (auto& e : ev) for (auto& h : e.heads) d << h.midi << ":" << h.string << "/" << h.fret << " "; return d; }() + ")");
                bool chordOk = fingered.bars.size() > 1 && fingered.bars[1].staff[0].size() >= 1 && fingered.bars[1].staff[0][0].heads.size() == 3;
                if (chordOk)
                {
                    std::set<int> strings;
                    int lo = 99, hi = 0;
                    for (auto& h : fingered.bars[1].staff[0][0].heads)
                    {
                        strings.insert (h.string);
                        chordOk = chordOk && h.string > 0 && tab::presets().front().pitches[(size_t) h.string - 1] + h.fret == h.midi;
                        if (h.fret > 0)
                        {
                            lo = std::min (lo, h.fret);
                            hi = std::max (hi, h.fret);
                        }
                    }
                    chordOk = chordOk && strings.size() == 3 && hi - lo <= 4;
                }
                rep.check (chordOk, "tab: the notes of a chord are on different strings within four frets");
                bool high = false;
                for (auto& bar : fingered.bars)
                    for (auto& e : bar.staff[0])
                        for (auto& h : e.heads)
                            high = high || (h.midi == 79 && h.string > 0 && tab::presets().front().pitches[(size_t) h.string - 1] + h.fret == 79);
                rep.check (high, "tab: a high note is found on some string");
                notation::Score kept = notation::build (state.project, *state.project.findClip (juce::Uuid (riffClip["id"].toString())), true);
                kept.bars[0].staff[0][0].heads[0].string = 2;   // low E (40) cannot be on string 2 (A, 45): the given fingering is ignored
                kept.bars[0].staff[0][0].heads[0].fret = 3;
                tab::finger (kept, tab::presets().front().pitches);
                rep.check (kept.bars[0].staff[0][0].heads[0].string == 1 && kept.bars[0].staff[0][0].heads[0].fret == 0, "tab: a fingering that does not give the pitch is replaced");
                const auto bassTrack = call ("track.add", Obj().set ("name", "Bass").set ("type", "midi"));
                const auto mine = state.project.findTrack (juce::Uuid (bassTrack["id"].toString()));
                if (mine != nullptr)
                    mine->tuning = tab::presets()[7].pitches;
                rep.check (mine != nullptr && tab::tuningOf (*mine).size() == 4 && tab::tuningOf (*state.project.findTrack (juce::Uuid (guitar["id"].toString()))).size() == 6, "tab: a track has its own tuning");
            }

            // a Guitar Pro 3 file written byte by byte: a note, a chord, rests, and a tie over two beats; the track's name is in Windows-1251
            {
                juce::MemoryOutputStream gp;
                auto i32 = [&] (int v) { gp.writeInt (v); };
                auto b = [&] (int v) { gp.writeByte ((char) v); };
                auto str = [&] (const juce::String& t) { i32 (t.length() + 1); b (t.length()); gp.write (t.toRawUTF8(), (size_t) t.length()); };
                auto fixed = [&] (const char* t, int size) { const int len = (int) std::strlen (t); b (len); gp.write (t, (size_t) len); for (int k = len; k < size; ++k) b (0); };
                struct Hit { int string, type, fret; std::function<void()> effects = {}; };
                auto beat = [&] (int code, std::vector<Hit> hits, bool isRest = false)
                {
                    b (isRest ? 64 : 0);
                    if (isRest)
                        b (2);
                    b (code);
                    int strings = 0;
                    for (auto& h : hits)
                        strings |= 1 << (7 - h.string);
                    b (strings);
                    for (auto& h : hits)   // flags: type and fret (32), velocity (16), effects (8)
                    {
                        b (32 | 16 | (h.effects ? 8 : 0));
                        b (h.type);
                        b (6);
                        b (h.fret);
                        if (h.effects)
                            h.effects();
                    }
                };
                fixed ("FICHIER GUITAR PRO v3.00", 30);
                for (int k = 0; k < 8; ++k)
                    str ({});
                i32 (0);    // notices
                b (0);      // triplet feel
                i32 (100);  // tempo
                i32 (0);    // key
                for (int k = 0; k < 64; ++k)
                {
                    i32 (25);
                    for (int m = 0; m < 6; ++m)
                        b (13);
                    b (0);
                    b (0);
                }
                i32 (2);    // measures
                i32 (1);    // tracks
                b (3); b (4); b (4);   // header 1: both signatures follow
                b (0);                 // header 2: as before
                b (0);                 // track flags
                fixed ("\xCB\xE8\xE4", 40);   // "Лид" in Windows-1251
                i32 (6);
                for (int t : { 64, 59, 55, 50, 45, 40, 0 })
                    i32 (t);
                i32 (1); i32 (1); i32 (2);
                i32 (24);
                i32 (0);
                b (0); b (0); b (0); b (0);
                i32 (4);                                    // measure 1: 4 beats
                beat (0, { { 1, 1, 3 } });                  // quarter, high E string, fret 3: G4
                beat (1, { { 3, 1, 0 }, { 5, 1, 2 } });     // eighth chord: G string open and A string fret 2
                beat (1, {}, true);                         // eighth rest
                beat (-1, {}, true);                        // half rest
                i32 (2);                                    // measure 2: 2 beats
                beat (-1, { { 1, 1, 5, [&] { b (1 | 2); b (0); i32 (100); i32 (2); i32 (0); i32 (0); b (0); i32 (60); i32 (100); b (0); } } });   // half note: A4, hammer-on and a bend of a whole tone
                beat (-1, { { 1, 2, 0 } });                 // half note tied to it
                gp.flush();
                const auto gpFile = dir.getChildFile ("hand.gp3");
                gpFile.replaceWithData (gp.getData(), gp.getDataSize());
                {
                    // what the effects become when played
                    std::vector<Note> in, out;
                    std::vector<CcEvent> cc;
                    auto spq = [] (double) { return 0.5; };
                    Note bent { 0.0, 1.0, 62, 100 };
                    bent.fx.bendCount = 2;
                    bent.fx.bendPos[1] = 12;
                    bent.fx.bendVal[1] = 4;   // a whole tone up by the end
                    in.push_back (bent);
                    effects::realize (in, spq, out, cc);
                    int peak = 0;
                    for (auto& e : cc)
                        peak = juce::jmax (peak, e.value);
                    rep.check (peak > 16000 && cc.back().value == 8192 && out.size() == 1, "effects: a bend of a whole tone reaches the top of the pitch wheel and returns");
                    in.clear();
                    out.clear();
                    cc.clear();
                    Note first { 0.0, 0.5, 60, 100 }, second { 0.5, 0.5, 62, 100 };
                    first.string = second.string = 3;
                    first.fx.flags = NoteFx::hopo;
                    in = { first, second };
                    effects::realize (in, spq, out, cc);
                    rep.check (out.size() == 2 && out[0].start + out[0].length > out[1].start, "effects: a hammer-on overlaps the note it goes to");
                    Note dead { 0.0, 1.0, 50, 100 }, harmonic { 1.0, 1.0, 52, 100 }, rolled1 { 2.0, 1.0, 40, 100 }, rolled2 { 2.0, 1.0, 55, 100 }, picked { 3.0, 1.0, 45, 100 };
                    dead.fx.flags = NoteFx::dead;
                    harmonic.fx.flags = NoteFx::harmonic;
                    harmonic.fx.harmonicKind = NoteFx::natural;
                    harmonic.fret = 12;
                    harmonic.note = 52;
                    rolled1.fx.flags = NoteFx::strokeDown;
                    rolled1.fx.strokeSpeed = 16;
                    picked.fx.flags = NoteFx::tremoloPicking;
                    picked.fx.speed = 16;
                    in = { dead, harmonic, rolled1, rolled2, picked };
                    out.clear();
                    cc.clear();
                    effects::realize (in, spq, out, cc);
                    int deadLength = 0, picks = 0, harmonicNote = 0, gap = 0;
                    for (auto& n : out)
                    {
                        deadLength += n.note == 50 && n.length < 0.1;
                        picks += n.note == 45;
                        harmonicNote = n.start == 1.0 ? n.note : harmonicNote;
                        gap += n.note == 55 && n.start > 2.0;
                    }
                    rep.check (deadLength == 1 && picks > 4 && harmonicNote == 52 && gap == 1,
                               "effects: a dead note is short, tremolo picking repeats, a natural harmonic sounds an octave up, a stroke spreads the chord");
                }
                const auto gpTracks = call ("clip.importGuitarPro", Obj().set ("file", gpFile.getFullPathName()));
                bool gpOk = gpTracks.size() == 1 && gpTracks[0]["name"].toString() == juce::String::fromUTF8 ("Лид");
                if (gpOk)
                {
                    const auto got = call ("midi.notes.get", Obj().set ("clip", gpTracks[0]["clips"][0]["id"]));
                    auto has = [&] (int note, double startQ, double lengthQ)
                    {
                        for (int i = 0; i < got.size(); ++i)
                            if ((int) got[i]["note"] == note && std::abs ((double) got[i]["start"] - startQ * 0.5) < 0.01 && std::abs ((double) got[i]["length"] - lengthQ * 0.5) < 0.01)
                                return true;
                        return false;
                    };
                    gpOk = got.size() == 4 && has (67, 0, 1) && has (55, 1, 0.5) && has (47, 1, 0.5) && has (69, 4, 4);
                    bool marked = false;
                    for (int i = 0; i < got.size(); ++i)
                        marked = marked || ((int) got[i]["note"] == 69 && ((int) got[i]["fx"] & (int) NoteFx::hopo) != 0);
                    rep.check (marked, "guitar pro 3: a hammer-on and a bend of a note effect are read (and the data after them is not lost)");
                }
                rep.check (gpOk, "guitar pro 3: notes, a chord, rests and a tie read from the binary format; a Windows-1251 name is read as Russian");
                {
                    call ("session.save");
                    AppState fresh;
                    fresh.project.reset (dir.getChildFile ("fresh"));   // it opened the last session, the one above: with its clips, if they are saved by now
                    Api freshApi (fresh, {});
                    freshApi.call ("clip.importGuitarPro", Obj().set ("file", gpFile.getFullPathName()));
                    rep.check (std::abs (fresh.project.bpm - 100.0) < 0.01, "guitar pro: an empty project takes the tempo of the file");
                }
                {
                    using R = gpif::RepeatBar;
                    const auto same = [] (const std::vector<size_t>& a, std::initializer_list<size_t> b) { return a == std::vector<size_t> (b); };
                    rep.check (same (gpif::playOrder ({ R {}, R { true, 0, 0 }, R { false, 1, 0 }, R {} }), { 0, 1, 2, 1, 2, 3 })
                                   && same (gpif::playOrder ({ R { true, 0, 0 }, R { false, 1, 1 }, R { false, 0, 2 }, R {} }), { 0, 1, 0, 2, 3 }),
                               "guitar pro: repeats and alternative endings are played out");
                }
            }

            // a drum track of a Guitar Pro file: its own numbers become General MIDI notes, the rest of the sounds are dropped
            {
                const auto drumGp = dir.getChildFile ("drums.gpif");
                drumGp.replaceWithText ("<?xml version=\"1.0\"?><GPIF><GPVersion>7.0.0.0</GPVersion><Score><Title>Beat</Title></Score><MasterTrack><Tracks>0</Tracks></MasterTrack>"
                                        "<Tracks><Track id=\"0\"><Name>Kit</Name><InstrumentSet><Name>Drums</Name><Type>drumKit</Type></InstrumentSet></Track></Tracks>"
                                        "<MasterBars><MasterBar><Time>4/4</Time><Bars>0</Bars></MasterBar></MasterBars><Bars><Bar id=\"0\"><Voices>0 -1 -1 -1</Voices></Bar></Bars>"
                                        "<Voices><Voice id=\"0\"><Beats>0 1 2 3</Beats></Voice></Voices>"
                                        "<Beats><Beat id=\"0\"><Rhythm ref=\"0\"/><Notes>0</Notes></Beat><Beat id=\"1\"><Rhythm ref=\"0\"/><Notes>1</Notes></Beat>"
                                        "<Beat id=\"2\"><Rhythm ref=\"0\"/><Notes>2</Notes></Beat><Beat id=\"3\"><Rhythm ref=\"0\"/><Notes>3</Notes></Beat></Beats>"
                                        "<Notes><Note id=\"0\"><Properties><Property name=\"Midi\"><Number>36</Number></Property></Properties></Note>"
                                        "<Note id=\"1\"><Properties><Property name=\"Midi\"><Number>91</Number></Property></Properties></Note>"
                                        "<Note id=\"2\"><Properties><Property name=\"Midi\"><Number>127</Number></Property></Properties></Note>"
                                        "<Note id=\"3\"><Properties><Property name=\"Midi\"><Number>113</Number></Property></Properties></Note></Notes>"
                                        "<Rhythms><Rhythm id=\"0\"><NoteValue>Quarter</NoteValue></Rhythm></Rhythms></GPIF>");
                juce::ZipFile::Builder drumBuilder;
                drumBuilder.addFile (drumGp, 9, "Content/score.gpif");
                const auto drumFile = dir.getChildFile ("drums.gp");
                drumFile.deleteFile();
                {
                    juce::FileOutputStream out (drumFile);
                    drumBuilder.writeToStream (out, nullptr);
                }
                const auto drumTracks = call ("clip.importGuitarPro", Obj().set ("file", drumFile.getFullPathName()));
                bool drumOk = drumTracks.size() == 1;
                if (drumOk)
                {
                    const auto got = call ("midi.notes.get", Obj().set ("clip", drumTracks[0]["clips"][0]["id"]));
                    drumOk = got.size() == 3 && (int) got[0]["note"] == 36 && (int) got[1]["note"] == 40 && (int) got[2]["note"] == 53;   // 113 (a tambourine) is left out
                }
                rep.check (drumOk, "guitar pro: a drum track's sounds become General MIDI drum notes (rim shot 91 -> 40, ride bell 127 -> 53)");
                rep.check (gpif::drumNote (39) == 38 && gpif::drumNote (58) == 49 && gpif::drumNote (75) == 37 && gpif::drumNote (42) == 42,
                           "guitar pro: a hand clap, a vibraslap and claves are played as a snare, a crash and a side stick");

                // the same score as a .gpx (Guitar Pro 6): a file system of 4096-byte blocks, in a compressed stream (plain runs only here)
                {
                    const auto xmlText = drumGp.loadFileAsString();
                    const auto xml = xmlText.toUTF8();
                    const int size = (int) std::strlen (xml.getAddress());
                    std::vector<unsigned char> fs (4 + 0x3000 + 0x1000, 0);
                    std::memcpy (fs.data(), "BCFS", 4);
                    auto put32 = [&] (size_t at, int v) { for (int k = 0; k < 4; ++k) fs[at + (size_t) k] = (unsigned char) ((unsigned) v >> (8 * k)); };
                    put32 (4 + 0x1000, 2);                     // an entry for a file: the name, the size, the blocks
                    std::memcpy (fs.data() + 4 + 0x1000 + 4, "score.gpif", 10);
                    put32 (4 + 0x1000 + 0x8C, size);
                    put32 (4 + 0x1000 + 0x94, 2);
                    put32 (4 + 0x1000 + 0x98, 0);
                    std::memcpy (fs.data() + 4 + 2 * 0x1000, xml.getAddress(), (size_t) size);
                    std::vector<unsigned char> packed { 'B', 'C', 'F', 'Z' };
                    for (int k = 0; k < 4; ++k)
                        packed.push_back ((unsigned char) ((unsigned) fs.size() >> (8 * k)));
                    unsigned char cur = 0;
                    int used = 0;
                    auto bit = [&] (int v) { cur = (unsigned char) ((cur << 1) | v); if (++used == 8) { packed.push_back (cur); cur = 0; used = 0; } };
                    for (size_t at = 0; at < fs.size(); at += 3)
                    {
                        const int n = (int) juce::jmin ((size_t) 3, fs.size() - at);
                        bit (0);
                        bit (n & 1);   // the size, lowest bit first
                        bit (n >> 1);
                        for (int k = 0; k < n; ++k)
                            for (int b = 7; b >= 0; --b)
                                bit ((fs[at + (size_t) k] >> b) & 1);
                    }
                    while (used != 0)
                        bit (0);
                    const auto gpxFile = dir.getChildFile ("drums.gpx");
                    gpxFile.replaceWithData (packed.data(), packed.size());
                    const auto gpxTracks = call ("clip.importGuitarPro", Obj().set ("file", gpxFile.getFullPathName()));
                    rep.check (gpxTracks.size() == 1 && call ("midi.notes.get", Obj().set ("clip", gpxTracks[0]["clips"][0]["id"])).size() == 3, "guitar pro: a .gpx (Guitar Pro 6) is unpacked and read");
                }
            }

            // a score out as MusicXML and in again, as a PDF, and a file written by hand
            {
                auto beat = [] (double b) { return b * 0.5; };   // 120 bpm
                juce::Array<juce::var> src;
                auto add = [&] (int note, double start, double length)
                { src.add (juce::var (Obj().set ("note", note).set ("start", beat (start)).set ("length", beat (length)))); };
                add (72, 0, 1); add (74, 1, 0.5); add (76, 1.5, 0.5); add (77, 2, 1); add (79, 3, 2);   // the last is tied over the bar line
                add (60, 5, 1); add (64, 5, 1); add (67, 6, 1.0 / 3); add (69, 6 + 1.0 / 3, 1.0 / 3); add (71, 6 + 2.0 / 3, 1.0 / 3);
                const auto melodyTrack = call ("track.add", Obj().set ("name", "Melody").set ("type", "midi"));
                const auto melody = call ("midi.addClip", Obj().set ("track", melodyTrack["id"]).set ("start", 40.0).set ("notes", src));
                const auto xmlFile = dir.getChildFile ("melody.musicxml");
                call ("clip.exportMusicXml", Obj().set ("file", xmlFile.getFullPathName()).set ("clips", juce::Array<juce::var> { melody["id"] }));
                const auto xmlText = xmlFile.loadFileAsString();
                rep.check (juce::XmlDocument::parse (xmlText) != nullptr && xmlText.contains ("<score-partwise") && xmlText.contains ("<tie type=\"start\"/>")
                               && xmlText.contains ("<tuplet type=\"start\"") && xmlText.contains ("<part-name>Melody</part-name>") && xmlText.contains ("<chord/>"),
                           "musicxml: the file is well-formed and holds the tie, the triplet, the chord and the part name");
                const auto back = call ("clip.importMusicXml", Obj().set ("file", xmlFile.getFullPathName()).set ("at", 60.0));
                bool same = back.size() == 1;
                if (same)
                {
                    const auto got = call ("midi.notes.get", Obj().set ("clip", back[0]["clips"][0]["id"]));
                    same = got.size() == src.size();
                    for (int i = 0; same && i < got.size(); ++i)
                    {
                        const auto& o = src[i];
                        bool found = false;
                        for (int j = 0; j < got.size(); ++j)
                            found = found || ((int) got[j]["note"] == (int) o["note"] && std::abs ((double) got[j]["start"] - (double) o["start"]) < 0.01
                                              && std::abs ((double) got[j]["length"] - (double) o["length"]) < 0.01);
                        same = found;
                    }
                }
                rep.check (same, "musicxml: the notes come back with the same pitch, start and length (ties joined)");

                const auto pdfFile = dir.getChildFile ("melody.pdf");
                call ("clip.scorePdf", Obj().set ("clip", melody["id"]).set ("file", pdfFile.getFullPathName()));
                juce::MemoryBlock pdfBytes;
                pdfFile.loadFileAsData (pdfBytes);
                const juce::String pdfHead = juce::String::fromUTF8 ((const char*) pdfBytes.getData(), (int) juce::jmin ((size_t) 200, pdfBytes.getSize())),
                                   pdfTail = juce::String::fromUTF8 ((const char*) pdfBytes.getData() + pdfBytes.getSize() - 6, 6);
                rep.check (pdfFile.getSize() > 20000 && pdfHead.startsWith ("%PDF-1.4") && pdfHead.contains ("/Count 1") && pdfTail.trim() == "%%EOF",
                           "score pdf: one A4 page with the notes (" + juce::String (pdfFile.getSize()) + " bytes)");

                const auto hand = dir.getChildFile ("hand.musicxml");
                hand.replaceWithText ("<?xml version=\"1.0\"?><score-partwise version=\"3.1\"><part-list><score-part id=\"P1\"><part-name>Hand</part-name></score-part></part-list>"
                                      "<part id=\"P1\"><measure number=\"1\"><attributes><divisions>2</divisions><time><beats>4</beats><beat-type>4</beat-type></time><staves>2</staves></attributes>"
                                      "<note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><staff>1</staff></note>"
                                      "<note><chord/><pitch><step>E</step><octave>4</octave></pitch><duration>2</duration><staff>1</staff></note>"
                                      "<note><pitch><step>D</step><octave>4</octave></pitch><duration>2</duration><staff>1</staff></note>"
                                      "<note><pitch><step>G</step><octave>4</octave></pitch><duration>4</duration><tie type=\"start\"/><staff>1</staff></note>"
                                      "<backup><duration>8</duration></backup>"
                                      "<note><pitch><step>C</step><octave>3</octave></pitch><duration>8</duration><staff>2</staff></note></measure>"
                                      "<measure number=\"2\"><note><pitch><step>G</step><octave>4</octave></pitch><duration>4</duration><tie type=\"stop\"/></note>"
                                      "<note><rest/><duration>4</duration></note></measure></part></score-partwise>");
                const auto handTracks = call ("clip.importMusicXml", Obj().set ("file", hand.getFullPathName()).set ("at", 80.0));
                bool handOk = handTracks.size() == 1;
                if (handOk)
                {
                    const auto got = call ("midi.notes.get", Obj().set ("clip", handTracks[0]["clips"][0]["id"]));
                    handOk = got.size() == 5;
                    bool g4 = false;
                    for (int i = 0; i < got.size(); ++i)
                        g4 = g4 || ((int) got[i]["note"] == 67 && std::abs ((double) got[i]["start"] - 1.0) < 0.01 && std::abs ((double) got[i]["length"] - 2.0) < 0.01);
                    handOk = handOk && g4;
                }
                rep.check (handOk, "musicxml: a file with a chord, a backup, a tie over the bar line and a rest reads right");

                juce::ZipFile::Builder builder;   // the compressed form
                const auto inner = dir.getChildFile ("hand-inner.musicxml");
                inner.replaceWithText (hand.loadFileAsString());
                const auto container = dir.getChildFile ("container.xml");
                container.replaceWithText ("<container><rootfiles><rootfile full-path=\"score.xml\"/></rootfiles></container>");
                builder.addFile (inner, 9, "score.xml");
                builder.addFile (container, 9, "META-INF/container.xml");
                const auto mxl = dir.getChildFile ("hand.mxl");
                mxl.deleteFile();
                {
                    juce::FileOutputStream out (mxl);
                    builder.writeToStream (out, nullptr);
                }
                const auto packed = call ("clip.importMusicXml", Obj().set ("file", mxl.getFullPathName()));
                rep.check (packed.size() == 1 && call ("midi.notes.get", Obj().set ("clip", packed[0]["clips"][0]["id"])).size() == 5, "musicxml: a compressed .mxl file reads too");
            }

            // a MIDI controller driving the app
            {
                const auto gid = state.project.tracks[0]->id.toString();
                auto& tr = *state.project.tracks[0];
                call ("midi.control.bind", Obj().set ("target", "vol:" + gid).set ("cc", 7));
                call ("midi.control.bind", Obj().set ("target", "pan:" + gid).set ("cc", 10).set ("channel", 2));
                call ("midi.control.bind", Obj().set ("target", "mute:" + gid).set ("note", 36));
                call ("midi.control.bind", Obj().set ("target", "cmd:" + juce::String (777)).set ("cc", 64));
                int ran = 0;
                state.midiControl.runCommand = [&ran] (int c) { if (c == 777) ++ran; };
                call ("midi.control.send", Obj().set ("cc", 7).set ("value", 127));
                const bool top = std::abs (tr.volumeDb - 12.0f) < 0.01f;
                call ("midi.control.send", Obj().set ("cc", 7).set ("value", 0));
                rep.check (top && tr.volumeDb <= -59.9f, "midi control: a controller moves the fader from -inf to +12 dB");
                call ("midi.control.send", Obj().set ("cc", 10).set ("value", 0).set ("channel", 2));
                const bool left = tr.pan < -0.99f;
                call ("midi.control.send", Obj().set ("cc", 10).set ("value", 127).set ("channel", 3));   // another channel: ignored
                rep.check (left && tr.pan < -0.99f, "midi control: a binding with a channel hears only that channel");
                const bool wasMuted = tr.mute;
                call ("midi.control.send", Obj().set ("note", 36));
                rep.check (tr.mute != wasMuted, "midi control: a note toggles mute");
                call ("midi.control.send", Obj().set ("cc", 64).set ("value", 127));
                call ("midi.control.send", Obj().set ("cc", 64).set ("value", 127));   // held: not again
                call ("midi.control.send", Obj().set ("cc", 64).set ("value", 0));
                call ("midi.control.send", Obj().set ("cc", 64).set ("value", 100));
                rep.check (ran == 2, "midi control: a command runs once each time the controller crosses the middle");
                rep.check (call ("midi.control.list").size() == 4, "midi control: the bindings are listed");
                call ("midi.control.unbind", Obj().set ("target", "vol:" + gid));
                rep.check (call ("midi.control.list").size() == 3, "midi control: unbind");
                for (auto* tg : { "pan:", "mute:" })
                    call ("midi.control.unbind", Obj().set ("target", tg + gid));
                call ("midi.control.unbind", Obj().set ("target", "cmd:777"));
                state.midiControl.runCommand = nullptr;
                tr.mute = false;
                tr.pan = 0.0f;
                tr.volumeDb = 0.0f;
            }

            // cutting at transients: four drum hits, half a second apart
            {
                const auto hitsFile = dir.getChildFile ("hits.wav");
                hitsFile.deleteFile();
                auto writer = makeAudioWriter (hitsFile, 44100.0, 1);
                juce::AudioBuffer<float> hb (1, 44100 * 3);
                hb.clear();
                juce::Random noise (3);
                for (int k = 1; k <= 4; ++k)
                    for (int i = 0; i < 1300; ++i)
                        hb.setSample (0, (int) (0.5 * k * 44100.0) + i, 0.8f * (noise.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) i / 260.0f));
                writer->writeFromAudioSampleBuffer (hb, 0, hb.getNumSamples());
                writer.reset();
                call ("track.add", Obj().set ("name", "Hits"));
                const auto hitsClip = call ("clip.importAudio", Obj().set ("file", hitsFile.getFullPathName()).set ("track", "Hits"));
                call ("clip.splitTransients", Obj().set ("clips", juce::Array<juce::var> { hitsClip["id"] }));
                const Track* hitsTrack = nullptr;
                for (auto& t : state.project.tracks)
                    if (t->name == "Hits")
                        hitsTrack = t.get();
                std::vector<double> starts;
                if (hitsTrack != nullptr)
                    for (auto& c : hitsTrack->clips)
                        starts.push_back (c.start);
                std::sort (starts.begin(), starts.end());
                bool atHits = starts.size() == 5;
                for (int k = 1; atHits && k <= 4; ++k)
                    atHits = std::abs (starts[(size_t) k] - 0.5 * k) < 0.02;
                rep.check (atHits, "api: clip.splitTransients cuts a clip before each drum hit (" + juce::String ((int) starts.size()) + " pieces)");
                call ("edit.undo");
                rep.check (hitsTrack != nullptr && hitsTrack->clips.size() == 1, "api: undo joins the pieces again");
            }

            const double qs = 0.5 * state.project.secondsPerBeat();   // the grid: an eighth of a beat pair, 0.5 beat
            const auto qTrack = call ("track.add", Obj().set ("name", "Quant").set ("type", "midi"))["id"];
            auto quantised = [&] (double strength, double swing)
            {
                const auto q = call ("midi.addClip", Obj().set ("track", qTrack)
                                                         .set ("notes", juce::Array<juce::var> { juce::var (Obj().set ("note", 60).set ("start", 0.02)),
                                                                                                  juce::var (Obj().set ("note", 62).set ("start", qs + 0.03)),
                                                                                                  juce::var (Obj().set ("note", 64).set ("start", 2.0 * qs - 0.02)) }));
                call ("midi.quantize", Obj().set ("clip", q["id"]).set ("grid", 0.5).set ("strength", strength).set ("swing", swing));
                return call ("midi.notes.get", Obj().set ("clip", q["id"]));
            };
            const auto straight = quantised (1.0, 50.0), swung = quantised (1.0, 66.7), half = quantised (0.5, 50.0);
            rep.check (std::abs ((double) straight[0]["start"]) < 1.0e-6 && std::abs ((double) straight[1]["start"] - qs) < 1.0e-6 && std::abs ((double) straight[2]["start"] - 2.0 * qs) < 1.0e-6,
                       "api: midi.quantize snaps onto the grid");
            rep.check (std::abs ((double) swung[0]["start"]) < 1.0e-6 && std::abs ((double) swung[1]["start"] - qs * 1.334) < 0.002 && std::abs ((double) swung[2]["start"] - 2.0 * qs) < 1.0e-6,
                       "api: midi.quantize swing delays the second note of each pair");
            rep.check (std::abs ((double) half[0]["start"] - 0.01) < 1.0e-6 && std::abs ((double) half[1]["start"] - (qs + 0.015)) < 1.0e-6,
                       "api: midi.quantize strength 0.5 moves the notes half way");

            call ("automation.set", Obj().set ("track", "Guitar").set ("target", "volume")
                                        .set ("points", juce::Array<juce::var> { juce::var (juce::Array<juce::var> { 0.0, 99.0 }) }));
            rep.check (std::abs (state.project.tracks[0]->envelopes[0].points[0].value - 12.0) < 1.0e-9, "api: automation values are clamped to the envelope's range");
            {
                auto& mods = state.project.tracks[0]->modulators;
                const auto got = call ("modulator.set", Obj().set ("track", "Guitar").set ("target", "volume").set ("shape", "square").set ("depth", 99.0).set ("rate", 0.001));
                rep.check (mods.size() == 1 && mods[0].shape == 3 && mods[0].depth == 24.0 && mods[0].rate == 0.01 && (double) got["depth"] == 24.0,
                           "api: modulator.set makes an LFO and keeps its numbers in range");
                const bool refused = fails ("modulator.set", Obj().set ("track", "Guitar").set ("target", "mute"))
                                     && fails ("modulator.set", Obj().set ("track", "Guitar").set ("target", "pan").set ("shape", "zigzag"));
                rep.check (refused && mods.size() == 1, "api: modulator.set refuses the mute and a wrong shape, and changes nothing");
                call ("modulator.set", Obj().set ("track", "Guitar").set ("target", "volume").set ("sync", true).set ("rate", 100.0));
                rep.check (mods[0].sync && mods[0].rate == 64.0 && mods[0].shape == 3, "api: modulator.set changes only what is given; the rate range follows sync");
                call ("modulator.remove", Obj().set ("track", "Guitar").set ("target", "volume"));
                rep.check (mods.empty() && call ("modulator.get", Obj().set ("track", "Guitar")).size() == 0, "api: modulator.remove deletes the LFO");
            }
            const auto tracksBefore = state.project.tracks.size();
            const auto twin = call ("track.duplicate", Obj().set ("track", "Guitar"));
            auto& pt = state.project.tracks;
            rep.check (twin.size() == 1 && pt.size() == tracksBefore + 1 && pt[1]->name == "Guitar copy" && pt[1]->clips.size() == 2 && pt[1]->envelopes.size() == 1
                           && pt[1]->clips[0].id != pt[0]->clips[0].id && pt[1]->clips[0].file == pt[0]->clips[0].file && pt[1]->id != pt[0]->id
                           && pt[1]->envelopes[0].id != pt[0]->envelopes[0].id,
                       "api: track.duplicate copies the track with its clips and envelopes under new ids, right after it");
            call ("edit.undo");
            rep.check (pt.size() == tracksBefore && pt[0]->name == "Guitar", "api: undo takes the copy away");
            call ("project.set", Obj().set ("bpm", 90.0));
            rep.check (std::abs (state.project.bpm - 90.0) < 1.0e-9, "api: project.set");
            rep.check ((bool) call ("edit.undo")["done"] && std::abs (state.project.bpm - 120.0) < 1.0e-9, "api: edit.undo takes the tempo change back");
            const auto bar = call ("time.convert", Obj().set ("bar", 3).set ("beat", 1));
            rep.check (std::abs ((double) bar["seconds"] - 4.0) < 1.0e-6, "api: time.convert bar 3 at 120 bpm is 4 s");

            call ("project.set", Obj().set ("grid", 64));
            rep.check (state.project.gridDiv == 64 && fails ("project.set", Obj().set ("grid", 3)), "api: project.set grid takes 1/2..1/64 only");
            call ("project.set", Obj().set ("polyNum", 4).set ("polyDen", 4));
            rep.check (state.project.polyNum == 4 && state.project.polyDen == 4 && fails ("project.set", Obj().set ("polyDen", 3)), "api: project.set polyDen takes 1, 2, 4, 8, 16, 32 only");

            // a template of several tracks keeps the routing between them, on new ids
            call ("track.add", Obj().set ("name", "TplA"));
            call ("track.add", Obj().set ("name", "TplB"));
            call ("track.add", Obj().set ("name", "TplC"));
            call ("track.output", Obj().set ("track", "TplA").set ("to", "TplB"));
            call ("send.add", Obj().set ("track", "TplC").set ("to", "TplB"));
            call ("template.save", Obj().set ("tracks", juce::Array<juce::var> { "TplA", "TplB", "TplC" }).set ("name", "redwing-check-template"));
            const auto before = state.project.tracks.size();
            juce::Uuid originalB;
            for (auto& t : state.project.tracks)
                if (t->name == "TplB")
                    originalB = t->id;
            call ("template.add", Obj().set ("name", "redwing-check-template"));
            AppState::templatesFolder().getChildFile ("redwing-check-template.aptrack").deleteFile();
            if (state.project.tracks.size() == before + 3)
            {
                auto& a = *state.project.tracks[before]; auto& b = *state.project.tracks[before + 1]; auto& c = *state.project.tracks[before + 2];
                rep.check (a.out.kind == Output::Kind::track && a.out.track == b.id && a.out.track != originalB
                               && c.sends.size() == 1 && c.sends[0].dest == b.id,
                           "api: a template of several tracks keeps their routing, on new track ids");
            }
            else
                rep.check (false, "api: a template of several tracks adds all of them");

            // the factory voice chains: every plugin loads and gets its settings
            const auto built = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("VST3");
            if (built.isDirectory())
            {
                juce::StringArray scanFailed;
                scanForPlugins (state.formats, state.knownPlugins, { built.getFullPathName() }, work.getChildFile ("pedal.txt"), {}, scanFailed);
                for (auto& name : AppState::factoryTemplates())
                {
                    call ("template.add", Obj().set ("name", name));
                    auto& t = *state.project.tracks.back();
                    auto loaded = [&] { return std::all_of (t.plugins.begin(), t.plugins.end(), [&] (auto& s) { return state.engine->getPluginInstance (s.id) != nullptr; }); };
                    for (int i = 0; i < 500 && ! loaded(); ++i)
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                    bool set = t.name == name && ! t.plugins.empty() && loaded();
                    if (set)
                        for (auto& slot : t.plugins)
                            for (auto& [param, value] : slot.initial)
                            {
                                bool found = false;
                                for (auto* p : state.engine->getPluginInstance (slot.id)->getParameters())
                                    if (p->getName (100) == param)
                                        found = std::abs (p->getValue() - p->getValueForText (juce::String (value))) < 0.001f;
                                if (! found)
                                    rep.log << "      not set: " << slot.desc.name << " " << param << "\n";
                                set = set && found;
                            }
                    rep.check (set, "factory template " + name + ": the chain loads with its settings");
                    call ("edit.undo");
                }

                // an FX chain: the plugins and their settings go to another track and to the master
                call ("template.add", Obj().set ("name", "Vocal"));
                auto& from = *state.project.tracks.back();
                for (int i = 0; i < 500 && ! std::all_of (from.plugins.begin(), from.plugins.end(), [&] (auto& s) { return state.engine->getPluginInstance (s.id) != nullptr; }); ++i)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                call ("chain.save", Obj().set ("track", from.name).set ("name", "redwing-check-chain"));
                call ("track.add", Obj().set ("name", "ChainTo"));
                auto& to = *state.project.tracks.back();
                call ("chain.load", Obj().set ("track", "ChainTo").set ("name", "redwing-check-chain"));
                bool same = ! from.plugins.empty() && to.plugins.size() == from.plugins.size();
                for (size_t i = 0; same && i < to.plugins.size(); ++i)
                    same = to.plugins[i].id != from.plugins[i].id && to.plugins[i].desc.name == from.plugins[i].desc.name
                               && to.plugins[i].state == from.plugins[i].state;
                rep.check (same, "api: an FX chain brings its plugins and their settings to another track");
                const auto onMaster = state.project.masterTrack.plugins.size();
                call ("chain.load", Obj().set ("track", "master").set ("name", "redwing-check-chain"));
                const bool added = state.project.masterTrack.plugins.size() == onMaster + from.plugins.size();
                call ("edit.undo");
                rep.check (added && state.project.masterTrack.plugins.size() == onMaster, "api: an FX chain loads on the master, and undo takes it off");
                AppState::chainsFolder().getChildFile ("redwing-check-chain.apchain").deleteFile();

                // a MIDI controller on a parameter of a plugin
                {
                    const auto slot = from.plugins[0].id;
                    auto& params = state.engine->getPluginInstance (slot)->getParameters();
                    int index = -1;
                    for (int i = 0; index < 0 && i < params.size(); ++i)
                        if (params[i]->isAutomatable() && ! params[i]->isDiscrete() && ! params[i]->isBoolean())
                            index = i;
                    rep.check (index >= 0, "midi control: the plugin has a parameter to learn");
                    if (index >= 0)
                    {
                        auto* param = params[index];
                        const float was = param->getValue();
                        const auto target = AppState::paramTarget (slot, index);
                        const juce::String other = "plugin:" + juce::Uuid().toString() + ":0";   // a plugin of another session
                        param->beginChangeGesture();
                        param->endChangeGesture();
                        rep.check (state.engine->lastTouchedParam (slot) == index && state.engine->lastTouchedParam (to.plugins[0].id) < 0, "midi control: the parameter touched last is known");
                        call ("midi.control.bind", Obj().set ("target", other).set ("cc", 21).set ("channel", 1));
                        state.midiControl.learn (target);
                        call ("midi.control.send", Obj().set ("cc", 21).set ("value", 5));
                        rep.check (state.midiControl.describe (target) == "CC 21 (ch 1)" && state.midiControl.describe (other).isNotEmpty(),
                                   "midi control: a plugin parameter is learned, a plugin of another session keeps its control");
                        call ("midi.control.send", Obj().set ("cc", 21).set ("value", 127));
                        const float high = param->getValue();
                        call ("midi.control.send", Obj().set ("cc", 21).set ("value", 0));
                        rep.check (std::abs (high - 1.0f) < 1.0e-4f && param->getValue() < 1.0e-4f, "midi control: a controller moves a plugin parameter over its whole range");

                        // Touch: the move is written to an envelope, also after the control was grabbed with the mouse
                        from.autoMode = 2;
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);   // the plugin's controls are watched from here
                        param->beginChangeGesture();
                        param->endChangeGesture();
                        state.engine->togglePlay();
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                        call ("midi.control.send", Obj().set ("cc", 21).set ("value", 100));
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
                        state.engine->stop();
                        const auto env = std::find_if (from.envelopes.begin(), from.envelopes.end(), [&] (auto& e) { return e.target == target; });
                        rep.check (env != from.envelopes.end() && std::any_of (env->points.begin(), env->points.end(), [] (auto& p) { return std::abs (p.value - 100.0 / 127.0) < 0.01; }),
                                   "midi control: Touch writes the move of a plugin parameter to its envelope");
                        while (std::any_of (from.envelopes.begin(), from.envelopes.end(), [&] (auto& e) { return e.target == target; }))
                            call ("edit.undo");   // the passes above
                        from.autoMode = 0;
                        for (auto& t : { target, other })
                            call ("midi.control.unbind", Obj().set ("target", t));
                        param->setValueNotifyingHost (was);
                    }
                }
                call ("edit.undo");   // chain.load
                call ("edit.undo");   // track.add
                call ("edit.undo");   // template.add
            }

            // branches: another version of the arrangement in the same session
            {
                const auto trackCount = state.project.tracks.size();
                const auto firstId = state.project.tracks[0]->id;
                const auto firstClips = state.project.tracks[0]->clips.size();
                const float firstVolume = state.project.tracks[0]->volumeDb;
                rep.check (call ("branch.list").getArray()->isEmpty(), "branches: none until the first is made");
                call ("branch.create", Obj().set ("name", "Alt"));
                rep.check (call ("branch.list").getArray()->size() == 2 && state.project.branches[1].name == "Alt" && state.project.currentBranch == state.project.branches[1].id,
                           "branches: the first one made also names the old arrangement Main, and you are in the new one");
                call ("track.add", Obj().set ("name", "AltOnly"));
                call ("track.set", Obj().set ("track", state.project.tracks[0]->name).set ("volumeDb", -9.0));
                state.project.tracks[0]->clips.clear();
                call ("branch.switch", Obj().set ("branch", "Main"));
                rep.check (state.project.tracks.size() == trackCount && state.project.findTrack (firstId) != nullptr
                               && std::abs (state.project.findTrack (firstId)->volumeDb - firstVolume) < 1.0e-4f && state.project.findTrack (firstId)->clips.size() == firstClips,
                           "branches: going back brings the old tracks, clips and fader");
                call ("branch.switch", Obj().set ("branch", "Alt"));
                rep.check (state.project.tracks.size() == trackCount + 1 && state.project.findTrack (firstId)->clips.empty()
                               && std::abs (state.project.findTrack (firstId)->volumeDb + 9.0f) < 1.0e-4f,
                           "branches: and the other one still has its own changes");
                call ("branch.switch", Obj().set ("branch", "Main"));
                call ("branch.merge", Obj().set ("branch", "Alt").set ("track", "AltOnly"));
                rep.check (state.project.tracks.size() == trackCount + 1, "branches: a track that only the other branch has can be merged in whole");
                call ("branch.merge", Obj().set ("branch", "Alt").set ("track", state.project.tracks[0]->name).set ("parts", juce::Array<juce::var> { juce::var ("mix") }));
                rep.check (std::abs (state.project.findTrack (firstId)->volumeDb + 9.0f) < 1.0e-4f && state.project.findTrack (firstId)->clips.size() == firstClips,
                           "branches: merging only the mix takes the fader and leaves the clips");
                call ("edit.undo");
                call ("edit.undo");
                rep.check (state.project.tracks.size() == trackCount && std::abs (state.project.findTrack (firstId)->volumeDb - firstVolume) < 1.0e-4f, "branches: a merge is one undo step");
                // the branches survive a save and a load
                {
                    Project reread;
                    reread.fromVar (state.project.toVar());
                    rep.check (reread.branches.size() == 2 && reread.currentBranch == state.project.currentBranch && reread.branches[1].data["tracks"].getArray() != nullptr,
                               "branches: they are saved with the session");
                }
                call ("branch.delete", Obj().set ("branch", "Alt"));
                rep.check (state.project.branches.empty() && state.project.currentBranch.isNull(), "branches: deleting the last other one turns the list off");
                call ("branch.create", Obj().set ("name", "Gone"));
                {
                    Project fresh;
                    fresh.branches = state.project.branches;
                    fresh.currentBranch = state.project.currentBranch;
                    fresh.reset (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("redwing-check-branch-reset"));
                    rep.check (fresh.branches.empty() && ! fresh.toVar().hasProperty ("branches"), "branches: a new session does not inherit them");
                }
                call ("branch.switch", Obj().set ("branch", "Main"));
                call ("branch.delete", Obj().set ("branch", "Gone"));
            }

            rep.check (fails ("no.such.method", {}), "api: an unknown method is an error");
            rep.check (fails ("track.set", Obj().set ("track", "Nobody").set ("mute", true)), "api: an unknown track is an error");
            rep.check (fails ("midi.notes.add", Obj().set ("clip", midi["id"]).set ("notes", juce::Array<juce::var> { juce::var (Obj().set ("note", "H9")) })), "api: a bad note name is an error");
            rep.check (fails ("clip.delete", {}), "api: clip.delete needs the clips named");
            rep.check (fails ("render", Obj().set ("file", "relative.wav")), "api: file paths must be full paths");
            rep.check (fails ("send.add", Obj().set ("track", "Guitar").set ("to", "Guitar")), "api: a send to itself is refused");

            // more routing: sends to device outputs and the master, a main output of none, master sends
            call ("track.output", Obj().set ("track", "Guitar").set ("to", "none"));
            const auto hardwareSend = call ("send.add", Obj().set ("track", "Guitar").set ("hardware", 2).set ("mono", 1).set ("db", -3.0).set ("pan", 0.5));
            call ("send.add", Obj().set ("track", "Guitar").set ("to", "master").set ("srcBus", 1));
            const auto masterSend = call ("masterSend.add", Obj().set ("hardware", 4));
            {
                auto& routed = *state.project.findTrack (state.project.tracks[0]->id);
                rep.check (routed.out.kind == Output::Kind::none && routed.sends.size() == 2 && routed.sends[0].to == Send::To::hardware
                               && routed.sends[0].toChannel == 2 && routed.sends[0].mono == 1 && std::abs (routed.sends[0].pan - 0.5f) < 1.0e-4f
                               && routed.sends[1].to == Send::To::master && routed.sends[1].srcBus == 1
                               && state.project.masterSends.size() == 1 && state.project.masterSends[0].toChannel == 4,
                           "api: sends to device outputs and the master, no main output, master sends");
            }
            call ("send.remove", Obj().set ("track", "Guitar").set ("send", hardwareSend["id"]));
            call ("masterSend.remove", Obj().set ("send", masterSend["id"]));
            call ("send.set", Obj().set ("track", "Guitar").set ("send", 0).set ("pan", -0.25));
            rep.check (state.project.masterSends.empty() && state.project.tracks[0]->sends.size() == 1 && std::abs (state.project.tracks[0]->sends[0].pan + 0.25f) < 1.0e-4f,
                       "api: sends are removed and changed");
            call ("track.output", Obj().set ("track", "Guitar").set ("to", "master"));
            call ("send.remove", Obj().set ("track", "Guitar").set ("send", 0));
            const auto feed = call ("masterSend.add", Obj().set ("to", "Guitar").set ("pan", 0.5));
            rep.check (state.project.masterSends.size() == 1 && state.project.masterSends[0].dest == state.project.tracks[0]->id
                           && state.project.tracks[0]->out.kind == Output::Kind::none && fails ("track.output", Obj().set ("track", "Guitar").set ("to", "master")),
                       "api: the master plays on a track, which cannot then go back into it");
            call ("masterSend.remove", Obj().set ("send", feed["id"]));
            call ("track.output", Obj().set ("track", "Guitar").set ("to", "master"));

            // the HTTP door: a request with the secret is answered, one without is not
            juce::String error;
            rep.check (api.startServer (0, error) && api.serverPort() > 0 && api.infoFile().existsAsFile(), "api: the server starts and writes api.json " + error);
            struct Replies { std::atomic<bool> done { false }; juce::String good, bad, wrongHost, localhost; };
            auto replies = std::make_shared<Replies>();
            const int port = api.serverPort();
            const auto token = api.token();
            juce::Thread::launch ([replies, port, token]
            {
                replies->good = httpPost (port, token, "{\"method\":\"transport.get\"}");
                replies->bad = httpPost (port, {}, "{\"method\":\"transport.get\"}");
                replies->wrongHost = httpPost (port, token, "{\"method\":\"transport.get\"}", "127.0.0.1.evil.example:" + juce::String (port));
                replies->localhost = httpPost (port, token, "{\"method\":\"transport.get\"}", "localhost:" + juce::String (port));
                replies->done = true;
            });
            for (int i = 0; i < 1000 && ! replies->done; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (10);   // the request is handed to this thread
            rep.check (replies->good.contains ("\"ok\": true") && replies->good.contains ("\"position\""), "api: a request with the secret is answered");
            rep.check (replies->bad.contains ("401") && ! replies->bad.contains ("position"), "api: a request without the secret is refused");
            rep.check (replies->wrongHost.contains ("401") && ! replies->wrongHost.contains ("position"), "api: a Host that only starts like 127.0.0.1 is refused, even with the secret");
            rep.check (replies->localhost.contains ("\"position\""), "api: Host localhost with the port is answered");
            api.stopServer();
            rep.check (! api.infoFile().existsAsFile(), "api: api.json goes when the server stops");
        }
    }

    rep.log << (rep.failures == 0 ? "ALL OK" : juce::String (rep.failures) + " FAILED") << "\n";
    logFile.replaceWithText (rep.log);
    return rep.failures == 0 ? 0 : 1;
}
}
