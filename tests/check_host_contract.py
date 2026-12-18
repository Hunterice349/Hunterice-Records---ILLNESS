#!/usr/bin/env python3
"""Regression checks for the JUCE host/MIDI contract and reported effect tails."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "Source/PluginProcessor.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")

def require(fragment: str, description: str, source: str) -> None:
    if fragment not in source:
        print(f"FAIL: {description}")
        sys.exit(1)

# ILLNESS must be exposed as a MIDI instrument, not an audio/MIDI effect.
for fragment, description in (
    ("bool acceptsMidi() const override { return true; }", "accept incoming MIDI"),
    ("bool producesMidi() const override { return false; }", "do not advertise MIDI output"),
    ("bool isMidiEffect() const override { return false; }", "remain an instrument plugin"),
    ("double getTailLengthSeconds() const override;", "expose effect tail to the host"),
):
    require(fragment, description, HEADER)

# FL Studio/Ableton commonly instantiate instruments on mono or stereo tracks.
for fragment, description in (
    ("if (layouts.inputBuses.size() != 0)", "reject unsupported audio input buses"),
    ("output == juce::AudioChannelSet::mono()", "accept mono output"),
    ("output == juce::AudioChannelSet::stereo()", "accept stereo output"),
    ("void IllnessAudioProcessor::processBlock", "provide audio callback"),
    ("synthesiser.renderNextBlock(buffer, midi, 0, buffer.getNumSamples())",
     "render incoming MIDI events into audio"),
):
    require(fragment, description, SOURCE)

# Host tail reporting must include instrument release and active time-based effects.
for fragment, description in (
    ('parameters.getRawParameterValue("amp_release")', "include amp release"),
    ('parameters.getRawParameterValue("final_fx_wet")', "respect global FX bypass"),
    ('parameters.getRawParameterValue("reverb_wet")', "include reverb tail"),
    ('parameters.getRawParameterValue("delay_wet")', "include delay tail"),
    ('parameters.getRawParameterValue("delay_feedback")', "account for delay feedback"),
    ('parameters.getRawParameterValue("chorus_wet")', "include chorus tail"),
    ("std::log(0.001)", "estimate delay repeats to -60 dB"),
    ("return juce::jmin(300.0, tailSeconds)", "bound host-reported tail"),
):
    require(fragment, description, SOURCE)

print("PASS: host contract and effect-tail regression audit")
