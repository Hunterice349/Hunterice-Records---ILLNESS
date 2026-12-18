#!/usr/bin/env python3
"""Static regression checks for ILLNESS modulation-matrix wiring.

These checks do not replace audio/DAW listening tests; they catch accidental
parameter/UI routing drift before the Windows VST3 build is published.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
PROCESSOR = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")
EDITOR = (ROOT / "Source/PluginEditor.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "Source/PluginProcessor.h").read_text(encoding="utf-8")

def fail(message: str) -> None:
    print(f"FAIL: {message}")
    sys.exit(1)

def quoted_array(source: str, name: str) -> list[str]:
    match = re.search(
        rf'(?:StringArray|juce::StringArray)\s+{re.escape(name)}\s*\{{(.*?)\}}\s*;',
        source, re.S
    )
    if not match:
        fail(f"Could not find {name} choice list")
    return re.findall(r'"([^"]*)"', match.group(1))

processor_sources = quoted_array(PROCESSOR, "matrixSources")
editor_sources = quoted_array(EDITOR, "matrixSources")
processor_destinations = quoted_array(PROCESSOR, "matrixDestinations")
editor_destinations = quoted_array(EDITOR, "matrixDestinations")

if processor_sources != editor_sources:
    fail("MATRIX source choices differ between processor and editor")
if processor_destinations != editor_destinations:
    fail("MATRIX destination choices differ between processor and editor")
if len(processor_sources) != 7:
    fail(f"Expected 7 sources including Off, found {len(processor_sources)}")
if len(processor_destinations) != 16:
    fail(f"Expected Off + 15 destinations, found {len(processor_destinations)}")

# Both processor and editor construct all eight parameter IDs from the
# slot number; verify the shared construction pattern and the complete 1..8 loop.
for source in (PROCESSOR, EDITOR):
    if '"matrix" + suffix + "_source"' not in source:
        fail("Missing MATRIX source parameter/attachment construction")
    if '"matrix" + suffix + "_destination"' not in source:
        fail("Missing MATRIX destination parameter/attachment construction")
    if '"matrix" + suffix + "_depth"' not in source:
        fail("Missing MATRIX depth parameter/attachment construction")
    if "slot <= 8" not in source and "slot < 8" not in source:
        fail("MATRIX construction does not cover all eight slots")

for destination in range(1, 16):
    if not re.search(rf'case\s+{destination}\s*:', PROCESSOR):
        fail(f"Destination index {destination} has no DSP route")

for source_case in range(1, 7):
    if not re.search(rf'case\s+{source_case}\s*:', PROCESSOR):
        fail(f"Source index {source_case} has no source implementation")

for required in (
    "matrixAmpEnvelope.noteOn()",
    "matrixAmpEnvelope.noteOff()",
    "matrixAmpEnvelope.getNextSample()",
    "controller == 64",
    "controller == 120 || controller == 123",
    "matrixDestinationFades",
    "matrixSourceSmoothers",
):
    if required not in PROCESSOR and required not in HEADER:
        fail(f"Missing MIDI/smoothing safeguard: {required}")

if "std::array<std::atomic<float>, 4> matrixOscillatorModulation" not in HEADER:
    fail("Oscillator modulation bridge is missing")
if "matrixOscillatorModulation" not in PROCESSOR:
    fail("Oscillator modulation bridge is not used by the processor")

# Audio-rate DSP must use a cached atomic pointer, not perform APVTS lookup per sample.
if PROCESSOR.count('parameters.getRawParameterValue("distortion_type")') != 1:
    fail("Distortion type should be looked up once during prepareToPlay")
if "distortionTypeParam->load(std::memory_order_relaxed)" not in PROCESSOR:
    fail("Cached distortion type parameter is not used in DSP")

print(
    "PASS: MATRIX regression audit — "
    f"{len(processor_sources)-1} sources, "
    f"{len(processor_destinations)-1} destinations, "
    "8 routes, UI/APVTS/DSP indices aligned, MIDI and smoothing guards present."
)
