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

    void handleController(int midiChannel, int controllerNumber, int controllerValue) override
    {
        if (controllerNumber == 121)
        {
            // MIDI Reset All Controllers also returns the channel pitch wheel to centre.
            const auto channel = juce::jlimit(1, 16, midiChannel) - 1;
            channelPitchBends[(size_t) channel].store(0.0f, std::memory_order_relaxed);
            juce::Synthesiser::handlePitchWheel(midiChannel, 8192);
        }

        juce::Synthesiser::handleController(midiChannel, controllerNumber, controllerValue);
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
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;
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
    // Matrix-to-voice bridge for oscillator and PSYCHOSIS targets; block-published and voice-smoothed.
    std::array<std::atomic<float>, 9> matrixOscillatorModulation {};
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
    juce::ADSR matrixAmpEnvelope;
    std::array<std::array<uint8_t, 128>, 16> heldMidiNotes {};
    std::array<std::array<uint8_t, 128>, 16> sustainedMidiNotes {};
    std::array<bool, 16> sustainPedalDown {};
    int activeMidiNoteCount = 0;
    float filterFmPhase = 0.0f;

    // AFTERMATH effect processors and preallocated stereo delay memory.
    juce::Reverb aftermathReverb;
    std::array<juce::dsp::Chorus<float>, 8> aftermathChorusVoices;
    juce::AudioBuffer<float> aftermathChorusScratch;
    juce::AudioBuffer<float> aftermathChorusDry;
    juce::dsp::Compressor<float> aftermathCompressor;
    std::array<std::vector<float>, 2> aftermathDelayBuffer;
    std::array<std::vector<float>, 2> aftermathReverbPreDelayBuffer;
    juce::AudioBuffer<float> aftermathReverbScratch;
    juce::AudioBuffer<float> finalDryBuffer;
    size_t aftermathReverbPreDelayWritePosition = 0;
    std::array<float, 2> aftermathDelayToneState { 0.0f, 0.0f };
    std::array<float, 2> aftermathDistortionToneState { 0.0f, 0.0f };
    size_t aftermathDelayWritePosition = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbRoomSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbDecaySmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbDampingSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbPreDelaySmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbWetSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayFeedbackSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayTimeSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayWidthSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayToneSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayWetSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> distortionDriveSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> distortionToneSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> distortionCompressionSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> distortionWetSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> chorusDepthSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> chorusRateSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> chorusWidthSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> chorusWetSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compressorThresholdSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compressorRatioSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compressorAttackSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compressorReleaseSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compressorMakeupSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> finalFxWetDrySmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> finalSaturationSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> finalSoftClipSmoother;
    float masterLimiterGain = 1.0f;

    // Two independent NERVOUS SYSTEM LFOs, routed to filter cutoff and resonance.
    std::array<float, 2> lfoPhase { 0.0f, 0.0f };
    std::array<float, 2> lfoDelayElapsed { 0.0f, 0.0f };
    std::array<float, 2> lfoRandomValue { 0.0f, 0.0f };
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoRateSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoSyncSmoothers;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> hostBpmSmoother;
    float lastKnownHostBpm = 120.0f;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoWaveformSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoAmountSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoRandomnessSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoShapeSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoDelaySmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 2> lfoPhaseSmoothers;
    juce::Random lfoRandom;
    // Cache the transfer-curve selector so the audio-rate loop never performs APVTS lookup.
    std::atomic<float>* distortionTypeParam = nullptr;
    std::array<std::atomic<float>*, 8> matrixSourceParams {};
    std::array<std::atomic<float>*, 8> matrixDestinationParams {};
    std::array<std::atomic<float>*, 8> matrixDepthParams {};
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 8> matrixDepthSmoothers;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 8> matrixSourceSmoothers;
    // Crossfade old and new destinations so live routing/automation never hard-switches.
    std::array<int, 8> matrixActiveDestinations {};
    std::array<int, 8> matrixPreviousDestinations {};
    // Keep only the latest requested destination while a crossfade is in flight.
    std::array<int, 8> matrixQueuedDestinations {};
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 8> matrixDestinationFades;
    std::array<float, 8> matrixRandomValues {};
    float matrixRandomPhase = 0.0f;
    float matrixInstabilityPhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IllnessAudioProcessor)
};
