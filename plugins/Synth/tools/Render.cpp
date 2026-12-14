// Offline render check.
//   SynthRender [out.wav]      startup patch: C minor chord, 2 s held + 2 s tail
//   SynthRender --all <dir>    every factory preset -> <dir>/<Category> - <Name>.wav
//                                 (mono / legato patches: G2, D3 joins at 1 s)
//   SynthRender --wt <table.wav> <out.wav>   user wavetable on osc 1, Position swept 0 -> 1 by the filter
//                                 envelope over 2 s (one note C3)
//   SynthRender --bench        worst case CPU: 16 / 32 notes and High quality, both oscs wavetable x7 unison, two filters, full matrix
//   SynthRender --selftest     A/B, snapshot/restore, presets, state, arp latch, smoothing, drag-and-drop matrix
//                                 (exit code 1 on failure)
// Prints peak / RMS / tail / non-finite count per render; exit code 1 if anything is non-finite or clips.

#include "../Source/ModMatrix.h"
#include <cstdio>

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    // Parameters straight in an array, as the host would hold them
    struct ArrayParams : ParamAccess
    {
        float normalised[Pid::count];
        ArrayParams() { for (int i = 0; i < Pid::count; ++i) normalised[i] = Params::def (i).toNormalised (Params::def (i).def); }
        float getNormalised (int index) const override { return normalised[index]; }
        void setNormalised (int index, float value) override { normalised[index] = cx::clamp (0.0f, 1.0f, value); }
    };

    // Engine + model as the plugin wires them
    struct Synth
    {
        ArrayParams params;
        Engine engine;
        Model model { params, engine };

        void set (int index, float value) { params.set (index, value); }
        void prepare() { sync(); engine.prepare (sampleRate, blockSize); }
        void sync() { for (int i = 0; i < Pid::count; ++i) engine.values[i] = params.get (i); }

        void process (float* l, float* r, int num, MidiList& midi)
        {
            sync();
            engine.process (l, r, num, midi, Transport {});
        }
    };

    struct Stereo
    {
        std::vector<float> ch[2];
        explicit Stereo (int n) { ch[0].assign ((size_t) n, 0.0f); ch[1].assign ((size_t) n, 0.0f); }
        float magnitude() const { float m = 0.0f; for (auto& c : ch) for (auto x : c) m = std::max (m, std::abs (x)); return m; }
        float rms (int c, int start, int n) const
        {
            double s = 0.0;
            for (int i = start; i < start + n; ++i) s += (double) ch[c][(size_t) i] * ch[c][(size_t) i];
            return (float) std::sqrt (s / std::max (1, n));
        }
    };

    bool render (int presetIndex, const fs::path& file, std::function<bool (Synth&)> setup = {})
    {
        auto synth = std::make_unique<Synth>();
        if (presetIndex >= 0)
            synth->model.presets.load (presetIndex);
        if (setup && ! setup (*synth))
            return false;

        synth->prepare();

        // Bass presets get a low note, leads a single mid note, everything else a chord
        const auto category = synth->model.presets.getCurrentCategory();
        std::vector<int> notes { 48, 55, 60, 63 };
        if (category == "Bass") notes = { 36 };
        if (category == "Lead") notes = { 67 };
        // Mono / legato patches: G2, then D3 joins at 1 s while G2 is still held (shows legato and glide)
        const auto mono = synth->params.get (Pid::voiceMode) > 0.5f;
        if (mono) notes = { 43, 50 };
        const int secondAt = (int) sampleRate;

        const int total = (int) sampleRate * 4;
        const int offAt = (int) sampleRate * 2;
        Stereo out (total);
        static MidiList midi;

        for (int pos = 0; pos < total; pos += blockSize)
        {
            const auto n = std::min (blockSize, total - pos);
            midi.clear();

            if (pos == 0)
                for (auto note : notes)
                    if (! mono || note == notes.front())
                        midi.add (MidiEvent::noteOn (note, 100, 0));

            if (mono && secondAt >= pos && secondAt < pos + n)
                midi.add (MidiEvent::noteOn (notes.back(), 100, secondAt - pos));

            if (offAt >= pos && offAt < pos + n)
                for (auto note : notes)
                    midi.add (MidiEvent::noteOff (note, offAt - pos));

            synth->process (out.ch[0].data() + pos, out.ch[1].data() + pos, n, midi);
        }

        int nans = 0;
        for (auto& c : out.ch)
            for (auto x : c)
                if (! std::isfinite (x))
                    ++nans;

        const auto peak = out.magnitude();
        std::printf ("%-24s peak %.3f  rms L %.4f R %.4f  tail rms %.5f  non-finite %d\n",
                     (category + " / " + synth->model.presets.getCurrentName()).c_str(), peak,
                     out.rms (0, 0, total), out.rms (1, 0, total), out.rms (0, total - 4800, 4800), nans);

        Wav::write (file, { out.ch[0], out.ch[1] }, sampleRate);
        return nans == 0 && peak < 1.0f;
    }

    int selftest()
    {
        int failures = 0;
        auto check = [&failures] (bool ok, const char* what)
        {
            std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what);
            failures += ok ? 0 : 1;
        };

        // Two single-frame tables in a temp folder
        const auto dir = fs::temp_directory_path() / "SynthSelftest";   // NOSONAR: self-test of a developer tool
        fs::create_directories (dir);
        const fs::path files[2] { dir / "One.wav", dir / "Two.wav" };
        for (int f = 0; f < 2; ++f)
        {
            std::vector<float> cycle (2048);
            for (int i = 0; i < 2048; ++i)
                cycle[(size_t) i] = std::sin (cx::twoPi * (float) ((f + 1) * i) / 2048.0f);
            Wav::write (files[f], { cycle }, 48000.0);
        }

        {
            auto s = std::make_unique<Synth>();
            auto& model = s->model;
            check (model.presets.getCurrentName() == "Three Heads" && ! model.isModified(), "startup preset Pad / Three Heads, not modified");

            check (model.loadUserTable (0, files[0]), "load table One into osc 1");
            check (model.isModified(), "a loaded table marks the preset modified");
            s->params.setNormalised (Pid::cutoff, 0.2f);
            const auto before = model.snapshot();

            check (model.loadUserTable (0, files[1]), "load table Two into osc 1");
            s->params.setNormalised (Pid::cutoff, 0.7f);
            check (model.snapshot() != before, "snapshot sees the table change");

            model.restore (before);
            check (model.getUserTableName (0) == "One", "restore brings table One back");
            check (std::abs (s->params.getNormalised (Pid::cutoff) - 0.2f) < 1.0e-6f, "restore brings the cutoff back");
            check (model.snapshot() == before, "state equals the snapshot after restore");

            model.selectAb (1);                       // B starts as a copy of A (table One)
            check (model.getUserTableName (0) == "One", "B starts with A's table");
            model.loadUserTable (0, files[1]);
            model.loadUserTable (1, files[0]);
            model.selectAb (0);
            check (model.getUserTableName (0) == "One" && model.getUserTableName (1).empty(), "back to A: A's tables");
            model.selectAb (1);
            check (model.getUserTableName (0) == "Two" && model.getUserTableName (1) == "One", "back to B: B's tables");

            // Saved state comes back whole in a fresh instance
            model.ccMap[74] = Pid::cutoff;
            s->set (Pid::tempo, 133.0f);
            const auto state = model.saveState();
            auto t = std::make_unique<Synth>();
            check (t->model.loadState (state), "state loads");
            const auto a = model.snapshot(), b = t->model.snapshot();
            bool same = a.tables[0] == b.tables[0] && a.tables[1] == b.tables[1];
            for (size_t i = 0; i < a.params.size(); ++i)
                same = same && std::abs (a.params[i] - b.params[i]) < 1.0e-5f;
            check (same, "state restores every parameter and the tables");
            check (t->model.ccMap[74] == Pid::cutoff, "state restores MIDI learn");
            check (t->model.presets.getCurrentName() == model.presets.getCurrentName() && t->model.isModified(), "state keeps the preset name and the modified mark");
        }

        // Factory presets: all load, values come back in units
        {
            auto s = std::make_unique<Synth>();
            const auto& list = s->model.presets.getPresets();
            int factory = 0, loaded = 0;
            for (size_t i = 0; i < list.size(); ++i)
                if (list[i].factory)
                {
                    ++factory;
                    loaded += s->model.presets.load ((int) i) ? 1 : 0;
                }
            std::printf ("      %d factory presets\n", factory);
            check (factory > 80 && loaded == factory, "every factory preset loads");
            const auto crowbar = s->model.presets.find ("Bass", "Crowbar", true);
            s->model.presets.load (crowbar);
            check (std::abs (s->params.get (Pid::cutoff) - 600.0f) < 0.05f && (int) s->params.get (Pid::distType) == 2
                   && std::abs (s->params.get (Pid::master) + 11.0f) < 0.001f && std::abs (s->params.get (Pid::aSustain) - 1.0f) < 1.0e-6f,
                   "Bass / Crowbar: cutoff 600, Clip, -11 dB, missing values at their defaults");
        }

        fs::remove_all (dir);

        // Arp latch: released keys keep playing; the next key after all were released starts a new set
        {
            Arpeggiator arp;
            static MidiList m;
            auto send = [&arp] (bool on, int note, bool latch)
            {
                m.clear();
                m.add (on ? MidiEvent::noteOn (note, 100, 0) : MidiEvent::noteOff (note, 0));
                return arp.track (m, latch);
            };
            send (true, 60, true); send (true, 64, true); send (false, 60, true); send (false, 64, true);
            check (arp.numHeld == 2, "latch: chord keeps playing after release");
            check (send (true, 67, true) && arp.numHeld == 1, "latch: a new key after release replaces the chord");
            send (true, 70, true);
            check (arp.numHeld == 2, "latch: keys pressed together add up");
            send (false, 67, true); send (false, 70, true);
            m.clear();
            arp.track (m, false);
            check (arp.numHeld == 0, "latch off: released notes stop");
            send (true, 60, false); send (false, 60, false);
            check (arp.numHeld == 0, "no latch: release stops the note");
        }

        // Smoothing: a jump of the osc level between blocks must not make a step in the output. Measured as the
        // largest sample-to-sample change right after the jump vs. a steady block at the new level.
        {
            auto s = std::make_unique<Synth>();
            s->set (Pid::osc1Wave, 3); s->set (Pid::osc1Unison, 1); s->set (Pid::osc2Level, 0); s->set (Pid::chorusMix, 0);
            s->set (Pid::reverbMix, 0); s->set (Pid::delayMix, 0); s->set (Pid::cutoff, 20000); s->set (Pid::mod1Amt, 0);
            s->prepare();
            Stereo buf (blockSize);
            auto maxStep = [&buf] (int len)
            {
                float m = 0.0f;
                for (int i = 1; i < len; ++i)
                    m = std::max (m, std::abs (buf.ch[0][(size_t) i] - buf.ch[0][(size_t) i - 1]));
                return m;
            };
            s->set (Pid::osc1Level, 0.05f);
            float jump = 0.0f, steady = 0.0f;
            static MidiList midi;
            for (int b = 0; b < 40; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.add (MidiEvent::noteOn (69, 100, 0));
                if (b == 30)
                    s->set (Pid::osc1Level, 0.8f);
                s->process (buf.ch[0].data(), buf.ch[1].data(), blockSize, midi);
                if (b == 30) jump = maxStep (32);
                if (b == 35) steady = maxStep (blockSize);
            }
            std::printf ("      largest step right after the jump %.4f, steady %.4f\n", jump, steady);
            check (jump <= steady * 1.2f, "a jump of the osc level is smoothed (no click)");
        }

        // Drag-and-drop modulation: a source dropped on a knob takes a free slot, the same pair again takes no
        // second one, a knob without a matrix target takes nothing, a full matrix takes nothing more
        {
            auto s = std::make_unique<Synth>();
            auto& p = s->params;
            auto drop = [&p] (int paramIndex, int source)
            {
                if (const auto dest = ModMatrix::destFor (paramIndex); dest != dstOff)
                    ModMatrix::assign (p, source, dest);
            };
            auto used = [&p] { int n = 0; for (int i = 0; i < numModSlots; ++i) n += ModMatrix::choiceOf (p, Pid::modDst (i)) != dstOff; return n; };

            const auto before = used();   // slot 1: Mod Wheel -> Cutoff 1 by default
            drop (Pid::cutoff2, srcLfo2);
            check (used() == before + 1 && ModMatrix::choiceOf (p, Pid::modSrc (1)) == srcLfo2 && ModMatrix::choiceOf (p, Pid::modDst (1)) == dstCutoff2,
                   "drop LFO 2 on Cutoff 2 takes slot 2");
            drop (Pid::cutoff2, srcLfo2);
            check (used() == before + 1, "the same source on the same knob takes no second slot");
            drop (Pid::glide, srcLfo1);
            check (used() == before + 1, "a knob that is no matrix target takes nothing");
            for (int src = srcFilterEnv; used() < numModSlots; ++src)
                drop (Pid::cutoff2, src);
            const auto full = used();
            drop (Pid::cutoff2, srcMacro4);
            check (full == numModSlots && ModMatrix::choiceOf (p, Pid::modSrc (numModSlots - 1)) != srcMacro4, "a full matrix takes nothing more");
        }

        // A plain sine voice, no FX: the Init patch (not the startup preset), the basis of the checks below
        auto plain = []
        {
            auto s = std::make_unique<Synth>();
            s->model.presets.load (s->model.presets.find ("Init", "Init", true));
            s->set (Pid::osc1Wave, 3); s->set (Pid::osc1Unison, 1); s->set (Pid::osc2Level, 0); s->set (Pid::chorusMix, 0);
            s->set (Pid::reverbMix, 0); s->set (Pid::delayMix, 0); s->set (Pid::cutoff, 20000); s->set (Pid::mod1Amt, 0);
            s->set (Pid::limiter, 0);
            return s;
        };
        // Renders seconds of audio; events(block start sample, midi) adds the block's MIDI
        auto play = [] (Synth& s, double seconds, const std::function<void (int, MidiList&)>& events)
        {
            s.prepare();
            const auto total = (int) (sampleRate * seconds);
            Stereo out (total);
            static MidiList midi;
            for (int pos = 0; pos < total; pos += blockSize)
            {
                midi.clear();
                events (pos, midi);
                s.process (out.ch[0].data() + pos, out.ch[1].data() + pos, std::min (blockSize, total - pos), midi);
            }
            return out;
        };
        auto at = [] (double seconds) { return (int) (sampleRate * seconds); };
        auto inBlock = [] (int pos, int sample) { return sample >= pos && sample < pos + blockSize; };

        // Envelope curve: 0 is the straight line as before; bent, the attack is ahead of the line and the level never jumps
        {
            Envelope straight, bent;
            straight.setSampleRate (1000.0);
            bent.setSampleRate (1000.0);
            straight.setParameters (0.1f, 0.2f, 0.5f, 0.3f, 0.0f);
            bent.setParameters (0.1f, 0.2f, 0.5f, 0.3f, 0.8f);
            straight.noteOn();
            bent.noteOn();
            float s25 = 0.0f, b25 = 0.0f, last = 0.0f, maxStep = 0.0f;
            for (int i = 1; i <= 600; ++i)
            {
                if (i == 400) { straight.noteOff(); bent.noteOff(); }
                if (i == 450) bent.noteOn();   // retrigger during the release
                const auto s = straight.next(), b = bent.next();
                if (i == 25) { s25 = s; b25 = b; }
                maxStep = std::max (maxStep, std::abs (b - last));
                last = b;
            }
            check (std::abs (s25 - 0.25f) < 0.011f && b25 > 0.5f && maxStep < 0.12f, "envelope curve: straight = linear, bent attack ahead, no jumps");
        }

        // Free LFO: notes started at different moments see the same LFO at the same moment; Retrig ones don't
        {
            auto gatedLevel = [&] (int mode, double start)
            {
                auto s = plain();
                s->set (Pid::lfoShape, 3); s->set (Pid::lfoRate, 2.0f); s->set (Pid::lfoMode, (float) mode);
                s->set (Pid::mod1Src, srcLfo1); s->set (Pid::mod1Dst, dstAmp); s->set (Pid::mod1Amt, -1.0f);
                const auto out = play (*s, 1.0, [&] (int pos, MidiList& m) { if (inBlock (pos, at (start))) m.add (MidiEvent::noteOn (69, 100, at (start) - pos)); });
                return out.rms (0, at (0.8), at (0.1));   // free: the LFO's low half (full level) at 0.75-1.0 s; retrig from 0.125 s: its high half
            };
            const auto freeA = gatedLevel (1, 0.0), freeB = gatedLevel (1, 0.125), retrigB = gatedLevel (0, 0.125);
            std::printf ("      gated level: free from 0 s %.4f, free from 0.125 s %.4f, retrig from 0.125 s %.4f\n", freeA, freeB, retrigB);
            check (std::abs (freeA - freeB) < 0.1f * freeA && std::abs (retrigB - freeB) > 0.3f * freeA, "free LFO: one cycle for every note");
        }

        // Stealing: with 2 voices, a third note takes a sounding voice without a click
        {
            auto s = plain();
            s->set (Pid::voices, 2); s->set (Pid::aRelease, 2.0f);
            const auto out = play (*s, 1.2, [&] (int pos, MidiList& m)
            {
                for (auto [t, note] : { std::pair { 0.0, 57 }, std::pair { 0.2, 60 }, std::pair { 0.6, 64 } })
                    if (inBlock (pos, at (t))) m.add (MidiEvent::noteOn (note, 100, at (t) - pos));
            });
            float steal = 0.0f, steady = 0.0f;
            for (int i = 1; i < at (1.2); ++i)
            {
                const auto step = std::abs (out.ch[0][(size_t) i] - out.ch[0][(size_t) i - 1]);
                if (i >= at (0.6) && i < at (0.61))
                    steal = std::max (steal, step);
                else if (i > at (0.3) && i < at (0.55))
                    steady = std::max (steady, step);
            }
            std::printf ("      largest step when a voice is stolen %.4f, steady %.4f\n", steal, steady);
            check (steal < steady * 2.0f, "a stolen voice moves on without a click");
        }

        // Quality High: same level as Normal, nothing broken
        {
            float level[2];
            for (int q = 0; q < 2; ++q)
            {
                auto s = std::make_unique<Synth>();   // the startup preset, a full patch
                s->set (Pid::quality, (float) q);
                const auto out = play (*s, 1.0, [&] (int pos, MidiList& m) { if (pos == 0) for (auto n : { 48, 55, 60, 63 }) m.add (MidiEvent::noteOn (n, 100, 0)); });
                level[q] = out.rms (0, at (0.3), at (0.5));
                bool finite = true;
                for (auto& c : out.ch) for (auto x : c) finite = finite && std::isfinite (x);
                if (! finite) level[q] = -1.0f;
            }
            std::printf ("      rms Normal %.4f, High %.4f\n", level[0], level[1]);
            check (level[1] > 0.0f && std::abs (cx::gainToDb (level[1] / level[0])) < 1.5f, "quality High: 2x voices, same level");
        }

        // Tuning: a 5-tone equal scale from middle C repeats every 5 keys; a missing scale is refused
        {
            const auto t = Tuning::fromScala ("! five.scl\nFive equal\n5\n240.0\n480.0\n720.0\n960.0\n2/1\n", {}, "five");
            check (t != nullptr && std::abs (t->semis[60] - (-9.0f)) < 0.01f && std::abs (t->semis[65] - 3.0f) < 0.01f
                   && std::abs (t->semis[61] - (-6.6f)) < 0.01f && Tuning::fromScala ("x\n", {}, "") == nullptr,
                   "tuning: Scala scale from middle C, repeats on its octave");
        }

        // MPE: each channel bends its own note; a note off on one channel leaves the same note on another sounding
        {
            auto crossings = [] (const Stereo& o, int from, int n)
            {
                int c = 0;
                for (int i = from + 1; i < from + n; ++i)
                    c += (o.ch[0][(size_t) i - 1] < 0.0f) != (o.ch[0][(size_t) i] < 0.0f);
                return c;
            };
            auto s = plain();
            s->set (Pid::mpe, 1);
            const auto bend = [] (int channel, int value, int offset) { return MidiEvent { offset, (uint8_t) (0xe0 | (channel - 1)), (uint8_t) (value & 127), (uint8_t) (value >> 7) }; };
            const auto bent = play (*s, 0.5, [&] (int pos, MidiList& m)
            {
                if (pos == 0) { m.add (bend (2, 8192 + 2048, 0)); m.add ({ 0, 0x91, 57, 100 }); }   // ch 2: +12 semitones
            });
            auto s2 = plain();
            s2->set (Pid::mpe, 1);
            const auto straight = play (*s2, 0.5, [&] (int pos, MidiList& m) { if (pos == 0) m.add ({ 0, 0x92, 57, 100 }); });
            const auto ratio = (float) crossings (bent, at (0.1), at (0.3)) / (float) crossings (straight, at (0.1), at (0.3));

            auto s3 = plain();
            s3->set (Pid::mpe, 1); s3->set (Pid::aRelease, 0.01f);
            const auto two = play (*s3, 0.6, [&] (int pos, MidiList& m)
            {
                if (pos == 0) { m.add ({ 0, 0x91, 57, 100 }); m.add ({ 0, 0x92, 57, 100 }); }
                if (inBlock (pos, at (0.2))) m.add ({ at (0.2) - pos, 0x81, 57, 0 });   // off on channel 2 only
                if (inBlock (pos, at (0.4))) m.add ({ at (0.4) - pos, 0x82, 57, 0 });
            });
            const auto both = two.rms (0, at (0.1), at (0.05)), one = two.rms (0, at (0.3), at (0.05)), none = two.rms (0, at (0.5), at (0.05));
            std::printf ("      MPE bend ratio %.2f (2 = an octave); level two notes %.4f, one %.4f, none %.5f\n", ratio, both, one, none);
            check (std::abs (ratio - 2.0f) < 0.05f && one > 0.3f * both && none < 0.01f * both, "MPE: per-channel bend and note off");
        }

        // Ping-pong delay: the first repeat on the left, the second on the right
        {
            auto s = plain();
            s->set (Pid::aDecay, 0.02f); s->set (Pid::aSustain, 0.0f); s->set (Pid::aRelease, 0.01f);
            s->set (Pid::delayMix, 1.0f); s->set (Pid::delayMode, 1); s->set (Pid::delayTime, 0.25f); s->set (Pid::delayFeedback, 0.6f);
            s->set (Pid::delayPingPong, 1);
            const auto out = play (*s, 0.8, [&] (int pos, MidiList& m) { if (pos == 0) m.add (MidiEvent::noteOn (69, 100, 0)); });
            const auto l1 = out.rms (0, at (0.25), at (0.04)), r1 = out.rms (1, at (0.25), at (0.04));
            const auto l2 = out.rms (0, at (0.5), at (0.04)), r2 = out.rms (1, at (0.5), at (0.04));
            std::printf ("      ping-pong: first repeat L %.4f R %.4f, second L %.4f R %.4f\n", l1, r1, l2, r2);
            check (l1 > 10.0f * r1 && r2 > 10.0f * l2, "ping-pong delay: left, then right");
        }

        // Compressor: a loud chord comes out quieter at a low threshold and a high ratio
        {
            float peak[2];
            for (int on = 0; on < 2; ++on)
            {
                auto s = plain();
                s->set (Pid::osc1Wave, 0); s->set (Pid::master, 0.0f);
                s->set (Pid::compOn, (float) on); s->set (Pid::compThreshold, -30.0f); s->set (Pid::compRatio, 10.0f);
                const auto out = play (*s, 0.6, [&] (int pos, MidiList& m) { if (pos == 0) for (auto n : { 48, 52, 55, 60 }) m.add (MidiEvent::noteOn (n, 127, 0)); });
                float p = 0.0f;
                for (int i = at (0.3); i < at (0.6); ++i) p = std::max (p, std::abs (out.ch[0][(size_t) i]));
                peak[on] = p;
            }
            std::printf ("      peak without the compressor %.3f, with %.3f\n", peak[0], peak[1]);
            check (peak[1] < 0.5f * peak[0], "compressor brings a loud chord down");
        }

        // Parameter ranges round-trip through the normalised value
        {
            bool ok = true;
            for (int i = 0; i < Pid::count; ++i)
            {
                const auto& d = Params::def (i);
                for (float t : { 0.0f, 0.25f, 0.5f, 0.9f, 1.0f })
                {
                    const auto v = d.fromNormalised (t);
                    ok = ok && std::abs (d.fromNormalised (d.toNormalised (v)) - v) <= (d.max - d.min) * 1.0e-4f;
                }
            }
            check (ok && std::abs (Params::def (Pid::cutoff).fromNormalised (0.5f) - 1000.0f) < 0.5f, "parameter ranges round-trip, cutoff centre 1 kHz");
        }

        std::printf ("%d failure(s)\n", failures);
        return failures == 0 ? 0 : 1;
    }
}

