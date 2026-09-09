# Audio profiles and custom settings

Profiles supply starting values. Any parameter can be overridden for one run.
The profile names describe capture settings and are independent of the source
being recorded. Firmware still captures one microphone as mono PCM16.

| Profile | Sample rate | Digital gain | High-pass cutoff | Purpose |
| --- | --- | --- | --- | --- |
| Baseline | 16000 Hz | 1x (0 dB) | 10 Hz | Reference capture |
| Wideband | 32000 Hz | 1x (0 dB) | 10 Hz | Wider bandwidth at the reference gain |
| Boost | 32000 Hz | 4x (+12 dB) | 60 Hz | Moderate amplification with rumble filtering |
| HighGain | 32000 Hz | 8x (+18 dB) | 60 Hz | Stronger amplification with rumble filtering |

## Parameters

| Setting | PowerShell option | Linux option | Values and meaning |
| --- | --- | --- | --- |
| Sample rate | `-SampleRate` | `--rate` | 16000, 24000 or 32000 **Hz**, not kHz |
| Digital gain | `-Gain` | `--gain` | Integer 1-32, an **amplitude multiplier**, not dB; 2x is +6 dB, 4x is +12 dB |
| High-pass cutoff | `-HighPassHz` | `--highpass` | Integer 0-200 **Hz**; 0 disables the filter, including DC removal |

Higher sample rates extend bandwidth. Gain raises signal, noise and reverberation
together and can clip loud peaks. Higher high-pass cutoffs reduce rumble but also
remove bass. These profiles do not enable AGC, compression, noise gating or a
limiter. Keeping some DC removal is generally useful.

Omitted parameters use the selected profile's defaults. Overrides do not edit
the preset and do not carry over into the next helper invocation. For example,
`-Profile Boost -Gain 2` means **32000 Hz, 2x gain, 60 Hz high-pass**.

## Windows and WSL

From PowerShell in the repository, preview settings without accessing the board:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/try_profile.ps1 -Profile Boost -ShowSettings
```

Build, flash and start the receiver with personalized parameters:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/try_profile.ps1 -Profile Boost -SampleRate 24000 -Gain 6 -HighPassHz 40
```

