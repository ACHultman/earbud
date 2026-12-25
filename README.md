# Earbud

[![Build](https://github.com/ACHultman/earbud/actions/workflows/build.yml/badge.svg)](https://github.com/ACHultman/earbud/actions/workflows/build.yml)

A DAW plugin that estimates how loud my headphones are in dB SPL and keeps a running noise dose. It builds as VST3, AU and a standalone app.

It is a prototype. It is not a medical or safety device, and its numbers are only as good as the calibration described below.

<img src="docs/screenshot.png" alt="The Earbud standalone app, uncalibrated, with no input" width="300">

## What it does

- **Level meter.** Shows the level in dBFS until calibrated, then in dB SPL. A-weighted by default, with Fast (125 ms) or Slow (1 s) time weighting.
- **Noise dose.** Accumulates dose against the NIOSH recommended exposure limit: 85 dBA for 8 hours, 3 dB exchange rate, 80 dBA threshold. Shows the dose, the session Leq and the time left at the current level.
- **Auto-mute.** Optional. Mutes the output when the peak level crosses a threshold and keeps it muted until 2 seconds after the level has dropped back.
- **Warnings.** An overlay when the level is over the warning threshold, when the dose passes 80 %, or when auto-mute has fired.

The A-weighting switch, the Fast/Slow switch and the warning threshold are plugin parameters. They are reachable from the host's parameter list but have no controls in the plugin window yet.

## How it measures

The plugin sees digital samples. It cannot hear anything. Everything rests on one number, the calibration offset, which says how many dB SPL correspond to 0 dBFS.

- **Scale.** 0 dBFS is a mean square of 1.0, so a full-scale sine reads -3.01 dBFS.
- **Per ear.** Left and right are measured separately and the louder one is reported.
- **A-weighting.** The IEC 61672-1 analogue curve, built as six first-order sections with a bilinear transform pre-warped at each pole, in double precision, scaled to exactly 0 dB at 1 kHz.
- **Time weighting.** Exponential averaging of the squared signal, time constant 125 ms or 1 s.
- **Dose.** Each audio block contributes its A-weighted equivalent level for its own duration. Allowed time at level L is `8 h / 2^((L - 85) / 3)`. Dose is the sum of time over allowed time. The dose does not depend on the Fast/Slow or weighting settings.
- **Peak.** The largest unweighted sample on either channel, held with a 20 dB/s decay. Auto-mute compares this to its threshold.
- **Time.** Counted in audio samples, not by the clock. If the host is not sending audio to the plugin, no time passes.

## Calibration

You need something that reads SPL. A phone app held against the earcup will do for a rough number. A measurement microphone in a coupler is better.

1. Put Earbud last on the master bus, after anything that changes level.
2. Set your interface and headphone volume where you normally work.
3. Click **Calibrate**. The plugin plays a 1 kHz sine at -20 dBFS peak for 3 seconds.
4. Read the SPL at the earcup while the tone plays. A-weighting is 0 dB at 1 kHz, so the meter's weighting setting does not matter.
5. Type the reading into the box and click **Apply**.

The calibration is saved with the session. It is valid for that headphone, that interface and that volume setting. Move the volume knob, or the master fader if it sits after the plugin, and the numbers are wrong until you calibrate again.

## Install

The [latest release](../../releases/latest) has a macOS installer, `Earbud-macOS.pkg`. It is a universal build (Apple silicon and Intel) for macOS 11 or later and installs the VST3 and AU into `/Library/Audio/Plug-Ins` and the standalone app into `/Applications`. There are no Linux or Windows binaries. Build from source on those.

The installer is not signed and not notarized. macOS will refuse to open it on a double-click. To run it anyway, try to open it once, then use **System Settings > Privacy & Security > Open Anyway**.

Do not use v0.1.0. Its meter read about 5 dB low after calibration. If you have it installed, install the current release over it. A calibration saved by v0.1.0 is corrected when it loads. The [changelog](CHANGELOG.md) has the details, including a change to the plugin's bus layout.

There is no AAX build, so it does not load in Pro Tools.

The standalone app processes an audio input device, not the system output. It is useful for trying the UI and little else.

## Build from source

Needs CMake 3.22 or newer and a C++17 compiler. On Linux, install the JUCE dependencies listed in `.github/workflows/build.yml`.

```bash
git clone --recurse-submodules https://github.com/ACHultman/earbud.git
cd earbud
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Outputs are in `build/Earbud_artefacts/`. AU is built on macOS only.

Options: `-DEARBUD_WARNINGS_AS_ERRORS=ON`, and `-DEARBUD_SANITIZER=address` or `thread` for a sanitizer build of the tests (Clang or GCC).

## How it was verified

The unit tests check numbers against analytic answers. There are 61 test cases. CI runs them on every pull request and every push to `main`, on macOS (Apple Clang, universal binary), Linux (GCC 13) and Windows (MSVC), with warnings treated as errors in this project's own sources.

**A-weighting.** The digital filter against the analytic curve at the third-octave frequencies from 10 Hz to 20 kHz:

| Sample rate | 1 kHz sine | Worst error, 16 Hz to 10 kHz | 12.5 kHz | 16 kHz | 20 kHz |
|---|---|---|---|---|---|
| 44.1 kHz | 0.00 dB | +0.85 dB | -0.25 dB | -3.89 dB | -18.97 dB |
| 48 kHz | 0.00 dB | +0.70 dB | -0.20 dB | -2.85 dB | -11.58 dB |
| 88.2 kHz | 0.00 dB | +0.19 dB | -0.05 dB | -0.55 dB | -1.65 dB |
| 96 kHz | 0.00 dB | +0.16 dB | -0.04 dB | -0.45 dB | -1.34 dB |
| 176.4 kHz | 0.00 dB | +0.05 dB | -0.01 dB | -0.12 dB | -0.35 dB |
| 192 kHz | 0.00 dB | +0.04 dB | -0.01 dB | -0.10 dB | -0.29 dB |

The worst error below 10 kHz is at 8 kHz in every row. All of these are inside the class 1 limits of IEC 61672-1:2002, Table 2. Those limits are written for a complete sound level meter with its microphone, so this says the filter is not the weak link, nothing more. I checked against the 2002 edition. The 2013 edition has narrower limits and I have not checked against it.

**Time weighting.** One time constant into a step the level is 1.99 dB below its final value. After the signal stops it falls at 34.7 dB/s (Fast) and 4.34 dB/s (Slow). Both match IEC 61672-1 to within 0.01 dB.

**Calibration.** The test plays the calibration tone, enters 94 dB, and feeds the same tone back in. The readout is 94.0 dBA within 0.02 dB at 44.1, 48 and 96 kHz.

**Dose.** 100 % for 85 dBA over 8 h, 88 dBA over 4 h, 91 dBA over 2 h, 94 dBA over 1 h, 97 dBA over 30 min and 100 dBA over 15 min. Allowed time halves for every 3 dB from 80 to 130 dBA. 79.9 dBA adds nothing. Through the whole plugin, a sine at 109 dBA for 112.5 s gives 100 % within 0.1 %, and the result holds within 0.2 % for block sizes from 32 to 6000 samples.

**Audio thread.** A test counts heap allocations inside `processBlock` for block sizes from 1 to 20000 samples while parameters change and the calibration tone starts and stops. The count is zero. On macOS and Linux the counter sees `malloc`. On Windows it only sees `operator new`.

**Sanitizers.** CI runs the tests under AddressSanitizer with UndefinedBehaviorSanitizer, and under ThreadSanitizer (Clang 18, Linux). Both are clean. The ThreadSanitizer run includes a test that calls `processBlock` on one thread while another saves and restores state, changes the calibration, resets the dose and moves parameters.

**Plugin validation.** CI runs pluginval 1.0.4 at strictness 10, its strictest level, on the VST3 on macOS, Linux and Windows and on the AU on macOS. It also runs Apple's `auval` on the AU. All pass.

None of this says anything about acoustic accuracy. The tests cover the arithmetic. What reaches the ear depends on the calibration.

## Known limitations

- **One calibration point.** The offset is set at 1 kHz. Headphones are not flat, so levels at other frequencies are off by however much the headphone's response differs from its 1 kHz level. That can be several dB.
- **A phone against an earcup is not an ear.** Proper headphone measurements use an ear simulator. Expect a rough calibration to be off by several dB.
- **NIOSH limits are defined for sound measured in the open**, at the position of the listener's head. Standards for sound sources close to the ear (ISO 11904) convert the level at the eardrum to a free-field or diffuse-field equivalent first. Earbud does not. It treats the calibrated level as if it were a free-field level.
- **Only audio that passes through the plugin counts.** Other apps, other plugin instances and the room are not seen. Each instance keeps its own dose.
- **The dose is kept per day, loosely.** It is saved with the session and restored only if the session is reopened on the same calendar day. It is not reset at midnight while a session stays open. Use **Reset Session**.
- **Bypassing the plugin in the host stops the measurement**, though the audio keeps playing.
- **Offline renders are ignored.** Nothing is measured and auto-mute does not act.
- **Auto-mute is not a limiter.** There is no look-ahead. The gain ramps down over 5 ms from the start of the audio block in which the peak was detected, so part of the transient gets through.
- **Sample peak, not true peak.** Peaks between samples are not seen. For a sine at a quarter of the sample rate the true peak can be 3 dB above the highest sample.
- **A-weighting near Nyquist.** At 44.1 and 48 kHz the filter reads up to 0.85 dB high around 8 kHz and falls away faster than the analogue curve above 12.5 kHz. The table above has the numbers.
- **Stereo only.** Mono and surround layouts are not supported.
- **The calibration tone is 3 seconds long**, which is short for reading a meter.
- **Host compatibility.** CI validates the plugin with pluginval and auval. There is no recorded testing in specific DAWs.
- **Loading the session's state again**, for example through undo in some hosts, restores the dose saved in that state.

## Licence

AGPL-3.0. See [LICENSE](LICENSE). Earbud is built with [JUCE](https://juce.com), which is used here under its AGPLv3 option.
