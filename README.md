# ILLNESS — Bio-Horror Synthesizer

ILLNESS is a real-time subtractive/FM hybrid software synthesizer with an organic, dark bio-horror sound identity. It is built with JUCE and CMake and targets VST3 across Windows, macOS and Linux, with Apple AU support on macOS and a standalone app build on each platform.

## Architecture

- **FLESH GENERATOR** — two continuously morphable oscillators with seven wave choices (Sine, Saw, Square, Triangle, Pulse, Organ and Formant), unison, sub, noise and analog drift. Pulse uses BLEP edge correction; Organ and Formant use bounded additive harmonic spectra.
- **STRANGULATION** — multimode resonant filtering and modulation.
- **NERVOUS SYSTEM / ORGANIC RESPONSE** — LFOs, modulation routing and amp/filter envelopes.
- **PSYCHOSIS ENGINE** — FM, ring modulation, wavefolding, random pitch and nonlinear shaping.
- **AFTERMATH** — stereo delay, reverb, distortion, chorus and compression.
- **FINAL DECAY** — global effect blend, saturation, soft clipping, output level and limiter.
- **MODULATION MATRIX** — eight routing slots with bipolar depth and smoothed modulation.

The instrument generates audio in real time; it is not a sample-playback instrument.

## Windows build and installer

The `Windows VST3 Build` GitHub Actions workflow runs the regression audits, builds the x64 VST3, and packages a Windows installer.

The installer:
- Defaults to the Windows Common Files VST3 directory.
- Allows choosing another existing drive and destination folder.
- Copies the complete JUCE VST3 bundle, including its nested resources.
- Remembers the previous install directory for upgrades.
- Includes an uninstaller and does not use broad deletion rules against unrelated folders.

If a custom install folder is selected, add that folder to the DAW's VST3 search paths and rescan plugins. The standard VST3 directory is the recommended choice for automatic discovery by most Windows DAWs.

## Presets, projects and moving installations

At this revision, ILLNESS has no separate external factory-sample, graphics, or user-preset data directory: the VST3 bundle is the installed product, and plugin parameter state is stored by the DAW in its project or plugin-preset state.

Consequently, reinstalling or moving the VST3 does not migrate DAW projects; keep those projects and exported DAW presets backed up independently. To move a custom installation to another drive, install to the new location, update the DAW's plugin search path and rescan, verify the new instance, then uninstall the old copy. Do not delete the old copy before confirming the new one loads. The installer does not claim to relocate DAW-owned projects or user files.

## Validation status

CI success confirms that the static regression audits, Windows x64 VST3 compilation and installer packaging completed. It does **not** substitute for opening the plugin in FL Studio, Ableton Live or another DAW. Runtime host validation remains a separate release check.
