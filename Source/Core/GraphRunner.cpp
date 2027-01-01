#include "GraphRunner.h"
#include <thread>

namespace daw
{
namespace
{
struct Input
{
    int from = 0, fromChannel = 0, toChannel = 0;
    bool midi = false;
    std::vector<float> line;   // holds the sound back until the slowest way here has arrived
    size_t pos = 0;
};

struct Step
{
    juce::AudioProcessorGraph::Node::Ptr node;   // keeps the processor alive while this is in use
    bool isOutput = false;
    std::shared_ptr<ClipSleep> sleep;   // the node belongs to the chain of a clip
    bool sleepFirst = false, sleepLast = false;
    juce::AudioBuffer<float> audio;
    juce::MidiBuffer midi, piece, pieceOut;   // piece, pieceOut: the MIDI of one piece of a block that a sink cuts up
    std::vector<Input> inputs;
    std::vector<int> next;   // the steps fed by this one, each once
    int numSources = 0;
    std::atomic<int> waiting { 0 };   // sources still to run in this block
};
}

struct GraphRunner::Plan
{
    std::vector<std::unique_ptr<Step>> steps;
    std::vector<int> roots;
    int output = -1;
    int helpersWanted = 0;

    // the state of the block in progress
    std::unique_ptr<std::atomic<int>[]> ready;   // a queue of step + 1
    mutable std::atomic<int> head { 0 }, tail { 0 }, remaining { 0 };
    mutable int numSamples = 0;
    mutable const ModTable* modulation = nullptr;   // for this block
    mutable juce::int64 position = 0;
    mutable bool playing = false;

    void push (int step) const { ready[(size_t) tail.fetch_add (1)].store (step + 1); }

    int pop() const
    {
        int h = head.load();
        while (h < (int) steps.size())
        {
            const int value = ready[(size_t) h].load();
            if (value == 0)
                break;
            if (head.compare_exchange_weak (h, h + 1))
                return value - 1;
        }
        return -1;
    }
};

struct GraphRunner::Helper : juce::Thread
{
    Helper (GraphRunner& r, int i) : juce::Thread ("Redwing audio " + juce::String (i + 1)), owner (r), index (i)
    {
        if (! startRealtimeThread (RealtimeOptions().withPriority (8)))
            startThread (Priority::highest);
    }

    void run() override
    {
        juce::uint32 seen = 0;
        for (;;)
        {
            const auto now = owner.blocks.load();
            if (threadShouldExit())
                return;
            if (now == seen)
            {
                owner.blocks.wait (seen);
                continue;
            }
            seen = now;

            owner.inside.fetch_add (1);
            if (owner.open.load())
                if (const auto* plan = owner.current.load(); index < plan->helpersWanted)
                {
                    juce::ScopedNoDenormals noDenormals;
                    drain (*plan);
                }
            owner.inside.fetch_sub (1);
        }
    }

    GraphRunner& owner;
    const int index;
};

GraphRunner::GraphRunner (int numHelpers)
{
    if (numHelpers < 0)
        numHelpers = juce::jlimit (0, 7, juce::SystemStats::getNumPhysicalCpus() - 1);
    for (int i = 0; i < numHelpers; ++i)
        helpers.push_back (std::make_unique<Helper> (*this, i));
}

GraphRunner::~GraphRunner()
{
    for (auto& h : helpers)
        h->signalThreadShouldExit();
    blocks.fetch_add (1);
    blocks.notify_all();
    for (auto& h : helpers)
        h->stopThread (2000);
}

void GraphRunner::update (const juce::AudioProcessorGraph& graph, int maxBlock, juce::AudioPlayHead* playHead)
{
    using IO = juce::AudioProcessorGraph::AudioGraphIOProcessor;
    auto plan = std::make_shared<Plan>();
    std::map<juce::uint32, int> indexOf;

    for (auto& node : graph.getNodes())
    {
        auto step = std::make_unique<Step>();
        step->node = node;
        auto* p = node->getProcessor();
        if (auto* io = dynamic_cast<IO*> (p); io != nullptr && io->getType() == IO::audioOutputNode)
        {
            step->isOutput = true;
            plan->output = (int) plan->steps.size();
        }
        else
            p->setPlayHead (playHead);
        step->audio.setSize (juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), maxBlock);
        step->audio.clear();
        step->midi.ensureSize (8192);
        step->piece.ensureSize (8192);
        step->pieceOut.ensureSize (8192);
        indexOf[node->nodeID.uid] = (int) plan->steps.size();
        plan->steps.push_back (std::move (step));
    }

