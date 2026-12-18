#include "PluginProcessor.h"
#include "PluginEditor.h"

IllnessAudioProcessor::IllnessAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "ILLNESS_STATE", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout IllnessAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const auto addFloat = [&p](const String& id, const String& name, NormalisableRange<float> range, float value)
    {
        p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, value));
    };
    addFloat("illness_level", "ILLNESS", { 0.0f, 1.0f }, 0.7f);
    addFloat("unison_voices", "MOANS", { 1.0f, 8.0f, 1.0f }, 1.0f);
    addFloat("unison_detune", "TEARFULNESS", { 0.0f, 50.0f }, 8.0f);
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "waveform", 1 }, "NIGHTMARE",
        StringArray { "Sine", "Saw", "Square", "Triangle" }, 1));
    addFloat("wave_shaping", "MALFORMATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("fm_amount", "MUTILATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("sub_level", "PARASITE", { 0.0f, 1.0f }, 0.0f);
    addFloat("noise_level", "ABYSS", { 0.0f, 1.0f }, 0.0f);
    addFloat("analog_drift", "INSTABILITY", { 0.0f, 1.0f }, 0.05f);
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "filter_type", 1 }, "STRANGULATION",
        StringArray { "Low-pass", "High-pass", "Band-pass", "Notch" }, 0));
    addFloat("filter_cutoff", "GAS", { 20.0f, 20000.0f, 0.0f, 0.35f }, 12000.0f);
    addFloat("filter_resonance", "HALLUCINATION", { 0.1f, 1.0f }, 0.2f);
    addFloat("filter_drive", "SUFFOCATION", { 0.0f, 1.0f }, 0.0f);
    addFloat("amp_attack", "PANIC", { 0.001f, 5.0f }, 0.01f);
    addFloat("amp_decay", "DECAY OF FLESH", { 0.001f, 5.0f }, 0.4f);
    addFloat("amp_sustain", "DESPAIR", { 0.0f, 1.0f }, 0.7f);
    addFloat("amp_release", "DEATH WISH", { 0.001f, 10.0f }, 0.6f);
    addFloat("master_output", "DEVOUR", { 0.0f, 1.0f }, 0.8f);
    return { p.begin(), p.end() };
}

void IllnessAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate;
    ampEnvelope.setSampleRate(sampleRate);
    filter.reset();
    juce::dsp::ProcessSpec spec { sampleRate, 512, (juce::uint32) getTotalNumOutputChannels() };
    filter.prepare(spec);
    filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    filter.setCutoffFrequency(12000.0f);
    filter.setResonance(0.2f);
    phase = 0.0;
}

void IllnessAudioProcessor::releaseResources()
{
    ampEnvelope.reset();
    filter.reset();
}

void IllnessAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (message.isNoteOn())
        {
            targetFrequency = (float) juce::MidiMessage::getMidiNoteInHertz(message.getNoteNumber());
            gate = true;
            ampEnvelope.noteOn();
        }
        else if (message.isNoteOff() || message.isAllNotesOff())
        {
            gate = false;
            ampEnvelope.noteOff();
        }
    }

    const auto level = parameters.getRawParameterValue("illness_level")->load();
    const auto waveform = (int) parameters.getRawParameterValue("waveform")->load();
    const auto shape = parameters.getRawParameterValue("wave_shaping")->load();
    const auto noiseLevel = parameters.getRawParameterValue("noise_level")->load();
    const auto subLevel = parameters.getRawParameterValue("sub_level")->load();
    const auto drift = parameters.getRawParameterValue("analog_drift")->load();
    const auto cutoff = parameters.getRawParameterValue("filter_cutoff")->load();
    const auto resonance = parameters.getRawParameterValue("filter_resonance")->load();
    const auto drive = parameters.getRawParameterValue("filter_drive")->load();
    const auto output = parameters.getRawParameterValue("master_output")->load();
    const auto filterMode = (int) parameters.getRawParameterValue("filter_type")->load();

    ampEnvelopeParameters.attack = parameters.getRawParameterValue("amp_attack")->load();
    ampEnvelopeParameters.decay = parameters.getRawParameterValue("amp_decay")->load();
    ampEnvelopeParameters.sustain = parameters.getRawParameterValue("amp_sustain")->load();
    ampEnvelopeParameters.release = parameters.getRawParameterValue("amp_release")->load();
    ampEnvelope.setParameters(ampEnvelopeParameters);

    filter.setCutoffFrequency(juce::jlimit(20.0f, 20000.0f, cutoff));
    filter.setResonance(juce::jlimit(0.1f, 1.0f, resonance));
    const juce::dsp::StateVariableTPTFilterType types[] = {
        juce::dsp::StateVariableTPTFilterType::lowpass,
        juce::dsp::StateVariableTPTFilterType::highpass,
        juce::dsp::StateVariableTPTFilterType::bandpass,
        juce::dsp::StateVariableTPTFilterType::notch
    };
    filter.setType(types[juce::jlimit(0, 3, filterMode)]);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        currentFrequency += (targetFrequency - currentFrequency) * 0.002f;
        const auto frequency = juce::jlimit(10.0f, (float) (currentSampleRate * 0.45),
            currentFrequency * (1.0f + drift * 0.002f * std::sin((float) phase * 0.013f)));
        const auto increment = juce::MathConstants<double>::twoPi * frequency / currentSampleRate;
        float osc = 0.0f;
        const auto p = (float) (phase / juce::MathConstants<double>::twoPi);
        if (waveform == 0) osc = std::sin((float) phase);
        else if (waveform == 1) osc = 2.0f * p - 1.0f;
        else if (waveform == 2) osc = p < 0.5f ? 1.0f : -1.0f;
        else osc = 1.0f - 4.0f * std::abs(p - 0.5f);

        const auto sub = std::sin((float) (phase * 0.5)) * subLevel;
        const auto noise = (random.nextFloat() * 2.0f - 1.0f) * noiseLevel;
        auto value = std::tanh((osc + sub + noise) * (1.0f + shape * 12.0f));
        value = std::tanh(value * (1.0f + drive * 12.0f));
        value = filter.processSample(0, value);
        value *= ampEnvelope.getNextSample() * level * output * 0.25f;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, value);
        phase += increment;
        if (phase >= juce::MathConstants<double>::twoPi)
            phase -= juce::MathConstants<double>::twoPi;
    }
}

juce::AudioProcessorEditor* IllnessAudioProcessor::createEditor()
{
    return new IllnessAudioProcessorEditor(*this);
}

void IllnessAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void IllnessAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new IllnessAudioProcessor();
}
