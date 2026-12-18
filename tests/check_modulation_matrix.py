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
if len(processor_destinations) != 21:
    fail(f"Expected Off + 20 destinations, found {len(processor_destinations)}")

# Choice indices are serialized in DAW projects. Matching UI and DSP lists is
# not enough: reordering both lists would silently redirect old saved routes.
expected_sources = [
    "Off", "LFO 1", "LFO 2", "AMP ENV", "FILTER ENV", "PARANOIA", "INSTABILITY"
]
expected_destinations = [
    "Off", "GAS / Cutoff", "HALLUCINATION / Resonance", "SUFFOCATION / Filter Drive",
    "CHOKING / Filter Env", "PRESSURE / Filter FM", "OBSTRUCTION / Mode Blend",
    "AGGRESSION / Self Osc", "REPETITION / Delay Feedback", "HAUNTED / Delay Wet",
    "BRUTALITY / Distortion Drive", "CONTAMINATION / Distortion Wet",
    "FLESH / Pitch (±24 semitones)", "POSSESSION / Osc Balance", "MALFORMATION / Wave Shape",
    "MUTILATION / Oscillator FM", "MADNESS / Ring Mod", "DISTORTED REALITY / Wavefold",
    "PARANOIA / Random Pitch", "DEGENERATION / Nonlinear Drive", "DISSOCIATION / FM",
]
if processor_sources != expected_sources:
    fail("MATRIX source choice indices changed; preserve saved project compatibility")
if processor_destinations != expected_destinations:
    fail("MATRIX destination choice indices changed; append new choices without reordering")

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

for destination in range(1, 21):
    if not re.search(rf'case\s+{destination}\s*:', PROCESSOR):
        fail(f"Destination index {destination} has no DSP route")

for source_case in range(1, 7):
    if not re.search(rf'case\s+{source_case}\s*:', PROCESSOR):
        fail(f"Source index {source_case} has no source implementation")

# Verify every destination is implemented inside the actual routing lambda.
route_match = re.search(
    r'const auto applyDestination = \[&\]\(int destination, float amount\)\s*\{(.*?)\n            \};',
    PROCESSOR, re.S
)
if not route_match:
    fail("Could not locate the modulation destination routing function")
route_body = route_match.group(1)
expected_routes = {
    1: "matrixCutoffOctaves += amount * 4.0f",
    2: "matrixResonance += amount * 0.45f",
    3: "matrixDrive += amount",
    4: "matrixEnvDepth += amount",
    5: "matrixFmAmount += amount",
    6: "matrixModeBlend += amount",
    7: "matrixAggression += amount",
    8: "matrixDelayFeedback += amount * 0.95f",
    9: "matrixDelayWet += amount",
    10: "matrixDistortionDrive += amount",
    11: "matrixDistortionWet += amount",
    12: "matrixOscPitch += amount * 24.0f",
    13: "matrixOscBalance += amount * 0.5f",
    14: "matrixOscShaping += amount * 0.5f",
    15: "matrixOscFm += amount * 0.5f",
    16: "matrixRingMod += amount * 0.5f",
    17: "matrixWavefold += amount * 0.5f",
    18: "matrixRandomPitch += amount * 0.5f",
    19: "matrixNonlinearDrive += amount * 0.5f",
    20: "matrixDissociationFm += amount * 0.5f",
}
for index, expression in expected_routes.items():
    if f"case {index}:" not in route_body or expression not in route_body:
        fail(f"Destination {index} does not accumulate the expected modulation")

# Ensure all eight routes are summed, depth is smoothed, and accumulated values
# are clamped before they reach filter, effects, and oscillator parameters.
for expression in (
    "for (int slot = 0; slot < 8; ++slot)",
    "matrixDepthSmoothers[(size_t) slot].setTargetValue",
    "matrixDepthSmoothers[(size_t) slot].getNextValue()",
    "juce::jlimit(0.0f, 0.95f,",
    "juce::jlimit(0.0f, 1.0f,",
    "juce::jlimit(-24.0f, 24.0f, matrixOscPitch)",
    "juce::jlimit(-0.5f, 0.5f, matrixOscBalance)",
    "juce::jlimit(-0.5f, 0.5f, matrixOscShaping)",
    "juce::jlimit(-0.5f, 0.5f, matrixOscFm)",
):
    if expression not in PROCESSOR:
        fail(f"Missing matrix summing, smoothing, or destination clamp: {expression}")

