#include "PluginEditor.h"

namespace
{
    const juce::Colour backgroundColour(0xff100d10);
    const juce::Colour panelColour(0xff21191e);
    const juce::Colour accentColour(0xff8e3948);
    const juce::Colour textColour(0xffe0d0d3);
    const juce::Colour mutedColour(0xffa77b83);
}

IllnessAudioProcessorEditor::IllnessAudioProcessorEditor(IllnessAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1160, 900);

    addSlider("FLESH", "illness_level", "ILLNESS");
    addSlider("FLESH", "unison_voices", "MOANS");
    addSlider("FLESH", "unison_detune", "TEARFULNESS");
    addChoice("FLESH", "waveform", "NIGHTMARE", { "Sine", "Saw", "Square", "Triangle" });
    addChoice("FLESH", "waveform2", "SECOND FLESH", { "Sine", "Saw", "Square", "Triangle" });
    addSlider("FLESH", "osc2_level", "SECOND OSCILLATOR");
    addSlider("FLESH", "osc_balance", "POSSESSION");
    addSlider("FLESH", "wave_shaping", "MALFORMATION");
    addSlider("FLESH", "fm_amount", "MUTILATION");
    addSlider("FLESH", "sub_level", "PARASITE");
    addSlider("FLESH", "noise_level", "ABYSS");
    addSlider("FLESH", "analog_drift", "INSTABILITY");

    addChoice("FILTER", "filter_type", "STRANGULATION", { "Low-pass", "High-pass", "Band-pass", "Notch" });
    addSlider("FILTER", "filter_cutoff", "GAS");
    addSlider("FILTER", "filter_resonance", "HALLUCINATION");
    addSlider("FILTER", "filter_drive", "SUFFOCATION");
    addSlider("FILTER", "filter_env_depth", "CHOKING");
    addSlider("FILTER", "filter_fm_amount", "PRESSURE");
    addSlider("FILTER", "filter_fm_rate", "FILTER FM RATE");
    addSlider("FILTER", "filter_mode_blend", "OBSTRUCTION");
    addSlider("FILTER", "filter_self_osc", "AGGRESSION");

    addSlider("MOD", "ring_mod_amount", "MADNESS");
    addSlider("MOD", "ring_mod_frequency", "DELIRIUM");
    addSlider("MOD", "wavefold_amount", "DISTORTED REALITY");
    addSlider("MOD", "dissociation_fm", "DISSOCIATION");
    addSlider("MOD", "random_pitch_amount", "PARANOIA");
    addSlider("MOD", "nonlinear_drive", "DEGENERATION");

    for (int n = 1; n <= 2; ++n)
    {
        const auto suffix = juce::String(n);
        addSlider("LFO", "lfo" + suffix + "_rate", "TREMORS " + suffix);
        addSlider("LFO", "lfo" + suffix + "_amount", "AGONY " + suffix);
        addSlider("LFO", "lfo" + suffix + "_randomness", "SEIZURE " + suffix);
        addChoice("LFO", "lfo" + suffix + "_waveform", "CONVULSION " + suffix,
                  { "Sine", "Triangle", "Saw", "Square", "Sample & Hold" });
        addSlider("LFO", "lfo" + suffix + "_shape", "SPASM " + suffix);
        addSlider("LFO", "lfo" + suffix + "_delay", "RELAPSE " + suffix);
        addChoice("LFO", "lfo" + suffix + "_sync", "CONTAGION " + suffix,
                  { "Free", "1/1", "1/2", "1/4", "1/8", "1/16" });
        addSlider("LFO", "lfo" + suffix + "_phase", "DISORDER " + suffix);
    }

    addSlider("ENV", "amp_attack", "PANIC");
    addSlider("ENV", "amp_decay", "DECAY OF FLESH");
    addSlider("ENV", "amp_sustain", "DESPAIR");
    addSlider("ENV", "amp_release", "DEATH WISH");
    addSlider("ENV", "trauma_curve", "TRAUMA");
    addSlider("ENV", "filter_attack", "FILTER PANIC");
    addSlider("ENV", "filter_decay", "FILTER DECAY");
    addSlider("ENV", "filter_sustain", "FILTER SUSTAIN");
    addSlider("ENV", "filter_release", "FILTER RELEASE");

    addSlider("AFTERMATH", "reverb_room_size", "HAUNTING");
    addSlider("AFTERMATH", "reverb_decay", "ETERNITY");
    addSlider("AFTERMATH", "reverb_damping", "COLDNESS");
    addSlider("AFTERMATH", "reverb_predelay", "DISTANCE");
    addSlider("AFTERMATH", "reverb_wet", "GHOSTS");
    addSlider("AFTERMATH", "delay_feedback", "REPETITION");
    addSlider("AFTERMATH", "delay_time", "AFTERLIFE");
    addSlider("AFTERMATH", "delay_width", "CONFUSION");
    addSlider("AFTERMATH", "delay_tone", "DECAYING");
    addSlider("AFTERMATH", "delay_wet", "HAUNTED");
    addSlider("AFTERMATH", "distortion_drive", "BRUTALITY");
    addChoice("AFTERMATH", "distortion_type", "DESTRUCTION",
              { "Soft Clip", "Hard Clip", "Fold", "Asymmetric" });
    addSlider("AFTERMATH", "distortion_tone", "ROTTEN");
    addSlider("AFTERMATH", "distortion_compression", "COLLAPSE");
    addSlider("AFTERMATH", "distortion_wet", "CONTAMINATION");
    addSlider("AFTERMATH", "chorus_depth", "MUTATION");
    addSlider("AFTERMATH", "chorus_rate", "SHIVER");
    addSlider("AFTERMATH", "chorus_voices", "MULTIPLICATION");
    addSlider("AFTERMATH", "chorus_width", "DISPLACEMENT");
    addSlider("AFTERMATH", "chorus_wet", "DISTORTION OF SELF");
    addSlider("AFTERMATH", "compressor_threshold", "CRUSH");
    addSlider("AFTERMATH", "compressor_ratio", "SUFFOCATION");
    addSlider("AFTERMATH", "compressor_attack", "COLLAPSED");
    addSlider("AFTERMATH", "compressor_release", "RECOVERY");
    addSlider("AFTERMATH", "compressor_makeup", "PULSE");

    addSlider("FINAL DECAY", "final_fx_wet", "VOID");
    addSlider("FINAL DECAY", "final_saturation", "DREADFULNESS");
    addSlider("FINAL DECAY", "final_soft_clip", "COLLAPSE");
    addSlider("FINAL DECAY", "master_output", "DEVOUR");
    addSlider("FINAL DECAY", "master_limiter", "DEATH");

    for (int i = 0; i < pageNames.size(); ++i)
    {
        auto button = std::make_unique<juce::TextButton>(pageNames[i]);
        button->setClickingTogglesState(true);
        button->setRadioGroupId(9001);
        button->setColour(juce::TextButton::buttonColourId, panelColour);
        button->setColour(juce::TextButton::buttonOnColourId, accentColour);
        button->setColour(juce::TextButton::textColourOffId, mutedColour);
        button->setColour(juce::TextButton::textColourOnId, textColour);
        button->onClick = [this, i] { selectPage(i); };
        addAndMakeVisible(*button);
        pageButtons.push_back(std::move(button));
    }
    pageButtons.front()->setToggleState(true, juce::dontSendNotification);
    selectPage(0);
}

