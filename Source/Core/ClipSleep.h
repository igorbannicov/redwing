#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace daw
{
// Lets the plugins of a clip run only while they are needed: from just before the clip starts until it has ended and its tail is
// silent. The first node of the clip's chain asks begin() in each block, the nodes after it follow, the last one reports what came out.
class ClipSleep : private juce::AudioProcessorListener
{
public:
    static constexpr double early = 0.1;       // seconds before the clip
    static constexpr double silence = 3.0;     // this long without a sound ends the tail: a slow delay pauses between its echoes
    static constexpr double longest = 10.0;    // a tail that never ends is faded out here
    static constexpr double fade = 0.5;

    ~ClipSleep() override { attach ({}); }

    // Message thread: the plugins of the chain. Moving a control wakes them for one block, so that they take the change
    void attach (std::vector<juce::AudioProcessorGraph::Node::Ptr> nodes)
    {
        for (auto& n : plugins)
            n->getProcessor()->removeListener (this);
        plugins = std::move (nodes);
        for (auto& n : plugins)
            n->getProcessor()->addListener (this);
    }

    std::atomic<juce::int64> start { 0 }, end { 0 };   // of the clip, in samples
    std::atomic<double> rate { 48000.0 };
    std::atomic<int> latency { 0 };                    // of the chain, in samples
    std::atomic<int> blocksRun { 0 };                  // for the self-check

    // Audio thread
    bool begin (juce::int64 pos, int n, bool playing)
    {
        const double sr = rate.load();
        if (playing && pos < end.load() && pos + n > start.load() - (juce::int64) (early * sr))
        {
            awake = true;
            since = quiet = 0;
        }
        else if (awake)
        {
            since += n;
            awake = since < latency.load() + (juce::int64) (longest * sr) && quiet < latency.load() + (juce::int64) (silence * sr);
        }
        running = poked.exchange (false) || awake;
        if (running)
            blocksRun.fetch_add (1, std::memory_order_relaxed);
        return running;
    }

    bool isRunning() const { return running; }

    void finish (juce::AudioBuffer<float>& out)
    {
        const int n = out.getNumSamples();
        quiet = out.getMagnitude (0, n) < 1.0e-5f ? quiet + n : 0;
        const double sr = rate.load(), left = ((double) latency.load() + longest * sr - (double) since) / (fade * sr);
        if (left < 1.0)
            out.applyGainRamp (0, n, (float) juce::jlimit (0.0, 1.0, left + n / (fade * sr)), (float) juce::jmax (0.0, left));
        if (! awake)
            poked = false;   // what the plugin moved itself in that one block does not count
    }

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { poked = true; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}

    std::vector<juce::AudioProcessorGraph::Node::Ptr> plugins;
    std::atomic<bool> poked { true };   // new plugins take their state
    // only used by the thread that runs the node in question: the nodes of a chain run one after the other
    bool awake = false, running = false;
    juce::int64 since = 0, quiet = 0;
};
}
