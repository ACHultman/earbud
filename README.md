# Earbud

Hearing safety plugin for DAWs. Tells you how loud your headphones actually are and warns you before you damage your hearing.

Musicians have zero hearing protection tools in their recording software. iPhones warn you about earbud volume -- why doesn't Pro Tools?

## Install (macOS)

1. Go to [**Releases**](../../releases)
2. Download **Earbud-macOS.pkg**
3. Double-click to install
4. Open your DAW and scan for new plugins

Installs VST3, AU, and a standalone app. Works in Logic, Pro Tools, Ableton, Reaper, FL Studio, etc.

> If macOS blocks it: **System Settings > Privacy & Security > Open Anyway**

## What it does

**SPL Meter** -- Shows your actual headphone volume in dB SPL (not just digital levels). Color-coded: green is safe, red is dangerous.

**Exposure Tracking** -- Tracks your cumulative noise dose for the day using NIOSH standards (85 dBA for 8 hours). Shows how much hearing budget you have left.

**Auto-Mute** -- Optional safety net that cuts the output if a sudden loud peak hits your ears. Configurable threshold.

**Warnings** -- Flashing overlay when things get too loud or your daily dose is getting high.

## How to calibrate

The plugin needs to know the relationship between your DAW's output level and the actual SPL at your ears. This depends on your headphones, audio interface, and volume settings.

1. Get any measurement mic (even a cheap one works) or use any condenser mic you have
2. Place the mic inside your headphone cup
3. In your DAW: load Earbud on the master bus, route the mic to Earbud's sidechain input
4. Click **Calibrate** in the plugin
5. It plays a short tone -- use a phone SPL meter app to read the level during the tone
6. Enter the SPL reading and hit Apply

Done. The calibration saves with your session. Do it once per headphone/interface/volume combo.

## Build from source

```bash
git clone https://github.com/ACHultman/earbud.git
cd earbud
git submodule update --init --recursive
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

Outputs are in `build/Earbud_artefacts/` (VST3, AU, Standalone).

Run tests: `cd build && ctest --output-on-failure`

## License

AGPL-3.0. See [LICENSE](LICENSE). Earbud is built with [JUCE](https://juce.com), which is used here under its AGPLv3 option.
