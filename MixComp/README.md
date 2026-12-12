[English](README.md) · [Русский](README_RU.md)

# MixComp

**By Andrey Novikov** · [All plugins](../README.md)

A stereo compressor for macOS 12 or later on Apple Silicon (VST3 and Audio Unit) and Windows x64 (VST3).

[**macOS Apple Silicon**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixcomp-v0.2.19/MixComp-0.2.19-macOS-arm64.zip) · [**Windows x64**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixcomp-v0.2.19/MixComp-0.2.19-Windows-x64.zip) · [MixComp 0.2.19 release notes](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/tag/mixcomp-v0.2.19)

![MixComp interface](docs/MixComp.png)

## Features

- Stereo, independent Dual Mono and Mid/Side compression with parameter linking.
- Threshold, Ratio, Attack, Release, Knee and peak/RMS detection.
- Manual Make Up, dry/wet Mix, Input and Output gain.
- Internal or external sidechain, HPF/LPF and Listen.
- Two gain reduction needles, transfer curve and input/output RMS meters with peak markers.
- User presets with save, load, import, export, rename and move to Trash.
- Resizable interface with proportional scaling and approximately 60 Hz metering.

## Metering

IN shows the level after Input gain and before compression. OUT shows the actual output after compression, Make Up, Mix and Output gain. Bypass passes the original signal unchanged and both meters show that source. Gray bars show RMS with a 300 ms time constant and a turquoise line at the top. A short gray marker shows the peak. The signal meters run from −∞ to +24 dB and give working levels more space. The fader brackets have their own ±24 dB range, with 0 dB at the center and finer adjustment near 0 dB. The number beneath each IN/OUT label shows the current fader gain.

## Install

### macOS

1. Quit your DAW and extract the ZIP downloaded from the official GitHub release above.
2. Open `Install.command` to install VST3 and AU under `~/Library/Audio/Plug-Ins/`. If a format is already installed in `/Library/Audio/Plug-Ins/`, the installer updates that copy in place and may prompt for an administrator password.
3. Open your DAW and rescan plugins if needed.

The installer checks the two bundles' signatures and clears quarantine only from the copies it installs. The signatures are ad hoc. Apple notarization is pending.

For manual installation, copy `VST3/MixComp.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `AU/MixComp.component` to `~/Library/Audio/Plug-Ins/Components/`. If you installed a format system-wide, replace that copy in `/Library/Audio/Plug-Ins/`. Keep one installed copy per format.

### Windows

Quit the DAW, extract the Windows x64 ZIP and copy the entire `MixComp.vst3` folder to `C:\Program Files\Common Files\VST3`. Open the DAW and rescan VST3 plug-ins if needed.

## Build

Install Xcode Command Line Tools and CMake 3.22 or later. Run `bash scripts/build-macos.sh` from this folder. CMake downloads a pinned JUCE archive and verifies its SHA-256. For an existing JUCE checkout, set `MIXCOMP_JUCE_PATH`. The release ZIP also includes source and an offline JUCE archive.

On Windows, install CMake 3.22+ and Visual Studio 2022 with the Desktop development with C++ workload. Run `./scripts/build-windows.ps1` in PowerShell from this folder. The script runs the regression suite and loads the resulting VST3 in the test host. REAPER is the primary target host.

## License

GNU AGPL v3 or later. JUCE is distributed under its own terms. See [LICENSE.md](LICENSE.md) and [JUCE license](third_party/JUCE-LICENSE.md).
