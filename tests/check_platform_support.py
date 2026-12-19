#!/usr/bin/env python3
"""Static guard for platform-specific JUCE formats and CI coverage."""
from pathlib import Path

cmake = Path("CMakeLists.txt").read_text(encoding="utf-8")
assert "LANGUAGES C CXX" in cmake, "JUCE cross-platform configuration requires both C and C++ compiler languages."
workflow = Path(".github/workflows/cross-platform.yml").read_text(encoding="utf-8")
readme = Path("README.md").read_text(encoding="utf-8")

assert "if(APPLE)" in cmake, "Apple-specific plugin format selection is required."
assert "set(ILLNESS_PLUGIN_FORMATS VST3 AU Standalone)" in cmake, "macOS must build VST3, AU and Standalone."
assert "set(ILLNESS_PLUGIN_FORMATS VST3 Standalone)" in cmake, "Windows/Linux must build VST3 and Standalone."
assert "FORMATS ${ILLNESS_PLUGIN_FORMATS}" in cmake, "JUCE must consume the platform-aware format list."
for platform in ("windows-latest", "ubuntu-latest", "macos-latest"):
    assert platform in workflow, f"Missing CI runner: {platform}"
for target in ("ILLNESS_VST3", "ILLNESS_Standalone", "ILLNESS_AU"):
    assert target in workflow, f"Missing build target: {target}"
assert "-DCMAKE_OSX_ARCHITECTURES=\"arm64;x86_64\"" in workflow, "macOS must build a universal Intel/Apple Silicon binary."
assert "if-no-files-found: error" in workflow, "Missing plugin artifacts must fail the build."
assert "macOS" in readme and "Linux" in readme, "README must document supported platforms."
print("Cross-platform format and CI coverage checks passed.")
