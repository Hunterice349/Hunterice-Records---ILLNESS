# ILLNESS — Bio-Horror Synthesizer

ILLNESS is a real-time subtractive/FM hybrid software synthesizer with an organic, dark bio-horror sound identity.

## Project goals
- Windows VST3 first, with JUCE/CMake and cross-DAW compatibility.
- Real-time synthesis; no playback of pre-rendered instrument samples.
- Modular DSP architecture: oscillators, modulation, filter, envelopes, effects, and master stage.
- UI built around the supplied instrument body; no physical knobs in the initial UI implementation.

## DSP roadmap
1. FLESH GENERATOR — oscillators, unison, sub, noise, drift.
2. PSYCHOSIS ENGINE — FM, ring modulation, wavefolding, nonlinear shaping.
3. STRANGULATION — multimode resonant filter and feedback.
4. NERVOUS SYSTEM — two LFOs and modulation routing.
5. ORGANIC RESPONSE — amp and filter ADSR envelopes.
6. AFTERMATH — reverb, delay, distortion, chorus, compressor.
7. FINAL DECAY — saturation, limiter, master output.

## Build
The project will use CMake and JUCE. Build and CI instructions will be added with the initial source scaffold.

## Status
Repository bootstrap started. No VST3 binary is claimed until a Windows build and DAW validation succeed.
