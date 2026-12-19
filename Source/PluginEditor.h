#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <memory>
#include <vector>

class IllnessKnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit IllnessKnobLookAndFeel(juce::Image image) : knobImage(std::move(image)) {}
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override;

private:
    juce::Image knobImage;
};

class IllnessAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit IllnessAudioProcessorEditor(IllnessAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    struct Control
    {
        juce::String page;
        juce::String parameterID;
        juce::String title;
        bool isChoice = false;
        juce::Label label;
        juce::Slider slider;
        juce::ComboBox combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
    };

    void addSlider(const juce::String& page, const juce::String& id, const juce::String& title);
    void addChoice(const juce::String& page, const juce::String& id, const juce::String& title,
                   const juce::StringArray& choices);
    void selectPage(int pageIndex);
    void updatePageVisibility();

    IllnessAudioProcessor& audioProcessor;
    juce::Image chassisImage;
    IllnessKnobLookAndFeel knobLookAndFeel;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<std::unique_ptr<juce::TextButton>> pageButtons;
    juce::StringArray pageNames { "FLESH", "FILTER", "MOD", "LFO", "ENV", "AFTERMATH", "FINAL DECAY", "MATRIX" };
    int activePage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IllnessAudioProcessorEditor)
};
