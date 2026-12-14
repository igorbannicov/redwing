// Offline checks for Drums (the core only, no iPlug2).
//   DrumsRender [kit.xml] [out.wav]   plays a test groove (soft bar with ghost notes, two bars of double kick,
//                                     tom fill, blast beat, final crash) through the core and writes a WAV
//   DrumsRender ... --rate <Hz>       render at another rate (the kit is resampled on the fly)
//   DrumsRender ... --vel             loudness of notes 36/38/48/42/49 by velocity, relative to 127
//   DrumsRender --info [kit.xml]      per instrument: notes, hit count, loudest hit's peak on every mic (dB)
//   DrumsRender --groove <n> <bpm> <out.wav> [kit.xml]   8 bars of built-in groove n (0 = Rock), fills every 4 bars
//   DrumsRender ... --swap <slot> <kit> <piece>   with --info and --groove: a piece of the kit swapped (KitSwap.h),
//                                     may repeat; --info lists a kit's pieces under "pieces:"
//   DrumsRender --pack <kit> <out.drumpack> [name]   writes a kit, with --swap too, to a .drumpack pack
//   DrumsRender ... --bits 24         keep the kit at 24 bits (--info, --groove and the test groove)
//   DrumsRender --kits                the kit list as the plugin shows it
//   DrumsRender --selftest [kit.xml]  (CrocellKit; taken from the kit folder when not named) mixer: mute, routing to Out 2 (and back to Main when Out 2 is off), a restored
//                                     session keeps its mixer, a newly loaded kit resets it, humanize, grooves, drum
//                                     maps, MIDI export, channel strips (exit code 1 on failure)
// Without kit.xml the default kit from Documents\Drums\Kits is used; an .sfz instrument works wherever kit.xml does.
// Prints load time, size, peak / RMS / tail / non-finite count; exit code 1 if anything is non-finite or clips.

#include "../Source/Core.h"
#include <iostream>

namespace
{
    double renderRate = 48000.0;   // --rate <Hz> to try the resampling path
    std::vector<KitSwap> swapArgs;
    int bitsArg = 0;   // 0: as in the settings
    constexpr int blockSize = 512;

    // The parameters in a plain array (the plugin keeps them in iPlug2)
    struct Values : ParamAccess
    {
        std::vector<float> v;
        Values() { for (auto& d : Params::all()) v.push_back (d.def); }
        float get (int i) const override { return v[(size_t) i]; }
        void set (int i, float value) override { v[(size_t) i] = Params::def (i).snap (value); }
    };

    // A core with its parameters and output buffers; `buses` = how many stereo outputs the "host" enabled
    struct Instance
    {
        Values values;
        DrumsCore core { values };
        int buses = 1;
        std::vector<std::vector<float>> out = std::vector<std::vector<float>> (2 * DrumsCore::maxBuses);

        void set (int index, float v) { values.set (index, v); }
        float get (int index) const { return values.get (index); }

        void prepare (int block) { core.prepare (renderRate, block); }

        // One block; MIDI note-ons as (sample, note, velocity 1..127)
        void process (int n, std::initializer_list<std::array<int, 3>> midi = {})
        {
            std::array<float*, 2 * DrumsCore::maxBuses> outs {};
            for (int c = 0; c < 2 * buses; ++c)
            {
                out[(size_t) c].assign ((size_t) n, 0.0f);
                outs[(size_t) c] = out[(size_t) c].data();
            }
            std::vector<NoteIn> notes;
            for (auto& m : midi)
                notes.push_back ({ m[0], m[1], (float) m[2] / 127.0f });
            core.process (outs.data(), n, notes.data(), (int) notes.size(), Transport {});
        }

        float rms (int c, int from = 0, int len = -1) const
        {
            const auto& d = out[(size_t) c];
            if (len < 0) len = (int) d.size() - from;
            double sum = 0;
            for (int i = from; i < from + len; ++i) sum += (double) d[(size_t) i] * d[(size_t) i];
            return len > 0 ? (float) std::sqrt (sum / len) : 0.0f;
        }
    };

    struct Hit { double beat; int note; int velocity; };

    // 160 BPM, 4/4; beats counted from 0
    std::vector<Hit> groove()
    {
        std::vector<Hit> h;
        auto add = [&] (double beat, int note, int vel) { h.push_back ({ beat, note, vel }); };

        // Bar 1: soft: closed hi-hat 8ths, kick on 1 and 3, ghost notes on the snare, a quiet backbeat
        for (int i = 0; i < 8; ++i) add (i * 0.5, 42, i % 2 ? 45 : 60);
        add (0, 36, 70); add (2, 36, 70);
        add (1, 38, 75); add (3, 38, 75);
        add (1.75, 38, 25); add (2.25, 38, 30); add (3.75, 38, 20);

        // Bars 2-3: crash, open-ish hats, 16th double kick, hard backbeat
        for (int bar = 1; bar < 3; ++bar)
        {
            const double b = bar * 4.0;
            add (b, bar == 1 ? 49 : 57, 120);
            for (int i = 0; i < 16; ++i) add (b + i * 0.25, i % 2 ? 35 : 36, 100 + (i % 4 == 0 ? 15 : 0));
            for (int i = 1; i < 8; ++i) add (b + i * 0.5, 42, 95);
            add (b + 1, 38, 120); add (b + 3, 38, 120);
        }
        add (11.5, 46, 110);

        // Bar 4: tom fill in 16ths, getting louder
        const int toms[] = { 48, 48, 47, 47, 43, 43, 41, 41 };
        for (int i = 0; i < 16; ++i) add (12 + i * 0.25, toms[i / 2], 70 + i * 3);

        // Bar 5: blast beat: kick and snare together on every 8th, ride on top
        for (int i = 0; i < 8; ++i)
        {
            add (16 + i * 0.5, 36, 110); add (16 + i * 0.5, 38, 105); add (16 + i * 0.5, 51, 95);
        }
        add (19.5, 52, 115);

        // Bar 6: final hit, then let it ring
        add (20, 36, 127); add (20, 35, 127); add (20, 49, 127); add (20, 57, 127);
        return h;
    }

    std::string db (float gain, int decimals = 2) { return cx::fixed (cx::gainToDb (gain, -120.0f), decimals); }

