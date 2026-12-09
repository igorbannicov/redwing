#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
#include "../PluginProcessor.h"

class MasteringEditor : public juce::AudioProcessorEditor
{
public:
    explicit MasteringEditor(MasteringProcessor&);
    ~MasteringEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void setView(int v);   // 0 = multiband, 1 = EQ, 2 = imager, 3 = saturator, 4 = assistant

    static constexpr int width = 1000, height = 664;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
