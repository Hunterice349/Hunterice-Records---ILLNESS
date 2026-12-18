#include "PluginEditor.h"

IllnessAudioProcessorEditor::IllnessAudioProcessorEditor(IllnessAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1160, 900);
}

void IllnessAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff100d10));
    g.setColour(juce::Colour(0xff7f303d));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(12.0f), 18.0f, 2.0f);
    g.setColour(juce::Colour(0xffd5c5c8));
    g.setFont(juce::Font(juce::FontOptions(34.0f, juce::Font::bold)));
    g.drawText("ILLNESS", 32, 24, getWidth() - 64, 48, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffa77b83));
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.drawText("BIO-HORROR SYNTHESIZER  /  FLESH GENERATOR", 34, 76, getWidth() - 68, 24,
               juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff30242a));
    g.drawRoundedRectangle(juce::Rectangle<float>(28.0f, 120.0f, (float) getWidth() - 56.0f,
                              (float) getHeight() - 150.0f), 12.0f, 1.0f);
    g.setColour(juce::Colour(0xffb98a93));
    g.setFont(juce::Font(juce::FontOptions(16.0f)));
    g.drawText("FLESH  •  FILTER  •  MOD  •  LFO  •  ENV  •  FX  •  FINAL DECAY",
               48, 142, getWidth() - 96, 28, juce::Justification::centred);
    g.setColour(juce::Colour(0xff80616a));
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawText("Interface shell — supplied instrument body and visual modules will be integrated here.",
               60, 210, getWidth() - 120, 60, juce::Justification::centred);
}

void IllnessAudioProcessorEditor::resized()
{
}
