#!/usr/bin/env python3
"""Regression checks for low-CPU oscillator rendering in the real-time voice path."""
from pathlib import Path

source = Path("Source/PluginProcessor.cpp").read_text(encoding="utf-8")

start = source.index("for (int u = 0; u < maxUnisonVoices; ++u)")
end = source.index("// Equal-power normalization", start)
voice_loop = source[start:end]

assert "if (voiceWeight > 0.0f)" in voice_loop, "Silent unison layers must not render oscillator waveforms."
assert "waveBMix > 0.000001f" in voice_loop, "Second modulator waveform should render only during an actual morph."
assert "waveAMix > 0.000001f" in voice_loop, "Second primary waveform should render only during an actual morph."
assert voice_loop.index("if (voiceWeight > 0.0f)") < voice_loop.index("renderWave(waveBLower"), \
    "Inactive layers must be skipped before oscillator evaluation."
assert voice_loop.index("phase1[(size_t) u] += incA;") > voice_loop.index("if (voiceWeight > 0.0f)"), \
    "All layer phases must keep advancing so re-enabled layers remain phase-coherent."
assert voice_loop.index("phase2[(size_t) u] += incB;") > voice_loop.index("if (voiceWeight > 0.0f)"), \
    "All layer phases must keep advancing so re-enabled layers remain phase-coherent."

print("PASS: inactive unison layers and unused morph endpoints are skipped safely.")
