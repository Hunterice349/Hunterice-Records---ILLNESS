#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <array>
#include <cmath>

namespace
{
constexpr int maxUnisonVoices = 8;
constexpr float twoPi = juce::MathConstants<float>::twoPi;
// Fixed positions keep existing unison layers from changing pitch when voice count moves.
constexpr std::array<float, maxUnisonVoices> unisonPositions {
    0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f
};

float polyBlep(float phase, float increment) noexcept
{
    if (phase < increment)
    {
        const auto t = phase / increment;
        return t + t - t * t - 1.0f;
    }
    if (phase > 1.0f - increment)
    {
        const auto t = (phase - 1.0f) / increment;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

float polyBlamp(float phase, float increment) noexcept
{
    // Integrated BLEP residual for correcting slope discontinuities.
    if (increment <= 0.0f || increment >= 0.5f)
        return 0.0f;

    if (phase < increment)
    {
        const auto t = phase / increment;
        return increment * (t * t * t / 3.0f - t * t + t - 1.0f / 3.0f);
    }

    if (phase > 1.0f - increment)
    {
        const auto t = (phase - 1.0f) / increment;
        return increment * (t * t * t / 3.0f + t * t + t + 1.0f / 3.0f);
    }

    return 0.0f;
}

float renderWave(int waveform, float phase, float increment) noexcept
{
    phase -= std::floor(phase);
    switch (waveform)
    {
        case 0: return std::sin(twoPi * phase);
        case 1: return (2.0f * phase - 1.0f) - polyBlep(phase, increment);
        case 2:
        {
            auto value = phase < 0.5f ? 1.0f : -1.0f;
            value += polyBlep(phase, increment);
            value -= polyBlep(std::fmod(phase + 0.5f, 1.0f), increment);
            return value;
        }
        case 3:
        {
            // Correct both triangle corners with PolyBLAMP to reduce high-frequency aliasing.
            const auto ideal = 1.0f - 4.0f * std::abs(phase - 0.5f);
            const auto risingCorner = polyBlamp(phase, increment);
            const auto fallingCorner = polyBlamp(std::fmod(phase + 0.5f, 1.0f), increment);
            return ideal + 8.0f * risingCorner - 8.0f * fallingCorner;
        }
        case 4:
        {
            // 25% pulse with BLEP correction at both discontinuities.
            auto value = phase < 0.25f ? 1.0f : -1.0f;
            value += polyBlep(phase, increment);
            value -= polyBlep(std::fmod(phase + 0.75f, 1.0f), increment);
            return value;
        }
        case 5:
        case 6:
        {
            // Band-limited additive spectra: harmonic count is bounded by Nyquist.
            // ORGAN emphasizes even harmonics; FORMANT uses a fixed vowel-like spectral peak.
            static constexpr std::array<float, 6> organWeights { 0.24f, 1.0f, 0.16f, 0.72f, 0.10f, 0.48f };
            static constexpr std::array<float, 6> formantWeights { 0.18f, 0.55f, 1.0f, 0.78f, 0.42f, 0.18f };
            const auto& weights = waveform == 5 ? organWeights : formantWeights;
            const auto maxHarmonic = juce::jlimit(1, 6, (int) std::floor(0.45f / increment));
            float value = 0.0f;
            float weightSum = 0.0f;
            for (int harmonic = 1; harmonic <= maxHarmonic; ++harmonic)
            {
                const auto weight = weights[(size_t) (harmonic - 1)];
                value += std::sin(twoPi * phase * (float) harmonic) * weight;
                weightSum += weight;
            }
            return weightSum > 0.0f ? value / weightSum : 0.0f;
        }
        default: return std::sin(twoPi * phase);
    }
}

class IllnessSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

class FleshVoice final : public juce::SynthesiserVoice
{
public:
    explicit FleshVoice(juce::AudioProcessorValueTreeState& state, std::array<std::atomic<float>, 16>& channelPitchBends,
                        std::array<std::atomic<float>, 9>& matrixOscillatorValues)
        : channelPitchBendValues(channelPitchBends), matrixOscillatorModulation(matrixOscillatorValues),
          level(state, "illness_level"),
          voices(state, "unison_voices"),
          detune(state, "unison_detune"),
          waveform1(state, "waveform"),
          waveform2(state, "waveform2"),
          osc2Level(state, "osc2_level"),
          balance(state, "osc_balance"),
          shaping(state, "wave_shaping"),
          fm(state, "fm_amount"),
          sub(state, "sub_level"),
          noise(state, "noise_level"),
          drift(state, "analog_drift"),
          attack(state, "amp_attack"),
          decay(state, "amp_decay"),
          sustain(state, "amp_sustain"),
          release(state, "amp_release"),
          curve(state, "trauma_curve"),
          ringModAmount(state, "ring_mod_amount"),
          ringModFrequency(state, "ring_mod_frequency"),
          wavefoldAmount(state, "wavefold_amount"),
          randomPitchAmount(state, "random_pitch_amount"),
          nonlinearDrive(state, "nonlinear_drive"),
          dissociationFm(state, "dissociation_fm")
    {
    }

    bool canPlaySound(juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<IllnessSound*>(sound) != nullptr;
    }

    void startNote(int midiNote, float velocity, juce::SynthesiserSound*, int midiChannel) override
    {
        noteFrequency = (float) juce::MidiMessage::getMidiNoteInHertz(midiNote);
        currentMidiChannel = juce::jlimit(1, 16, midiChannel);
        pitchBendSmoother.reset(getSampleRate(), 0.01);
        pitchBendSemitones = channelPitchBendValues[(size_t) (currentMidiChannel - 1)].load(std::memory_order_relaxed);
        pitchBendSmoother.setCurrentAndTargetValue(pitchBendSemitones);
        initializeSmoother(levelSmoother, level.get(), getSampleRate());
        initializeSmoother(detuneSmoother, detune.get(), getSampleRate());
        initializeSmoother(osc2LevelSmoother, osc2Level.get(), getSampleRate());
        initializeSmoother(balanceSmoother, balance.get(), getSampleRate());
        initializeSmoother(shapingSmoother, shaping.get(), getSampleRate());
        initializeSmoother(fmSmoother, fm.get(), getSampleRate());
        initializeSmoother(matrixPitchSmoother, matrixOscillatorModulation[0].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixBalanceSmoother, matrixOscillatorModulation[1].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixShapingSmoother, matrixOscillatorModulation[2].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixFmSmoother, matrixOscillatorModulation[3].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixRingModSmoother, matrixOscillatorModulation[4].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixWavefoldSmoother, matrixOscillatorModulation[5].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixRandomPitchSmoother, matrixOscillatorModulation[6].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixNonlinearDriveSmoother, matrixOscillatorModulation[7].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(matrixDissociationFmSmoother, matrixOscillatorModulation[8].load(std::memory_order_relaxed), getSampleRate());
        initializeSmoother(subSmoother, sub.get(), getSampleRate());
        initializeSmoother(noiseSmoother, noise.get(), getSampleRate());
        initializeSmoother(driftSmoother, drift.get(), getSampleRate());
        initializeSmoother(waveform1Smoother, waveform1.get(), getSampleRate());
        initializeSmoother(waveform2Smoother, waveform2.get(), getSampleRate());
        initializeSmoother(unisonCountSmoother, voices.get(), getSampleRate());
        initializeSmoother(curveSmoother, curve.get(), getSampleRate());
        initializeSmoother(ringModAmountSmoother, ringModAmount.get(), getSampleRate());
        initializeSmoother(ringModFrequencySmoother, ringModFrequency.get(), getSampleRate());
        initializeSmoother(wavefoldAmountSmoother, wavefoldAmount.get(), getSampleRate());
        initializeSmoother(randomPitchAmountSmoother, randomPitchAmount.get(), getSampleRate());
        initializeSmoother(nonlinearDriveSmoother, nonlinearDrive.get(), getSampleRate());
        initializeSmoother(dissociationFmSmoother, dissociationFm.get(), getSampleRate());
        randomPitchPhase = 0.0f;
        randomPitchOffsetSmoother.reset(getSampleRate(), 0.03);
        randomPitchOffsetSmoother.setCurrentAndTargetValue(0.0f);
        // Clear the per-voice DC blocker on every new note so old tails cannot leak
        // into a reused voice.
        dcBlockerInput = 0.0f;
        dcBlockerOutput = 0.0f;
        dcBlockerCoefficient = std::exp(-twoPi * 2.0f / (float) getSampleRate());
        ringModPhase = random.nextFloat();
        // Start PARANOIA on the first note sample instead of leaving it silent
        // until the first 4 Hz sample-and-hold tick (250 ms after note-on).
        const auto initialRandomPitchDepth = juce::jlimit(0.0f, 1.0f,
            randomPitchAmount.get()
            + matrixOscillatorModulation[6].load(std::memory_order_relaxed));
        randomPitchTarget = (random.nextFloat() * 2.0f - 1.0f)
                          * initialRandomPitchDepth * 12.0f;
        randomPitchOffsetSmoother.setTargetValue(randomPitchTarget);
        noteVelocity = velocity;
        for (auto& p : phase1) p = random.nextFloat();
        for (auto& p : phase2) p = random.nextFloat();
        subPhase = random.nextFloat();
        driftPhase = random.nextFloat() * twoPi;
        envelope.setSampleRate(getSampleRate());
        updateEnvelope();
        envelope.noteOn();
    }

    void stopNote(float, bool allowTailOff) override
    {
        if (allowTailOff)
            envelope.noteOff();
        else
        {
            envelope.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved(int newPitchWheelValue) override
    {
        // MIDI pitch wheel is 14-bit: 0..16383, with 8192 as the centre.
        // Standard two-semitone bend range; no parameter IDs or automation are changed.
        const auto normalized = ((float) newPitchWheelValue - 8192.0f) / 8192.0f;
        pitchBendSemitones = juce::jlimit(-2.0f, 2.0f, normalized * 2.0f);
        channelPitchBendValues[(size_t) (juce::jlimit(1, 16, currentMidiChannel) - 1)].store(
            pitchBendSemitones, std::memory_order_relaxed);
        pitchBendSmoother.setTargetValue(pitchBendSemitones);
    }

    void controllerMoved(int, int) override {}

    void renderNextBlock(juce::AudioBuffer<float>& output, int startSample, int numSamples) override
    {
        if (!isVoiceActive())
            return;

        // Recalculate the blocker coefficient per render call so changing the host
        // sample rate while a voice is active cannot leave stale filter tuning.
        dcBlockerCoefficient = std::exp(-twoPi * 2.0f / (float) getSampleRate());
        updateEnvelope();
        const auto targetCount = juce::jlimit(1.0f, (float) maxUnisonVoices, voices.get());
        unisonCountSmoother.setTargetValue(targetCount);
        curveSmoother.setTargetValue(curve.get());
        waveform1Smoother.setTargetValue(waveform1.get());
        waveform2Smoother.setTargetValue(waveform2.get());
        levelSmoother.setTargetValue(level.get());
        detuneSmoother.setTargetValue(detune.get());
        osc2LevelSmoother.setTargetValue(osc2Level.get());
        balanceSmoother.setTargetValue(balance.get());
        shapingSmoother.setTargetValue(shaping.get());
        fmSmoother.setTargetValue(fm.get());
        subSmoother.setTargetValue(sub.get());
        noiseSmoother.setTargetValue(noise.get());
        driftSmoother.setTargetValue(drift.get());
        ringModAmountSmoother.setTargetValue(ringModAmount.get());
        ringModFrequencySmoother.setTargetValue(ringModFrequency.get());
        wavefoldAmountSmoother.setTargetValue(wavefoldAmount.get());
        randomPitchAmountSmoother.setTargetValue(randomPitchAmount.get());
        nonlinearDriveSmoother.setTargetValue(nonlinearDrive.get());
        dissociationFmSmoother.setTargetValue(dissociationFm.get());
        matrixPitchSmoother.setTargetValue(matrixOscillatorModulation[0].load(std::memory_order_relaxed));
        matrixBalanceSmoother.setTargetValue(matrixOscillatorModulation[1].load(std::memory_order_relaxed));
        matrixShapingSmoother.setTargetValue(matrixOscillatorModulation[2].load(std::memory_order_relaxed));
        matrixFmSmoother.setTargetValue(matrixOscillatorModulation[3].load(std::memory_order_relaxed));
        matrixRingModSmoother.setTargetValue(matrixOscillatorModulation[4].load(std::memory_order_relaxed));
        matrixWavefoldSmoother.setTargetValue(matrixOscillatorModulation[5].load(std::memory_order_relaxed));
        matrixRandomPitchSmoother.setTargetValue(matrixOscillatorModulation[6].load(std::memory_order_relaxed));
        matrixNonlinearDriveSmoother.setTargetValue(matrixOscillatorModulation[7].load(std::memory_order_relaxed));
        matrixDissociationFmSmoother.setTargetValue(matrixOscillatorModulation[8].load(std::memory_order_relaxed));

        for (int i = 0; i < numSamples; ++i)
        {
            // Keep analog drift speed consistent at every host sample rate (0.25 Hz).
            driftPhase += (twoPi * 0.25f) / (float) getSampleRate();
            if (driftPhase >= twoPi) driftPhase -= twoPi;
            const auto driftAmount = driftSmoother.getNextValue();
            const auto cents = detuneSmoother.getNextValue();
            const auto osc2Gain = osc2LevelSmoother.getNextValue();
            const auto mix = juce::jlimit(0.0f, 1.0f, balanceSmoother.getNextValue() + matrixBalanceSmoother.getNextValue());
            const auto shape = juce::jlimit(0.0f, 1.0f, shapingSmoother.getNextValue() + matrixShapingSmoother.getNextValue());
            const auto fmAmount = juce::jlimit(0.0f, 1.0f, fmSmoother.getNextValue() + matrixFmSmoother.getNextValue());
            const auto subGain = subSmoother.getNextValue();
            const auto noiseGain = noiseSmoother.getNextValue();
            const auto master = levelSmoother.getNextValue();
            const auto waveA = waveform1Smoother.getNextValue();
            const auto waveB = waveform2Smoother.getNextValue();
            const auto count = juce::jlimit(1.0f, (float) maxUnisonVoices, unisonCountSmoother.getNextValue());
            const auto pitchDrift = 1.0f + std::sin(driftPhase) * driftAmount * 0.0015f;
            const auto bend = pitchBendSmoother.getNextValue();
            const auto randomPitchDepth = juce::jlimit(0.0f, 1.0f,
                randomPitchAmountSmoother.getNextValue() + matrixRandomPitchSmoother.getNextValue());
            randomPitchPhase += 4.0f / (float) getSampleRate();
            if (randomPitchPhase >= 1.0f)
            {
                randomPitchPhase -= 1.0f;
                // PARANOIA spans a full octave in either direction at maximum depth.
                // Keep the random target bounded and glide between steps to avoid zipper noise.
                randomPitchTarget = (random.nextFloat() * 2.0f - 1.0f)
                                  * randomPitchDepth * 12.0f;
                randomPitchOffsetSmoother.setTargetValue(randomPitchTarget);
            }
            const auto randomPitch = randomPitchOffsetSmoother.getNextValue();
            const auto matrixPitch = matrixPitchSmoother.getNextValue();
            const auto bentNoteFrequency = noteFrequency * std::pow(2.0f, (bend + randomPitch + matrixPitch) / 12.0f);
            float sumA = 0.0f;
            float sumB = 0.0f;
            float subSample = 0.0f;
            // Consume this smoother once per audio sample, not once per unison layer.
            const auto dissociationAmount = juce::jlimit(0.0f, 1.0f,
                dissociationFmSmoother.getNextValue() + matrixDissociationFmSmoother.getNextValue());

            float unisonWeightPower = 0.0f;
            for (int u = 0; u < maxUnisonVoices; ++u)
            {
                // Fractional voice weights fade each unison layer smoothly in/out.
                const auto voiceWeight = juce::jlimit(0.0f, 1.0f, count - (float) u);
                // Layer positions are fixed; changing MOANS only fades layers, not their tuning.
                const auto position = unisonPositions[(size_t) u];
                const auto spread = std::pow(2.0f, (position * cents * 0.01f) / 12.0f);
                const auto baseFrequency = juce::jlimit(5.0f, (float) getSampleRate() * 0.44f,
                                                         bentNoteFrequency * pitchDrift * spread);
                const auto incA = juce::jlimit(0.000001f, 0.45f, baseFrequency / (float) getSampleRate());
                const auto incB = juce::jlimit(0.000001f, 0.45f, baseFrequency * 1.003f / (float) getSampleRate());
                const auto waveBLower = juce::jlimit(0, 6, (int) std::floor(waveB));
                const auto waveBUpper = juce::jmin(6, waveBLower + 1);
                const auto waveBMix = juce::jlimit(0.0f, 1.0f, waveB - (float) waveBLower);
                if (voiceWeight > 0.0f)
                {
                    // Render only active unison layers. In the common one-voice
                    // setting this avoids seven silent layers of oscillator work.
                    const auto modulatorLower = renderWave(waveBLower, phase2[(size_t) u], incB);
                    const auto modulator = waveBMix > 0.000001f
                        ? modulatorLower + (renderWave(waveBUpper, phase2[(size_t) u], incB) - modulatorLower) * waveBMix
                        : modulatorLower;
                    const auto modulatedPhase = phase1[(size_t) u]
                        + modulator * (fmAmount * 0.12f + dissociationAmount * 0.3f);
                    const auto waveALower = juce::jlimit(0, 6, (int) std::floor(waveA));
                    const auto waveAUpper = juce::jmin(6, waveALower + 1);
                    const auto waveAMix = juce::jlimit(0.0f, 1.0f, waveA - (float) waveALower);
                    const auto oscALower = renderWave(waveALower, modulatedPhase, incA);
                    const auto oscillator = waveAMix > 0.000001f
                        ? oscALower + (renderWave(waveAUpper, modulatedPhase, incA) - oscALower) * waveAMix
                        : oscALower;
                    sumA += oscillator * voiceWeight;
                    sumB += modulator * voiceWeight;
                    unisonWeightPower += voiceWeight * voiceWeight;
                    if (u == 0)
                        subSample = std::sin(twoPi * subPhase);
                }
                // Advance every layer, including faded-out ones, to avoid stale phase on re-entry.
                phase1[(size_t) u] += incA;
                phase2[(size_t) u] += incB;
                if (phase1[(size_t) u] >= 1.0f) phase1[(size_t) u] -= 1.0f;
                if (phase2[(size_t) u] >= 1.0f) phase2[(size_t) u] -= 1.0f;
            }

            // Equal-power normalization prevents level jumps while layers fade.
            const auto norm = 1.0f / std::sqrt(juce::jmax(1.0f, unisonWeightPower));

            // Keep the sub oscillator independent of the main oscillator phase.
            // Its octave relationship follows the played note while preserving its own phase.
            const auto subFrequency = juce::jlimit(5.0f, (float) getSampleRate() * 0.22f,
                                                    bentNoteFrequency * pitchDrift * 0.5f);
            subPhase += subFrequency / (float) getSampleRate();
            if (subPhase >= 1.0f) subPhase -= 1.0f;

            auto signal = sumA * norm * (1.0f - mix) + sumB * norm * osc2Gain * mix;
            signal += subSample * subGain;
            signal += (random.nextFloat() * 2.0f - 1.0f) * noiseGain;

            // PSYCHOSIS ENGINE: independent ring-modulator with smoothed controls.
            const auto ringAmount = juce::jlimit(0.0f, 1.0f,
                ringModAmountSmoother.getNextValue() + matrixRingModSmoother.getNextValue());
            const auto ringFrequency = ringModFrequencySmoother.getNextValue();
            ringModPhase += ringFrequency / (float) getSampleRate();
            if (ringModPhase >= 1.0f) ringModPhase -= std::floor(ringModPhase);
            if (ringAmount > 0.0001f)
            {
                const auto ringCarrier = std::sin(twoPi * ringModPhase);
                const auto ringSignal = signal * ringCarrier;
                signal += (ringSignal - signal) * ringAmount;
            }

            // Wavefolding adds harmonics while remaining exactly neutral at zero.
            const auto foldAmount = juce::jlimit(0.0f, 1.0f,
                wavefoldAmountSmoother.getNextValue() + matrixWavefoldSmoother.getNextValue());
            if (foldAmount > 0.0001f)
            {
                const auto folded = std::asin(std::sin(signal * (1.0f + foldAmount * 20.0f)))
                                  * (2.0f / juce::MathConstants<float>::pi);
                signal += (folded - signal) * foldAmount;
            }

            // DEGENERATION: normalized arctangent saturation, blended from a clean state.
            const auto nonlinearAmount = juce::jlimit(0.0f, 1.0f,
                nonlinearDriveSmoother.getNextValue() + matrixNonlinearDriveSmoother.getNextValue());
            if (nonlinearAmount > 0.0001f)
            {
                const auto drive = 1.0f + nonlinearAmount * 24.0f;
                const auto saturated = std::atan(signal * drive) / std::atan(drive);
                signal += (saturated - signal) * nonlinearAmount;
            }

            // MALFORMATION is neutral at zero: do not silently saturate the clean oscillator.
            if (shape > 0.0001f)
            {
                const auto shapedSignal = std::tanh(signal * 15.0f) / std::tanh(15.0f);
                signal += (shapedSignal - signal) * shape;
            }
            // A gentle per-voice DC blocker removes offset introduced by asymmetric
            // wavefolding and saturation without materially thinning sub-bass content.
            // Sanitize the input before storing filter history: otherwise a single
            // non-finite sample could poison the blocker state for the rest of the note.
            const auto finiteSignal = std::isfinite(signal) ? signal : 0.0f;
            const auto dcBlocked = finiteSignal - dcBlockerInput
                                 + dcBlockerCoefficient * dcBlockerOutput;
            dcBlockerInput = finiteSignal;
            dcBlockerOutput = std::isfinite(dcBlocked) ? dcBlocked : 0.0f;
            signal = dcBlockerOutput;

            const auto envelopeValue = envelope.getNextSample();
            // TRAUMA bends both the attack and release contour without changing ADSR timing.
            const auto curveValue = juce::jlimit(0.0f, 1.0f, curveSmoother.getNextValue());
            const auto curveExponent = std::pow(4.0f, 0.5f - curveValue);
            signal *= std::pow(juce::jlimit(0.0f, 1.0f, envelopeValue), curveExponent)
                    * noteVelocity * master * 0.22f;

            // Final per-voice guard: keep invalid parameter/envelope states from
            // contaminating the host buffer even after the DC-blocker stage.
            if (!std::isfinite(signal))
            {
                signal = 0.0f;
                dcBlockerInput = 0.0f;
                dcBlockerOutput = 0.0f;
            }

            for (int channel = 0; channel < output.getNumChannels(); ++channel)
                output.addSample(channel, startSample + i, signal);
        }

        if (!envelope.isActive())
            clearCurrentNote();
    }

private:
    struct Parameter
    {
        Parameter(juce::AudioProcessorValueTreeState& state, const juce::String& id)
            : value(state.getRawParameterValue(id)) {}
        float get() const noexcept { return value != nullptr ? value->load(std::memory_order_relaxed) : 0.0f; }
        std::atomic<float>* value = nullptr;
    };

    static void initializeSmoother(juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>& smoother,
                                   float initialValue, double sampleRate)
    {
        smoother.reset(sampleRate, 0.01);
        smoother.setCurrentAndTargetValue(initialValue);
    }

    void updateEnvelope()
    {
        juce::ADSR::Parameters p;
        p.attack = juce::jlimit(0.001f, 5.0f, attack.get());
        p.decay = juce::jlimit(0.001f, 5.0f, decay.get());
        p.sustain = juce::jlimit(0.0f, 1.0f, sustain.get());
        p.release = juce::jlimit(0.001f, 10.0f, release.get());
        envelope.setParameters(p);
    }

    std::array<std::atomic<float>, 16>& channelPitchBendValues;
    std::array<std::atomic<float>, 9>& matrixOscillatorModulation;
    int currentMidiChannel = 1;
    Parameter level, voices, detune, waveform1, waveform2, osc2Level, balance;
    Parameter shaping, fm, sub, noise, drift, attack, decay, sustain, release, curve;
    Parameter ringModAmount, ringModFrequency, wavefoldAmount, randomPitchAmount, nonlinearDrive, dissociationFm;
    juce::ADSR envelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> levelSmoother, detuneSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> osc2LevelSmoother, balanceSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> shapingSmoother, fmSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixPitchSmoother, matrixBalanceSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixShapingSmoother, matrixFmSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixRingModSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixWavefoldSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixRandomPitchSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixNonlinearDriveSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matrixDissociationFmSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> subSmoother, noiseSmoother, driftSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> waveform1Smoother, waveform2Smoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> unisonCountSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> curveSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ringModAmountSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ringModFrequencySmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> wavefoldAmountSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> randomPitchAmountSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> nonlinearDriveSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> dissociationFmSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> randomPitchOffsetSmoother;
    juce::Random random;
    std::array<float, maxUnisonVoices> phase1 {};
    std::array<float, maxUnisonVoices> phase2 {};
    float noteFrequency = 110.0f;
    float noteVelocity = 0.0f;
    float pitchBendSemitones = 0.0f;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> pitchBendSmoother;
    float driftPhase = 0.0f;
    float subPhase = 0.0f;
    float ringModPhase = 0.0f;
    float randomPitchPhase = 0.0f;
    float randomPitchTarget = 0.0f;
    float dcBlockerInput = 0.0f;
    float dcBlockerOutput = 0.0f;
    float dcBlockerCoefficient = 0.0f;
};
}

bool IllnessAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // ILLNESS is an instrument with no input bus; accept the common mono and stereo
    // output layouts so hosts can instantiate it on either kind of track.
    if (layouts.inputBuses.size() != 0)
        return false;

    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
}

IllnessAudioProcessor::IllnessAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "ILLNESS_STATE", createParameterLayout()),
      synthesiser(channelPitchBendSemitones)
{
    synthesiser.clearVoices();
    // Keep MIDI note and controller events sample-accurate instead of JUCE's default 32-sample subdivision.
    synthesiser.setMinimumRenderingSubdivisionSize(1, true);
    for (auto& bend : channelPitchBendSemitones)
        bend.store(0.0f, std::memory_order_relaxed);
    for (int i = 0; i < 16; ++i)
        synthesiser.addVoice(new FleshVoice(parameters, channelPitchBendSemitones, matrixOscillatorModulation));
    synthesiser.addSound(new IllnessSound());
}

juce::AudioProcessorValueTreeState::ParameterLayout IllnessAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const auto addFloat = [&p](const String& id, const String& name, NormalisableRange<float> range, float value)
    {
        // Display units are metadata only: parameter IDs, raw DSP values, ranges,
        // defaults and normalized host automation values remain unchanged.
        String unit;
        if (id == "filter_cutoff" || id == "filter_fm_rate"
            || id == "ring_mod_frequency" || id == "chorus_rate"
            || id == "lfo1_rate" || id == "lfo2_rate")
            unit = "Hz";
        else if (id == "amp_attack" || id == "amp_decay" || id == "amp_release"
                 || id == "filter_attack" || id == "filter_decay" || id == "filter_release"
                 || id == "lfo1_delay" || id == "lfo2_delay")
            unit = "s";
        else if (id == "reverb_predelay" || id == "delay_time"
                 || id == "compressor_attack" || id == "compressor_release")
            unit = "ms";
        else if (id == "unison_detune")
            unit = "cents";
        else if (id == "unison_voices" || id == "chorus_voices")
            unit = "voices";
        else if (id == "lfo1_phase" || id == "lfo2_phase")
            unit = "deg";
        else if (id == "compressor_threshold" || id == "compressor_makeup")
            unit = "dB";
        else if (id == "compressor_ratio")
            unit = ":1";
        else if (id == "master_limiter")
            unit = "On/Off";
        else if (id == "illness_level" || id == "osc2_level" || id == "osc_balance"
                 || id == "wave_shaping" || id == "fm_amount" || id == "sub_level"
                 || id == "noise_level" || id == "analog_drift" || id == "filter_resonance"
                 || id == "filter_drive" || id == "filter_env_depth" || id == "filter_fm_amount"
                 || id == "filter_mode_blend" || id == "filter_self_osc" || id == "amp_sustain"
                 || id == "trauma_curve" || id == "ring_mod_amount" || id == "wavefold_amount"
                 || id == "random_pitch_amount" || id == "nonlinear_drive" || id == "dissociation_fm"
                 || id == "reverb_room_size" || id == "reverb_decay" || id == "reverb_damping"
                 || id == "reverb_wet" || id == "delay_feedback" || id == "delay_width"
                 || id == "delay_tone" || id == "delay_wet" || id == "distortion_drive"
                 || id == "distortion_tone" || id == "distortion_compression" || id == "distortion_wet"
                 || id == "chorus_depth" || id == "chorus_width" || id == "chorus_wet"
                 || id == "filter_sustain" || id == "final_fx_wet" || id == "final_saturation"
                 || id == "final_soft_clip" || id == "master_output"
                 || id == "lfo1_amount" || id == "lfo1_randomness" || id == "lfo1_shape"
                 || id == "lfo2_amount" || id == "lfo2_randomness" || id == "lfo2_shape"
                  || id.startsWith("matrix") && id.endsWith("_depth"))
            unit = "%";

        auto attributes = AudioParameterFloatAttributes().withLabel(unit);
        if (unit == "On/Off")
        {
            attributes = attributes
                .withStringFromValueFunction([](float parameterValue, int)
                {
                    return parameterValue >= 0.5f ? String("ON") : String("OFF");
                })
                .withValueFromStringFunction([](const String& text)
                {
                    const auto value = text.trim().toUpperCase();
                    return value == "ON" ? 1.0f : (value == "OFF" ? 0.0f : text.getFloatValue());
                });
        }
        else if (unit == ":1")
        {
            attributes = attributes
                .withStringFromValueFunction([](float parameterValue, int)
                {
                    return String(parameterValue, 1);
                })
                .withValueFromStringFunction([](const String& text)
                {
                    return text.getFloatValue();
                });
        }
        else if (unit == "%")
        {
            attributes = attributes
                .withStringFromValueFunction([](float parameterValue, int)
                {
                    return String(roundToInt(parameterValue * 100.0f));
                })
                .withValueFromStringFunction([](const String& text)
                {
                    return jlimit(0.0f, 1.0f, text.getFloatValue() * 0.01f);
                });
        }

        p.push_back(std::make_unique<AudioParameterFloat>(
            ParameterID { id, 1 }, name, range, value, attributes));
    };

    // FLESH GENERATOR — stable parameter IDs preserve existing project automation.
    addFloat("illness_level", "ILLNESS", { 0.0f, 1.0f }, 0.7f);
    addFloat("unison_voices", "MOANS", { 1.0f, 8.0f, 1.0f }, 1.0f);
    addFloat("unison_detune", "TEARFULNESS", { 0.0f, 50.0f }, 8.0f);
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "waveform", 1 }, "NIGHTMARE",
        StringArray { "Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant" }, 1));
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "waveform2", 1 }, "SECOND FLESH",
        StringArray { "Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant" }, 0));
    addFloat("osc2_level", "SECOND OSCILLATOR", { 0.0f, 1.0f }, 0.35f);
    addFloat("osc_balance", "POSSESSION", { 0.0f, 1.0f }, 0.5f);
    addFloat("wave_shaping", "MALFORMATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("fm_amount", "MUTILATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("sub_level", "PARASITE", { 0.0f, 1.0f }, 0.0f);
    addFloat("noise_level", "ABYSS", { 0.0f, 1.0f }, 0.0f);
    addFloat("analog_drift", "INSTABILITY", { 0.0f, 1.0f }, 0.05f);

    // Later-stage controls remain available with their original IDs and defaults.
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "filter_type", 1 }, "STRANGULATION",
        StringArray { "Low-pass", "High-pass", "Band-pass", "Notch" }, 0));
    addFloat("filter_cutoff", "GAS", { 20.0f, 20000.0f, 0.0f, 0.35f }, 12000.0f);
    addFloat("filter_resonance", "HALLUCINATION", { 0.1f, 1.0f }, 0.2f);
    addFloat("filter_drive", "SUFFOCATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("filter_env_depth", "CHOKING", { 0.0f, 1.0f }, 0.0f);
    addFloat("filter_fm_amount", "PRESSURE", { 0.0f, 1.0f }, 0.0f);
    addFloat("filter_fm_rate", "FILTER FM RATE", { 0.05f, 20.0f }, 0.5f);
    addFloat("filter_mode_blend", "OBSTRUCTION", { 0.0f, 1.0f }, 1.0f);
    addFloat("filter_self_osc", "AGGRESSION", { 0.0f, 1.0f }, 0.0f);
    addFloat("amp_attack", "PANIC", { 0.001f, 5.0f }, 0.01f);
    addFloat("amp_decay", "DECAY OF FLESH", { 0.001f, 5.0f }, 0.4f);
    addFloat("amp_sustain", "DESPAIR", { 0.0f, 1.0f }, 0.7f);
    addFloat("amp_release", "DEATH WISH", { 0.001f, 10.0f }, 0.6f);
    addFloat("trauma_curve", "TRAUMA", { 0.0f, 1.0f }, 0.5f);

    // PSYCHOSIS ENGINE — distinct from the oscillator's existing MUTILATION FM.
    addFloat("ring_mod_amount", "MADNESS", { 0.0f, 1.0f }, 0.0f);
    addFloat("ring_mod_frequency", "DELIRIUM", { 0.1f, 2000.0f, 0.0f, 0.35f }, 80.0f);
    addFloat("wavefold_amount", "DISTORTED REALITY", { 0.0f, 1.0f }, 0.0f);
    addFloat("random_pitch_amount", "PARANOIA", { 0.0f, 1.0f }, 0.0f);
    addFloat("nonlinear_drive", "DEGENERATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("dissociation_fm", "DISSOCIATION", { 0.0f, 1.0f }, 0.0f);

    // AFTERMATH — time, space, and dynamics effects. Neutral defaults preserve the dry synth.
    addFloat("reverb_room_size", "HAUNTING", { 0.0f, 1.0f }, 0.5f);
    addFloat("reverb_decay", "ETERNITY", { 0.1f, 0.99f }, 0.5f);
    addFloat("reverb_damping", "COLDNESS", { 0.0f, 1.0f }, 0.5f);
    addFloat("reverb_predelay", "DISTANCE", { 0.0f, 250.0f }, 0.0f);
    addFloat("reverb_wet", "GHOSTS", { 0.0f, 1.0f }, 0.0f);
    addFloat("delay_feedback", "REPETITION", { 0.0f, 0.95f }, 0.0f);
    addFloat("delay_time", "AFTERLIFE", { 1.0f, 2000.0f }, 375.0f);
    addFloat("delay_width", "CONFUSION", { 0.0f, 1.0f }, 0.5f);
    addFloat("delay_tone", "DECAYING", { 0.0f, 1.0f }, 0.7f);
    addFloat("delay_wet", "HAUNTED", { 0.0f, 1.0f }, 0.0f);
    addFloat("distortion_drive", "BRUTALITY", { 0.0f, 1.0f }, 0.0f);
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "distortion_type", 1 }, "DESTRUCTION",
        StringArray { "Soft Clip", "Hard Clip", "Fold", "Asymmetric" }, 0));
    addFloat("distortion_tone", "ROTTEN", { 0.0f, 1.0f }, 0.5f);
    addFloat("distortion_compression", "COLLAPSE", { 0.0f, 1.0f }, 0.0f);
    addFloat("distortion_wet", "CONTAMINATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("chorus_depth", "MUTATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("chorus_rate", "SHIVER", { 0.05f, 8.0f }, 0.8f);
    addFloat("chorus_voices", "MULTIPLICATION", { 1.0f, 8.0f, 1.0f }, 2.0f);
    addFloat("chorus_width", "DISPLACEMENT", { 0.0f, 1.0f }, 0.5f);
    addFloat("chorus_wet", "DISTORTION OF SELF", { 0.0f, 1.0f }, 0.0f);
    addFloat("compressor_threshold", "CRUSH", { -60.0f, 0.0f }, 0.0f);
    addFloat("compressor_ratio", "SUFFOCATION", { 1.0f, 20.0f }, 1.0f);
    addFloat("compressor_attack", "COLLAPSED", { 0.1f, 100.0f }, 10.0f);
    addFloat("compressor_release", "RECOVERY", { 10.0f, 1000.0f }, 100.0f);
    addFloat("compressor_makeup", "PULSE", { 0.0f, 24.0f }, 0.0f);

    // Independent FILTER envelope; kept separate from the amplifier ADSR.
    addFloat("filter_attack", "FILTER PANIC", { 0.001f, 5.0f }, 0.02f);
    addFloat("filter_decay", "FILTER DECAY", { 0.001f, 5.0f }, 0.5f);
    addFloat("filter_sustain", "FILTER SUSTAIN", { 0.0f, 1.0f }, 0.0f);
    addFloat("filter_release", "FILTER RELEASE", { 0.001f, 10.0f }, 0.4f);
    // NERVOUS SYSTEM — two independently clocked modulation generators.
    const StringArray lfoWaveforms { "Sine", "Triangle", "Saw", "Square", "Sample & Hold" };
    const StringArray lfoSyncModes { "Free", "1/1", "1/2", "1/4", "1/8", "1/16" };
    for (int lfo = 1; lfo <= 2; ++lfo)
    {
        const auto suffix = String(lfo);
        addFloat("lfo" + suffix + "_rate", "TREMORS " + suffix, { 0.01f, 20.0f, 0.0f, 0.35f }, lfo == 1 ? 0.5f : 2.0f);
        addFloat("lfo" + suffix + "_amount", "AGONY " + suffix, { 0.0f, 1.0f }, 0.0f);
        addFloat("lfo" + suffix + "_randomness", "SEIZURE " + suffix, { 0.0f, 1.0f }, 0.0f);
        p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "lfo" + suffix + "_waveform", 1 },
            "CONVULSION " + suffix, lfoWaveforms, 0));
        addFloat("lfo" + suffix + "_shape", "SPASM " + suffix, { 0.0f, 1.0f }, 0.0f);
        addFloat("lfo" + suffix + "_delay", "RELAPSE " + suffix, { 0.0f, 10.0f }, 0.0f);
        p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "lfo" + suffix + "_sync", 1 },
            "CONTAGION " + suffix, lfoSyncModes, 0));
        addFloat("lfo" + suffix + "_phase", "DISORDER " + suffix, { 0.0f, 360.0f }, 0.0f);
    }

    // MODULATION MATRIX — eight freely assignable, bipolar routes.
    const StringArray matrixSources { "Off", "LFO 1", "LFO 2", "AMP ENV", "FILTER ENV", "PARANOIA", "INSTABILITY" };
    const StringArray matrixDestinations { "Off", "GAS / Cutoff", "HALLUCINATION / Resonance",
        "SUFFOCATION / Filter Drive", "CHOKING / Filter Env", "PRESSURE / Filter FM",
        "OBSTRUCTION / Mode Blend", "AGGRESSION / Self Osc", "REPETITION / Delay Feedback",
        "HAUNTED / Delay Wet", "BRUTALITY / Distortion Drive", "CONTAMINATION / Distortion Wet",
        "FLESH / Pitch (±24 semitones)", "POSSESSION / Osc Balance",
        "MALFORMATION / Wave Shape", "MUTILATION / Oscillator FM",
        "MADNESS / Ring Mod", "DISTORTED REALITY / Wavefold", "PARANOIA / Random Pitch",
        "DEGENERATION / Nonlinear Drive", "DISSOCIATION / FM" };
    for (int slot = 1; slot <= 8; ++slot)
    {
        const auto suffix = String(slot);
        const auto sourceDefault = slot == 1 ? 1 : (slot == 2 ? 2 : 0);
        const auto destinationDefault = slot == 1 ? 1 : (slot == 2 ? 2 : 0);
        p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "matrix" + suffix + "_source", 1 },
            "MATRIX " + suffix + " SOURCE", matrixSources, sourceDefault));
        p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "matrix" + suffix + "_destination", 1 },
            "MATRIX " + suffix + " DESTINATION", matrixDestinations, destinationDefault));
        addFloat("matrix" + suffix + "_depth", "MATRIX " + suffix + " DEPTH", { -1.0f, 1.0f }, slot <= 2 ? 1.0f : 0.0f);
    }

    // FINAL DECAY — global post-effects output stage.
    addFloat("final_fx_wet", "VOID", { 0.0f, 1.0f }, 1.0f);
    addFloat("final_saturation", "DREADFULNESS", { 0.0f, 1.0f }, 0.0f);
    addFloat("final_soft_clip", "COLLAPSE", { 0.0f, 1.0f }, 0.0f);
    addFloat("master_output", "DEVOUR", { 0.0f, 1.0f }, 0.8f);
    addFloat("master_limiter", "DEATH", { 0.0f, 1.0f, 1.0f }, 1.0f);
    return { p.begin(), p.end() };
}

void IllnessAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    distortionTypeParam = parameters.getRawParameterValue("distortion_type");
    currentSampleRate = sampleRate;
    hostBpmSmoother.reset(sampleRate, 0.02);
    lastKnownHostBpm = 120.0f;
    hostBpmSmoother.setCurrentAndTargetValue(lastKnownHostBpm);
    synthesiser.setCurrentPlaybackSampleRate(sampleRate);
    filterCutoffSmoother.reset(sampleRate, 0.02);
    filterResonanceSmoother.reset(sampleRate, 0.02);
    filterDriveSmoother.reset(sampleRate, 0.02);
    masterOutputSmoother.reset(sampleRate, 0.02);
    filterModeSmoother.reset(sampleRate, 0.01);
    filterEnvDepthSmoother.reset(sampleRate, 0.02);
    filterFmAmountSmoother.reset(sampleRate, 0.02);
    filterFmRateSmoother.reset(sampleRate, 0.02);
    filterModeBlendSmoother.reset(sampleRate, 0.02);
    filterAggressionSmoother.reset(sampleRate, 0.02);
    envelopeCurveSmoother.reset(sampleRate, 0.02);
    filterEnvelope.setSampleRate(sampleRate);
    matrixAmpEnvelope.setSampleRate(sampleRate);
    juce::ADSR::Parameters initialAmpEnvelope;
    initialAmpEnvelope.attack = parameters.getRawParameterValue("amp_attack")->load();
    initialAmpEnvelope.decay = parameters.getRawParameterValue("amp_decay")->load();
    initialAmpEnvelope.sustain = parameters.getRawParameterValue("amp_sustain")->load();
    initialAmpEnvelope.release = parameters.getRawParameterValue("amp_release")->load();
    matrixAmpEnvelope.setParameters(initialAmpEnvelope);
    matrixAmpEnvelope.reset();
    juce::ADSR::Parameters initialFilterEnvelope;
    initialFilterEnvelope.attack = parameters.getRawParameterValue("filter_attack")->load();
    initialFilterEnvelope.decay = parameters.getRawParameterValue("filter_decay")->load();
    initialFilterEnvelope.sustain = parameters.getRawParameterValue("filter_sustain")->load();
    initialFilterEnvelope.release = parameters.getRawParameterValue("filter_release")->load();
    filterEnvelope.setParameters(initialFilterEnvelope);
    filterEnvelope.reset();
    heldMidiNotes = {};
    sustainedMidiNotes = {};
    sustainPedalDown = {};
    activeMidiNoteCount = 0;
    filterFmPhase = 0.0f;
    for (auto& modulation : matrixOscillatorModulation)
        modulation.store(0.0f, std::memory_order_relaxed);
    matrixRandomPhase = 0.0f;
    matrixInstabilityPhase = 0.0f;
    for (auto& randomValue : matrixRandomValues)
        randomValue = lfoRandom.nextFloat() * 2.0f - 1.0f;
    for (int slot = 0; slot < 8; ++slot)
    {
        const auto suffix = juce::String(slot + 1);
        matrixSourceParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_source");
        matrixDestinationParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_destination");
        matrixDepthParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_depth");
        matrixDepthSmoothers[(size_t) slot].reset(sampleRate, 0.02);
        matrixDepthSmoothers[(size_t) slot].setCurrentAndTargetValue(
            matrixDepthParams[(size_t) slot]->load(std::memory_order_relaxed));
        matrixSourceSmoothers[(size_t) slot].reset(sampleRate, 0.02);
        matrixSourceSmoothers[(size_t) slot].setCurrentAndTargetValue(0.0f);
        const auto initialDestination = (int) matrixDestinationParams[(size_t) slot]->load(std::memory_order_relaxed);
        matrixActiveDestinations[(size_t) slot] = initialDestination;
        matrixPreviousDestinations[(size_t) slot] = initialDestination;
        matrixQueuedDestinations[(size_t) slot] = initialDestination;
        matrixDestinationFades[(size_t) slot].reset(sampleRate, 0.02);
        matrixDestinationFades[(size_t) slot].setCurrentAndTargetValue(1.0f);
    }
    for (int lfo = 0; lfo < 2; ++lfo)
    {
        const auto suffix = juce::String(lfo + 1);
        lfoPhase[(size_t) lfo] = 0.0f;
        lfoDelayElapsed[(size_t) lfo] = 0.0f;
        lfoRandomValue[(size_t) lfo] = lfoRandom.nextFloat() * 2.0f - 1.0f;
        lfoRateSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoSyncSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoSyncSmoothers[(size_t) lfo].setCurrentAndTargetValue(juce::jlimit(0.0f, 5.0f,
            parameters.getRawParameterValue("lfo" + suffix + "_sync")->load()));
        lfoWaveformSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoWaveformSmoothers[(size_t) lfo].setCurrentAndTargetValue(
            juce::jlimit(0.0f, 4.0f,
                parameters.getRawParameterValue("lfo" + suffix + "_waveform")->load()));
        lfoAmountSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoRandomnessSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoShapeSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoDelaySmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoPhaseSmoothers[(size_t) lfo].reset(sampleRate, 0.02);
        lfoRateSmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_rate")->load());
        lfoAmountSmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_amount")->load());
        lfoRandomnessSmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_randomness")->load());
        lfoShapeSmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_shape")->load());
        lfoDelaySmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_delay")->load());
        lfoPhaseSmoothers[(size_t) lfo].setCurrentAndTargetValue(parameters.getRawParameterValue("lfo" + suffix + "_phase")->load());
    }
    // Initialize from the current APVTS state, including restored project values.
    filterCutoffSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("filter_cutoff")->load());
    filterResonanceSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("filter_resonance")->load());
    filterDriveSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("filter_drive")->load());
    masterOutputSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("master_output")->load());
    const auto initialMode = parameters.getRawParameterValue("filter_type")->load();
    filterModeSmoother.setCurrentAndTargetValue(initialMode);
    filterEnvDepthSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("filter_env_depth")->load());
    filterFmAmountSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("filter_fm_amount")->load());
    filterFmRateSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("filter_fm_rate")->load());
    filterModeBlendSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("filter_mode_blend")->load());
    filterAggressionSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("filter_self_osc")->load());
    envelopeCurveSmoother.setCurrentAndTargetValue(parameters.getRawParameterValue("trauma_curve")->load());
    // Prepare AFTERMATH processors off the audio thread; delay memory is preallocated.
    // Preallocate generously for hosts that deliver variable or unusually large blocks.
    // The audio callback must never resize scratch buffers or allocate memory.
    const auto fxBufferSize = juce::jmax(65536, samplesPerBlock);
    const juce::dsp::ProcessSpec fxSpec { sampleRate, (juce::uint32) fxBufferSize,
        (juce::uint32) getTotalNumOutputChannels() };
    aftermathReverb.setSampleRate(sampleRate);
    aftermathReverb.reset();
    for (auto& chorusVoice : aftermathChorusVoices)
    {
        chorusVoice.prepare(fxSpec);
        chorusVoice.reset();
    }
    aftermathChorusScratch.setSize(getTotalNumOutputChannels(), fxBufferSize, false, true, false);
    aftermathChorusDry.setSize(getTotalNumOutputChannels(), fxBufferSize, false, true, false);
    aftermathCompressor.prepare(fxSpec);
    aftermathCompressor.reset();
    const auto delayCapacity = (size_t) juce::jmax(2.0, std::ceil(sampleRate * 2.1));
    for (auto& channelDelay : aftermathDelayBuffer)
        channelDelay.assign(delayCapacity, 0.0f);
    for (auto& channelPreDelay : aftermathReverbPreDelayBuffer)
        channelPreDelay.assign((size_t) juce::jmax(2.0, std::ceil(sampleRate * 0.251)), 0.0f);
    aftermathReverbScratch.setSize(getTotalNumOutputChannels(), fxBufferSize, false, true, false);
    finalDryBuffer.setSize(getTotalNumOutputChannels(), fxBufferSize, false, true, false);
    aftermathReverbPreDelayWritePosition = 0;
    aftermathDelayWritePosition = 0;
    aftermathDelayToneState = { 0.0f, 0.0f };
    aftermathDistortionToneState = { 0.0f, 0.0f };
    const auto resetFxSmoother = [sampleRate](auto& smoother, float value)
    {
        smoother.reset(sampleRate, 0.02);
        smoother.setCurrentAndTargetValue(value);
    };
    resetFxSmoother(reverbRoomSmoother, parameters.getRawParameterValue("reverb_room_size")->load());
    resetFxSmoother(reverbDecaySmoother, parameters.getRawParameterValue("reverb_decay")->load());
    resetFxSmoother(reverbDampingSmoother, parameters.getRawParameterValue("reverb_damping")->load());
    resetFxSmoother(reverbPreDelaySmoother, parameters.getRawParameterValue("reverb_predelay")->load());
    resetFxSmoother(reverbWetSmoother, parameters.getRawParameterValue("reverb_wet")->load());
    resetFxSmoother(delayFeedbackSmoother, parameters.getRawParameterValue("delay_feedback")->load());
    resetFxSmoother(delayTimeSmoother, parameters.getRawParameterValue("delay_time")->load());
    resetFxSmoother(delayWidthSmoother, parameters.getRawParameterValue("delay_width")->load());
    resetFxSmoother(delayToneSmoother, parameters.getRawParameterValue("delay_tone")->load());
    resetFxSmoother(delayWetSmoother, parameters.getRawParameterValue("delay_wet")->load());
    resetFxSmoother(distortionDriveSmoother, parameters.getRawParameterValue("distortion_drive")->load());
    resetFxSmoother(distortionToneSmoother, parameters.getRawParameterValue("distortion_tone")->load());
    resetFxSmoother(distortionCompressionSmoother, parameters.getRawParameterValue("distortion_compression")->load());
    resetFxSmoother(distortionWetSmoother, parameters.getRawParameterValue("distortion_wet")->load());
    resetFxSmoother(chorusDepthSmoother, parameters.getRawParameterValue("chorus_depth")->load());
    resetFxSmoother(chorusRateSmoother, parameters.getRawParameterValue("chorus_rate")->load());
    resetFxSmoother(chorusWidthSmoother, parameters.getRawParameterValue("chorus_width")->load());
    resetFxSmoother(chorusWetSmoother, parameters.getRawParameterValue("chorus_wet")->load());
    resetFxSmoother(compressorThresholdSmoother, parameters.getRawParameterValue("compressor_threshold")->load());
    resetFxSmoother(compressorRatioSmoother, parameters.getRawParameterValue("compressor_ratio")->load());
    resetFxSmoother(compressorAttackSmoother, parameters.getRawParameterValue("compressor_attack")->load());
    resetFxSmoother(compressorReleaseSmoother, parameters.getRawParameterValue("compressor_release")->load());
    resetFxSmoother(compressorMakeupSmoother, parameters.getRawParameterValue("compressor_makeup")->load());
    resetFxSmoother(finalFxWetDrySmoother, parameters.getRawParameterValue("final_fx_wet")->load());
    resetFxSmoother(finalSaturationSmoother, parameters.getRawParameterValue("final_saturation")->load());
    resetFxSmoother(finalSoftClipSmoother, parameters.getRawParameterValue("final_soft_clip")->load());
    masterLimiterGain = 1.0f;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) fxBufferSize,
        (juce::uint32) getTotalNumOutputChannels() };
    const juce::dsp::StateVariableTPTFilterType types[] = {
        juce::dsp::StateVariableTPTFilterType::lowpass,
        juce::dsp::StateVariableTPTFilterType::highpass,
        juce::dsp::StateVariableTPTFilterType::bandpass
    };
    for (size_t i = 0; i < filters.size(); ++i)
    {
        filters[i].reset();
        filters[i].prepare(spec);
        filters[i].setType(types[i]);
        filters[i].setCutoffFrequency(12000.0f);
        filters[i].setResonance(0.2f);
    }
}

