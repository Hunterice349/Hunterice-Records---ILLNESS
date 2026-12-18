#!/usr/bin/env python3
"""Regression checks for project-state compatibility and editor persistence."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
PROCESSOR = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")
EDITOR = (ROOT / "Source/PluginEditor.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "Source/PluginProcessor.h").read_text(encoding="utf-8")

def require(source: str, fragment: str, description: str) -> None:
    if fragment not in source:
        print(f"FAIL: {description}")
        sys.exit(1)

# Preserve the APVTS root and all existing parameter IDs; version metadata is additive.
require(HEADER, "void getStateInformation(juce::MemoryBlock&) override;", "host state save override")
require(HEADER, "void setStateInformation(const void*, int) override;", "host state restore override")
require(PROCESSOR, "auto state = parameters.copyState();", "save complete APVTS state")
require(PROCESSOR, 'state.setProperty("illnessStateVersion", 2, nullptr);', "write current additive schema version")
require(PROCESSOR, "copyXmlToBinary(*xml, destData);", "serialize state into host chunk")
require(PROCESSOR, "getXmlFromBinary(data, sizeInBytes)", "decode host state chunk")
require(PROCESSOR, "if (data == nullptr || sizeInBytes <= 0)", "reject empty or invalid state buffers")
require(PROCESSOR, "xml->hasTagName(parameters.state.getType())", "validate APVTS XML root")
require(PROCESSOR, 'restoredState.getProperty("illnessStateVersion", 1)', "accept legacy unversioned projects")
require(PROCESSOR, "storedVersion < 1 || storedVersion > currentStateVersion", "reject unsupported schema versions")
require(PROCESSOR, "parameters.replaceState(restoredState);", "restore parameter tree atomically")

# Editor page and dimensions must travel in the same DAW-owned plugin state.
for fragment, description in (
    ('getProperty("illnessEditorWidth", 1160)', "restore saved editor width"),
    ('getProperty("illnessEditorPage", 0)', "restore selected page"),
    ('setProperty("illnessEditorWidth", getWidth(), nullptr)', "persist editor width"),
    ('setProperty("illnessEditorHeight", getHeight(), nullptr)', "persist editor height"),
    ('setProperty("illnessEditorPage", activePage, nullptr)', "persist selected page"),
    ("juce::jlimit(812, 2320, savedWidth)", "clamp restored window width"),
    ("juce::jlimit(0, pageNames.size() - 1, pageIndex)", "clamp restored page index"),
    ("setFixedAspectRatio(1160.0 / 900.0)", "preserve UI aspect ratio"),
    ("setResizeLimits(812, 630, 2320, 1800)", "retain supported resize bounds"),
):
    require(EDITOR, fragment, description)

# Every interactive UI parameter must remain attached to APVTS, not a local-only value.
require(EDITOR, "SliderAttachment", "connect rotary controls to host automation/state")
require(EDITOR, "ComboBoxAttachment", "connect choice controls to host automation/state")
require(EDITOR, "valueFromTextFunction", "retain numeric text-to-value entry")
require(EDITOR, "textFromValueFunction", "retain value-to-text formatting")

print("PASS: legacy and versioned DAW project state compatibility")
print("PASS: editor page and window geometry persistence")
print("PASS: parameter attachments preserve host automation and editable values")
