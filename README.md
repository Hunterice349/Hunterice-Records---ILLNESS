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

## Supported platforms and installation

- **Windows x64:** VST3 for 64-bit DAWs; the Windows installer lets you choose the destination drive and folder. The standalone application is also built.
- **macOS:** VST3 and Audio Unit (AU) for compatible hosts, plus a standalone application. A universal Intel and Apple Silicon CI build is produced.
- **Linux x64:** VST3 for compatible hosts, plus a standalone application.

Use the plugin format supported by the host. A DAW that supports VST3 can load the VST3 build; a macOS DAW that supports AU can use the AU build. Hosts that support neither format cannot load this plugin. The standalone build runs without a DAW.

Typical user plugin locations:
- Windows VST3: `C:\\Program Files\\Common Files\\VST3`
- macOS VST3: `~/Library/Audio/Plug-Ins/VST3`
- macOS AU: `~/Library/Audio/Plug-Ins/Components`
- Linux VST3: `~/.vst3`

After copying a plugin bundle into the appropriate location, restart the DAW or rescan its plugin paths. The macOS CI artifacts are unsigned; distribution outside a developer/test environment requires Apple Developer ID code signing and notarization. Linux builds target the GitHub Ubuntu runner environment and may require compatible system libraries on older distributions.

No software can guarantee operation on literally every computer or every DAW: CPU architecture, operating-system version, host format support, audio drivers and system dependencies matter. This project currently targets Windows x64, macOS Intel/Apple Silicon, and Linux x64; it does not provide 32-bit, Windows ARM-native, or Linux ARM builds.

## Presets, projects and moving installations

At this revision, ILLNESS has no separate external factory-sample, graphics, or user-preset data directory: the VST3 bundle is the installed product, and plugin parameter state is stored by the DAW in its project or plugin-preset state.

Consequently, reinstalling or moving the VST3 does not migrate DAW projects; keep those projects and exported DAW presets backed up independently. To move a custom installation to another drive, install to the new location, update the DAW's plugin search path and rescan, verify the new instance, then uninstall the old copy. Do not delete the old copy before confirming the new one loads. The installer does not claim to relocate DAW-owned projects or user files.

## Validation status

CI success confirms that the static regression audits, Windows x64 VST3 compilation and installer packaging completed. It does **not** substitute for opening the plugin in FL Studio, Ableton Live or another DAW. Runtime host validation remains a separate release check.
