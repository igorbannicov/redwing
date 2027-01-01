#pragma once

#include "ClipSleep.h"
#include "RtSnapshot.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace daw
{
// Processes the nodes of a juce::AudioProcessorGraph on several cores: a node runs as soon as everything that feeds it has,
// so independent tracks run side by side. The graph stays the description of what is connected to what (and prepares the
// processors); this replaces its processBlock, which runs everything on one thread. Paths are lined up by the plugins'
// latency as the graph does it. No graph input, double precision or node bypass: the engine uses none of them.
// What changes a processor's controls between the pieces of a block (see GraphRunner::process)
struct ModSink
{
    virtual ~ModSink() = default;
    // Audio thread: before the piece of the block that starts offset samples in (the block starts at samplePos, has blockSamples)
    virtual void apply (juce::int64 samplePos, int offset, int blockSamples) = 0;
    virtual void idle() {}                       // the project is not playing
    virtual void endBlock (int /*blockSamples*/) {}   // after every node has run
};

struct ModTable
{
    struct Entry
    {
        const juce::AudioProcessor* processor = nullptr;   // null: only endBlock and idle matter
        std::shared_ptr<ModSink> sink;
    };
    std::vector<Entry> entries;
};

class GraphRunner
{
public:
    // helpers: threads besides the one that calls process; -1: one per spare core
    explicit GraphRunner (int helpers = -1);
    ~GraphRunner();

    // Message thread, after every change to the graph. maxBlock: the most samples process will be asked for.
    void update (const juce::AudioProcessorGraph&, int maxBlock, juce::AudioPlayHead*);
    // The chains of clips, which sleep while the clip does not play: their nodes in order. Message thread, before update.
    struct SleepingChain
    {
        std::shared_ptr<ClipSleep> sleep;
        std::vector<juce::AudioProcessorGraph::NodeID> nodes;
    };
    void setSleeping (std::vector<SleepingChain> chains) { sleeping = std::move (chains); }
    // The controls that move while the project plays: a node with an entry runs in pieces of modulationStep samples, and its sink
    // sets the controls before each piece. Message thread.
    void setModulation (std::shared_ptr<const ModTable> table) { modulation.publish (std::move (table)); }
    static constexpr int modulationStep = 32;
    // Audio thread (or the message thread while there is no device callback): fills out with what reaches the output node.
    // pos: the project position of the block's first sample, playing: whether it moves
    void process (juce::AudioBuffer<float>& out, juce::int64 pos, bool playing);
    void collect() { plans.collect(); modulation.collect(); }   // message thread, as RtSnapshot::collect

private:
    struct Plan;
    struct Helper;

    static void drain (const Plan&);
    static int runStep (const Plan&, int step);   // returns a step this one made ready, for the same thread, or -1

    std::vector<SleepingChain> sleeping;
    RtSnapshot<Plan> plans;
    RtSnapshot<ModTable> modulation;
    std::vector<std::unique_ptr<Helper>> helpers;
    std::atomic<const Plan*> current { nullptr };   // the block being processed
    std::atomic<bool> open { false };               // helpers may join it
    std::atomic<int> inside { 0 };                  // helpers that are looking at it
    std::atomic<juce::uint32> blocks { 0 };         // helpers sleep on this
};
}
