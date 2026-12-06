#include "Engine.h"

#if defined (_M_X64) || defined (__x86_64__) || defined (_M_IX86)
 #include <xmmintrin.h>
#endif

namespace
{
    // Flush denormals to zero while a block runs
    struct NoDenormals
    {
#if defined (_M_X64) || defined (__x86_64__) || defined (_M_IX86)
        NoDenormals() : saved (_mm_getcsr()) { _mm_setcsr (saved | 0x8040); }
        ~NoDenormals() { _mm_setcsr (saved); }
        unsigned int saved;
#endif
    };
}

Engine::Engine()
{
    for (int i = 0; i < Pid::count; ++i)
        values[i] = Params::def (i).def;

    Wavetables::prepare();   // build the tables now, not on the audio thread
}

void Engine::prepare (double sr, int maxBlock)
{
    sampleRate = sr;
    synth.prepare (sr, maxBlock);
    distortion.prepare (sr, maxBlock);
    compressor.prepare (sr);
    delayToneState[0] = delayToneState[1] = 0.0f;
    gate.prepare (sr);
    arp.prepare();
    internalPpq = 0.0;

    modFx.prepare (sr);
    reverb.prepare (sr);
    eq.prepare (sr);
    limiter.prepare (sr);

    for (auto& d : delayBuffer)
        d.assign ((size_t) (sr * 3.0), 0.0f);
    delayPos = 0;
    delayTime = -1.0f;
    lastDelayMix = lastFeedback = 0.0f;
    tap.sampleRate = sr;

    masterGain = masterTarget = cx::dbToGain (values[Pid::master]);
    masterRamp = 0;
}

