[English](README.md) · [Русский](README_RU.md)

# MixDelay

**By Andrey Novikov** · [All plugins](../README.md)

A stereo delay with three distinct characters, ducking and reverb. VST3 and standalone for Windows x64 and macOS 12+ on Apple Silicon. Audio Unit is available on macOS.

[**Download VST3 / AU · 0.1.2 r10**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-r10-Plugins-macOS-arm64.zip) · [Full package with source](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-Soft-Studio-r10-macOS-arm64.zip) · [Release notes](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/tag/mixdelay-v0.1.2-r10)

[**Download Windows x64 · VST3 + standalone**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-r10-Windows-x64.zip)

![MixDelay](docs/MixDelay.png)

## Features

- Digital for clean repeats, Tape for progressively darker tails, Plex for saturation, phase colour and gentle modulation.
- Stereo preserves independent input channels. Wide adds a 13 ms offset to the right output. Ping Pong decays in equal pairs: 1=2, 3=4, including tonal colour. Feedback 0 retains the first pair.
- Project Sync with 1/1–1/64 notes, dotted and triplet rhythms. Switching Sync off converts the selected note to milliseconds; switching it on selects the nearest division.
- Tap the desired repeat interval. With Sync on, Tap selects the nearest note, dotted note or triplet at project BPM and keeps Sync on. With Sync off, Tap sets milliseconds directly, including rapid taps below 200 ms. For example, at 100 BPM, 150 / 225 / 100 ms select 1/16 / dotted 1/16 / triplet 1/16.
- Drag Time vertically from anywhere on the dial. Double-click its central value to type milliseconds or a note. Enter applies, Escape cancels. Other numeric fields support vertical drag and single-click entry. Double-click parameter names to reset.
- High-pass and low-pass filters, ducking with Attack/Release, Hall/Plate reverb with editable Decay.
- Factory and user presets: Save as, Save, Rename and Delete. Mix defaults to 100%; Mix and Output remain unchanged when switching presets.
- Compact, resizable dark interface.

## Install

Quit your DAW, extract the plugin ZIP and run `Install-MixDelay.command`. Alternatively copy `Plugins/MixDelay.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Plugins/MixDelay.component` to `~/Library/Audio/Plug-Ins/Components/`. Rescan plugins in your DAW. Bundles are ad-hoc signed and are not notarized by Apple.

User presets: `~/Library/Application Support/MixDelay/Presets`. Installation does not replace them.

## Installer for upcoming releases

Upcoming archives include `Install.command`; `Install-MixDelay.command` remains a compatibility launcher. The installer verifies signatures and the complete plugin file checksums, prepares both replacements, replaces the previous VST3/AU without merging stale files, and removes `com.apple.quarantine` only from the verified plugin copies. Presets are preserved. If replacement fails, the previous bundles are restored. No administrator password is needed for installation in the current user's plugin folders.

Use only a release you trust from this repository: a matching checksum and an ad-hoc signature do not establish the publisher's identity. This installer does not change Gatekeeper settings. The published r10 archives keep their original installer; the new installer applies to later releases.

For public distribution, Developer ID signing and Apple notarization are a separate future step requiring the author's signing certificate and Apple Developer credentials. See [Apple's notarization guide](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution).

## Build and checks

Install Xcode Command Line Tools and CMake 3.22+. Run `bash scripts/build-macos.sh` from this folder. The script downloads JUCE 9.0.3, verifies its SHA-256, builds VST3/AU/standalone and runs six regression suites. The full release includes the offline JUCE archive. A local checkout can be supplied through `MIXDELAY_JUCE_PATH`.

Local validation passed six regression suites, the real editor, native AU rendering, built VST3 audio/state checks and 983 VST3 resizing checks. Tap checks cover all 21 note/rhythm combinations at four project tempos, rapid free taps and project recall. Details of the binary host are in [ValidationHost](ValidationHost/README.md).

## Windows x64

Quit your DAW and extract the Windows ZIP from the release. Copy the entire `VST3/MixDelay.vst3` folder into `C:\Program Files\Common Files\VST3` and rescan plugins. Run `Standalone/MixDelay.exe` to use MixDelay without a DAW. Windows user presets are stored in `%APPDATA%\MixDelay\Presets`.

To build on Windows, install CMake and Visual Studio 2022 with Desktop development with C++. Extract the included `third_party/JUCE.tar.gz` and set `MIXDELAY_JUCE_PATH` to the extracted JUCE directory. Configure CMake with `-A x64`, build with `--config Release`, then run `ctest --test-dir build -C Release --output-on-failure`.

## License

GNU AGPL v3 or later. See [LICENSE.txt](LICENSE.txt) and [JUCE license](third_party/JUCE-LICENSE.md).
