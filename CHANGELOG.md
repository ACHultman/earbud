# Changelog

Dates are YYYY-MM-DD. Versions follow [Semantic Versioning](https://semver.org).

## 0.2.1 - 2026-12-24

The plugin code is the same as 0.2.0. This fixes how the macOS binaries and the installer are built. If you are coming from v0.1.0, read the 0.2.0 entry below first: it has the calibration fix, the change to the bus layout and what happens to saved state.

### Fixed

- **The 0.2.0 binaries needed macOS 26.** No deployment target was set, so they took the version of the machine that built them. v0.1.0 had the same problem at macOS 15. The target is now macOS 11, and the release build fails if a binary in the installer says otherwise. I have not run it on anything older than macOS 26. What is checked is the minimum version recorded in the binaries.
- **The installer could put the standalone app in the wrong place.** The 0.1.0 and 0.2.0 packages marked `Earbud.app` relocatable. If another copy of the app was already on the disk, for example in a build directory, the installer wrote to that copy and not to `/Applications`. The plugins were not affected. The bundles are now marked as not relocatable.

### Known limitations

- The VST3 bundle's ad hoc signature does not cover its `moduleinfo.json`, so `codesign --verify` reports a sealed resource as missing or invalid. JUCE writes that file after it signs the bundle. Hosts load the plugin regardless. Signing the release properly will replace that signature.

## 0.2.0 - 2026-12-24

This release replaces v0.1.0, whose meter read about 5 dB low after calibration. A dose shown by v0.1.0 was roughly a third of the real figure. If you installed v0.1.0, install this over it.

### Breaking

- **The sidechain input bus is gone.** v0.1.0 declared a stereo input, a stereo output and an optional mono sidechain input. v0.2.0 declares the stereo input and output only. The plugin IDs are unchanged, so a host treats it as the same plugin with a different bus layout. A session that routed something to the sidechain loses that routing, and a host that cached the old layout may need a plugin rescan. The sidechain signal was never used for anything, so no measurement changes because of this.

### Upgrading from v0.1.0

- **Saved calibration still loads.** State written by v0.1.0 has no version number. When v0.2.0 loads it, the calibration offset is raised by 3.01 dB to correct the peak/RMS error described below, so a profile made with v0.1.0 stays valid and the meter reads the level you calibrated to.
- **The saved dose is discarded.** It was accumulated with the under-reading meter and has no date on it.

### Fixed

- **A calibrated meter read about 5 dB low.** Two causes. The A-weighting filter was not normalised and sat at -1.97 dB at 1 kHz. The calibration offset was computed from the tone's peak level (-20 dBFS) while the meter reads RMS (-23.01 dBFS). The calibration tone, measured at 94 dB SPL, read back as 89.0 dBA. It now reads 94.0 dBA.
- **Dose depended on display settings.** It was computed from the time-weighted readout, so Fast and Slow gave different doses, and with A-weighting off the dose was not A-weighted. It now uses the A-weighted equivalent level of each audio block.
- **Offline renders added dose and could be muted.** They are now ignored.
- **A signal in one ear read 3 dB low.** The two channels were averaged. They are now measured separately and the louder one is reported.
- **Auto-mute watched the A-weighted signal**, so low-frequency peaks did not trigger it. It now uses the unweighted sample peak.
- **Data races** between the audio thread and the UI on the exposure totals, the calibration state machine and the calibration profile.
- **Malformed saved state could throw** out of `setStateInformation`. The exposure data was parsed with `std::stod`, which is also locale dependent.
- **The audio thread could allocate** when the host sent a block larger than it had announced.
- **A dose from an earlier day was restored** with the session.
- **The output stayed silent** after the calibration tone until Apply or Cancel was clicked.
- The Slow time weighting stalled 0.025 dB short of its target at 192 kHz (single-precision accumulator).
- Filter state survived a sample-rate change. `reset()` was not implemented.
- UI: hidden calibration fields were visible at startup, the bottom of the window was clipped, and the divider lines ran through text.

### Changed

- The sidechain microphone input is removed (see Breaking). Calibration has always been the SPL value typed in by the user.
- Saved state carries a version number (see Upgrading from v0.1.0).
- The dose is saved with a timestamp and restored only on the same local calendar day.
- Nothing accumulates until the plugin has been calibrated.
- The peak readout is now an unweighted sample peak. The auto-mute threshold is compared against it.
- The readout shows dBZ when A-weighting is switched off. Leq and dose are always A-weighted.
- JUCE is pinned to the 8.0.12 tag. Catch2 is pinned by commit.

### Added

- Unit tests that check against analytic values: A-weighting against the IEC 61672-1 table at six sample rates, Fast and Slow time weighting, the NIOSH dose formula, calibration end to end, state round trip and migration, and an allocation check on the audio thread.
- CI on macOS, Linux and Windows with warnings as errors on the project's own code, ASan, UBSan and TSan runs of the tests, pluginval at strictness 10, and auval.
- CMake options `EARBUD_WARNINGS_AS_ERRORS` and `EARBUD_SANITIZER`.

### Known limitations

The README has the full list. The ones that matter most for trusting the numbers:

- The installer is macOS only, and it is not signed and not notarized. Linux and Windows build from source and pass the same tests and pluginval run in CI, but no binaries are published for them.
- One calibration point, at 1 kHz. Levels at other frequencies are off by however much the headphone's response differs from its 1 kHz level.
- The calibrated level is treated as a free-field level. No ISO 11904 ear-to-free-field conversion is applied.
- Only audio that passes through the plugin is counted, and each instance keeps its own dose.
- Auto-mute is not a limiter. It has no look-ahead and it watches the sample peak, not the true peak.
- Stereo only.
- Validated with pluginval and auval. Not tested in specific DAWs.

## 0.1.0 - 2026-04-08

First release. SPL meter with headphone calibration, NIOSH dose tracking, auto-mute and warnings. VST3, AU and standalone, with an unsigned macOS installer. Superseded by 0.2.0: after calibration its meter reads about 5 dB low.
