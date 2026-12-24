#include "Nodes.h"

namespace daw
{
TrackPlayer::TrackPlayer (RtContext& c)
    : NodeBase (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo())), ctx (c)
{
}

TrackPlayer::LowPassState* TrackPlayer::lowPassFor (juce::uint64 id)
{
    for (auto& s : lowPass)
        if (s.id == id)
            return &s;
    auto& s = lowPass[lowPassNext];
    lowPassNext = (lowPassNext + 1) % 16;
    s = {};
    s.id = id;
    return &s;
}

void TrackPlayer::releaseHeld (juce::MidiBuffer& midi)
{
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n])
            midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
    held.reset();
}

void TrackPlayer::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    buffer.clear();

    const bool playing = ctx.playing.load();
    const auto pos = ctx.pos.load();
    const auto* rt = snapshot.acquire();

    if ((wasPlaying && ! playing) || (playing && wasPlaying && pos != expected))
        releaseHeld (midi);

    if (playing && rt != nullptr)
    {
        for (auto& c : rt->clips)
        {
            if (c.end <= pos || c.start >= pos + n)
                continue;

            if (c.type == Clip::Type::audio)
            {
                if (c.media == nullptr || ! c.media->ready)
                    continue;
                auto& d = c.media->data;
                const int chans = d.getNumChannels();
                const auto lastSrc = (double) (d.getNumSamples() - 1);
                const double ratio = c.media->rate / ctx.sampleRate;
                const double base = c.offset * c.media->rate;
                const auto from = juce::jmax (pos, c.start), to = juce::jmin (pos + n, c.end);
                for (auto i = from; i < to; ++i)
                {
                    double src = base + (double) (i - c.start) * ratio;
                    if (c.loop)   // past the end the file starts again
                    {
                        src = std::fmod (src, (double) d.getNumSamples());
                        if (src < 0.0)
                            src += (double) d.getNumSamples();
                    }
                    if (src < 0.0 || (src > lastSrc && ! c.loop))   // a loop reads on past the last sample into the first one
                        continue;
                    const int s0 = (int) src;
                    const float frac = (float) (src - s0);
                    const int s1 = c.loop ? (s0 + 1) % d.getNumSamples() : juce::jmin (s0 + 1, d.getNumSamples() - 1);

                    float g = c.gain, open = 1.0f;
                    bool filtered = false;
                    if (c.fadeIn > 0 && i - c.start < c.fadeIn)
                    {
                        const float x = (float) (i - c.start) / (float) c.fadeIn;
                        g *= fadeGain (c.fadeInShape, x, c.crossfadeIn);
                        if (c.lowPassIn)
                        {
                            filtered = true;
                            open = juce::jmin (open, x);
                        }
                    }
                    if (c.fadeOut > 0 && c.end - i < c.fadeOut)
                    {
                        const float x = (float) (c.end - i) / (float) c.fadeOut;
                        g *= fadeGain (c.fadeOutShape, x, c.crossfadeOut);
                        if (c.lowPassOut)
                        {
                            filtered = true;
                            open = juce::jmin (open, x);
                        }
                    }

                    float v[2];
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        auto* p = d.getReadPointer (juce::jmin (ch, chans - 1));
                        v[ch] = p[s0] + (p[s1] - p[s0]) * frac;
                    }
                    if (filtered)
                    {
                        auto* st = lowPassFor (c.id);
                        if (st->lastSample != i - 1)
                        {
                            st->z[0] = v[0];
                            st->z[1] = v[1];
                        }
                        const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * lowPassCutoffHz (open, (float) ctx.sampleRate) / (float) ctx.sampleRate);
                        for (int ch = 0; ch < 2; ++ch)
                        {
                            st->z[ch] += a * (v[ch] - st->z[ch]);
                            v[ch] = st->z[ch];
                        }
                        st->lastSample = i;
                    }

                    const int o = (int) (i - pos);
                    buffer.addSample (0, o, g * v[0]);
                    buffer.addSample (1, o, g * v[1]);
                }
            }
            else
            {
                for (auto& cc : c.ccs)
                    if (cc.at >= pos && cc.at < pos + n)
                        midi.addEvent (cc.controller == CcEvent::pitchBend ? juce::MidiMessage::pitchWheel (1, cc.value)
                                                                            : juce::MidiMessage::controllerEvent (1, cc.controller, cc.value), (int) (cc.at - pos));
                for (auto& note : c.notes)
                {
                    if (note.on >= pos && note.on < pos + n)
                    {
                        midi.addEvent (juce::MidiMessage::noteOn (1, note.note, (juce::uint8) note.velocity), (int) (note.on - pos));
                        held.set ((size_t) note.note);
                    }
                    if (note.off >= pos && note.off < pos + n)
                    {
                        midi.addEvent (juce::MidiMessage::noteOff (1, note.note), (int) (note.off - pos));
                        held.reset ((size_t) note.note);
                    }
                }
            }
        }
    }

    midiIn.removeNextBlockOfMessages (midi, n);   // live input of an armed track and keyboard previews
    if (armed.load() && ! inputMidi.load() && ctx.monitor.load() && ctx.input != nullptr)
    {
        const int ch = inputChannel.load();
        if (ch >= 0 && ch < ctx.numInputs)
        {
            const bool stereo = inputStereo.load() && ch + 1 < ctx.numInputs;
            buffer.addFrom (0, 0, ctx.input[ch], n);
            buffer.addFrom (1, 0, ctx.input[stereo ? ch + 1 : ch], n);
        }
        for (int k = 0, more = moreInputs.load(); k < more; ++k)
        {
            const int mc = moreChannel[k].load();
            if (mc < 0 || mc >= ctx.numInputs)
                continue;
            const bool ms = moreStereo[k].load() && mc + 1 < ctx.numInputs;
            buffer.addFrom (0, 0, ctx.input[mc], n);
            buffer.addFrom (1, 0, ctx.input[ms ? mc + 1 : mc], n);
        }
    }

    wasPlaying = playing;
    expected = pos + n;
}