    fs::path kitArg (const std::vector<std::string>& args, size_t index)
    {
        if (args.size() > index && args[index].size() > 4)
            if (const auto ext = cx::lower (args[index].substr (args[index].size() - 4)); ext == ".xml" || ext == ".sfz")
                return cx::toPath (args[index]);
        if (args.size() > index && args[index].size() > 9 && cx::lower (args[index].substr (args[index].size() - 9)) == ".drumpack")
            return cx::toPath (args[index]);
        return DrumsCore::findDefaultKit();
    }

    int info (const fs::path& kitFile)
    {
        std::string error;
        auto kit = DrumKit::load (kitFile, error);
        if (kit == nullptr || ! DrumKit::applySwaps (*kit, kitFile, swapArgs, error, nullptr))
        {
            std::cout << "kit not loaded: " << error << "\n";
            return 1;
        }
        std::cout << "pieces:";
        for (const auto& p : DrumKit::listPieces (kitFile))
            std::cout << " [" << p.key << "]";
        std::cout << "\n";

        std::cout << kit->name << ", " << kit->sampleRate << " Hz, channels:";
        for (auto& c : kit->channels) std::cout << " " << c;
        std::cout << "\n";
        for (size_t i = 0; i < kit->instruments.size(); ++i)
        {
            const auto& inst = kit->instruments[i];
            std::string notes;
            for (int n = 0; n < 128; ++n)
                if (kit->noteToInstrument[(size_t) n] == (int) i) notes += std::to_string (n) + " ";
            const auto& loud = inst.hits.back();
            std::cout << inst.name << " [" << cx::trim (notes) << "] " << inst.hits.size() << " hits, "
                      << cx::fixed (loud.length / kit->sampleRate, 1) << " s, dB:";
            for (int c = 0; c < kit->numChannels(); ++c)
                std::cout << " " << kit->channels[(size_t) c] << (inst.main[(size_t) c] ? "*" : "") << "="
                          << cx::fixed (cx::gainToDb (loud.scale[(size_t) c] * 32767.0f, -99.0f), 0);
            std::cout << "\n";
        }
        return 0;
    }

    // Kick, snare and crash at once, 0.3 s; returns the RMS of every enabled output channel
    std::vector<float> hitAll (Instance& p)
    {
        const int len = (int) (renderRate * 0.3);
        p.prepare (len);
        p.process (len, { { 0, 36, 120 }, { 0, 38, 120 }, { 0, 49, 120 } });
        std::vector<float> rms;
        for (int c = 0; c < 2 * p.buses; ++c)
            rms.push_back (p.rms (c));
        return rms;
    }

