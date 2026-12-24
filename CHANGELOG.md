# Changelog

Dates are YYYY-MM-DD. Versions follow [Semantic Versioning](https://semver.org).

## Unreleased

These changes are on `main`. They are not in the v0.1.0 installer.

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

- **The sidechain input is gone.** The microphone signal was never used. Calibration has always been the SPL value typed in by the user. This changes the plugin's bus layout.
- **Saved state is versioned.** State from v0.1.0 still loads. Its calibration offset is raised by 3.01 dB to correct the error above, so the profile stays valid. Its saved dose is discarded, because it was accumulated with the under-reading meter.
- The dose is saved with a timestamp and restored only on the same local calendar day.
- Nothing accumulates until the plugin has been calibrated.
- The peak readout is now an unweighted sample peak. The auto-mute threshold is compared against it.
- The readout shows dBZ when A-weighting is switched off. Leq and dose are always A-weighted.
- JUCE is pinned to the 8.0.12 tag. Catch2 is pinned by commit.

### Added

- Unit tests that check against analytic values: A-weighting against the IEC 61672-1 table at six sample rates, Fast and Slow time weighting, the NIOSH dose formula, calibration end to end, state round trip and migration, and an allocation check on the audio thread.
- CI on macOS, Linux and Windows with warnings as errors on the project's own code, ASan, UBSan and TSan runs of the tests, pluginval at strictness 10, and auval.
- CMake options `EARBUD_WARNINGS_AS_ERRORS` and `EARBUD_SANITIZER`.

## 0.1.0 - 2026-04-08

First release. SPL meter with headphone calibration, NIOSH dose tracking, auto-mute and warnings. VST3, AU and standalone, with an unsigned macOS installer.