void IllnessAudioProcessor::releaseResources()
{
    // A stopped/released device must not retain the last block's MATRIX values.
    for (auto& modulation : matrixOscillatorModulation)
        modulation.store(0.0f, std::memory_order_relaxed);
    matrixAmpEnvelope.reset();
    filterEnvelope.reset();
    for (auto& activeFilter : filters)
        activeFilter.reset();
    aftermathReverb.reset();
    for (auto& chorusVoice : aftermathChorusVoices)
        chorusVoice.reset();
    aftermathChorusScratch.clear();
    aftermathChorusDry.clear();
    aftermathCompressor.reset();
    for (auto& channelDelay : aftermathDelayBuffer)
        std::fill(channelDelay.begin(), channelDelay.end(), 0.0f);
    for (auto& channelPreDelay : aftermathReverbPreDelayBuffer)
        std::fill(channelPreDelay.begin(), channelPreDelay.end(), 0.0f);
    aftermathReverbScratch.clear();
    finalDryBuffer.clear();
    aftermathReverbPreDelayWritePosition = 0;
    aftermathDelayToneState = { 0.0f, 0.0f };
    aftermathDistortionToneState = { 0.0f, 0.0f };
    aftermathDelayWritePosition = 0;
}

void IllnessAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // Protect the audio thread if a host unexpectedly exceeds the prepared block size.
    // Never access a scratch buffer out of bounds or resize it (which could allocate here).
    const auto preparedSamples = juce::jmin(finalDryBuffer.getNumSamples(),
        juce::jmin(aftermathReverbScratch.getNumSamples(),
                   juce::jmin(aftermathChorusScratch.getNumSamples(), aftermathChorusDry.getNumSamples())));
    const auto preparedChannels = juce::jmin(finalDryBuffer.getNumChannels(),
        juce::jmin(aftermathReverbScratch.getNumChannels(),
                   juce::jmin(aftermathChorusScratch.getNumChannels(), aftermathChorusDry.getNumChannels())));
    if (buffer.getNumSamples() > preparedSamples || buffer.getNumChannels() > preparedChannels)
    {
        buffer.clear();
        synthesiser.allNotesOff(0, false);
        filterEnvelope.reset();
        matrixAmpEnvelope.reset();
        // Do not carry stale oscillator routing into the next valid host block.
        for (auto& modulation : matrixOscillatorModulation)
            modulation.store(0.0f, std::memory_order_relaxed);
        heldMidiNotes = {};
        sustainedMidiNotes = {};
        sustainPedalDown = {};
        activeMidiNoteCount = 0;
        return;
    }

    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());

    buffer.clear();

    // Synthesiser handles MIDI in sample order. The filter envelope below follows
    // the same event offsets rather than applying the final block state to every sample.

    synthesiser.renderNextBlock(buffer, midi, 0, buffer.getNumSamples());

    juce::ADSR::Parameters filterEnvParameters;
    filterEnvParameters.attack = juce::jlimit(0.001f, 5.0f, parameters.getRawParameterValue("filter_attack")->load());
    filterEnvParameters.decay = juce::jlimit(0.001f, 5.0f, parameters.getRawParameterValue("filter_decay")->load());
    filterEnvParameters.sustain = juce::jlimit(0.0f, 1.0f, parameters.getRawParameterValue("filter_sustain")->load());
    filterEnvParameters.release = juce::jlimit(0.001f, 10.0f, parameters.getRawParameterValue("filter_release")->load());
    filterEnvelope.setParameters(filterEnvParameters);
    juce::ADSR::Parameters ampEnvParameters;
    ampEnvParameters.attack = juce::jlimit(0.001f, 5.0f, parameters.getRawParameterValue("amp_attack")->load());
    ampEnvParameters.decay = juce::jlimit(0.001f, 5.0f, parameters.getRawParameterValue("amp_decay")->load());
    ampEnvParameters.sustain = juce::jlimit(0.0f, 1.0f, parameters.getRawParameterValue("amp_sustain")->load());
    ampEnvParameters.release = juce::jlimit(0.001f, 10.0f, parameters.getRawParameterValue("amp_release")->load());
    matrixAmpEnvelope.setParameters(ampEnvParameters);

    reverbRoomSmoother.setTargetValue(parameters.getRawParameterValue("reverb_room_size")->load());
    reverbDecaySmoother.setTargetValue(parameters.getRawParameterValue("reverb_decay")->load());
    reverbDampingSmoother.setTargetValue(parameters.getRawParameterValue("reverb_damping")->load());
    reverbPreDelaySmoother.setTargetValue(parameters.getRawParameterValue("reverb_predelay")->load());
    reverbWetSmoother.setTargetValue(parameters.getRawParameterValue("reverb_wet")->load());
    delayFeedbackSmoother.setTargetValue(parameters.getRawParameterValue("delay_feedback")->load());
    delayTimeSmoother.setTargetValue(parameters.getRawParameterValue("delay_time")->load());
    delayWidthSmoother.setTargetValue(parameters.getRawParameterValue("delay_width")->load());
    delayToneSmoother.setTargetValue(parameters.getRawParameterValue("delay_tone")->load());
    delayWetSmoother.setTargetValue(parameters.getRawParameterValue("delay_wet")->load());
    distortionDriveSmoother.setTargetValue(parameters.getRawParameterValue("distortion_drive")->load());
    distortionToneSmoother.setTargetValue(parameters.getRawParameterValue("distortion_tone")->load());
    distortionCompressionSmoother.setTargetValue(parameters.getRawParameterValue("distortion_compression")->load());
    distortionWetSmoother.setTargetValue(parameters.getRawParameterValue("distortion_wet")->load());
    const auto distortionType = (int) distortionTypeParam->load(std::memory_order_relaxed);
    chorusDepthSmoother.setTargetValue(parameters.getRawParameterValue("chorus_depth")->load());
    chorusRateSmoother.setTargetValue(parameters.getRawParameterValue("chorus_rate")->load());
    chorusWidthSmoother.setTargetValue(parameters.getRawParameterValue("chorus_width")->load());
    chorusWetSmoother.setTargetValue(parameters.getRawParameterValue("chorus_wet")->load());
    compressorThresholdSmoother.setTargetValue(parameters.getRawParameterValue("compressor_threshold")->load());
    compressorRatioSmoother.setTargetValue(parameters.getRawParameterValue("compressor_ratio")->load());
    compressorAttackSmoother.setTargetValue(parameters.getRawParameterValue("compressor_attack")->load());
    compressorReleaseSmoother.setTargetValue(parameters.getRawParameterValue("compressor_release")->load());
    compressorMakeupSmoother.setTargetValue(parameters.getRawParameterValue("compressor_makeup")->load());

    filterCutoffSmoother.setTargetValue(parameters.getRawParameterValue("filter_cutoff")->load());
    filterResonanceSmoother.setTargetValue(parameters.getRawParameterValue("filter_resonance")->load());
    filterDriveSmoother.setTargetValue(parameters.getRawParameterValue("filter_drive")->load());
    masterOutputSmoother.setTargetValue(parameters.getRawParameterValue("master_output")->load());
    finalFxWetDrySmoother.setTargetValue(parameters.getRawParameterValue("final_fx_wet")->load());
    finalSaturationSmoother.setTargetValue(parameters.getRawParameterValue("final_saturation")->load());
    finalSoftClipSmoother.setTargetValue(parameters.getRawParameterValue("final_soft_clip")->load());
    filterModeSmoother.setTargetValue(
        juce::jlimit(0.0f, 3.0f, parameters.getRawParameterValue("filter_type")->load()));
    filterEnvDepthSmoother.setTargetValue(parameters.getRawParameterValue("filter_env_depth")->load());
    filterFmAmountSmoother.setTargetValue(parameters.getRawParameterValue("filter_fm_amount")->load());
    filterFmRateSmoother.setTargetValue(parameters.getRawParameterValue("filter_fm_rate")->load());
    filterModeBlendSmoother.setTargetValue(parameters.getRawParameterValue("filter_mode_blend")->load());
    filterAggressionSmoother.setTargetValue(parameters.getRawParameterValue("filter_self_osc")->load());
    envelopeCurveSmoother.setTargetValue(parameters.getRawParameterValue("trauma_curve")->load());

    auto midiIterator = midi.begin();
    const auto midiEnd = midi.end();
    juce::MidiMessage nextMidiMessage;
    int nextMidiSample = 0;
    bool hasNextMidiEvent = midiIterator != midiEnd;
    if (hasNextMidiEvent)
    {
        const auto metadata = *midiIterator;
        nextMidiMessage = metadata.getMessage();
        nextMidiSample = metadata.samplePosition;
    }

    // Resolve LFO parameter pointers once per block; never build Strings or search APVTS
    // parameter IDs inside the sample loop.
    const std::array<std::atomic<float>*, 2> lfoRateParams {
        parameters.getRawParameterValue("lfo1_rate"), parameters.getRawParameterValue("lfo2_rate") };
    const std::array<std::atomic<float>*, 2> lfoAmountParams {
        parameters.getRawParameterValue("lfo1_amount"), parameters.getRawParameterValue("lfo2_amount") };
    const std::array<std::atomic<float>*, 2> lfoRandomnessParams {
        parameters.getRawParameterValue("lfo1_randomness"), parameters.getRawParameterValue("lfo2_randomness") };
    const std::array<std::atomic<float>*, 2> lfoWaveformParams {
        parameters.getRawParameterValue("lfo1_waveform"), parameters.getRawParameterValue("lfo2_waveform") };
    const std::array<std::atomic<float>*, 2> lfoShapeParams {
        parameters.getRawParameterValue("lfo1_shape"), parameters.getRawParameterValue("lfo2_shape") };
    const std::array<std::atomic<float>*, 2> lfoDelayParams {
        parameters.getRawParameterValue("lfo1_delay"), parameters.getRawParameterValue("lfo2_delay") };
    const std::array<std::atomic<float>*, 2> lfoPhaseParams {
        parameters.getRawParameterValue("lfo1_phase"), parameters.getRawParameterValue("lfo2_phase") };
    const std::array<std::atomic<float>*, 2> lfoSyncParams {
        parameters.getRawParameterValue("lfo1_sync"), parameters.getRawParameterValue("lfo2_sync") };
    for (int slot = 0; slot < 8; ++slot)
    {
        matrixDepthSmoothers[(size_t) slot].setTargetValue(
            matrixDepthParams[(size_t) slot]->load(std::memory_order_relaxed));
    }
    for (size_t lfo = 0; lfo < 2; ++lfo)
    {
        lfoRateSmoothers[lfo].setTargetValue(lfoRateParams[lfo]->load(std::memory_order_relaxed));
        lfoSyncSmoothers[lfo].setTargetValue(juce::jlimit(0.0f, 5.0f,
            lfoSyncParams[lfo]->load(std::memory_order_relaxed)));
        lfoWaveformSmoothers[lfo].setTargetValue(juce::jlimit(0.0f, 4.0f,
            lfoWaveformParams[lfo]->load(std::memory_order_relaxed)));
        lfoAmountSmoothers[lfo].setTargetValue(lfoAmountParams[lfo]->load(std::memory_order_relaxed));
        lfoRandomnessSmoothers[lfo].setTargetValue(lfoRandomnessParams[lfo]->load(std::memory_order_relaxed));
        lfoShapeSmoothers[lfo].setTargetValue(lfoShapeParams[lfo]->load(std::memory_order_relaxed));
        lfoDelaySmoothers[lfo].setTargetValue(lfoDelayParams[lfo]->load(std::memory_order_relaxed));
        lfoPhaseSmoothers[lfo].setTargetValue(lfoPhaseParams[lfo]->load(std::memory_order_relaxed));
    }

    float lastAppliedResonance = -1.0f;
    // Retain the last valid tempo if a host temporarily omits its playhead position.
    float hostBpm = lastKnownHostBpm;
    if (auto* audioPlayHead = getPlayHead())
    {
        const auto position = audioPlayHead->getPosition();
        if (position.hasValue())
        {
            const auto bpm = position->getBpm();
            // Ignore non-finite host tempo values and bound pathological values
            // before they reach the sample-rate LFO phase accumulator.
            if (bpm.hasValue() && std::isfinite(*bpm) && *bpm > 0.0)
                lastKnownHostBpm = juce::jlimit(1.0f, 1000.0f, (float) *bpm);
            hostBpm = lastKnownHostBpm;
        }
    }
    hostBpmSmoother.setTargetValue(hostBpm);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto smoothedHostBpm = hostBpmSmoother.getNextValue();
        // Apply every MIDI note transition at its exact sample offset.
        while (hasNextMidiEvent && nextMidiSample <= sample)
        {
            if (nextMidiMessage.isNoteOn())
            {
                const int channel = juce::jlimit(1, 16, nextMidiMessage.getChannel()) - 1;
                const int note = juce::jlimit(0, 127, nextMidiMessage.getNoteNumber());
                auto& heldCount = heldMidiNotes[(size_t) channel][(size_t) note];
                if (heldCount < 255)
                {
                    ++heldCount;
                    if (++activeMidiNoteCount == 1)
                    {
                        filterEnvelope.noteOn();
                        matrixAmpEnvelope.noteOn();
                        // RELAPSE is a note-triggered LFO fade-in: restart its
                        // delay only when a new MIDI phrase begins, not for
                        // every additional note in an already-held chord.
                        lfoDelayElapsed = {};
                    }
                }
            }
            else if (nextMidiMessage.isNoteOff())
            {
                const int channel = juce::jlimit(1, 16, nextMidiMessage.getChannel()) - 1;
                const int note = juce::jlimit(0, 127, nextMidiMessage.getNoteNumber());
                auto& heldCount = heldMidiNotes[(size_t) channel][(size_t) note];
                if (heldCount > 0)
                {
                    --heldCount;
                    if (sustainPedalDown[(size_t) channel])
                    {
                        auto& sustainedCount = sustainedMidiNotes[(size_t) channel][(size_t) note];
                        if (sustainedCount < 255)
                            ++sustainedCount;
                        else
                            activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - 1);
                    }
                    else
                    {
                        activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - 1);
                        if (activeMidiNoteCount == 0)
                        {
                            filterEnvelope.noteOff();
                            matrixAmpEnvelope.noteOff();
                        }
                    }
                }
            }
            else if (nextMidiMessage.isController())
            {
                const auto channel = (size_t) (juce::jlimit(1, 16, nextMidiMessage.getChannel()) - 1);
                const auto controller = nextMidiMessage.getControllerNumber();
                const auto value = nextMidiMessage.getControllerValue();
                if (controller == 64)
                {
                    const auto pedalDown = value >= 64;
                    if (sustainPedalDown[channel] && !pedalDown)
                    {
                        int released = 0;
                        for (auto& count : sustainedMidiNotes[channel])
                        {
                            released += count;
                            count = 0;
                        }
                        activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released);
                        if (activeMidiNoteCount == 0)
                        {
                            filterEnvelope.noteOff();
                            matrixAmpEnvelope.noteOff();
                        }
                    }
                    sustainPedalDown[channel] = pedalDown;
                }
                else if (controller == 121)
                {
                    // Reset All Controllers releases notes held only by sustain,
                    // while preserving physically held keys on this MIDI channel.
                    sustainPedalDown[channel] = false;
                    int released = 0;
                    for (auto& count : sustainedMidiNotes[channel])
                    {
                        released += count;
                        count = 0;
                    }
                    activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released);
                    if (activeMidiNoteCount == 0)
                    {
                        filterEnvelope.noteOff();
                        matrixAmpEnvelope.noteOff();
                    }
                }
                else if (controller == 120 || controller == 123)
                {
                    int released = 0;
                    for (size_t note = 0; note < 128; ++note)
                    {
                        released += heldMidiNotes[channel][note] + sustainedMidiNotes[channel][note];
                        heldMidiNotes[channel][note] = 0;
                        sustainedMidiNotes[channel][note] = 0;
                    }
                    activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released);
                    // All Sound Off on one channel must not cut the shared filter
                    // envelope while notes on other MIDI channels are still held.
                    if (activeMidiNoteCount == 0)
                    {
                        if (controller == 120)
                        {
                            filterEnvelope.reset();
                            matrixAmpEnvelope.reset();
                        }
                        else
                        {
                            filterEnvelope.noteOff();
                            matrixAmpEnvelope.noteOff();
                        }
                    }
                }
            }
            ++midiIterator;
            hasNextMidiEvent = midiIterator != midiEnd;
            if (hasNextMidiEvent)
            {
                const auto metadata = *midiIterator;
                nextMidiMessage = metadata.getMessage();
                nextMidiSample = metadata.samplePosition;
            }
        }

        const auto cutoff = juce::jlimit(20.0f, (float) currentSampleRate * 0.45f,
                                         filterCutoffSmoother.getNextValue());
        const auto resonance = juce::jlimit(0.1f, 1.0f, filterResonanceSmoother.getNextValue());
        const auto drive = juce::jlimit(0.0f, 1.0f, filterDriveSmoother.getNextValue());
        const auto filterMode = juce::jlimit(0.0f, 3.0f, filterModeSmoother.getNextValue());
        const auto envDepth = filterEnvDepthSmoother.getNextValue();
        const auto fmAmount = filterFmAmountSmoother.getNextValue();
        const auto fmRate = filterFmRateSmoother.getNextValue();
        const auto modeBlend = filterModeBlendSmoother.getNextValue();
        const auto aggression = filterAggressionSmoother.getNextValue();

        float lfoValues[2] { 0.0f, 0.0f };
        for (int lfo = 0; lfo < 2; ++lfo)
        {
            const auto rate = lfoRateSmoothers[(size_t) lfo].getNextValue();
            const auto amount = lfoAmountSmoothers[(size_t) lfo].getNextValue();
            const auto randomness = lfoRandomnessSmoothers[(size_t) lfo].getNextValue();
            // Smooth waveform changes and crossfade adjacent shapes to avoid
            // discontinuities when the host automates the LFO waveform selector.
            const auto waveform = juce::jlimit(0.0f, 4.0f,
                lfoWaveformSmoothers[(size_t) lfo].getNextValue());
            const auto waveformLower = (int) std::floor(waveform);
            const auto waveformUpper = juce::jmin(4, waveformLower + 1);
            const auto waveformBlend = waveform - (float) waveformLower;
            const auto shape = lfoShapeSmoothers[(size_t) lfo].getNextValue();
            const auto delay = lfoDelaySmoothers[(size_t) lfo].getNextValue();
            const auto phaseOffset = lfoPhaseSmoothers[(size_t) lfo].getNextValue() / 360.0f;
            const auto syncPosition = juce::jlimit(0.0f, 5.0f,
                lfoSyncSmoothers[(size_t) lfo].getNextValue());

            // Smooth transitions between Free and tempo divisions, and between
            // adjacent divisions, without resetting the running LFO phase.
            constexpr float syncMultipliers[] { 0.0f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
            float cyclesPerSecond = rate;
            const auto syncLower = (int) std::floor(syncPosition);
            if (syncLower == 0)
            {
                const auto firstSyncedRate = (smoothedHostBpm / 60.0f) * syncMultipliers[1];
                cyclesPerSecond += (firstSyncedRate - rate) * syncPosition;
            }
            else
            {
                const auto lowerIndex = juce::jlimit(1, 5, syncLower);
                const auto upperIndex = juce::jmin(5, lowerIndex + 1);
                const auto divisionBlend = syncPosition - (float) lowerIndex;
                const auto multiplier = syncMultipliers[lowerIndex]
                    + (syncMultipliers[upperIndex] - syncMultipliers[lowerIndex]) * divisionBlend;
                cyclesPerSecond = (smoothedHostBpm / 60.0f) * multiplier;
            }
            auto phase = lfoPhase[(size_t) lfo] + phaseOffset;
            phase -= std::floor(phase);
            const auto evaluateWaveform = [&](int waveformIndex)
            {
                switch (waveformIndex)
                {
                    case 0: return std::sin(twoPi * phase);
                    case 1: return 1.0f - 4.0f * std::abs(phase - 0.5f);
                    case 2: return 2.0f * phase - 1.0f;
                    case 3: return phase < 0.5f ? 1.0f : -1.0f;
                    case 4: return lfoRandomValue[(size_t) lfo];
                    default: return std::sin(twoPi * phase);
                }
            };
            const auto lowerWave = evaluateWaveform(waveformLower);
            const auto upperWave = evaluateWaveform(waveformUpper);
            const auto wave = lowerWave + (upperWave - lowerWave) * waveformBlend;
            const auto saturatedWave = std::tanh(wave * 9.0f) / std::tanh(9.0f);
            const auto shaped = wave + (saturatedWave - wave) * shape;
            const auto modulated = shaped * (1.0f - randomness) + lfoRandomValue[(size_t) lfo] * randomness;
            const auto delayGain = delay <= 0.0f ? 1.0f
                : juce::jlimit(0.0f, 1.0f, lfoDelayElapsed[(size_t) lfo] / delay);
            lfoValues[lfo] = modulated * amount * delayGain;

            lfoPhase[(size_t) lfo] += cyclesPerSecond / (float) currentSampleRate;
            if (lfoPhase[(size_t) lfo] >= 1.0f)
            {
                lfoPhase[(size_t) lfo] -= std::floor(lfoPhase[(size_t) lfo]);
                lfoRandomValue[(size_t) lfo] = lfoRandom.nextFloat() * 2.0f - 1.0f;
            }
            lfoDelayElapsed[(size_t) lfo] += 1.0f / (float) currentSampleRate;
        }

        const auto rawFilterEnvValue = filterEnvelope.getNextSample();
        const auto rawAmpEnvValue = matrixAmpEnvelope.getNextSample();
        const auto curveAmount = envelopeCurveSmoother.getNextValue();
        const auto curveExponent = std::pow(4.0f, 0.5f - curveAmount);
        const auto envValue = std::pow(juce::jlimit(0.0f, 1.0f, rawFilterEnvValue), curveExponent);
        const auto ampEnvValue = std::pow(juce::jlimit(0.0f, 1.0f, rawAmpEnvValue), curveExponent);
        matrixRandomPhase += 4.0f / (float) currentSampleRate;
        if (matrixRandomPhase >= 1.0f)
        {
            matrixRandomPhase -= std::floor(matrixRandomPhase);
            for (auto& randomValue : matrixRandomValues)
                randomValue = lfoRandom.nextFloat() * 2.0f - 1.0f;
        }
        matrixInstabilityPhase += juce::MathConstants<float>::twoPi * 0.25f / (float) currentSampleRate;
        if (matrixInstabilityPhase >= juce::MathConstants<float>::twoPi)
            matrixInstabilityPhase -= juce::MathConstants<float>::twoPi;
        const auto instabilityValue = std::sin(matrixInstabilityPhase);
        float matrixCutoffOctaves = 0.0f;
        float matrixResonance = 0.0f;
        float matrixDrive = 0.0f;
        float matrixEnvDepth = 0.0f;
        float matrixFmAmount = 0.0f;
        float matrixModeBlend = 0.0f;
        float matrixAggression = 0.0f;
        float matrixDelayFeedback = 0.0f;
        float matrixDelayWet = 0.0f;
        float matrixDistortionDrive = 0.0f;
        float matrixDistortionWet = 0.0f;
        float matrixOscPitch = 0.0f;
        float matrixOscBalance = 0.0f;
        float matrixOscShaping = 0.0f;
        float matrixOscFm = 0.0f;
        float matrixRingMod = 0.0f;
        float matrixWavefold = 0.0f;
        float matrixRandomPitch = 0.0f;
        float matrixNonlinearDrive = 0.0f;
        float matrixDissociationFm = 0.0f;
        for (int slot = 0; slot < 8; ++slot)
        {
            const auto source = (int) matrixSourceParams[(size_t) slot]->load(std::memory_order_relaxed);
            const auto requestedDestination = (int) matrixDestinationParams[(size_t) slot]->load(std::memory_order_relaxed);
            auto& activeDestination = matrixActiveDestinations[(size_t) slot];
            auto& previousDestination = matrixPreviousDestinations[(size_t) slot];
            auto& queuedDestination = matrixQueuedDestinations[(size_t) slot];
            auto& destinationFade = matrixDestinationFades[(size_t) slot];
            if (destinationFade.isSmoothing())
            {
                // Track the latest automation value even when it returns to the
                // active destination; this cancels any now-obsolete queued target.
                queuedDestination = requestedDestination;
            }
            else if (requestedDestination != activeDestination)
            {
                previousDestination = activeDestination;
                activeDestination = requestedDestination;
                queuedDestination = requestedDestination;
                destinationFade.setCurrentAndTargetValue(0.0f);
                destinationFade.setTargetValue(1.0f);
            }
            const auto destinationBlend = destinationFade.getNextValue();
            const auto depth = matrixDepthSmoothers[(size_t) slot].getNextValue();
            float sourceValue = 0.0f;
            switch (source)
            {
                case 1: sourceValue = lfoValues[0]; break;
                case 2: sourceValue = lfoValues[1]; break;
                case 3: sourceValue = ampEnvValue; break;
                case 4: sourceValue = envValue; break;
                case 5: sourceValue = matrixRandomValues[(size_t) slot]; break;
                case 6: sourceValue = instabilityValue; break;
                default: break;
            }
            // Smooth each route's source before applying depth. This prevents
            // sample-and-hold PARANOIA changes and source switching from stepping
            // abruptly into filter and effect parameters.
            auto& sourceSmoother = matrixSourceSmoothers[(size_t) slot];
            sourceSmoother.setTargetValue(sourceValue);
            const auto smoothedSource = sourceSmoother.getNextValue();
            const auto modulation = smoothedSource * depth;
            const auto applyDestination = [&](int destination, float amount)
            {
                switch (destination)
                {
                    case 1: matrixCutoffOctaves += amount * 4.0f; break;
                    case 2: matrixResonance += amount * 0.45f; break;
                    case 3: matrixDrive += amount; break;
                    case 4: matrixEnvDepth += amount; break;
                    case 5: matrixFmAmount += amount; break;
                    case 6: matrixModeBlend += amount; break;
                    case 7: matrixAggression += amount; break;
                    case 8: matrixDelayFeedback += amount * 0.95f; break;
                    case 9: matrixDelayWet += amount; break;
                    case 10: matrixDistortionDrive += amount; break;
                    case 11: matrixDistortionWet += amount; break;
                    case 12: matrixOscPitch += amount * 24.0f; break;
                    case 13: matrixOscBalance += amount * 0.5f; break;
                    case 14: matrixOscShaping += amount * 0.5f; break;
                    case 15: matrixOscFm += amount * 0.5f; break;
                    case 16: matrixRingMod += amount * 0.5f; break;
                    case 17: matrixWavefold += amount * 0.5f; break;
                    case 18: matrixRandomPitch += amount * 0.5f; break;
                    case 19: matrixNonlinearDrive += amount * 0.5f; break;
                    case 20: matrixDissociationFm += amount * 0.5f; break;
                    default: break;
                }
            };
            // Fade out the old destination while fading in the new one over 20 ms.
            if (previousDestination != activeDestination && destinationBlend < 1.0f)
                applyDestination(previousDestination, modulation * (1.0f - destinationBlend));
            applyDestination(activeDestination, modulation * destinationBlend);
            if (destinationBlend >= 1.0f)
            {
                previousDestination = activeDestination;
                if (queuedDestination != activeDestination)
                {
                    previousDestination = activeDestination;
                    activeDestination = queuedDestination;
                    destinationFade.setCurrentAndTargetValue(0.0f);
                    destinationFade.setTargetValue(1.0f);
                }
            }
        }
        // Voices have already rendered this block. Only the final sample's
        // matrix values can be consumed by the next block, so publish once per
        // block instead of performing four redundant atomic stores per sample.
        if (sample == buffer.getNumSamples() - 1)
        {
            matrixOscillatorModulation[0].store(juce::jlimit(-24.0f, 24.0f, matrixOscPitch), std::memory_order_relaxed);
            matrixOscillatorModulation[1].store(juce::jlimit(-0.5f, 0.5f, matrixOscBalance), std::memory_order_relaxed);
            matrixOscillatorModulation[2].store(juce::jlimit(-0.5f, 0.5f, matrixOscShaping), std::memory_order_relaxed);
            matrixOscillatorModulation[3].store(juce::jlimit(-0.5f, 0.5f, matrixOscFm), std::memory_order_relaxed);
            matrixOscillatorModulation[4].store(juce::jlimit(-0.5f, 0.5f, matrixRingMod), std::memory_order_relaxed);
            matrixOscillatorModulation[5].store(juce::jlimit(-0.5f, 0.5f, matrixWavefold), std::memory_order_relaxed);
            matrixOscillatorModulation[6].store(juce::jlimit(-0.5f, 0.5f, matrixRandomPitch), std::memory_order_relaxed);
            matrixOscillatorModulation[7].store(juce::jlimit(-0.5f, 0.5f, matrixNonlinearDrive), std::memory_order_relaxed);
            matrixOscillatorModulation[8].store(juce::jlimit(-0.5f, 0.5f, matrixDissociationFm), std::memory_order_relaxed);
        }
        filterFmPhase += juce::MathConstants<float>::twoPi * fmRate / (float) currentSampleRate;
        if (filterFmPhase >= juce::MathConstants<float>::twoPi)
            filterFmPhase -= juce::MathConstants<float>::twoPi;
        const auto fmOctaves = std::sin(filterFmPhase) * juce::jlimit(0.0f, 1.0f, fmAmount + matrixFmAmount) * 2.0f;
        const auto envOctaves = envValue * juce::jlimit(0.0f, 1.0f, envDepth + matrixEnvDepth) * 4.0f;
        const auto modulatedCutoff = juce::jlimit(20.0f, (float) currentSampleRate * 0.45f,
            cutoff * std::pow(2.0f, fmOctaves + envOctaves + matrixCutoffOctaves));
        const auto drivenResonance = juce::jlimit(0.1f, 0.999f,
            resonance + juce::jlimit(0.0f, 1.0f, aggression + matrixAggression)
                * (1.0f - resonance) * 0.98f + matrixResonance);
        const auto modulatedDrive = juce::jlimit(0.0f, 1.0f, drive + matrixDrive);
        const auto modulatedModeBlend = juce::jlimit(0.0f, 1.0f, modeBlend + matrixModeBlend);
        for (auto& activeFilter : filters)
            activeFilter.setCutoffFrequency(modulatedCutoff);

        // Resonance has no audio-rate modulation here; avoid recalculating its coefficients
        // on every sample while retaining the existing smoothed parameter ramp.
        if (lastAppliedResonance < 0.0f || std::abs(drivenResonance - lastAppliedResonance) >= 0.0001f)
        {
            for (auto& activeFilter : filters)
                activeFilter.setResonance(drivenResonance);
            lastAppliedResonance = drivenResonance;
        }

        const auto delayFeedback = juce::jlimit(0.0f, 0.95f,
            delayFeedbackSmoother.getNextValue() + matrixDelayFeedback);
        const auto delayMs = delayTimeSmoother.getNextValue();
        const auto delayWidth = delayWidthSmoother.getNextValue();
        const auto delayTone = delayToneSmoother.getNextValue();
        const auto delayWet = juce::jlimit(0.0f, 1.0f,
            delayWetSmoother.getNextValue() + matrixDelayWet);
        const auto distortionDrive = juce::jlimit(0.0f, 1.0f,
            distortionDriveSmoother.getNextValue() + matrixDistortionDrive);
        const auto distortionTone = distortionToneSmoother.getNextValue();
        const auto distortionCompression = distortionCompressionSmoother.getNextValue();
        const auto distortionWet = juce::jlimit(0.0f, 1.0f,
            distortionWetSmoother.getNextValue() + matrixDistortionWet);
        const auto delaySamples = juce::jlimit<size_t>(1, aftermathDelayBuffer[0].size() - 1,
            (size_t) std::round((double) delayMs * currentSampleRate / 1000.0));
        std::array<float, 2> delayRead { 0.0f, 0.0f };
        for (int channel = 0; channel < juce::jmin(2, buffer.getNumChannels()); ++channel)
        {
            const auto readPosition = (aftermathDelayWritePosition + aftermathDelayBuffer[(size_t) channel].size()
                                       - delaySamples) % aftermathDelayBuffer[(size_t) channel].size();
            const auto delayed = aftermathDelayBuffer[(size_t) channel][readPosition];
            const auto toneCoefficient = 0.02f + delayTone * 0.8f;
            aftermathDelayToneState[(size_t) channel] += toneCoefficient
                * (delayed - aftermathDelayToneState[(size_t) channel]);
            delayRead[(size_t) channel] = aftermathDelayToneState[(size_t) channel];
        }
        const auto monoOutput = buffer.getNumChannels() == 1;
        const auto crossLeft = monoOutput ? delayRead[0]
            : delayRead[0] * (1.0f - delayWidth) + delayRead[1] * delayWidth;
        const auto crossRight = monoOutput ? delayRead[0]
            : delayRead[1] * (1.0f - delayWidth) + delayRead[0] * delayWidth;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto value = buffer.getSample(channel, sample);
            const auto inputValue = value;
            // SUFFOCATION at zero must be a true bypass, not a hidden tanh stage.
            if (modulatedDrive > 0.0001f)
            {
                const auto driven = std::tanh(inputValue * (1.0f + modulatedDrive * 12.0f));
                value = inputValue + (driven - inputValue) * modulatedDrive;
            }
            const auto dry = value;
            const auto low = filters[0].processSample(channel, value);
            const auto high = filters[1].processSample(channel, value);
            const auto band = filters[2].processSample(channel, value);
            const auto modeIndex = juce::jlimit(0, 2, (int) std::floor(filterMode));
            const auto modeFraction = filterMode - (float) modeIndex;
            const std::array<float, 4> modeOutputs { low, high, band, dry - band };
            auto filtered = modeOutputs[modeIndex]
                          + (modeOutputs[modeIndex + 1] - modeOutputs[modeIndex]) * modeFraction;
            // OBSTRUCTION blends the selected filter response with its unfiltered input.
            value = dry + (filtered - dry) * modulatedModeBlend;

            // Keep invalid filter states out of all downstream effect memories.
            // Reset the affected channel's state so one bad sample cannot poison
            // the delay/reverb feedback path for the rest of the session.
            const auto stateChannel = (size_t) juce::jlimit(0, 1, channel);
            if (!std::isfinite(value))
            {
                value = 0.0f;
                aftermathDistortionToneState[stateChannel] = 0.0f;
                aftermathDelayToneState[stateChannel] = 0.0f;
                for (auto& activeFilter : filters)
                    activeFilter.reset();
            }

            // Preserve the post-filter signal for FINAL DECAY global FX wet/dry.
            finalDryBuffer.setSample(channel, sample, value);

            // Distortion with four selectable transfer curves; zero drive is a true bypass.
            if (distortionDrive > 0.0001f)
            {
                const auto compressed = value / (1.0f + std::abs(value) * distortionCompression * 4.0f);
                const auto gain = 1.0f + distortionDrive * 18.0f;
                const auto driven = compressed * gain;
                float shaped = driven;
                switch (juce::jlimit(0, 3, distortionType))
                {
                    case 0: shaped = std::tanh(driven); break;
                    case 1: shaped = juce::jlimit(-1.0f, 1.0f, driven); break;
                    case 2: shaped = std::asin(std::sin(driven)) * (2.0f / juce::MathConstants<float>::pi); break;
                    case 3: shaped = std::tanh(driven + distortionDrive * 0.35f) - std::tanh(distortionDrive * 0.35f); break;
                    default: break;
                }
                const auto toneCoeff = 0.02f + distortionTone * 0.96f;
                const auto toneChannel = (size_t) juce::jlimit(0, 1, channel);
                aftermathDistortionToneState[toneChannel] += toneCoeff
                    * (shaped - aftermathDistortionToneState[toneChannel]);
                shaped = aftermathDistortionToneState[toneChannel];
                value += (shaped - value) * distortionWet;
            }

            const auto delayedRaw = channel == 0 ? crossLeft : crossRight;
            const auto delayed = std::isfinite(delayedRaw) ? delayedRaw : 0.0f;
            const auto delayInput = std::isfinite(value) ? value : 0.0f;
            value = delayInput + delayed * delayWet;
            if (channel < 2)
            {
                const auto feedbackSample = delayInput + delayed * delayFeedback;
                aftermathDelayBuffer[(size_t) channel][aftermathDelayWritePosition] =
                    std::isfinite(feedbackSample) ? feedbackSample : 0.0f;
            }
            buffer.setSample(channel, sample, std::isfinite(value) ? value : 0.0f);
        }
        aftermathDelayWritePosition = (aftermathDelayWritePosition + 1) % aftermathDelayBuffer[0].size();
    }

    // Stereo modulation, ambience and dynamics run on the completed synth/filter block.
    // Advance block-rate effect controls by the full block length. Calling
    // getNextValue() only once here would stretch a 20 ms ramp into many seconds.
    const auto blockSamples = buffer.getNumSamples();
    // Sanitize each effect boundary so a faulty processor cannot poison the
    // internal state of the next effect or persist invalid samples across blocks.
    const auto sanitizeFxBuffer = [&buffer, blockSamples]()
    {
        bool hadInvalidSample = false;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            for (int sample = 0; sample < blockSamples; ++sample)
            {
                if (!std::isfinite(samples[sample]))
                {
                    samples[sample] = 0.0f;
                    hadInvalidSample = true;
                }
            }
        }
        return hadInvalidSample;
    };
    const auto room = reverbRoomSmoother.skip(blockSamples);
    const auto decay = reverbDecaySmoother.skip(blockSamples);
    const auto damping = reverbDampingSmoother.skip(blockSamples);
    const auto preDelayMs = reverbPreDelaySmoother.skip(blockSamples);
    const auto reverbWet = reverbWetSmoother.skip(blockSamples);
    juce::Reverb::Parameters reverbParams;
    // Feed the reverb from a dedicated pre-delay line, then blend its wet output
    // with the untouched dry synth. This keeps DISTANCE from delaying the dry path.
    reverbParams.roomSize = juce::jlimit(0.0f, 1.0f, room * (0.5f + decay));
    reverbParams.damping = damping;
    reverbParams.wetLevel = 1.0f;
    reverbParams.dryLevel = 0.0f;
    reverbParams.width = 1.0f;
    reverbParams.freezeMode = 0.0f;
    aftermathReverb.setParameters(reverbParams);
    const auto fxChannels = juce::jmin(2, buffer.getNumChannels());
    const auto preDelaySamples = (size_t) juce::jlimit(0.0, (double) aftermathReverbPreDelayBuffer[0].size() - 1.0,
        std::round((double) preDelayMs * 0.001 * currentSampleRate));
    for (int sample = 0; sample < blockSamples; ++sample)
    {
        const auto writePosition = aftermathReverbPreDelayWritePosition;
        const auto lineSize = aftermathReverbPreDelayBuffer[0].size();
        const auto readPosition = (writePosition + lineSize - preDelaySamples) % lineSize;
        for (int channel = 0; channel < fxChannels; ++channel)
        {
            const auto channelIndex = (size_t) channel;
            auto& line = aftermathReverbPreDelayBuffer[channelIndex];
            const auto drySample = buffer.getSample(channel, sample);
            aftermathReverbScratch.setSample(channel, sample,
                preDelaySamples == 0 ? drySample : line[readPosition]);
            line[writePosition] = drySample;
        }
        aftermathReverbPreDelayWritePosition = (writePosition + 1) % lineSize;
    }
    if (fxChannels >= 2)
        aftermathReverb.processStereo(aftermathReverbScratch.getWritePointer(0),
            aftermathReverbScratch.getWritePointer(1), blockSamples);
    else if (fxChannels == 1)
        aftermathReverb.processMono(aftermathReverbScratch.getWritePointer(0), blockSamples);
    for (int channel = 0; channel < fxChannels; ++channel)
    {
        auto* destination = buffer.getWritePointer(channel);
        const auto* wet = aftermathReverbScratch.getReadPointer(channel);
        for (int sample = 0; sample < blockSamples; ++sample)
            destination[sample] += (wet[sample] - destination[sample]) * reverbWet;
    }
    if (sanitizeFxBuffer())
        aftermathReverb.reset();

    const auto chorusDepth = chorusDepthSmoother.skip(blockSamples);
    const auto chorusRate = chorusRateSmoother.skip(blockSamples);
    const auto chorusWidth = chorusWidthSmoother.skip(blockSamples);
    const auto chorusWet = chorusWetSmoother.skip(blockSamples);
    const auto chorusVoiceCount = juce::jlimit(1, 8, juce::roundToInt(
        parameters.getRawParameterValue("chorus_voices")->load(std::memory_order_relaxed)));
    if (chorusWet > 0.0001f)
    {
        // Each chorus voice processes the same dry source independently. Their wet
        // outputs are averaged, then blended with the untouched dry signal.
        // Keep the prepared buffers at their maximum size. makeCopyOf() would
        // resize them to each host block and can allocate on the audio thread
        // when a DAW changes its block size during playback.
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            aftermathChorusDry.copyFrom(channel, 0, buffer, channel, 0, blockSamples);
        buffer.clear();
        for (int voice = 0; voice < chorusVoiceCount; ++voice)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                aftermathChorusScratch.copyFrom(channel, 0, aftermathChorusDry, channel, 0, blockSamples);
            auto& chorus = aftermathChorusVoices[(size_t) voice];
            const auto voicePosition = (float) voice - (float) (chorusVoiceCount - 1) * 0.5f;
            chorus.setRate(juce::jlimit(0.05f, 8.0f, chorusRate * (0.82f + 0.07f * (float) voice)));
            chorus.setDepth(chorusDepth);
            chorus.setCentreDelay(juce::jlimit(1.0f, 100.0f,
                7.0f + chorusWidth * 12.0f + voicePosition * 1.25f));
            chorus.setFeedback(0.0f);
            chorus.setMix(1.0f);
            juce::dsp::AudioBlock<float> voiceBlock(aftermathChorusScratch);
            auto activeVoiceBlock = voiceBlock.getSubBlock(0, (size_t) blockSamples);
            juce::dsp::ProcessContextReplacing<float> voiceContext(activeVoiceBlock);
            chorus.process(voiceContext);
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.addFrom(channel, 0, aftermathChorusScratch, channel, 0, blockSamples,
                    1.0f / (float) chorusVoiceCount);
        }
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* wet = buffer.getWritePointer(channel);
            const auto* dry = aftermathChorusDry.getReadPointer(channel);
            for (int sample = 0; sample < blockSamples; ++sample)
                wet[sample] = dry[sample] + (wet[sample] - dry[sample]) * chorusWet;
        }
    }
    if (sanitizeFxBuffer())
        for (auto& chorusVoice : aftermathChorusVoices)
            chorusVoice.reset();

    aftermathCompressor.setThreshold(compressorThresholdSmoother.skip(blockSamples));
    aftermathCompressor.setRatio(compressorRatioSmoother.skip(blockSamples));
    aftermathCompressor.setAttack(compressorAttackSmoother.skip(blockSamples));
    aftermathCompressor.setRelease(compressorReleaseSmoother.skip(blockSamples));
    const auto makeup = juce::Decibels::decibelsToGain(compressorMakeupSmoother.skip(blockSamples));
    juce::dsp::AudioBlock<float> compressorBlock(buffer);
    juce::dsp::ProcessContextReplacing<float> compressorContext(compressorBlock);
    aftermathCompressor.process(compressorContext);
    buffer.applyGain(makeup);
    if (sanitizeFxBuffer())
        aftermathCompressor.reset();

    // FINAL DECAY: blend the complete effect chain against the post-filter dry path,
    // then apply master saturation, soft clipping, output level and peak limiting.
    const auto limiterEnabled = parameters.getRawParameterValue("master_limiter")->load(std::memory_order_relaxed) >= 0.5f;
    const auto releaseCoefficient = std::exp(-1.0f / (0.05f * (float) currentSampleRate));
    for (int sample = 0; sample < blockSamples; ++sample)
    {
        const auto wetMix = finalFxWetDrySmoother.getNextValue();
        const auto saturation = finalSaturationSmoother.getNextValue();
        const auto softClip = finalSoftClipSmoother.getNextValue();
        const auto outputGain = masterOutputSmoother.getNextValue();
        float peak = 0.0f;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto dry = finalDryBuffer.getSample(channel, sample);
            auto value = dry + (buffer.getSample(channel, sample) - dry) * wetMix;

            // The upstream voice guard cannot catch invalid values introduced by
            // reverb, delay, chorus or compression. Sanitize at the final bus
            // before nonlinear processing and before peak detection.
            if (!std::isfinite(value))
                value = 0.0f;

            if (saturation > 0.0001f)
            {
                const auto driveAmount = 1.0f + saturation * 12.0f;
                const auto saturated = std::atan(value * driveAmount) / std::atan(driveAmount);
                value += (saturated - value) * saturation;
            }
            if (softClip > 0.0001f)
            {
                const auto clipped = std::tanh(value * 1.5f) / std::tanh(1.5f);
                value += (clipped - value) * softClip;
            }

            const auto outputSample = value * outputGain;
            const auto safeOutputSample = std::isfinite(outputSample) ? outputSample : 0.0f;
            buffer.setSample(channel, sample, safeOutputSample);
            peak = juce::jmax(peak, std::abs(safeOutputSample));
        }

        if (limiterEnabled)
        {
            const auto targetGain = peak > 0.98f ? 0.98f / peak : 1.0f;
            if (targetGain < masterLimiterGain)
                masterLimiterGain = targetGain;
            else
                masterLimiterGain = targetGain + (masterLimiterGain - targetGain) * releaseCoefficient;
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample(channel, sample, buffer.getSample(channel, sample) * masterLimiterGain);
        }
        else
            masterLimiterGain = 1.0f;
    }
}