void IllnessAudioProcessorEditor::addSlider(const juce::String& page, const juce::String& id,
                                             const juce::String& title)
{
    auto control = std::make_unique<Control>();
    control->page = page;
    control->parameterID = id;
    control->title = title;
    control->label.setText(title, juce::dontSendNotification);
    control->label.setJustificationType(juce::Justification::centred);
    control->label.setColour(juce::Label::textColourId, textColour);
    control->label.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    control->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    control->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 82, 20);
    control->slider.setColour(juce::Slider::rotarySliderFillColourId, accentColour);
    control->slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff49343b));
    control->slider.setColour(juce::Slider::thumbColourId, textColour);
    control->slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    control->slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    control->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, id, control->slider);
    addAndMakeVisible(control->label);
    addAndMakeVisible(control->slider);
    controls.push_back(std::move(control));
}

void IllnessAudioProcessorEditor::addChoice(const juce::String& page, const juce::String& id,
                                              const juce::String& title, const juce::StringArray& choices)
{
    auto control = std::make_unique<Control>();
    control->page = page;
    control->parameterID = id;
    control->title = title;
    control->isChoice = true;
    control->label.setText(title, juce::dontSendNotification);
    control->label.setJustificationType(juce::Justification::centred);
    control->label.setColour(juce::Label::textColourId, textColour);
    control->label.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    for (int i = 0; i < choices.size(); ++i)
        control->combo.addItem(choices[i], i + 1);
    control->combo.setColour(juce::ComboBox::backgroundColourId, panelColour);
    control->combo.setColour(juce::ComboBox::textColourId, textColour);
    control->combo.setColour(juce::ComboBox::outlineColourId, accentColour);
    control->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, id, control->combo);
    addAndMakeVisible(control->label);
    addAndMakeVisible(control->combo);
    controls.push_back(std::move(control));
}

