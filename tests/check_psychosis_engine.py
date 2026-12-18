#!/usr/bin/env python3
"""Static regression checks for the ILLNESS PSYCHOSIS ENGINE."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")

def require(fragment: str, description: str) -> None:
    if fragment not in SOURCE:
        print(f"FAIL: {description}")
        sys.exit(1)

# All five audible PSYCHOSIS controls remain attached to the voice DSP.
for parameter in (
    'ringModAmount(state, "ring_mod_amount")',
    'ringModFrequency(state, "ring_mod_frequency")',
    'wavefoldAmount(state, "wavefold_amount")',
    'randomPitchAmount(state, "random_pitch_amount")',
    'nonlinearDrive(state, "nonlinear_drive")',
    'dissociationFm(state, "dissociation_fm")',
):
    require(parameter, f"missing voice parameter binding: {parameter}")

# Verify independent ring modulation, folding, nonlinear saturation and FM paths.
for fragment, description in (
    ("ringSignal = signal * ringCarrier", "ring modulation signal path"),
    ("std::asin(std::sin(signal * (1.0f + foldAmount * 20.0f)))", "wavefolding transfer"),
    ("std::atan(signal * drive) / std::atan(drive)", "normalized nonlinear saturation"),
    ("dissociationAmount * 0.3f", "independent DISSOCIATION FM"),
    ("randomPitchDepth * 12.0f", "bounded one-octave PARANOIA depth"),
    ("dcBlockerCoefficient = std::exp(-twoPi * 2.0f / (float) getSampleRate())", "sample-rate-aware DC blocker"),
    ("std::isfinite(dcBlocked)", "non-finite DC blocker protection"),
    ("std::isfinite(signal) ? signal : 0.0f", "sanitize signal before storing blocker history"),
    ("dcBlockerCoefficient = std::exp(-twoPi * 2.0f / (float) getSampleRate());\n        updateEnvelope();",
     "refresh blocker coefficient for current host sample rate"),
):
    require(fragment, description)

# The blocker is reset for a reused voice and runs before the amp envelope.
require("dcBlockerInput = 0.0f;", "DC blocker input reset on note start")
require("dcBlockerOutput = 0.0f;", "DC blocker output reset on note start")
require("signal = dcBlockerOutput;", "DC blocker is in the per-sample signal path")

print("PASS: PSYCHOSIS ENGINE regression audit")