    for (auto& chain : sleeping)
    {
        int latency = 0;
        for (size_t i = 0; i < chain.nodes.size(); ++i)
            if (auto it = indexOf.find (chain.nodes[i].uid); it != indexOf.end())
            {
                auto& step = *plan->steps[(size_t) it->second];
                step.sleep = chain.sleep;
                step.sleepFirst = i == 0;
                step.sleepLast = i + 1 == chain.nodes.size();
                latency += step.node->getProcessor()->getLatencySamples();
            }
        chain.sleep->latency = latency;
    }

    for (auto& c : graph.getConnections())
    {
        const int from = indexOf.at (c.source.nodeID.uid), to = indexOf.at (c.destination.nodeID.uid);
        const bool midi = c.source.isMIDI();
        plan->steps[(size_t) to]->inputs.push_back ({ from, midi ? 0 : c.source.channelIndex, midi ? 0 : c.destination.channelIndex, midi, {}, 0 });
        auto& next = plan->steps[(size_t) from]->next;
        if (std::find (next.begin(), next.end(), to) == next.end())
        {
            next.push_back (to);
            ++plan->steps[(size_t) to]->numSources;
        }
    }

    // walk the steps in order of dependency: how late each one hears the sound, and how many can run at once
    const auto n = plan->steps.size();
    std::vector<int> order, left (n), depth (n, 0), inputLatency (n, 0), atDepth (n + 1, 0);
    for (size_t i = 0; i < n; ++i)
        if ((left[i] = plan->steps[i]->numSources) == 0)
            order.push_back ((int) i);
    plan->roots = order;
    for (size_t k = 0; k < order.size(); ++k)
    {
        const auto i = (size_t) order[k];
        auto& step = *plan->steps[i];
        const int outputLatency = inputLatency[i] + step.node->getProcessor()->getLatencySamples();
        for (int to : step.next)
        {
            inputLatency[(size_t) to] = juce::jmax (inputLatency[(size_t) to], outputLatency);
            depth[(size_t) to] = juce::jmax (depth[(size_t) to], depth[i] + 1);
            if (--left[(size_t) to] == 0)
                order.push_back (to);
        }
    }
    for (size_t i = 0; i < n; ++i)
    {
        ++atDepth[(size_t) depth[i]];
        for (auto& in : plan->steps[i]->inputs)
            if (! in.midi)
            {
                const auto from = (size_t) in.from;
                const int late = inputLatency[i] - inputLatency[from] - plan->steps[from]->node->getProcessor()->getLatencySamples();
                in.line.assign ((size_t) juce::jmax (0, late), 0.0f);
            }
    }

    plan->helpersWanted = juce::jmin ((int) helpers.size(), *std::max_element (atDepth.begin(), atDepth.end()) - 1);
    plan->ready = std::make_unique<std::atomic<int>[]> (n);
    plans.publish (std::move (plan));
}

void GraphRunner::drain (const Plan& plan)
{
    for (int step = plan.pop(); step >= 0; step = plan.pop())
        while (step >= 0)
            step = runStep (plan, step);
}

