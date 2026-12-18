#!/usr/bin/env python3
"""Static regression checks for ILLNESS visual editor dashboards."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
EDITOR = (ROOT / "Source/PluginEditor.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "Source/PluginEditor.h").read_text(encoding="utf-8")
PROCESSOR = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")

def fail(message: str) -> None:
    print(f"FAIL: {message}")
    sys.exit(1)

required_pages = ["FLESH", "FILTER", "MOD", "LFO", "ENV", "AFTERMATH", "FINAL DECAY", "MATRIX"]
for page in required_pages:
    if f'"{page}"' not in HEADER:
        fail(f"Missing editor navigation page: {page}")

required_visuals = [
    "drawOscillatorPreview", "drawFilterResponsePreview", "drawPsychoOverview",
    "drawLfoPreview", "drawEnvelopePreview", "drawFxOverview",
    "drawFinalDecayOverview", "drawMatrixOverview"
]
for visual in required_visuals:
    if visual not in EDITOR:
        fail(f"Missing visual component: {visual}")

required_parameters = [
    "waveform", "waveform2", "osc2_level", "osc_balance", "wave_shaping",
    "filter_type", "filter_cutoff", "filter_resonance",
    "ring_mod_amount", "wavefold_amount", "dissociation_fm",
    "random_pitch_amount", "nonlinear_drive",
    "reverb_wet", "delay_wet", "distortion_wet", "chorus_wet",
    "compressor_threshold", "final_fx_wet", "final_saturation",
    "final_soft_clip", "master_output", "master_limiter"
]
for parameter in required_parameters:
    if f'"{parameter}"' not in EDITOR or f'"{parameter}"' not in PROCESSOR:
        fail(f"Visual parameter is not backed by a processor parameter: {parameter}")

if "MODEL PREVIEW, NOT AN AUDIO METER" not in EDITOR and "MODEL PREVIEW" not in EDITOR:
    fail("Oscillator preview must clearly identify itself as a model preview")
for lfo_control in ["_amount", "_randomness", "_phase", "_rate", "_sync"]:
    if f'"{lfo_control}"' not in EDITOR or f'"{lfo_control}"' not in PROCESSOR:
        fail(f"LFO dashboard or DSP is missing dynamic control mapping: {lfo_control}")
if "filter_env_depth" not in EDITOR or "safeDepth" not in EDITOR:
    fail("FILTER ENV preview must reflect the filter envelope depth control")

if "DEPTH " not in EDITOR or "RANDOM " not in EDITOR or "MODEL PREVIEW" not in EDITOR:
    fail("LFO dashboard must disclose depth, randomness and preview-only status")

if "depthLabel" not in EDITOR or "depth * 100.0f" not in EDITOR:
    fail("MATRIX overview must display each route's signed modulation depth")

if "const auto column = slot / 4" not in EDITOR or "const auto row = slot % 4" not in EDITOR:
    fail("MATRIX overview must use a readable two-column, four-row route layout")

if "SRC " in EDITOR or "DST " in EDITOR:
    fail("MATRIX overview should show readable source and destination names, not numeric indices")

paint_dispatch = [
    'pageNames[activePage] == "FLESH"', 'pageNames[activePage] == "FILTER"',
    'pageNames[activePage] == "MOD"', 'pageNames[activePage] == "LFO"',
    'pageNames[activePage] == "ENV"', 'pageNames[activePage] == "AFTERMATH"',
    'pageNames[activePage] == "FINAL DECAY"', 'pageNames[activePage] == "MATRIX"',
]
for branch in paint_dispatch:
    if branch not in EDITOR:
        fail(f"Missing paint dispatch for page: {branch}")

for scale_token in [
    "g.addTransform(juce::AffineTransform::scale(uiScale))",
    "const auto px = [scale]",
    "13.0f * scale",
    "setTextBoxStyle(juce::Slider::TextBoxBelow, false,",
    "px(82.0f), px(20.0f)",
    "setFixedAspectRatio(1160.0 / 900.0)",
]:
    if scale_token not in EDITOR:
        fail(f"Editor resize/scale regression: missing {scale_token}")


if "SliderAttachment" not in EDITOR or "ComboBoxAttachment" not in EDITOR:
    fail("Every editable control type must remain connected to APVTS")

if 'text.trim().replace(",", ".")' not in EDITOR:
    fail("Editable parameter values must accept decimal commas as well as decimal points")
if "valueFromTextFunction" not in EDITOR or "textFromValueFunction" not in EDITOR:
    fail("Editable numeric controls must retain bidirectional value text conversion")

# Verify every statically declared editor control resolves to a registered DSP parameter.
# LFO and MATRIX controls are generated from indexed IDs and are audited separately.
static_control_ids = re.findall(r'add(?:Slider|Choice)\("[^"]+",\s*"([^"]+)"\s*,', EDITOR)
for control_id in static_control_ids:
    if f'"{control_id}"' not in PROCESSOR:
        fail(f"Editor control has no matching processor parameter: {control_id}")
if len(static_control_ids) < 60:
    fail("Unexpectedly small static control inventory; page controls may be missing")

control_counts = {}
for match in re.finditer(r'add(?:Slider|Choice)\("([^"]+)"', EDITOR):
    page = match.group(1)
    control_counts[page] = control_counts.get(page, 0) + 1
if not control_counts or max(control_counts.values()) > 30:
    fail("A page exceeds the six-row, five-column control grid capacity")
if control_counts.get("AFTERMATH", 0) != 25:
    fail("AFTERMATH control inventory changed unexpectedly; review its grid layout")

expected_control_counts = {
    "FLESH": 12, "FILTER": 9, "MOD": 6, "LFO": 6,
    "ENV": 10, "AFTERMATH": 25, "FINAL DECAY": 5, "MATRIX": 3,
}
for page, expected in expected_control_counts.items():
    if control_counts.get(page, 0) != expected:
        fail(f"{page} control inventory changed: expected {expected}, got {control_counts.get(page, 0)}")

if "for (int n = 1; n <= 2; ++n)" not in EDITOR or "for (int slot = 1; slot <= 8; ++slot)" not in EDITOR:
    fail("Dynamic LFO and MATRIX controls must retain both complete indexed slot loops")

if "setResizeLimits(812, 630, 2320, 1800)" not in EDITOR:
    fail("Editor must retain its tested minimum and maximum resize bounds")
if "setFixedAspectRatio(1160.0 / 900.0)" not in EDITOR:
    fail("Editor must preserve the 1160:900 design aspect ratio")

print("PASS: all editor pages and visual dashboards are present")
print("PASS: displayed synthesis, filter, modulation, FX and master controls map to processor parameters")
print("PASS: MATRIX routes use readable names and preview labels avoid claiming audio metering")