void Strip::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int n = buffer.getNumSamples();
    for (int b = 0; b < maxEqBands; ++b)
    {
        const float gain = eq[b].gain.load();
        auto& f = bands[b];
        if (std::abs (gain) < 0.01f)
        {
            f.seenGain = 0.0f;
            continue;
        }
        const float freq = eq[b].freq.load(), q = eq[b].q.load();
        if (freq != f.seenFreq || gain != f.seenGain || q != f.seenQ)
        {
            if (f.seenGain == 0.0f)
                for (int c = 0; c < 2; ++c)
                    f.x1[c] = f.x2[c] = f.y1[c] = f.y2[c] = 0.0f;
            f.seenFreq = freq;
            f.seenGain = gain;
            f.seenQ = q;
            // RBJ peaking filter
            const double a = std::pow (10.0, gain / 40.0), w0 = 2.0 * juce::MathConstants<double>::pi * juce::jmin ((double) freq, rate * 0.45) / rate;
            const double alpha = std::sin (w0) / (2.0 * q), cs = std::cos (w0), a0 = 1.0 + alpha / a;
            f.b0 = (float) ((1.0 + alpha * a) / a0);
            f.b1 = (float) (-2.0 * cs / a0);
            f.b2 = (float) ((1.0 - alpha * a) / a0);
            f.a1 = (float) (-2.0 * cs / a0);
            f.a2 = (float) ((1.0 - alpha / a) / a0);
        }
        for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i];
                const float y = f.b0 * x + f.b1 * f.x1[c] + f.b2 * f.x2[c] - f.a1 * f.y1[c] - f.a2 * f.y2[c];
                f.x2[c] = f.x1[c];
                f.x1[c] = x;
                f.y2[c] = f.y1[c];
                f.y1[c] = y;
                d[i] = y;
            }
        }
    }
    if (auto* t = tap.load())
        for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels(), t->getNumChannels()); ++ch)
            if (const int at = tapOffset.load(); at < t->getNumSamples())
                t->copyFrom (ch, at, buffer, ch, 0, juce::jmin (n, t->getNumSamples() - at));
    const float v = (overrideVolume.load() ? 1.0f : volume.load()) * audible.load() * autoGain.load() * modGain.load() * (autoMute.load() > 0.5f ? 0.0f : 1.0f);
    const float p = juce::jlimit (-1.0f, 1.0f, (overridePan.load() ? autoPan.load() : pan.load() + autoPan.load()) + modPan.load());
    const float gl = v * (p > 0.0f ? 1.0f - p : 1.0f);
    const float gr = v * (p < 0.0f ? 1.0f + p : 1.0f);

    buffer.applyGainRamp (0, 0, n, lastL, gl);
    if (buffer.getNumChannels() > 1)
        buffer.applyGainRamp (1, 0, n, lastR, gr);
    lastL = gl;
    lastR = gr;

    float loudest = buffer.getMagnitude (0, 0, n);
    peakL.store (juce::jmax (peakL.load(), loudest));
    if (buffer.getNumChannels() > 1)
    {
        const float right = buffer.getMagnitude (1, 0, n);
        peakR.store (juce::jmax (peakR.load(), right));
        loudest = juce::jmax (loudest, right);
    }
    blockPeak.store (juce::jmax (blockPeak.load(), loudest));

    if (const float limit = fuse.load(); limit > 0.0f && (blown.load() || overLimit (buffer, limit)))
    {
        blown = true;
        buffer.clear();   // the loud block itself does not get out
    }
}
}