for required in (
    "matrixAmpEnvelope.noteOn()",
    "matrixAmpEnvelope.noteOff()",
    "matrixAmpEnvelope.getNextSample()",
    "controller == 64",
    "controller == 121",
    "controller == 120 || controller == 123",
    "matrixDestinationFades",
    "matrixQueuedDestinations",
    "destinationFade.isSmoothing()",
    "queuedDestination = requestedDestination",
    "if (destinationFade.isSmoothing())",
    "else if (requestedDestination != activeDestination)",
    "matrixSourceSmoothers",
):
    if required not in PROCESSOR and required not in HEADER:
        fail(f"Missing MIDI/smoothing safeguard: {required}")

# MIDI Reset All Controllers (CC121) must release notes held by sustain
# without discarding keys that are still physically held on that channel.
cc121_block = re.search(
    r'else if \(controller == 121\)(.*?)\n                \}\n                else if \(controller == 120',
    PROCESSOR, re.S
)
if not cc121_block:
    fail("Missing dedicated MIDI CC121 sustain-reset handling")
for required in (
    "sustainPedalDown[channel] = false",
    "for (auto& count : sustainedMidiNotes[channel])",
    "activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released)",
    "matrixAmpEnvelope.noteOff()",
):
    if required not in cc121_block.group(1):
        fail(f"MIDI CC121 does not safely release sustained MATRIX notes: {required}")
if "heldMidiNotes[channel]" in cc121_block.group(1):
    fail("MIDI CC121 must preserve physically held keys")
if "sustainedMidiNotes[channel]" not in cc121_block.group(1):
    fail("MIDI CC121 must clear sustain-held notes on the affected channel")

# Reset All Controllers must also centre the channel pitch wheel, including
# when no voice is active to receive the controller event.
if "void handlePitchWheel(int midiChannel, int wheelValue) override" not in HEADER:
    fail("Channel pitch bend must be captured even when no synth voice is active")
if "void handleController(int midiChannel, int controllerNumber, int controllerValue) override" not in HEADER:
    fail("MIDI CC121 does not reset channel pitch-bend state")
cc121_handler = HEADER[HEADER.index("void handleController"):HEADER.index("private:", HEADER.index("void handleController"))]
for required in (
    "if (controllerNumber == 121)",
    "channelPitchBends[(size_t) channel].store(0.0f, std::memory_order_relaxed)",
    "juce::Synthesiser::handlePitchWheel(midiChannel, 8192)",
    "juce::Synthesiser::handleController(midiChannel, controllerNumber, controllerValue)",
):
    if required not in cc121_handler:
        fail(f"MIDI CC121 pitch-bend reset is incomplete: {required}")

# The processor-side envelope and modulation sources must follow MIDI events
# at sample precision. A while-loop is required so multiple events sharing the
# same sample offset (e.g. chord note-ons) are all consumed before that sample.
for required in (
    "auto midiIterator = midi.begin();",
    "const auto midiEnd = midi.end();",
    "nextMidiSample = metadata.samplePosition;",
    "for (int sample = 0; sample < buffer.getNumSamples(); ++sample)",
    "while (hasNextMidiEvent && nextMidiSample <= sample)",
    "++midiIterator;",
    "hasNextMidiEvent = midiIterator != midiEnd;",
):
    if required not in PROCESSOR:
        fail(f"Missing sample-accurate MIDI event traversal: {required}")
midi_loop_start = PROCESSOR.index("while (hasNextMidiEvent && nextMidiSample <= sample)")
midi_loop_end = PROCESSOR.index("const auto cutoff =", midi_loop_start)
midi_loop = PROCESSOR[midi_loop_start:midi_loop_end]
if midi_loop.count("++midiIterator;") != 1:
    fail("MIDI traversal must advance once for every consumed event")