    int selftest (const fs::path& kitFile)
    {
        int failures = 0;
        auto check = [&failures] (bool ok, const std::string& what)
        {
            std::cout << (ok ? "ok    " : "FAIL  ") << what << "\n";
            failures += ok ? 0 : 1;
        };

        Instance a;
        if (const auto error = a.core.loadKitNow (kitFile); ! error.empty())
        {
            std::cout << "kit not loaded: " << error << "\n";
            return 1;
        }

        const auto normal = hitAll (a);
        check (normal.size() == 2 && normal[0] > 0.0f, "plays on the main bus");

        for (int m = 0; m < DrumsCore::numMics; ++m)
            a.set (Pid::mic (m, Pid::mute), 1.0f);
        const auto muted = hitAll (a);
        check (muted[0] == 0.0f && muted[1] == 0.0f, "all mics muted -> silence");
        for (int m = 0; m < DrumsCore::numMics; ++m)
            a.set (Pid::mic (m, Pid::mute), 0.0f);

        // Kick mics (KDrumInside / KDrumOutside, slots 14 and 15) to Out 2 while Out 2 is off: they stay in Main
        a.set (Pid::mic (13, Pid::out), 1.0f);
        a.set (Pid::mic (14, Pid::out), 1.0f);
        const auto fallback = hitAll (a);
        check (std::abs (cx::gainToDb (fallback[0] / normal[0])) < 3.0f,
               "mic sent to a disabled output plays on Main (" + db (fallback[0] / normal[0], 1) + " dB)");

        a.buses = 2;
        const auto routed = hitAll (a);
        check (routed.size() == 4 && routed[2] > 0.0f && routed[3] > 0.0f, "kick mics come out of Out 2");
        check (routed[0] > 0.0f && routed[0] < fallback[0], "Main keeps the rest, without the kick mics");
        a.buses = 1;

        // Humanize timing: hits come late by up to the set time, some across a block boundary, none lost
        {
            a.set (Pid::humanTime, 20.0f);
            const int block = 256, maxLate = (int) (renderRate * 0.02);
            int latest = 0, lost = 0;
            for (int trial = 0; trial < 30; ++trial)
            {
                a.prepare (block);
                int onset = -1;
                for (int b = 0; b < 8 && onset < 0; ++b)
                {
                    if (b == 0) a.process (block, { { 0, 38, 110 } });
                    else        a.process (block);
                    for (int i = 0; i < block && onset < 0; ++i)
                        if (a.out[0][(size_t) i] != 0.0f)
                            onset = b * block + i;
                }
                if (onset < 0) ++lost;
                latest = std::max (latest, onset);
            }
            check (lost == 0 && latest > block && latest <= maxLate + 1,
                   "humanize timing: latest hit " + std::to_string (latest) + " samples late (max " + std::to_string (maxLate) + "), lost " + std::to_string (lost));
            a.set (Pid::humanTime, 0.0f);
        }

        {
            int bad = 0;
            for (const auto& g : Grooves::all())
                for (const auto& line : g.lines)
                    if ((int) std::strlen (line.second) != g.steps() || g.steps() % g.barSteps != 0)
                        ++bad;
            check (bad == 0, std::to_string (Grooves::all().size()) + " grooves, every line a whole number of bars");
        }

        // Groove: Rock with fills every 4 bars at 120 BPM: no toms in bars 1-3, toms in the second half of bar 4,
        // a crash on bar 5
        {
            a.set (Pid::groove, 0.0f);
            a.set (Pid::grooveFill, 1.0f);
            a.set (Pid::tempo, 120.0f);
            const int block = 512;
            a.prepare (block);
            const auto* kit = a.core.getLoadedKit();
            auto instOf = [kit] (int note) { return kit->noteToInstrument[(size_t) note]; };
            for (int i = 0; i < (int) kit->instruments.size(); ++i)
                a.core.takeHitFlash (i);
            a.set (Pid::grooveOn, 1.0f);
            double firstTom = -1, firstCrash = -1;
            for (int b = 0; b * block < renderRate * 8.5; ++b)
            {
                a.process (block);
                const auto t = (double) b * block / renderRate;
                if (a.core.takeHitFlash (instOf (48)) > 0.0f && firstTom < 0) firstTom = t;
                if (a.core.takeHitFlash (instOf (49)) > 0.0f && firstCrash < 0) firstCrash = t;
            }
            a.set (Pid::grooveOn, 0.0f);
            // 2 s per bar: fill toms from 7 s, crashes at 0 s (start of the cycle) and 8 s
            check (firstTom >= 6.9 && firstTom < 7.1, "groove fill: first tom at " + cx::fixed (firstTom, 2) + " s (expected 7.0)");
            check (firstCrash >= 0.0 && firstCrash < 0.05, "groove: crash on the first bar (" + cx::fixed (firstCrash, 2) + " s)");
        }

        // Drum maps: MIDI written for MT Power Drum Kit 2 / SSD5 plays the right instruments
        {
            const auto* kit = a.core.getLoadedKit();
            auto hitsInstrument = [&] (int in) -> std::string
            {
                for (int i = 0; i < (int) kit->instruments.size(); ++i)
                    a.core.takeHitFlash (i);
                a.process (256, { { 0, in, 100 } });
                for (int i = 0; i < (int) kit->instruments.size(); ++i)
                    if (a.core.takeHitFlash (i) > 0.0f)
                        return kit->instruments[(size_t) i].name;
                return "nothing";
            };
            auto usePreset = [&] (const std::string& name)
            {
                for (auto& p : DrumMaps::presets())
                    if (name == p.name)
                        a.core.setDrumMap (DrumMaps::fromPreset (p), p.name);
            };
            usePreset ("MT Power Drum Kit 2");
            check (hitsInstrument (62) == "HihatClosed" && hitsInstrument (65) == "HihatPedal" && hitsInstrument (83) == "nothing",
                   "MT Power Drum Kit 2 map: 62 closed hat, 65 pedal, 83 nothing");
            usePreset ("Superior Drummer 3");
            check (hitsInstrument (49) == "CrashL" && hitsInstrument (61) == "HihatClosed" && hitsInstrument (23) == "HihatPedalHit"
                       && hitsInstrument (52) == "ChinaR" && hitsInstrument (127) == "nothing",
                   "SD3 map: 49 crash, 61 closed hat, 23 foot splash, 52 china, 127 (brush) nothing");
            usePreset ("Steven Slate Drums 5");
            check (hitsInstrument (91) == "CrashL" && hitsInstrument (39) == "SnareRim" && hitsInstrument (49) == "SplashL",
                   "SSD5 map: 91 crash L, 39 rim click, 49 splash");

            // MIDI export in that map: Rock with fills every 4 -> 4 bars, the cycle's crash on SSD5's L crash edge (55)
            const auto& rock = Grooves::all().front();
            const auto map = a.core.getDrumMap();
            const auto notes = Grooves::toMidiNotes (rock, 4, [&map] (int n) { return DrumMaps::noteFor (map, n); });
            int crashAtZero = 0, last = 0;
            for (auto& n : notes)
            {
                last = std::max (last, n.tick);
                crashAtZero += n.tick == 0 && n.note == 55 ? 1 : 0;
            }
            const auto bytes = Grooves::midiFile (rock, notes, 120.0);
            // header 14 + track header 8 + tempo 7 + time signature 8 + end 4, each note on and off 4 bytes (delta < 128 ticks
            // for most, 2 bytes for longer gaps): check the frame and the size roughly
            check (notes.size() > 40 && crashAtZero == 1 && last < 4 * 4 * 960 && bytes.substr (0, 4) == "MThd"
                       && bytes.substr (14, 4) == "MTrk" && bytes.size() > 14 + 8 + notes.size() * 8,
                   "MIDI export: " + std::to_string (notes.size()) + " notes in 4 bars, crash in SSD5's map, " + std::to_string (bytes.size()) + " bytes");

            const auto state = a.core.saveState();
            Instance c;
            c.core.loadState (state);
            check (c.core.getDrumMapName() == "Steven Slate Drums 5" && c.core.getDrumMap()[91] == 49, "drum map saved with the session");
            usePreset ("Drums / General MIDI");
        }

        // A saved session restores its mixer, even while the instance's own default kit is still loading
        a.set (Pid::mic (2, Pid::vol), -7.0f);
        a.set (Pid::mic (4, Pid::pan), 0.3f);
        const auto state = a.core.saveState();
        {
            Instance b;
            // Worst case: the default kit (cached) is already in and has queued its mixer reset
            for (int i = 0; i < 100 && b.core.getLoadedKit() == nullptr; ++i)
                std::this_thread::sleep_for (std::chrono::milliseconds (20));
            b.core.loadState (state);
            for (int i = 0; i < 300 && b.core.getLoadedKit() == nullptr; ++i)
            {
                b.core.idle();
                std::this_thread::sleep_for (std::chrono::milliseconds (100));
            }
            for (int i = 0; i < 50; ++i)
            {
                b.core.idle();
                std::this_thread::sleep_for (std::chrono::milliseconds (10));
            }
            check (b.core.getLoadedKit() != nullptr, "restored instance loads its kit");
            check (std::abs (b.get (Pid::mic (2, Pid::vol)) + 7.0f) < 0.05f && std::abs (b.get (Pid::mic (4, Pid::pan)) - 0.3f) < 0.01f
                       && (int) b.get (Pid::mic (13, Pid::out)) == 1,
                   "restored instance keeps the session's mixer");
        }

        // Loading a kit (as when the user picks one) sets the mixer to that kit's defaults
        a.core.loadKitNow (kitFile);
        const auto* kit = a.core.getLoadedKit();
        check (std::abs (a.get (Pid::mic (2, Pid::vol))) < 0.05f && std::abs (a.get (Pid::mic (2, Pid::pan)) - kit->pan[2]) < 0.01f
                   && (int) a.get (Pid::mic (13, Pid::out)) == 0,
               "a newly loaded kit resets the mixer");

        // Mixer strips: a snare hit (all mics), flat; with +12 dB highs; with every compressor and the glue at 100 %
        {
            a.prepare (256);
            auto snare = [&] (float& peak)
            {
                for (int i = 0; i < 400; ++i)   // let earlier hits ring out
                    a.process (256);
                a.core.playNote (38, 1.0f);
                double sum = 0.0;
                int count = 0;
                peak = 0.0f;
                for (int i = 0; i < (int) (0.5 * renderRate / 256); ++i)
                {
                    a.process (256);
                    for (int s = 0; s < 256; ++s)
                    {
                        const auto v = a.out[0][(size_t) s];
                        sum += v * v;
                        ++count;
                        peak = std::max (peak, std::abs (v));
                    }
                }
                return (float) std::sqrt (sum / count);
            };
            auto setAll = [&] (int field, float value)
            {
                for (int m = 0; m < DrumsCore::numMics; ++m)
                    a.set (Pid::mic (m, field), value);
            };

            // Through the whole core (hits differ a little each time): everything at the extremes stays sane
            float flatPeak, wildPeak;
            const auto flat = snare (flatPeak);
            setAll (Pid::low, 12.0f);
            setAll (Pid::high, 12.0f);
            setAll (Pid::comp, 100.0f);
            a.set (Pid::glue, 100.0f);
            const auto wild = snare (wildPeak);
            for (auto f : { Pid::low, Pid::high, Pid::comp })
                setAll (f, 0.0f);
            a.set (Pid::glue, 0.0f);
            std::cout << "      snare flat: RMS " << db (flat) << " dB, peak " << db (flatPeak) << " dB; EQ +12/+12, comps 100 %: RMS "
                      << db (wild) << " dB, peak " << db (wildPeak) << " dB\n";
            check (std::isfinite (wild) && wild > flat && wildPeak < 1.0f, "strips at the extremes: louder, finite, below 0 dBFS");

            // The strip parts alone, on steady sines (exact numbers)
            auto sineLevel = [] (float hz, float amp, std::function<void (float*, int)> process)
            {
                std::vector<float> d (48000);
                for (size_t i = 0; i < d.size(); ++i)
                    d[i] = amp * std::sin (cx::twoPi * hz * (float) i / 48000.0f);
                for (size_t at = 0; at < d.size(); at += 512)
                    process (d.data() + at, (int) std::min<size_t> (512, d.size() - at));
                float peak = 0.0f;
                for (size_t i = 24000; i < d.size(); ++i)   // the second half: settled
                    peak = std::max (peak, std::abs (d[i]));
                return cx::gainToDb (peak / amp);
            };
            Strip::Eq eq;
            eq.prepare (48000.0);
            const auto low = sineLevel (40.0f, 0.1f, [&] (float* d, int n) { eq.process (d, n, 12.0f, 0.0f, 0.0f); });
            eq.prepare (48000.0);
            const auto mid = sineLevel (800.0f, 0.1f, [&] (float* d, int n) { eq.process (d, n, 0.0f, -12.0f, 0.0f); });
            eq.prepare (48000.0);
            const auto high = sineLevel (15000.0f, 0.1f, [&] (float* d, int n) { eq.process (d, n, 0.0f, 0.0f, 12.0f); });
            Strip::Compressor comp (3.0f, 120.0f, 24.0f, 4.0f);
            comp.prepare (48000.0);
            const auto loud = sineLevel (100.0f, 1.0f, [&] (float* d, int n) { comp.process (d, nullptr, n, 1.0f); });
            comp.prepare (48000.0);
            const auto quiet = sineLevel (100.0f, 0.01f, [&] (float* d, int n) { comp.process (d, nullptr, n, 1.0f); });
            std::cout << "      EQ: low shelf at 40 Hz " << low << " dB, bell at 800 Hz " << mid << " dB, high shelf at 15 kHz "
                      << high << " dB; comp 100 %: 0 dBFS -> " << loud << " dB, -40 dBFS -> " << quiet << " dB\n";
            check (low > 11.0f && low < 12.5f && mid < -11.0f && mid > -12.5f && high > 11.0f && high < 12.5f,
                   "EQ bands: +-12 dB where they should be");
            check (loud < -10.0f && quiet > 3.0f && quiet < 6.0f, "compressor: pulls 0 dBFS down, lifts quiet parts by its makeup");
        }

        // SFZ and composite kits, on tiny kits written here
        {
            const auto dir = fs::temp_directory_path() / "drums-selftest-kit";   // NOSONAR: self-test of a developer tool
            fs::create_directories (dir);
            auto tone = [&dir] (const char* name, float amp, double rate)
            {
                std::vector<float> d ((size_t) (rate / 10.0));
                for (size_t i = 0; i < d.size(); ++i)
                    d[i] = amp * std::sin (cx::twoPi * 200.0f * (float) i / (float) rate);
                Wav::write (dir / name, { d }, rate);
            };
            auto text = [&dir] (const char* name, const std::string& content) { std::ofstream (dir / name) << content; };
            tone ("soft.wav", 0.1f, 48000.0);
            tone ("hard.wav", 0.8f, 48000.0);
            tone ("snare.wav", 0.5f, 48000.0);
            tone ("other.wav", 0.5f, 24000.0);
            text ("base.sfz", "<region> sample=hard.wav key=36 seq_position=1\n<region> sample=soft.wav key=36 seq_position=2\n<region> sample=snare.wav key=38\n");
            text ("piece.sfz", "<region> sample=other.wav key=38\n");
            text ("mix.xml", "<composite-kit name=\"Mix\"><base kit=\"base.sfz\"/><piece type=\"snare\" kit=\"piece.sfz\"/></composite-kit>");
            text ("vel.sfz", "<region> sample=soft.wav key=36 hivel=63 amp_veltrack=0\n<region> sample=hard.wav key=36 lovel=64 amp_veltrack=0\n"
                             "<region> sample=hard.wav key=38\n");
            tone ("snareA.wav", 0.8f, 48000.0);
            tone ("snareB.wav", 0.2f, 48000.0);
            text ("two.sfz", "<region> sample=hard.wav key=36\n<region> sample=snareA.wav key=38\n<region> sample=snareB.wav key=40\n");
            text ("bad.xml", "<composite-kit><base kit=\"base.sfz\"/><piece type=\"ride\" kit=\"piece.sfz\"/></composite-kit>");

            std::string error;
            auto sfz = DrumKit::load (dir / "base.sfz", error);
            check (sfz != nullptr && sfz->instruments.size() == 2 && sfz->noteToInstrument[36] >= 0, "SFZ: one instrument per key");
            if (sfz != nullptr)
            {
                auto& kick = sfz->instruments[(size_t) sfz->noteToInstrument[36]];
                check (kick.hits.size() == 2 && kick.hits[0].logPower < kick.hits[1].logPower, "SFZ: layers become hits, quietest first");
            }
            auto mix = DrumKit::load (dir / "mix.xml", error);
            check (mix != nullptr && mix->name == "Mix" && mix->instruments.size() == 2, "composite: the piece replaces the base kit's snare");
            if (mix != nullptr)
            {
                const auto length = mix->instruments[(size_t) mix->noteToInstrument[38]].hits[0].length;
                check (std::abs (length - 4800) < 10, "composite: a piece at another rate is resampled (" + std::to_string (length) + " samples)");
            }
            {
                Instance p;
                p.core.loadKitNow (dir / "vel.sfz");
                p.prepare (512);
                auto hitPeak = [&p] (int note, int velocity)
                {
                    float peak = 0.0f;
                    p.process (512, { { 0, note, velocity } });
                    for (int b = 0; b < 12; ++b)
                    {
                        for (auto x : p.out[0])
                            peak = std::max (peak, std::abs (x));
                        p.process (512);
                    }
                    return peak;
                };
                const auto layered = cx::gainToDb (hitPeak (36, 40) / hitPeak (36, 127));
                const auto tracked = cx::gainToDb (hitPeak (38, 64) / hitPeak (38, 127));
                std::cout << "      SFZ velocity: layer at 40 " << layered << " dB, amp_veltrack 100 at 64 " << tracked << " dB\n";
                check (std::abs (layered + 18.06f) < 1.0f, "SFZ: lovel/hivel pick the layer, amp_veltrack 0 adds no gain");
                check (std::abs (tracked + 11.9f) < 1.0f, "SFZ: amp_veltrack 100 by default, velocity 64 about -12 dB");
            }
            // Swaps: same kit, another kit at another rate; the mics stay, the notes stay, the level follows the slot
            {
                auto pieces = DrumKit::listPieces (dir / "two.sfz");
                check (pieces.size() == 3 && pieces[1].key == "snareA" && pieces[2].key == "snareB", "pieces listed without reading audio");

                auto peakOf = [] (const DrumKit& k, int note)
                {
                    float peak = 0.0f;
                    for (const auto& h : k.instruments[(size_t) k.noteToInstrument[(size_t) note]].hits)
                        for (auto s : h.scale)
                            peak = std::max (peak, s * 32767.0f);
                    return peak;
                };
                auto plain = DrumKit::load (dir / "two.sfz", error);
                auto same = DrumKit::load (dir / "two.sfz", error);
                auto ok = DrumKit::applySwaps (*same, dir / "two.sfz", { { "snareA", dir / "two.sfz", "snareB" } }, error, nullptr);
                check (ok && same->channels == plain->channels && same->instruments.size() == 3
                           && same->instruments[(size_t) same->noteToInstrument[38]].name == "snareB"
                           && same->instruments[(size_t) same->noteToInstrument[40]].name == "snareB"
                           && DrumKit::pieceOf (same->instruments[(size_t) same->noteToInstrument[38]]) == "snareA",
                       "swap within a kit: the piece plays on the slot's note, the mics stay");
                check (std::abs (peakOf (*same, 38) / peakOf (*plain, 38) - 1.0f) < 0.01f, "swap: the piece comes in at the slot's level");

                const auto other = DrumKit::listPieces (dir / "piece.sfz").front().key;
                auto cross = DrumKit::load (dir / "two.sfz", error);
                ok = DrumKit::applySwaps (*cross, dir / "two.sfz", { { "snareA", dir / "piece.sfz", other } }, error, nullptr);
                check (ok && cross->channels == plain->channels && cross->instruments.size() == 3
                           && std::abs (cross->instruments[(size_t) cross->noteToInstrument[38]].hits[0].length - 4800) < 10,
                       "swap from another kit: resampled, on the same mics");

                error.clear();
                auto missing = DrumKit::load (dir / "two.sfz", error);
                check (! DrumKit::applySwaps (*missing, dir / "two.sfz", { { "nothing", dir / "two.sfz", "snareB" } }, error, nullptr) && ! error.empty(),
                       "swap: a slot the kit doesn't have is an error");

                // Saved with the session
                Instance saved, restored;
                const std::vector<KitSwap> swaps { { "snareA", dir / "two.sfz", "snareB" } };
                saved.core.loadKitNow (dir / "two.sfz", swaps);
                restored.core.loadState (saved.core.saveState());
                check (restored.core.getSwaps() == swaps, "swaps are saved with the session");
                restored.core.loadKitNow (dir / "two.sfz", swaps);
                check (restored.core.getLoadedKit() == saved.core.getLoadedKit(), "instances with the same swaps share the kit");
            }
            // What sounds at a kit's default settings: mics of one hit together, levels from controllers, what's off stays out
            {
                text ("layers.sfz", "<control> set_cc20=127 set_cc21=0\n<global> sw_default=20\n"
                                    "<group> key=36 amplitude_oncc20=100 locc20=1\n<region> sample=hard.wav\n"   // on, full
                                    "<group> key=36 amplitude_oncc20=25 locc20=1\n<region> sample=hard.wav\n"    // on, a quarter
                                    "<group> key=36 locc21=1\n<region> sample=hard.wav\n"                        // off: its controller is at 0
                                    "<group> key=38 hivel=64 amp_velcurve_64=1 seq_position=1\n<region> sample=snare.wav\n"
                                    "<group> key=38 hivel=64 seq_position=2\n<region> sample=snare.wav\n"
                                    "<group> key=40 sw_last=21\n<region> sample=snare.wav\n"                     // another keyswitch: off
                                    "<group> key=41 pan=-100\n<region> sample=snare.wav\n");
                std::string layerError;
                const auto k = KitCache::get (dir / "layers.sfz", {}, 16, layerError);
                check (k != nullptr, "SFZ controllers: loads (" + layerError + ")");
                if (k != nullptr)
                {
                    const auto& kick = k->instruments[(size_t) k->noteToInstrument[36]];
                    check (kick.hits.size() == 1, "SFZ: regions sounding together make one hit");
                    const auto note40 = k->noteToInstrument[40];
                    check (note40 < 0 || k->instruments[(size_t) note40].name != "x", "SFZ: a region on another keyswitch stays out");
                    check (k->instruments.size() == 3, "SFZ: 3 pieces: kick, snare, the panned one (keyswitched one out)");
                    const auto& snare = k->instruments[(size_t) k->noteToInstrument[38]];
                    check (snare.hits.size() == 2 && (snare.hits[0].velTop == 64 || snare.hits[1].velTop == 64), "SFZ: round robin stays separate hits, amp_velcurve read");
                }
            }

            // 24 bits in memory, and .drumpack packs
            {
                std::string packError;
                auto noise = [&dir] (const char* name)
                {
                    std::vector<float> d (48000);
                    cx::Random r;
                    for (size_t i = 0; i < d.size(); ++i)
                        d[i] = (0.5f * std::sin (cx::twoPi * 200.0f * (float) i / 48000.0f) + 0.02f * (r.nextFloat() - 0.5f)) * std::exp (-(float) i / 6000.0f);
                    Wav::write (dir / name, { d, d }, 48000.0);
                };
                noise ("n.wav");
                std::ofstream (dir / "n.sfz") << "<region> sample=n.wav key=36\n<region> sample=n.wav key=38 lovel=64 amp_veltrack=50\n";

                const auto full = KitCache::get (dir / "n.sfz", {}, 24, packError);
                const auto small = KitCache::get (dir / "n.sfz", {}, 16, packError);
                const auto& h24 = full->instruments[0].hits[0];
                const auto& h16 = small->instruments[0].hits[0];
                check (! h24.low.empty() && h16.low.empty() && std::abs (h24.channelLength[0] - 48000) < 2000, "24 bits: low bytes kept, tails to -120 dBFS");
                double worst = 0.0;
                for (size_t i = 0; i < (size_t) h16.channelLength[0]; ++i)
                    worst = std::max (worst, std::abs ((double) h24.sample (h24.offset[0] + i) - (double) h16.sample (h16.offset[0] + i)));
                check (worst <= 0.51 && worst > 0.1, "24 bits: differs from 16 bits by the rounding of 16 bits only (" + cx::fixed (worst, 3) + " of a 16-bit step)");

                const auto pack = dir / "n.drumpack";
                check (DrumKit::savePack (*full, "Packed", { { "bleed", 0.25f } }, pack, nullptr, nullptr).empty(), "pack written");
                std::string raw;
                cx::readFileInto (pack, raw);
                check (! cx::contains (raw, "Packed") && ! cx::contains (raw, "RIFF") && ! cx::contains (raw, "region") && raw.compare (0, 8, "DRUMPAK1") == 0,
                       "pack: nothing readable inside");

                auto same24 = [] (const DrumKit& a, const DrumKit& b)
                {
                    if (a.instruments.size() != b.instruments.size() || a.channels != b.channels || a.noteToInstrument != b.noteToInstrument)
                        return false;
                    for (size_t i = 0; i < a.instruments.size(); ++i)
                    {
                        const auto& x = a.instruments[i];
                        const auto& y = b.instruments[i];
                        if (x.name != y.name || x.velocityLayers != y.velocityLayers || x.ampVeltrack != y.ampVeltrack || x.hits.size() != y.hits.size())
                            return false;
                        for (size_t k = 0; k < x.hits.size(); ++k)
                            if (x.hits[k].data != y.hits[k].data || x.hits[k].low != y.hits[k].low || x.hits[k].scale != y.hits[k].scale
                                || x.hits[k].loVel != y.hits[k].loVel || x.hits[k].logPower != y.hits[k].logPower)
                                return false;
                    }
                    return true;
                };
                const auto opened = KitCache::get (pack, {}, 24, packError);
                check (opened != nullptr && same24 (*full, *opened) && opened->name == "Packed" && opened->settings.at ("bleed") == 0.25f,
                       "pack: every sample, the notes, layers and settings come back exactly");
                const auto opened16 = KitCache::get (pack, {}, 16, packError);
                check (opened16 != nullptr && opened16->instruments[0].hits[0].low.empty() && opened16->bytes() < opened->bytes(), "pack: opens at 16 bits too");

                // The export the plugin runs: with what's playing, its swaps and mixer
                {
                    Instance exporting;
                    exporting.core.loadKitNow (dir / "n.sfz");
                    exporting.set (Pid::mic (1, Pid::vol), -5.0f);
                    exporting.core.exportPack (dir / "exported.drumpack", "Exported"); for (int wait = 0; wait < 600 && ! cx::startsWith (exporting.core.getKitStatus(), "Pack saved") && ! cx::startsWith (exporting.core.getKitStatus(), "Pack not"); ++wait) std::this_thread::sleep_for (std::chrono::milliseconds (100));
                }
                {
                    Instance reading;
                    const auto packError2 = reading.core.loadKitNow (dir / "exported.drumpack");
                    check (packError2.empty() && reading.core.getLoadedKit()->name == "Exported" && std::abs (reading.get (Pid::mic (1, Pid::vol)) + 5.0f) < 0.05f,
                           "pack: exported with what's playing, its mixer comes back when chosen");
                }

                // Damage is noticed
                raw[raw.size() / 2] = (char) (raw[raw.size() / 2] ^ 1);
                { std::ofstream (dir / "bad.drumpack", std::ios::binary) << raw; }
                packError.clear();
                check (DrumKit::load (dir / "bad.drumpack", packError) == nullptr && ! packError.empty(), "pack: damage is noticed");
                check (DrumKit::listPieces (pack).size() == 2, "pack: its pieces can be swapped in");
            }

            // A kit saved from Drums: its swaps and mixer come back when it's chosen
            {
                const std::vector<KitSwap> swaps { { "snareA", dir / "two.sfz", "snareB" } };
                Instance maker;
                maker.core.loadKitNow (dir / "two.sfz", swaps);
                maker.set (Pid::mic (1, Pid::vol), -7.0f);
                maker.set (Pid::mic (1, Pid::low), 3.0f);
                maker.set (Pid::mic (1, Pid::out), 2.0f);
                maker.set (Pid::bleed, 0.5f);
                const auto file = dir / "My Saved.xml";
                check (maker.core.saveKit (file, "My Saved").empty() && maker.core.getKitFile() == file && maker.core.getSwaps().empty(),
                       "saved kit: written, and it's now the kit in use");

                Instance user;
                user.core.loadKitNow (file);
                auto saved = user.core.getLoadedKit();
                check (saved != nullptr && saved->name == "My Saved" && saved->channels == maker.core.getLoadedKit()->channels
                           && saved->instruments[(size_t) saved->noteToInstrument[38]].name == "snareB",
                       "saved kit: same mics, the swap is there");
                check (std::abs (user.get (Pid::mic (1, Pid::vol)) + 7.0f) < 0.05f && std::abs (user.get (Pid::mic (1, Pid::low)) - 3.0f) < 0.05f
                           && std::abs (user.get (Pid::mic (1, Pid::out)) - 2.0f) < 0.05f && std::abs (user.get (Pid::bleed) - 0.5f) < 0.01f,
                       "saved kit: mixer and feel come back when it's chosen");

                // Saved again with another swap on top: both are in the file, it doesn't refer to itself
                user.core.loadKitNow (file, { { "Kick", dir / "two.sfz", "snareA" } });
                check (user.core.saveKit (file, "My Saved").empty(), "saved kit: saved over itself");
                Instance again;
                again.core.loadKitNow (file);
                auto twice = again.core.getLoadedKit();
                check (twice != nullptr && twice->instruments[(size_t) twice->noteToInstrument[38]].name == "snareB"
                           && twice->instruments[(size_t) twice->noteToInstrument[36]].name == "snareA",
                       "saved kit: swaps add up when saved again");

                // Another kit's name is taken: a new file, never over it
                const auto kits = DrumsCore::findKits();
                check (kits.empty() || maker.core.myKitFile (cx::fromPath (kits.front().stem())).parent_path().filename() == "My Kits",
                       "saved kits go to My Kits");
            }
            error.clear();
            check (DrumKit::load (dir / "bad.xml", error) == nullptr && ! error.empty(), "composite: a piece the kit doesn't have is an error");

            // Broken or hostile kits: bounded or refused
            text ("deep.sfz", "<region> sample=soft.wav key=38 tune=-12000\n");
            auto deep = DrumKit::load (dir / "deep.sfz", error);
            check (deep != nullptr && deep->instruments[0].hits[0].length <= 16 * 4800 + 16, "hostile: tune is limited");
            tone ("slow.wav", 0.5f, 100.0);
            text ("slow.sfz", "<region> sample=soft.wav key=36\n<region> sample=slow.wav key=38\n");
            check (DrumKit::load (dir / "slow.sfz", error) == nullptr, "hostile: an implausible sample rate is refused");
            tone ("fast.wav", 0.5f, 192000.0);
            tone ("low.wav", 0.5f, 8000.0);
            text ("both.sfz", "<region> sample=fast.wav key=38 hivel=60\n<region> sample=low.wav key=38 lovel=61 tune=-4800\n");
            check (DrumKit::load (dir / "both.sfz", error) == nullptr, "hostile: rate and tune together are limited");
            text ("loop.sfz", "<region> sample=soft.wav key=38\n#include \"loop.sfz\"\n#include \"loop.sfz\"\n");
            check (DrumKit::load (dir / "loop.sfz", error) == nullptr, "hostile: runaway #include is refused");
            Instance flash;
            check (flash.core.takeHitFlash (-1) == 0.0f && flash.core.takeHitFlash (DrumEngine::maxInstruments) == 0.0f,
                   "hostile: no hit light outside the instrument table");
            fs::remove_all (dir);
        }

        // Parameters: normalised round trip and the text the host shows
        {
            int bad = 0;
            for (int i = 0; i < Pid::count; ++i)
            {
                const auto& d = Params::def (i);
                if (std::abs (d.fromNormalised (d.toNormalised (d.def)) - d.def) > 1.0e-3f)
                    ++bad;
            }
            const auto& vol = Params::def (Pid::mic (0, Pid::vol));
            check (bad == 0 && std::abs (vol.fromNormalised (0.5f) + 12.0f) < 0.1f && vol.text (-60.0f) == "-inf"
                       && Params::def (Pid::master).text (-6.0f) == "-6.0",
                   "parameters: defaults survive normalising, volume centre -12 dB, texts");
        }

        std::cout << (failures == 0 ? "all passed\n" : "FAILED\n");
        return failures == 0 ? 0 : 1;
    }

