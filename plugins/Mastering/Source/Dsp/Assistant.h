#pragma once
// Master Assistant: listens to a piece of the (post-trim) input and works out a full set of settings for the chain:
// tonal balance (EQ against a target curve), compression (thresholds from the level spread of each band), stereo width
// (mono bass, wider highs), whether a mild saturator should ease the limiter, and the limiter gain that reaches the loudness
// target. The last two are closed-loop: the
// chain is rendered offline with the new settings and the limiter gain is adjusted until the measured integrated
// loudness matches the target. Nothing here touches the processor; the caller applies `values`.
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <utility>
#include <vector>

namespace mst
{
struct AssistantSettings
{
    int style = 0;            // 0 balanced, 1 warm, 2 bright
    float targetLufs = -14.f;
    std::vector<float> refL, refR;   // a reference at the same sample rate: if given, it replaces style and target
};

struct AssistantPlan
{
    bool ok = false;
    juce::String report;
    std::vector<std::pair<juce::String, float>> values;   // parameter id -> real (not normalised) value
    float outputLufs = -200.f, truePeakDb = -200.f;
    float toneBeforeDb = 0.f, toneAfterDb = 0.f;   // with a reference: RMS difference of the tonal balance
};

constexpr double assistantMinSeconds = 3.0;

AssistantPlan runAssistant(const std::vector<float>& l, const std::vector<float>& r, double sampleRate, const AssistantSettings& settings,
                           const std::function<void(float)>& progress, const std::atomic<bool>& cancel);
}