if "if (hasNextMidiEvent)" not in midi_loop or "nextMidiSample = metadata.samplePosition;" not in midi_loop:
    fail("MIDI traversal must fetch the next event and its exact sample offset")
if not (0 <= midi_loop.find("++midiIterator;") < midi_loop.find("nextMidiSample = metadata.samplePosition;")):
    fail("MIDI traversal must refresh event metadata after advancing")

# RELAPSE must restart its delay when a fresh MIDI phrase begins, while
# additional notes in a held chord must not repeatedly restart the fade-in.
note_on_start = PROCESSOR.find("if (nextMidiMessage.isNoteOn())")
note_off_start = PROCESSOR.find("else if (nextMidiMessage.isNoteOff())", note_on_start)
if note_on_start < 0 or note_off_start < 0:
    fail("Could not locate sample-accurate MIDI note-on handling")
note_on_body = PROCESSOR[note_on_start:note_off_start]
if "if (++activeMidiNoteCount == 1)" not in note_on_body:
    fail("LFO delay retrigger must be tied to the first note of a phrase")
if "lfoDelayElapsed = {};" not in note_on_body:
    fail("RELAPSE delay is not restarted on a new MIDI phrase")
if not (note_on_body.find("if (++activeMidiNoteCount == 1)") < note_on_body.find("lfoDelayElapsed = {};")):
    fail("RELAPSE delay reset must occur only inside the first-note transition")

# Keep the LFO waveform menu, DSP enum indices, and restored parameter
# values aligned. Choice order is serialized by APVTS and must not drift.
if '{ "Sine", "Triangle", "Saw", "Square", "Sample & Hold" }' not in EDITOR:
    fail("LFO waveform UI choice order no longer matches DSP indices")
if 'case 0: return std::sin(twoPi * phase)' not in PROCESSOR:
    fail("LFO waveform index 0 must remain Sine")
if 'case 1: return 1.0f - 4.0f * std::abs(phase - 0.5f)' not in PROCESSOR:
    fail("LFO waveform index 1 must remain Triangle")
if 'case 2: return 2.0f * phase - 1.0f' not in PROCESSOR:
    fail("LFO waveform index 2 must remain Saw")
if 'case 3: return phase < 0.5f ? 1.0f : -1.0f' not in PROCESSOR:
    fail("LFO waveform index 3 must remain Square")
if 'case 4: return lfoRandomValue[(size_t) lfo]' not in PROCESSOR:
    fail("LFO waveform index 4 must remain Sample & Hold")
if 'lfoWaveformSmoothers[(size_t) lfo].setCurrentAndTargetValue(' not in PROCESSOR:
    fail("LFO waveform smoother must initialize from restored APVTS state")
if 'juce::jlimit(0.0f, 4.0f,' not in PROCESSOR:
    fail("LFO waveform selector must be clamped to the five supported shapes")

# Host tempo must be finite and bounded before driving tempo-synced LFOs.
# LFO waveform selector automation must crossfade between adjacent shapes.
if "lfoWaveformSmoothers[lfo].setTargetValue(juce::jlimit(0.0f, 4.0f," not in PROCESSOR:
    fail("LFO waveform automation is not smoothed and bounded")
if "lfoWaveformSmoothers[(size_t) lfo].getNextValue()" not in PROCESSOR:
    fail("LFO waveform smoother is not consumed per sample")
if "waveformLower" not in PROCESSOR or "waveformUpper" not in PROCESSOR or "waveformBlend" not in PROCESSOR:
    fail("LFO waveform changes must interpolate between adjacent shapes")
if "std::isfinite(*bpm)" not in PROCESSOR:
    fail("Tempo-synced LFO must reject non-finite host BPM values")
if "float hostBpm = lastKnownHostBpm;" not in PROCESSOR or "lastKnownHostBpm = juce::jlimit(1.0f, 1000.0f, (float) *bpm);" not in PROCESSOR:
    fail("LFO sync must retain the last valid host tempo during temporary playhead gaps")
