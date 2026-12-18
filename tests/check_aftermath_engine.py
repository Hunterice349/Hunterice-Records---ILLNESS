#!/usr/bin/env python3
"""Static regression checks for the ILLNESS AFTERMATH and FINAL DECAY buses."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "Source/PluginProcessor.h").read_text(encoding="utf-8")

def require(fragment: str, description: str, source: str = SOURCE) -> None:
    if fragment not in source:
        print(f"FAIL: {description}")
        sys.exit(1)

# All five AFTERMATH processors remain in the signal chain.
for fragment, description in (
    ("aftermathDelayBuffer[(size_t) channel][aftermathDelayWritePosition]", "stereo delay write"),
    ("value = delayInput + delayed * delayWet", "delay wet blend"),
    ("if (!std::isfinite(value))", "filter output finite guard before effect state"),
    ("std::isfinite(feedbackSample) ? feedbackSample : 0.0f", "finite delay feedback memory"),
    ("std::isfinite(value) ? value : 0.0f", "finite signal entering next FX stage"),
    ("aftermathDistortionToneState", "distortion tone state"),
    ("aftermathReverb.processStereo", "stereo reverb processing"),
    ("chorus.process(voiceContext)", "chorus voice processing"),
    ("aftermathCompressor.process(compressorContext)", "compressor processing"),
    ("const auto sanitizeFxBuffer", "shared finite guard between effect stages"),
    ("if (sanitizeFxBuffer())\n        aftermathReverb.reset();", "reverb state recovery"),
    ("if (sanitizeFxBuffer())\n        for (auto& chorusVoice : aftermathChorusVoices)", "chorus state recovery"),
    ("if (sanitizeFxBuffer())\n        aftermathCompressor.reset();", "compressor state recovery"),
):
    require(fragment, description)

# Reverb pre-delay must affect only the wet feed; dry remains in the final blend.
require("preDelaySamples == 0 ? drySample : line[readPosition]",
        "reverb pre-delay wet-feed selection")
require("destination[sample] += (wet[sample] - destination[sample]) * reverbWet",
        "reverb wet/dry blend")

# FINAL DECAY remains downstream of the effect chain and protects the host output.
for fragment, description in (
    ("finalFxWetDrySmoother.getNextValue()", "global FX wet/dry smoothing"),
    ("finalSaturationSmoother.getNextValue()", "master saturation smoothing"),
    ("finalSoftClipSmoother.getNextValue()", "master soft-clip smoothing"),
    ("masterOutputSmoother.getNextValue()", "master output smoothing"),
    ("parameters.getRawParameterValue(\"master_limiter\")", "master limiter switch"),
    ("if (!std::isfinite(value))", "final bus input finite guard"),
    ("std::isfinite(outputSample) ? outputSample : 0.0f", "host output finite guard"),
    ("buffer.setSample(channel, sample, safeOutputSample)", "write only sanitized samples to the host buffer"),
    ("peak = juce::jmax(peak, std::abs(safeOutputSample))", "finite peak detection"),
    ("masterLimiterGain", "smoothed master limiter gain"),
):
    require(fragment, description)

# Scratch buffers and effect state are prepared outside the audio callback.
for fragment, description in (
    ("aftermathChorusScratch.setSize", "preallocated chorus scratch buffer"),
    ("aftermathReverbScratch.setSize", "preallocated reverb scratch buffer"),
    ("finalDryBuffer.setSize", "preallocated final dry buffer"),
    ("aftermathDelayBuffer[0].size()", "bounded delay storage"),
):
    require(fragment, description)

print("PASS: AFTERMATH / FINAL DECAY regression audit")