int main (int argc, char* argv[])
{
    const auto cwd = fs::current_path();
    const auto arg = [&] (int i) { return std::string (argv[i]); };

    if (argc > 3 && arg (1) == "--wt")
    {
        const auto table = cwd / cx::toPath (arg (2)), file = cwd / cx::toPath (arg (3));
        const auto ok = render (-1, file, [&table] (Synth& s)
        {
            if (! s.model.loadUserTable (0, table))
            {
                std::printf ("can't read %s\n", cx::fromPath (table).c_str());
                return false;
            }
            s.set (Pid::osc1Wave, 4);  s.set (Pid::osc1Unison, 1); s.set (Pid::osc1Pos, 0); s.set (Pid::osc2Level, 0);
            s.set (Pid::cutoff, 20000); s.set (Pid::filterEnv, 0); s.set (Pid::chorusMix, 0); s.set (Pid::delayMix, 0); s.set (Pid::reverbMix, 0);
            s.set (Pid::fAttack, 2.0f); s.set (Pid::fSustain, 1.0f);
            s.set (Pid::mod1Src, srcFilterEnv); s.set (Pid::mod1Dst, dstOsc1Pos); s.set (Pid::mod1Amt, 1.0f);
            s.set (Pid::voiceMode, 1);   // one note
            return true;
        });
        std::printf ("wrote %s\n", cx::fromPath (file).c_str());
        return ok ? 0 : 1;
    }

    if (argc > 1 && arg (1) == "--bench")
    {
        // As before (16 notes, Normal), then 32 notes and the High quality
        for (auto [notes, quality] : { std::pair { 16, 0 }, std::pair { 32, 0 }, std::pair { 16, 1 } })
        {
            auto s = std::make_unique<Synth>();
            for (int o = 0; o < 2; ++o)
            {
                s->set (Pid::osc (o, Pid::wave), 4); s->set (Pid::osc (o, Pid::table), 9); s->set (Pid::osc (o, Pid::unison), 7);
                s->set (Pid::osc (o, Pid::level), 0.6f);
            }
            s->set (Pid::osc2Sync, 1); s->set (Pid::fmAmount, 0.3f); s->set (Pid::subLevel, 0.3f); s->set (Pid::noiseLevel, 0.1f);
            s->set (Pid::filterType, 3); s->set (Pid::filter2Type, 2); s->set (Pid::aSustain, 1.0f);
            for (int i = 0; i < numModSlots; ++i)
            {
                s->set (Pid::modSrc (i), (float) (1 + (i + 1) % 9));
                s->set (Pid::modDst (i), (float) (i + 4));
                s->set (Pid::modAmt (i), 0.2f);
            }
            s->set (Pid::distType, 1); s->set (Pid::chorusMix, 0.3f); s->set (Pid::delayMix, 0.2f); s->set (Pid::reverbMix, 0.3f); s->set (Pid::eqMid, 3.0f);

            s->set (Pid::voices, (float) notes);
            s->set (Pid::quality, (float) quality);
            s->prepare();
            Stereo block (blockSize);
            static MidiList midi;
            const int seconds = 10, blocks = (int) (seconds * sampleRate / blockSize);

            const auto t0 = cx::millisHiRes();
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    for (int n = 0; n < notes; ++n)
                        midi.add (MidiEvent::noteOn (30 + n * 2, 100, 0));
                s->process (block.ch[0].data(), block.ch[1].data(), blockSize, midi);
            }
            const auto ms = cx::millisHiRes() - t0;
            std::printf ("%d voices, %s quality, %d s of audio in %.0f ms: %.1f%% of one core (%.1fx realtime)\n",
                         notes, quality ? "High" : "Normal", seconds, ms, ms / (seconds * 10.0), seconds * 1000.0 / ms);
        }
        return 0;
    }

    if (argc > 1 && arg (1) == "--selftest")
        return selftest();

    if (argc > 2 && arg (1) == "--all")
    {
        const auto dir = cwd / cx::toPath (arg (2));
        fs::create_directories (dir);

        auto probe = std::make_unique<Synth>();
        bool ok = true;
        const auto list = probe->model.presets.getPresets();

        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].factory)
                ok = render ((int) i, dir / cx::toPath (cx::legalFileName (list[i].category + " - " + list[i].name) + ".wav")) && ok;

        std::printf ("wrote %s\n", cx::fromPath (dir).c_str());
        return ok ? 0 : 1;
    }

    const auto file = argc > 1 ? cwd / cx::toPath (arg (1)) : cwd / "synth.wav";
    const auto ok = render (-1, file);
    std::printf ("wrote %s\n", cx::fromPath (file).c_str());
    return ok ? 0 : 1;
}