void Engine::process (float* left, float* right, int num, MidiList& midi, const Transport& transport)
{
    NoDenormals noDenormals;
    std::fill (left, left + num, 0.0f);
    std::fill (right, right + num, 0.0f);

    const auto* v = values;

    // Song position for the arp, gate and delay: the host's while it plays, otherwise our own clock
    // that restarts on the first key, so the pattern begins with the note
    const auto bpm = transport.hasTempo ? transport.bpm : (double) v[Pid::tempo];
    const auto hostPlaying = transport.hasTempo && transport.playing;

    tempoFromHost = transport.hasTempo;
    synth.controllers.bpm.store ((float) bpm, std::memory_order_relaxed);

    if (arp.track (midi, v[Pid::arpLatch] >= 0.5f) && ! hostPlaying)
        internalPpq = 0.0;

    const auto ppqStart = hostPlaying ? transport.ppq : internalPpq;
    const auto ppqPerSample = bpm / 60.0 / sampleRate;
    internalPpq += num * ppqPerSample;

    // Switching voice mode or the arp leaves notes in a state the new mode does not know about
    const auto voiceMode = (int) v[Pid::voiceMode], arpOn = (int) v[Pid::arpOn];
    if (voiceMode != lastVoiceMode || arpOn != lastArpOn)
    {
        synth.allNotesOff (true);
        arp.reset();
        lastVoiceMode = voiceMode;
        lastArpOn = arpOn;
    }

    if (arpOn != 0)
    {
        int steps[Arpeggiator::maxSteps], transpose[Arpeggiator::maxSteps];
        for (int i = 0; i < Arpeggiator::maxSteps; ++i)
        {
            steps[i] = (int) v[Pid::arpStep (i)];
            transpose[i] = (int) v[Pid::arpTrans (i)];
        }

        arp.process (midi, num, ppqStart, ppqPerSample, stepRates[(size_t) v[Pid::arpRate]].second,
                     (int) v[Pid::arpMode], (int) v[Pid::arpOctaves], v[Pid::arpLength],
                     steps, transpose, (int) v[Pid::arpSteps]);
    }

    arpPlayingStep = arpOn != 0 && arp.numHeld > 0 ? arp.currentStep : -1;

    synth.setSongPosition (ppqStart, ppqPerSample);
    synth.render (left, right, midi, num);

    Block block { { left, right }, num };
    distortion.process (block, (int) v[Pid::distType], v[Pid::distAmount], v[Pid::distTone]);
    gate.process (block, gatePatterns[(size_t) v[Pid::gatePattern]].second, v[Pid::gateDepth],
                  ppqStart, ppqPerSample, stepRates[(size_t) v[Pid::gateRate]].second);

    modFx.process (block, (int) v[Pid::modFxType], v[Pid::modRate], v[Pid::modDepth], v[Pid::chorusMix]);

    // Stereo delay with feedback, time synced to the host tempo (our Tempo when there is none) or set in seconds.
    // A new time glides in over ~50 ms (a short pitch bend like a tape delay instead of a click); mix and feedback
    // ramp per block. Tone: a low-pass on the repeats, every pass darker (100 % = none). Ping-pong: the dry sound
    // goes into the left line and the repeats bounce between the sides.
    const auto quarters = delayDivisions[(size_t) v[Pid::delaySync]].second;
    const auto delayLen = (int) delayBuffer[0].size();
    const auto seconds = v[Pid::delayMode] >= 0.5f ? (double) v[Pid::delayTime] : quarters * 60.0 / bpm;
    const auto targetTime = (float) cx::clamp (1.0, (double) delayLen - 2.0, seconds * sampleRate);
    const auto pingPong = v[Pid::delayPingPong] >= 0.5f;
    const auto toneOn = v[Pid::delayTone] < 0.999f;
    const auto toneCoef = 1.0f - std::exp (-cx::twoPi * 800.0f * std::pow (25.0f, v[Pid::delayTone]) / (float) sampleRate);
    if (delayTime < 0.0f)
        delayTime = targetTime;
    const auto timeGlide = 1.0f - std::exp (-1.0f / (0.05f * (float) sampleRate));
    const auto feedback = v[Pid::delayFeedback], delayMix = v[Pid::delayMix];
    const auto feedbackFrom = lastFeedback, mixFrom = lastDelayMix;
    lastFeedback = feedback;
    lastDelayMix = delayMix;

    for (int i = 0; i < num; ++i)
    {
        delayTime += (targetTime - delayTime) * timeGlide;
        auto readPos = (float) delayPos - delayTime;
        if (readPos < 0.0f) readPos += (float) delayLen;
        const auto i0 = (int) readPos;
        const auto i1 = i0 + 1 < delayLen ? i0 + 1 : 0;
        const auto frac = readPos - (float) i0;
        const auto ramp = (float) i / (float) num;
        const auto fb = feedbackFrom + (feedback - feedbackFrom) * ramp, mix = mixFrom + (delayMix - mixFrom) * ramp;

        float wet[2], dry[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto& line = delayBuffer[ch];
            dry[ch] = block.ch[ch][i];
            const auto a = line[(size_t) i0], b = line[(size_t) i1];
            wet[ch] = a + (b - a) * frac;
            if (toneOn)
                wet[ch] = delayToneState[ch] += (wet[ch] - delayToneState[ch]) * toneCoef;
        }
        if (pingPong)
        {
            delayBuffer[0][(size_t) delayPos] = (dry[0] + dry[1]) * 0.5f + wet[1] * fb;
            delayBuffer[1][(size_t) delayPos] = wet[0] * fb;
        }
        else
            for (int ch = 0; ch < 2; ++ch)
                delayBuffer[ch][(size_t) delayPos] = dry[ch] + wet[ch] * fb;
        for (int ch = 0; ch < 2; ++ch)
            block.ch[ch][i] = dry[ch] + wet[ch] * mix;

        if (++delayPos >= delayLen) delayPos = 0;
    }

    reverb.process (block, v[Pid::reverbDecay], v[Pid::reverbDamp], v[Pid::reverbMix], v[Pid::reverbPreDelay], v[Pid::reverbSize],
                    v[Pid::reverbWidth]);
    eq.process (block, v[Pid::eqLow], v[Pid::eqMid], v[Pid::eqMidFreq], v[Pid::eqHigh]);
    compressor.process (block, v[Pid::compOn] >= 0.5f, v[Pid::compThreshold], v[Pid::compRatio], v[Pid::compAttack],
                        v[Pid::compRelease], v[Pid::compGain]);

    // Master volume ramps linearly over 20 ms to a new value
    const auto target = cx::dbToGain (v[Pid::master]);
    if (target != masterTarget)
    {
        masterTarget = target;
        masterRamp = std::max (1, (int) (0.02 * sampleRate));
        masterStep = (target - masterGain) / (float) masterRamp;
    }
    for (int i = 0; i < num; ++i)
    {
        if (masterRamp > 0)
        {
            masterGain += masterStep;
            if (--masterRamp == 0)
                masterGain = masterTarget;
        }
        left[i] *= masterGain;
        right[i] *= masterGain;
    }

    if (v[Pid::limiter] >= 0.5f)
        limiter.process (block);

    tap.push (left, right, num);
}