if "float lastKnownHostBpm = 120.0f;" not in HEADER:
    fail("Last valid host tempo state is missing")
if "juce::jlimit(1.0f, 1000.0f, (float) *bpm)" not in PROCESSOR:
    fail("Tempo-synced LFO host BPM must be bounded")
if "lfoSyncSmoothers" not in HEADER:
    fail("LFO tempo-sync transition smoother is missing")
if "hostBpmSmoother" not in HEADER:
    fail("Host BPM automation smoother is missing")
if "hostBpmSmoother.setTargetValue(hostBpm)" not in PROCESSOR:
    fail("Host tempo changes must be smoothed before reaching synced LFOs")
if "const auto smoothedHostBpm = hostBpmSmoother.getNextValue()" not in PROCESSOR:
    fail("Smoothed host BPM must be consumed once per audio sample")
if "(smoothedHostBpm / 60.0f) * multiplier" not in PROCESSOR:
    fail("Tempo divisions must use the smoothed host BPM")
if "lfoSyncSmoothers[(size_t) lfo].setCurrentAndTargetValue" not in PROCESSOR:
    fail("LFO sync smoother must initialize from restored APVTS state")
if "lfoSyncSmoothers[lfo].setTargetValue(juce::jlimit(0.0f, 5.0f," not in PROCESSOR:
    fail("LFO sync automation must be smoothed and bounded")
if "lfoSyncSmoothers[(size_t) lfo].getNextValue()" not in PROCESSOR:
    fail("LFO sync smoother is not consumed per sample")
if "if (syncLower == 0)" not in PROCESSOR or "firstSyncedRate - rate" not in PROCESSOR:
    fail("LFO Free-to-sync transition must interpolate from free rate")
if "const auto multiplier = syncMultipliers[lowerIndex]" not in PROCESSOR:
    fail("Adjacent tempo divisions must interpolate without a rate jump")
if "(smoothedHostBpm / 60.0f) * multiplier" not in PROCESSOR:
    fail("Tempo-synced LFO must derive rate from smoothed host BPM")

if "std::array<std::atomic<float>, 9> matrixOscillatorModulation" not in HEADER:
    fail("Oscillator modulation bridge is missing")
if "matrixOscillatorModulation" not in PROCESSOR:
    fail("Oscillator modulation bridge is not used by the processor")
# The synth is rendered before the matrix's per-sample control pass. Publishing
# every intermediate value would waste atomic traffic: only the block's final
# value is visible to voices in the following block.
if "if (sample == buffer.getNumSamples() - 1)" not in PROCESSOR:
    fail("Oscillator matrix values must be published once at the end of the block")
if PROCESSOR.count("matrixOscillatorModulation[0].store") != 1:
    fail("Unexpected duplicate oscillator matrix publication")

# Oscillator and PSYCHOSIS destinations cross the bridge into active voices,
# be smoothed there, and affect the intended synthesis controls. The current
# architecture deliberately publishes the block-end value for the next block;
# this is bounded block latency, not sample-accurate zero-latency modulation.
voice_block = PROCESSOR[:PROCESSOR.index("IllnessAudioProcessor::IllnessAudioProcessor")]
for required in (
    "matrixPitchSmoother.setTargetValue(matrixOscillatorModulation[0].load",
    "matrixBalanceSmoother.setTargetValue(matrixOscillatorModulation[1].load",
    "matrixShapingSmoother.setTargetValue(matrixOscillatorModulation[2].load",
    "matrixFmSmoother.setTargetValue(matrixOscillatorModulation[3].load",
    "matrixRingModSmoother.setTargetValue(matrixOscillatorModulation[4].load",
    "matrixWavefoldSmoother.setTargetValue(matrixOscillatorModulation[5].load",
    "matrixRandomPitchSmoother.setTargetValue(matrixOscillatorModulation[6].load",
    "matrixNonlinearDriveSmoother.setTargetValue(matrixOscillatorModulation[7].load",
    "matrixDissociationFmSmoother.setTargetValue(matrixOscillatorModulation[8].load",
    "matrixPitchSmoother.getNextValue()",
    "matrixBalanceSmoother.getNextValue()",
    "matrixShapingSmoother.getNextValue()",
    "matrixFmSmoother.getNextValue()",
    "matrixRingModSmoother.getNextValue()",
    "matrixWavefoldSmoother.getNextValue()",
    "matrixRandomPitchSmoother.getNextValue()",
    "matrixNonlinearDriveSmoother.getNextValue()",
    "matrixDissociationFmSmoother.getNextValue()",
    "(bend + randomPitch + matrixPitch) / 12.0f",
):
    if required not in voice_block:
        fail(f"Oscillator MATRIX bridge is not fully consumed and smoothed: {required}")
