from pathlib import Path

editor = Path("Source/PluginEditor.cpp").read_text(encoding="utf-8")

required_help = [
    'if (id == "illness_level")',
    'if (id == "filter_cutoff")',
    'if (id == "ring_mod_amount")',
    'id.startsWith("lfo") && id.endsWith("_rate")',
    'id.startsWith("matrix") && id.endsWith("_source")',
    'id.startsWith("matrix") && id.endsWith("_destination")',
    'id.startsWith("amp_")',
    'id.startsWith("reverb_")',
    'id.startsWith("delay_")',
    'id.startsWith("distortion_")',
    'id.startsWith("chorus_")',
    'id.startsWith("compressor_")',
    'if (id == "master_limiter")',
]
for token in required_help:
    assert token in editor, f"Missing musician guidance: {token}"

assert "control->label.setTooltip(parameterHelp(id));" in editor
assert "control->slider.setTooltip(parameterHelp(id));" in editor
assert "control->combo.setTooltip(parameterHelp(id));" in editor
assert "button->setTooltip(pageTips[i]);" in editor

# This is a UI-only usability layer: stable host parameter identity and DSP
# implementation must remain untouched by the guidance change.
processor = Path("Source/PluginProcessor.cpp").read_text(encoding="utf-8")
for stable_id in ['"illness_level"', '"filter_cutoff"', '"matrix1_source"', '"master_output"']:
    assert stable_id in processor, f"Expected stable parameter ID missing: {stable_id}"

print("PASS: parameter/page tooltips cover core synthesis, modulation, envelopes, FX, and output.")
