#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class IllnessPitchBendSynthesiser final : public juce::Synthesiser
{
public:
    explicit IllnessPitchBendSynthesiser(std::array<std::atomic<float>, 16>& channelBends) noexcept
        : channelPitchBends(channelBends) {}

    void handlePitchWheel(int midiChannel, int wheelValue) override
    {
        const auto channel = juce::jlimit(1, 16, midiChannel) - 1;
        const auto normalized = ((float) wheelValue - 8192.0f) / 8192.0f;
        channelPitchBends[(size_t) channel].store(juce::jlimit(-2.0f, 2.0f, normalized * 2.0f),
                                                  std::memory_order_relaxed);
        juce::Synthesiser::handlePitchWheel(midiChannel, wheelValue);
    }

private:
    std::array<std::atomic<float>, 16>& channelPitchBends;
};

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
    std::array<std::atomic<float>, 16> channelPitchBendSemitones {};
    IllnessPitchBendSynthesiser synthesiser;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 3> filters;
    double currentSampleRate = 44100.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterCutoffSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterResonanceSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterDriveSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> masterOutputSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterModeSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterEnvDepthSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterFmAmountSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterFmRateSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterModeBlendSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterAggressionSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> envelopeCurveSmoother;
    juce::ADSR filterEnvelope;
    std::array<std::array<uint8_t, 128>, 16> heldMidiNotes {};
    int activeMidiNoteCount = 0;
    float filterFmPhase = 0.0f;

    // Two independent NERVOUS SYSTEM LFOs, routed to filter cutoff and resonance.
    std::array<float, 2> lfoPhase { 0.0f, 0.0f };
    std::array<float, 2> lfoDelayElapsed { 0.0f, 0.0f };
    std::array<float, 2> lfoRandomValue { 0.0f, 0.0f };
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoRateSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoAmountSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoRandomnessSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoShapeSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoDelaySmoothers;
    juce::Random lfoRandom;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IllnessAudioProcessor)
};