    void writeWav (const fs::path& file, const std::vector<std::vector<float>>& data)
    {
        Wav::write (file, data, renderRate);
    }

    // 8 bars of a built-in groove with fills every 4 bars
    int renderGroove (int index, double bpm, const fs::path& outFile, const fs::path& kitFile)
    {
        Instance p;
        if (const auto error = p.core.loadKitNow (kitFile, swapArgs); ! error.empty())
        {
            std::cout << "kit not loaded: " << error << "\n";
            return 1;
        }
        p.set (Pid::groove, (float) index);
        p.set (Pid::tempo, (float) bpm);
        p.set (Pid::grooveFill, 1.0f);
        p.set (Pid::grooveOn, 1.0f);
        const int block = 512;
        p.prepare (block);

        const auto& g = Grooves::all()[(size_t) index];
        const auto barSeconds = g.steps() / (double) g.stepsPerQuarter * 60.0 / bpm;
        const auto playLen = (int) (barSeconds * 8 * renderRate);
        const auto total = playLen + (int) (renderRate * 3);
        std::vector<std::vector<float>> out (2, std::vector<float> ((size_t) total));
        float peak = 0.0f;
        for (int pos = 0; pos < total; pos += block)
        {
            if (pos >= playLen)
                p.set (Pid::grooveOn, 0.0f);
            const auto n = std::min (block, total - pos);
            p.process (n);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    out[(size_t) c][(size_t) (pos + i)] = p.out[(size_t) c][(size_t) i];
                    peak = std::max (peak, std::abs (p.out[(size_t) c][(size_t) i]));
                }
        }
        writeWav (outFile, out);
        std::cout << cx::fromPath (outFile.filename()) << ": " << g.name << " at " << bpm << " BPM, peak " << db (peak) << " dB\n";
        return peak >= 1.0f ? 1 : 0;
    }
}

