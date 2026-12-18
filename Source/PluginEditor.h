#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class IllnessAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit IllnessAudioProcessorEditor(IllnessAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    IllnessAudioProcessor& audioProcessor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IllnessAudioProcessorEditor)
};