if "Voices have already rendered this block" not in PROCESSOR:
    fail("Oscillator MATRIX block-latency contract is not documented at publication")

# Audio-rate DSP must use a cached atomic pointer, not perform APVTS lookup per sample.
if PROCESSOR.count('parameters.getRawParameterValue("distortion_type")') != 1:
    fail("Distortion type should be looked up once during prepareToPlay")
if "distortionTypeParam->load(std::memory_order_relaxed)" not in PROCESSOR:
    fail("Cached distortion type parameter is not used in DSP")
if PROCESSOR.count("distortionTypeParam->load(std::memory_order_relaxed)") != 1:
    fail("Distortion mode must be read exactly once per audio block")

# Verify the eight APVTS routes have stable, complete parameter definitions.
parameter_block = re.search(
    r'for \(int slot = 1; slot <= 8; \+\+slot\)(.*?)return \{ p\.begin\(\), p\.end\(\) \};',
    PROCESSOR, re.S
)
if not parameter_block:
    fail("Could not locate the eight-slot APVTS parameter definitions")
parameter_body = parameter_block.group(1)
for required in (
    '"matrix" + suffix + "_source"',
    '"matrix" + suffix + "_destination"',
    '"matrix" + suffix + "_depth"',
    '{ -1.0f, 1.0f }',
    'slot == 1 ? 1 : (slot == 2 ? 2 : 0)',
):
    if required not in parameter_body:
        fail(f"Missing MATRIX parameter definition/default: {required}")

# Every route must expose exactly one source, target, and depth control in the UI.
editor_block = re.search(
    r'for \(int slot = 1; slot <= 8; \+\+slot\)(.*?)addSlider\("AFTERMATH"',
    EDITOR, re.S
)
if not editor_block:
    fail("Could not locate the MATRIX editor controls")
editor_body = editor_block.group(1)
for required in (
    'addChoice("MATRIX", "matrix" + suffix + "_source"',
    'addChoice("MATRIX", "matrix" + suffix + "_destination"',
    'addSlider("MATRIX", "matrix" + suffix + "_depth"',
):
    if editor_body.count(required) != 1:
        fail(f"MATRIX editor must define each route control once: {required}")

# Verify cached APVTS route pointers are populated during prepareToPlay and
# consumed in the audio callback; this catches null/stale routing after reloads.
for required in (
    'matrixSourceParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_source")',
    'matrixDestinationParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_destination")',
    'matrixDepthParams[(size_t) slot] = parameters.getRawParameterValue("matrix" + suffix + "_depth")',
    'matrixSourceParams[(size_t) slot]->load(std::memory_order_relaxed)',
    'matrixDestinationParams[(size_t) slot]->load(std::memory_order_relaxed)',
    'matrixDepthParams[(size_t) slot]->load(std::memory_order_relaxed)',
):
    if required not in PROCESSOR:
        fail(f"Missing cached MATRIX parameter lifecycle: {required}")

