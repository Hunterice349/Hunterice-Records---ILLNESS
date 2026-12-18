#pragma once
#include <JuceHeader.h>

class IllnessAudioProcessor final : public juce::AudioProcessor
{
public:
    IllnessAudioProcessor();
    ~IllnessAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    double currentSampleRate = 44100.0;
    double phase = 0.0;
    float currentFrequency = 110.0f;
    float targetFrequency = 110.0f;
    bool gate = false;
    juce::ADSR ampEnvelope;
    juce::ADSR::Parameters ampEnvelopeParameters { 0.01f, 0.4f, 0.7f, 0.6f };
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IllnessAudioProcessor)
};