double IllnessAudioProcessor::getTailLengthSeconds() const
{
    // The instrument's own release remains audible even when global FX are bypassed.
    double tailSeconds = juce::jmax(0.0,
        (double) parameters.getRawParameterValue("amp_release")->load(std::memory_order_relaxed));
    if (parameters.getRawParameterValue("final_fx_wet")->load(std::memory_order_relaxed) <= 0.0001f)
        return tailSeconds;
    if (parameters.getRawParameterValue("reverb_wet")->load(std::memory_order_relaxed) > 0.0001f)
        tailSeconds = juce::jmax(tailSeconds, 8.0);

    auto effectiveDelayWet = (double) parameters.getRawParameterValue("delay_wet")->load(std::memory_order_relaxed);
    auto effectiveDelayFeedback = (double) parameters.getRawParameterValue("delay_feedback")->load(std::memory_order_relaxed);
    for (int slot = 1; slot <= 8; ++slot)
    {
        const auto suffix = juce::String(slot);
        const auto source = parameters.getRawParameterValue("matrix" + suffix + "_source")->load(std::memory_order_relaxed);
        const auto destination = parameters.getRawParameterValue("matrix" + suffix + "_destination")->load(std::memory_order_relaxed);
        const auto depth = std::abs((double) parameters.getRawParameterValue("matrix" + suffix + "_depth")->load(std::memory_order_relaxed));
        if (source > 0.5f && destination == 9.0f)
            effectiveDelayWet = juce::jmax(effectiveDelayWet, depth);
        else if (source > 0.5f && destination == 8.0f)
            effectiveDelayFeedback += depth * 0.95;
    }
    if (effectiveDelayWet > 0.0001)
    {
        const auto delaySeconds = parameters.getRawParameterValue("delay_time")->load(std::memory_order_relaxed) * 0.001;
        const auto feedback = juce::jlimit(0.0, 0.95, effectiveDelayFeedback);
        const auto repeatsToMinus60dB = feedback > 0.001
            ? std::log(0.001) / std::log(feedback) : 1.0;
        tailSeconds = juce::jmax(tailSeconds, delaySeconds * juce::jmax(1.0, repeatsToMinus60dB));
    }

    if (parameters.getRawParameterValue("chorus_wet")->load(std::memory_order_relaxed) > 0.0001f)
        tailSeconds = juce::jmax(tailSeconds, 0.25);

    return juce::jmin(300.0, tailSeconds);
}

juce::AudioProcessorEditor* IllnessAudioProcessor::createEditor()
{
    return new IllnessAudioProcessorEditor(*this);
}

void IllnessAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();

    // Version metadata is additive: the APVTS root and all parameter IDs stay
    // unchanged, so sessions saved by earlier ILLNESS builds remain readable.
    state.setProperty("illnessStateVersion", 2, nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr)
        copyXmlToBinary(*xml, destData);
}

void IllnessAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName(parameters.state.getType()))
        return;

    auto restoredState = juce::ValueTree::fromXml(*xml);
    if (!restoredState.isValid() || restoredState.getType() != parameters.state.getType())
        return;

    // Legacy states have no version property; their original parameter tree is
    // intentionally accepted without rewriting or renaming any parameter IDs.
    const auto storedVersion = (int) restoredState.getProperty("illnessStateVersion", 1);
    // Reject unsupported future schemas rather than partially loading a project
    // written by a newer ILLNESS version and silently discarding unknown state.
    constexpr int currentStateVersion = 2;
    if (storedVersion < 1 || storedVersion > currentStateVersion)
        return;

    parameters.replaceState(restoredState);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new IllnessAudioProcessor();
}