int main (int argc, char* argv[])
{
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i)
        if (std::string (argv[i]) == "--swap" && i + 3 < argc)
        {
            swapArgs.push_back ({ argv[i + 1], fs::absolute (cx::toPath (argv[i + 2])), argv[i + 3] });
            i += 3;
        }
        else if (std::string (argv[i]) == "--bits" && i + 1 < argc)
            bitsArg = std::atoi (argv[++i]);
        else
            args.push_back (argv[i]);
    if (bitsArg != 0)
        Prefs::store().values["sampleBits"] = std::to_string (bitsArg);   // this run only
    auto arg = [&args] (size_t i) { return i < args.size() ? args[i] : std::string(); };

    if (arg (0) == "--info")
        return info (kitArg (args, 1));
    if (arg (0) == "--kits")
    {
        for (const auto& f : DrumsCore::findKits())
            std::cout << DrumsCore::kitTitle (f) << "\n";
        return 0;
    }
    if (arg (0) == "--pack")
    {
        std::string error;
        const auto kitFile = fs::absolute (cx::toPath (arg (1)));
        const auto kit = KitCache::get (kitFile, swapArgs, 24, error);
        if (kit == nullptr)
        {
            std::cout << "kit not loaded: " << error << "\n";
            return 1;
        }
        const auto out = fs::absolute (cx::toPath (arg (2)));
        error = DrumKit::savePack (*kit, arg (3).empty() ? kit->name : arg (3), {}, out, nullptr, nullptr);
        std::cout << (error.empty() ? "pack written, " + std::to_string (fs::file_size (out) / (1024 * 1024)) + " MB" : "not written: " + error)
                  << ", samples in memory " << kit->bytes() / (1024 * 1024) << " MB\n";
        return error.empty() ? 0 : 1;
    }
    if (arg (0) == "--selftest")
    {
        // its checks name CrocellKit's mics and instruments: without a kit on the line it takes that one
        auto kit = args.size() > 1 ? kitArg (args, 1) : fs::path();
        if (kit.empty())
            for (const auto& f : DrumsCore::findKits())
                if (f.filename() == "CrocellKit_full.xml")
                    kit = f;
        if (kit.empty())
        {
            std::cout << "the self-test needs CrocellKit: get it in the plugin, or pass the path of its CrocellKit_full.xml\n";
            return 1;
        }
        return selftest (kit);
    }
    if (arg (0) == "--groove")
        return renderGroove (std::atoi (arg (1).c_str()), std::atof (arg (2).c_str()), fs::absolute (cx::toPath (arg (3))), kitArg (args, 4));

    for (size_t i = 0; i + 1 < args.size(); ++i)
        if (args[i] == "--rate")
            renderRate = std::atof (args[i + 1].c_str());
    const auto kitFile = kitArg (args, 0);
    auto outFile = fs::absolute ("drums.wav");
    for (auto& a : args)
        if (a.size() > 4 && cx::lower (a.substr (a.size() - 4)) == ".wav")
            outFile = fs::absolute (cx::toPath (a));

    Instance proc;
    const auto t0 = cx::millisHiRes();
    if (const auto error = proc.core.loadKitNow (kitFile); ! error.empty())
    {
        std::cout << "kit not loaded: " << error << "\n";
        return 1;
    }
    std::cout << proc.core.getKitStatus() << ", loaded in " << cx::fixed ((cx::millisHiRes() - t0) / 1000.0, 1) << " s\n";

    // A second instance on the same kit must get the same copy, not another few gigabytes
    {
        Instance second;
        const auto t = cx::millisHiRes();
        second.core.loadKitNow (kitFile);
        const auto shared = second.core.getLoadedKit() == proc.core.getLoadedKit();
        std::cout << "second instance: " << (shared ? "shares the kit" : "LOADED ITS OWN COPY") << ", "
                  << cx::fixed ((cx::millisHiRes() - t) / 1000.0, 2) << " s\n";
        if (! shared)
            return 1;
    }

    // Loudness against velocity: RMS of the first 100 ms, averaged over 8 hits, relative to velocity 127
    if (std::find (args.begin(), args.end(), "--vel") != args.end())
    {
        const int len = (int) (renderRate * 0.1);
        auto level = [&] (int note, int vel)
        {
            double sum = 0;
            for (int k = 0; k < 8; ++k)
            {
                proc.prepare (len);   // silences what's still ringing
                proc.process (len, { { 0, note, vel } });
                sum += std::max (proc.rms (0), proc.rms (1));
            }
            return cx::gainToDb ((float) (sum / 8));
        };
        const int vels[] = { 1, 16, 32, 48, 64, 80, 96, 112, 127 };
        for (const int note : { 36, 38, 48, 42, 49 })
        {
            const auto full = level (note, 127);
            std::cout << "note " << note << " dB vs 127:";
            for (auto v : vels)
                std::cout << "  " << v << "=" << cx::fixed (level (note, v) - full, 1);
            std::cout << "\n";
        }
        return 0;
    }

    proc.prepare (blockSize);

    const auto hits = groove();
    const auto samplesPerBeat = renderRate * 60.0 / 160.0;
    const auto total = (int) (21 * samplesPerBeat + 10 * renderRate);
    std::vector<std::vector<float>> out (2, std::vector<float> ((size_t) total));

    const auto t1 = cx::millisHiRes();
    for (int pos = 0; pos < total; pos += blockSize)
    {
        const auto n = std::min (blockSize, total - pos);
        std::array<float*, 2 * DrumsCore::maxBuses> outs {};
        outs[0] = out[0].data() + pos;
        outs[1] = out[1].data() + pos;
        std::vector<NoteIn> notes;
        for (auto& h : hits)
            if (const auto at = (int) std::lround (h.beat * samplesPerBeat); at >= pos && at < pos + n)
                notes.push_back ({ at - pos, h.note, (float) h.velocity / 127.0f });
        proc.core.process (outs.data(), n, notes.data(), (int) notes.size(), Transport {});
    }
    const auto renderSeconds = (cx::millisHiRes() - t1) / 1000.0;

    int bad = 0;
    float peak = 0.0f;
    for (auto& ch : out)
        for (auto v : ch)
        {
            if (! std::isfinite (v)) ++bad;
            else peak = std::max (peak, std::abs (v));
        }
    auto rmsOf = [&] (int c, int from)
    {
        double sum = 0;
        for (int i = from; i < total; ++i) sum += (double) out[(size_t) c][(size_t) i] * out[(size_t) c][(size_t) i];
        return (float) std::sqrt (sum / std::max (1, total - from));
    };
    const auto rms = std::max (rmsOf (0, 0), rmsOf (1, 0));
    const auto tailStart = total - (int) (renderRate * 0.5);
    const auto tail = std::max (rmsOf (0, tailStart), rmsOf (1, tailStart));

    writeWav (outFile, out);
    std::cout << cx::fromPath (outFile.filename()) << ": peak " << db (peak) << " dB, RMS " << db (rms) << " dB, last 0.5 s "
              << db (tail) << " dB, non-finite " << bad << ", render " << cx::fixed (renderSeconds, 2) << " s for "
              << cx::fixed (total / renderRate, 1) << " s of audio\n";

    return bad > 0 || peak >= 1.0f ? 1 : 0;
}