void IllnessAudioProcessorEditor::selectPage(int pageIndex)
{
    activePage = juce::jlimit(0, pageNames.size() - 1, pageIndex);
    for (int i = 0; i < (int) pageButtons.size(); ++i)
        pageButtons[(size_t) i]->setToggleState(i == activePage, juce::dontSendNotification);
    updatePageVisibility();
    resized();
    repaint();
}

void IllnessAudioProcessorEditor::updatePageVisibility()
{
    const auto selectedPage = pageNames[activePage];
    for (auto& control : controls)
    {
        const bool visible = control->page == selectedPage;
        control->label.setVisible(visible);
        if (control->isChoice)
            control->combo.setVisible(visible);
        else
            control->slider.setVisible(visible);
    }
}

void IllnessAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(backgroundColour);
    g.setColour(accentColour);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(10.0f), 16.0f, 2.0f);

    g.setColour(textColour);
    g.setFont(juce::Font(juce::FontOptions(34.0f, juce::Font::bold)));
    g.drawText("ILLNESS", 28, 18, getWidth() - 56, 46, juce::Justification::centredLeft);
    g.setColour(mutedColour);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText("BIO-HORROR SYNTHESIZER  /  ANALOG ORGANIC ENGINE",
               30, 65, getWidth() - 60, 22, juce::Justification::centredLeft);

    g.setColour(panelColour);
    g.fillRoundedRectangle(juce::Rectangle<float>(22.0f, 132.0f,
                              (float) getWidth() - 44.0f, (float) getHeight() - 154.0f), 12.0f);
    g.setColour(accentColour.withAlpha(0.65f));
    g.drawRoundedRectangle(juce::Rectangle<float>(22.0f, 132.0f,
                              (float) getWidth() - 44.0f, (float) getHeight() - 154.0f), 12.0f, 1.0f);
    g.setColour(textColour);
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText(pageNames[activePage], 42, 145, getWidth() - 84, 26, juce::Justification::centredLeft);
}

void IllnessAudioProcessorEditor::resized()
{
    const int margin = 24;
    const int gap = 8;
    const int buttonY = 94;
    const int buttonH = 30;
    const int buttonW = (getWidth() - margin * 2 - gap * (pageButtons.size() - 1)) / pageButtons.size();
    for (int i = 0; i < (int) pageButtons.size(); ++i)
        pageButtons[(size_t) i]->setBounds(margin + i * (buttonW + gap), buttonY, buttonW, buttonH);

    const int left = 40;
    const int top = 184;
    const int areaW = getWidth() - 80;
    const int areaH = getHeight() - 224;
    const int columns = 5;
    const int rows = 6;
    const int cellW = areaW / columns;
    const int cellH = areaH / rows;
    int index = 0;
    for (auto& control : controls)
    {
        if (control->page != pageNames[activePage])
            continue;
        const int col = index % columns;
        const int row = index / columns;
        const int x = left + col * cellW;
        const int y = top + row * cellH;
        control->label.setBounds(x + 4, y, cellW - 8, 22);
        if (control->isChoice)
            control->combo.setBounds(x + 12, y + 34, cellW - 24, 34);
        else
            control->slider.setBounds(x + 8, y + 22, cellW - 16, cellH - 26);
        ++index;
    }
}
