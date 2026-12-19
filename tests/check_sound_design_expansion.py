from pathlib import Path

processor = Path("Source/PluginProcessor.cpp").read_text(encoding="utf-8")
editor = Path("Source/PluginEditor.cpp").read_text(encoding="utf-8")

# The original four oscillator choices remain first and in the same order.
choices = 'StringArray { "Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant" }'
assert processor.count(choices) == 2, "Both APVTS oscillator selectors must expose the same seven choices."
assert editor.count('"Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant"') == 2, \
    "Both visible oscillator selectors must expose the same seven choices."

# New waveforms are implemented in the shared oscillator renderer.
for marker in ("case 4:", "case 5:", "case 6:", "organWeights", "formantWeights", "polyBlep"):
    assert marker in processor, f"Missing oscillator implementation marker: {marker}"

# Both oscillators must interpolate through the complete choice range.
for marker in (
    "juce::jlimit(0, 6, (int) std::floor(waveB))",
    "juce::jmin(6, waveBLower + 1)",
    "juce::jlimit(0, 6, (int) std::floor(waveA))",
    "juce::jmin(6, waveALower + 1)",
):
    assert marker in processor, f"Oscillator choice range was not extended safely: {marker}"

# Additive spectra are explicitly bounded below Nyquist.
assert "std::floor(0.45f / increment)" in processor
assert "organWeights { 0.24f, 1.0f, 0.16f, 0.72f, 0.10f, 0.48f }" in processor, \\
    "Organ spectrum should emphasize even harmonics for a hollow pipe-like character."
print("Sound design expansion audit passed.")