Or override only gain:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/try_profile.ps1 -Profile Wideband -Gain 2
```

Add `-BuildOnly` to compile without opening a serial port, flashing or starting
the receiver. `-ShowSettings` only prints settings, even if both switches are used.
Use `Get-Help ./tools/try_profile.ps1 -Examples` for examples.

The personalized Boost example logs:

```text
Profile: Boost | Sample rate: 24000 Hz | Digital gain: 6x (+15.6 dB) | High-pass cutoff: 40 Hz (0 = disabled) | Mono PCM16
Build: build/Boost | Recordings: recordings/Boost-24000Hz-g6-hp40
```

The same effective settings are printed by CMake and again before the receiver
starts. Each build writes `build/<profile>/audio-settings.json`; the Windows
helper copies this metadata beside recordings. Parameter-specific output folders
keep custom takes distinguishable even when they share a base profile.

The helper uses WSL to build when the repository is on a WSL share, otherwise
native CMake/Ninja/Arm tools on PATH. It checks the board's `DIS_L4IOT` volume
label, copies its HEX firmware to `D:`, then receives on `COM5`. Override these
with `-BoardDrive E: -Port COM6`. The execution-policy option is process-local.
No `FAIL.TXT` after USB programming means no error was reported, not an independent
flash readback. Every firmware link checks the interrupt vectors.

Finish the current recording and close its receiver before changing profiles.
Ctrl+C closes a foreground receiver. For the background receiver started earlier:

```powershell
New-Item -ItemType File -Path build/runtime/receiver.stop -Force
```

Wait for `Receiver stopped by request.` in its log (the initial session uses
`build/runtime/jam-trial.log`). The helper refuses a busy port and removes the
old stop file before starting a new receiver. Stopping mid-take retains a partial
WAV. USER still needs a 2-second hold and release to start, then a 1-second hold
to stop a recording.

## Linux

```bash
./tools/build.sh --help
./tools/build.sh Boost --rate 24000 --gain 6 --highpass 40
# Add --flash to program with STM32CubeProgrammer:
./tools/build.sh Boost --rate 24000 --gain 6 --highpass 40 --flash
build/host-venv/bin/python tools/receive_audio.py --output recordings/Boost-24000Hz-g6-hp40
```

Use `.venv/bin/python` instead if following the original Linux setup. The build
helper logs the selected profile and the effective rate, gain, cutoff and format.
It builds in `build/Boost`; running `./tools/build.sh Boost` again restores the
profile defaults. `--flash` can appear before or after the override options.
Use this branch's receiver: the original accepts only 16 kHz.

For direct CMake, the equivalent build is:

```bash
cmake --preset Boost -DAUDIO_RATE=24000 -DAUDIO_GAIN=6 -DAUDIO_HIGHPASS_HZ=40
cmake --build --preset Boost
```

Re-running `cmake --preset Boost` resets its audio values to the profile defaults.
For separate retained firmware variants, add `-B build/Custom24` to configuration
and build with `cmake --build build/Custom24`. CMake settings use `AUDIO_RATE`,
`AUDIO_GAIN`, and `AUDIO_HIGHPASS_HZ`, with the same units/ranges above.
Rate is conveyed in START and becomes the WAV sample rate. Gain and cutoff are
build metadata, not fields in the wire protocol.

## Listening comparisons

Compare Baseline and Wideband with the same source, distance and playback volume
to assess bandwidth. Compare Wideband, Boost and HighGain for audibility and
clipping. For multi-person recording, try the same short voice/instrument phrase
at 0.5, 1.5 and 3 metres, including quiet phrases and loud attacks. Place the board
centrally with microphone openings unobstructed and away from table vibration.
Higher gain cannot recover a voice masked by a louder nearby instrument.

Each saved take logs peak/RMS in dBFS and the fraction of full-scale samples.
Prefer zero clipping; peaks around -6 to -3 dBFS leave some headroom. Whole-file
RMS includes silence and does not measure intelligibility or noise in isolation.
Analyze an existing WAV without altering it:

```powershell
.venv\Scripts\python.exe tools/analyze_audio.py recordings/Boost-24000Hz-g6-hp40/recording_NAME.wav
```

## Engineering notes

| Rate | 48 MHz clock divider | PDM clock | Sinc3 oversampling | UART use |
| --- | --- | --- | --- | --- |
| 16 kHz | 24 | 2 MHz | 125 | 34% |
| 24 kHz | 16 | 3 MHz | 125 | 51% |
| 32 kHz | 15 | 3.2 MHz | 100 | 68% |

PDM stays within the microphone's 1-3.25 MHz range. PCM scaling compensates for
Sinc3 gain (oversampling cubed), so changing decimation does not itself reduce
the level. Raising sample rate moves the Sinc3 roll-off upward. No computer-side
equalization or resampling is applied.

Packets remain 160 samples/320 bytes, giving 10/6.67/5 ms blocks and
320/213/160 ms queues. Warmup is at least 100 ms. 48 kHz would exceed the framed
1 Mbaud UART capacity. The float DSP uses the Cortex-M4 FPU. Host tests cover
scaling, gain, DC removal, filtering and saturation at all supported rates;
protocol tests cover all rates and simulate real-time 32 kHz serial reception.
Host tests do not verify the physical microphone response or board timing.

References: [ST microphone specifications](https://www.st.com/resource/en/datasheet/mp34dt01-m.pdf),
[ST DFSDM filtering notes](https://www.st.com/resource/en/application_note/an4990-getting-started-with-sigmadelta-digital-interface-on-applicable-stm32-microcontrollers-stmicroelectronics.pdf),
[ST-LINK programming notes](https://www.st.com/resource/en/release_note/rn0093-firmware-upgrade-for-stlink-stlinkv2-stlinkv21-and-stlinkv3-boards-stmicroelectronics.pdf).