int GraphRunner::runStep (const Plan& plan, int index)
{
    auto& step = *plan.steps[(size_t) index];
    const int n = plan.numSamples;
    juce::AudioBuffer<float> view (step.audio.getArrayOfWritePointers(), step.audio.getNumChannels(), n);
    view.clear();
    step.midi.clear();

    for (auto& in : step.inputs)
    {
        const auto& source = *plan.steps[(size_t) in.from];
        if (in.midi)
            step.midi.addEvents (source.midi, 0, n, 0);
        else if (in.line.empty())
            view.addFrom (in.toChannel, 0, source.audio, in.fromChannel, 0, n);
        else
        {
            const float* src = source.audio.getReadPointer (in.fromChannel);
            float* dst = view.getWritePointer (in.toChannel);
            for (int i = 0; i < n; ++i)
            {
                dst[i] += in.line[in.pos];
                in.line[in.pos] = src[i];
                if (++in.pos == in.line.size())
                    in.pos = 0;
            }
        }
    }

    if (! step.isOutput)
    {
        auto& processor = *step.node->getProcessor();
        const bool asleep = step.sleep != nullptr && ! (step.sleepFirst ? step.sleep->begin (plan.position, n, plan.playing) : step.sleep->isRunning());
        if (asleep || processor.isSuspended())
        {
            view.clear();
            step.midi.clear();
        }
        else
        {
            const juce::ScopedLock lock (processor.getCallbackLock());
            ModSink* sink = nullptr;
            if (plan.modulation != nullptr && plan.playing)
                for (auto& e : plan.modulation->entries)
                    if (e.processor == &processor)
                    {
                        sink = e.sink.get();
                        break;
                    }
            if (sink == nullptr)
                processor.processBlock (view, step.midi);
            else
            {
                const bool midiOut = processor.producesMidi();
                step.pieceOut.clear();
                for (int at = 0; at < n; at += modulationStep)
                {
                    const int len = juce::jmin (modulationStep, n - at);
                    sink->apply (plan.position, at, n);
                    juce::AudioBuffer<float> piece (view.getArrayOfWritePointers(), view.getNumChannels(), at, len);
                    step.piece.clear();
                    step.piece.addEvents (step.midi, at, len, -at);
                    processor.processBlock (piece, step.piece);
                    if (midiOut)
                        step.pieceOut.addEvents (step.piece, 0, len, at);
                }
                if (midiOut)
                    step.midi.swapWith (step.pieceOut);
            }
        }
        if (step.sleepLast && ! asleep)
            step.sleep->finish (view);
    }

    int mine = -1;
    for (int to : step.next)
        if (plan.steps[(size_t) to]->waiting.fetch_sub (1) == 1)
        {
            if (mine < 0)
                mine = to;
            else
                plan.push (to);
        }
    plan.remaining.fetch_sub (1);
    return mine;
}

void GraphRunner::process (juce::AudioBuffer<float>& out, juce::int64 pos, bool playing)
{
    out.clear();
    const Plan* plan = plans.acquire();
    if (plan == nullptr)
        return;
    const int n = out.getNumSamples();

    // no helper is inside here: the last block waited for them to leave
    plan->numSamples = n;
    plan->modulation = modulation.acquire();
    plan->position = pos;
    plan->playing = playing;
    if (plan->modulation != nullptr && ! playing)
        for (auto& e : plan->modulation->entries)
            e.sink->idle();
    plan->head = 0;
    plan->tail = 0;
    plan->remaining = (int) plan->steps.size();
    for (size_t i = 0; i < plan->steps.size(); ++i)
    {
        plan->ready[i] = 0;
        plan->steps[i]->waiting = plan->steps[i]->numSources;
    }
    for (int root : plan->roots)
        plan->push (root);

    if (plan->helpersWanted > 0)
    {
        current = plan;
        open = true;
        blocks.fetch_add (1);
        blocks.notify_all();
    }

    while (plan->remaining.load() > 0)
    {
        drain (*plan);
        if (plan->remaining.load() > 0)
            std::this_thread::yield();
    }

    open = false;
    while (inside.load() > 0)
        std::this_thread::yield();

    if (plan->modulation != nullptr && playing)
        for (auto& e : plan->modulation->entries)
            e.sink->endBlock (n);

    if (plan->output >= 0)
    {
        const auto& sum = plan->steps[(size_t) plan->output]->audio;
        for (int ch = 0; ch < juce::jmin (out.getNumChannels(), sum.getNumChannels()); ++ch)
            out.copyFrom (ch, 0, sum, ch, 0, n);
    }
}
}