# The processor-side AMP envelope must be initialized for each sample rate and
# reset on prepare; oscillator modulation must not leak across reinitialization.
for required in (
    'matrixAmpEnvelope.setSampleRate(sampleRate)',
    'matrixAmpEnvelope.setParameters(initialAmpEnvelope)',
    'matrixAmpEnvelope.reset()',
    'for (auto& modulation : matrixOscillatorModulation)',
    'modulation.store(0.0f, std::memory_order_relaxed)',
):
    if required not in PROCESSOR:
        fail(f"Missing MATRIX prepare/reset safeguard: {required}")

# MATRIX routing is part of APVTS state, so project save/load must serialize the
# full tree and replace it on restore without a separate transient-only store.
if 'auto state = parameters.copyState();' not in PROCESSOR:
    fail("Project save no longer serializes the complete APVTS state")
if 'parameters.replaceState(restoredState);' not in PROCESSOR:
    fail("Project restore no longer restores the complete APVTS state")

# Releasing the audio device or rejecting an oversized host block must
# clear the oscillator bridge so old modulation cannot leak into a later run.
release_block = re.search(
    r'void IllnessAudioProcessor::releaseResources\(\)\s*\{(.*?)\n\}', PROCESSOR, re.S
)
if not release_block:
    fail("Could not locate releaseResources reset handling")
for required in (
    "matrixOscillatorModulation",
    "modulation.store(0.0f, std::memory_order_relaxed)",
    "matrixAmpEnvelope.reset()",
    "filterEnvelope.reset()",
):
    if required not in release_block.group(1):
        fail(f"Missing MATRIX/audio reset safeguard in releaseResources: {required}")

oversize_guard = re.search(
    r'if \(buffer.getNumSamples\(\) > preparedSamples.*?\n    \}', PROCESSOR, re.S
)
if not oversize_guard:
    fail("Could not locate oversized-host-block safety guard")
if "matrixOscillatorModulation" not in oversize_guard.group(0):
    fail("Oversized host blocks must clear the oscillator MATRIX bridge")

print(
    "PASS: MATRIX regression audit — "
    f"{len(processor_sources)-1} sources, "
    f"{len(processor_destinations)-1} destinations, "
    "8 routes, UI/APVTS/DSP indices aligned, MIDI and smoothing guards present."
)

# Sustain pedal release (CC64) must release only sustain-held notes on that
# channel and must not terminate shared envelopes while another channel is held.
cc64_block = re.search(
    r'if \(controller == 64\)(.*?)\n                \}\n                else if \(controller == 121',
    PROCESSOR, re.S
)
if not cc64_block:
    fail("Missing dedicated MIDI CC64 sustain-pedal handling")
cc64_body = cc64_block.group(1)
for required in (
    "sustainPedalDown[channel] && !pedalDown",
    "for (auto& count : sustainedMidiNotes[channel])",
    "released += count",
    "count = 0",
    "activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released)",
    "if (activeMidiNoteCount == 0)",
    "filterEnvelope.noteOff()",
    "matrixAmpEnvelope.noteOff()",
    "sustainPedalDown[channel] = pedalDown",
):
    if required not in cc64_body:
        fail(f"Unsafe MIDI CC64 sustain release: missing {required}")

# CC120/123 are channel-scoped; All Sound Off resets immediately, while
# All Notes Off enters the envelope release stage.
cc120_block = re.search(
    r'else if \(controller == 120 \|\| controller == 123\)(.*?)\n                \}',
    PROCESSOR, re.S
)
if not cc120_block:
    fail("Missing MIDI CC120/123 handling")
cc120_body = cc120_block.group(1)
for required in (
    "heldMidiNotes[channel][note] = 0",
    "sustainedMidiNotes[channel][note] = 0",
    "activeMidiNoteCount = juce::jmax(0, activeMidiNoteCount - released)",
    "if (activeMidiNoteCount == 0)",
    "if (controller == 120)",
    "filterEnvelope.reset()",
    "matrixAmpEnvelope.reset()",
    "filterEnvelope.noteOff()",
    "matrixAmpEnvelope.noteOff()",
):
    if required not in cc120_body:
        fail(f"Unsafe MIDI channel panic/all-notes-off handling: missing {required}")
