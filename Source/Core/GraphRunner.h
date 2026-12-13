#pragma once

#include "RtSnapshot.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace daw
{
// Processes the nodes of a juce::AudioProcessorGraph on several cores: a node runs as soon as everything that feeds it has,
// so independent tracks run side by side. The graph stays the description of what is connected to what (and prepares the
// processors); this replaces its processBlock, which runs everything on one thread. Paths are lined up by the plugins'
// latency as the graph does it. No graph input, double precision or node bypass: the engine uses none of them.
class GraphRunner
{
public:
    // helpers: threads besides the one that calls process; -1: one per spare core
    explicit GraphRunner (int helpers = -1);
    ~GraphRunner();

    // Message thread, after every change to the graph. maxBlock: the most samples process will be asked for.
    void update (const juce::AudioProcessorGraph&, int maxBlock, juce::AudioPlayHead*);
    // Audio thread (or the message thread while there is no device callback): fills out with what reaches the output node
    void process (juce::AudioBuffer<float>& out);
    void collect() { plans.collect(); }   // message thread, as RtSnapshot::collect

private:
    struct Plan;
    struct Helper;

    static void drain (const Plan&);
    static int runStep (const Plan&, int step);   // returns a step this one made ready, for the same thread, or -1

    RtSnapshot<Plan> plans;
    std::vector<std::unique_ptr<Helper>> helpers;
    std::atomic<const Plan*> current { nullptr };   // the block being processed
    std::atomic<bool> open { false };               // helpers may join it
    std::atomic<int> inside { 0 };                  // helpers that are looking at it
    std::atomic<juce::uint32> blocks { 0 };         // helpers sleep on this
};
}
