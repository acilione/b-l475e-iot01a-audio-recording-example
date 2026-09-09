# B-L475E-IOT01A audio recording example

**Experiment branch:** [Audio profiles and custom settings](docs/audio-profiles.md) adds 16/24/32 kHz,
configurable gain and rumble filtering, recording-level reports, and ready-made
presets: `Baseline`, `Wideband`, `Boost`, and `HighGain`. `Boost` defaults to
32 kHz, 4x gain and a 60 Hz high-pass. The original
16 kHz quick start remains below; Debug/Release keep the baseline defaults.

To customize a profile on Windows/WSL, run from PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/try_profile.ps1 -Profile Boost -SampleRate 24000 -Gain 6 -HighPassHz 40
```

Add `-ShowSettings` to preview without using the board, or `-BuildOnly` to compile
without flashing or recording. Omitted parameters use the selected profile's
defaults. Gain is an amplitude multiplier, not dB. The helper logs all effective
settings and groups recordings by profile, rate, gain and high-pass cutoff.

**Record audio with an STM32 Discovery board and automatically save it as a WAV file on your computer.**

Hold the blue USER button for **2 seconds** to start recording. Release it, speak, then hold it again for **1 second** to stop. A Python receiver writes a new file in `recordings/` for each recording.

This example targets the **B-L475E-IOT01** Discovery board, using one of its onboard digital MEMS microphones.

```text
Onboard microphone → DFSDM + DMA → PCM buffer → ST-LINK USB → Python → recording.wav
```

- 16 kHz mono, signed 16-bit PCM WAV.
- One USB data cable for power, programming, and audio transfer.
- Debounced long presses and a release latch between start and stop.
- Buffered capture, packet checksums, and detection of lost data or a disconnected receiver.
- Separate C modules for audio capture, buffering, button control, and PC transfer.

## What you need

- A **B-L475E-IOT01A2** board and a **Micro-USB data cable**.
- Python **3.10 or newer** with virtual-environment support.
- **Arm GNU Toolchain** (`arm-none-eabi-gcc`, `g++`, `objcopy`, `nm`, and `size`, including newlib), **CMake 3.21+**, and **Ninja**.
- **STM32CubeProgrammer**, including its `STM32_Programmer_CLI` command, to flash the board.

The [STM32Cube command-line tools](https://www.st.com/en/development-tools/stm32cubeclt.html) provide a suitable embedded toolchain; [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) is also available separately. You can use STM32Cube for VS Code to manage the installed tools. The Linux build helper discovers its bundles in the standard `~/.local/share/stm32cube/bundles` location; otherwise put the commands above on `PATH`.

The HAL and CMSIS source dependencies are included in `Drivers/`, with their licenses. No firmware source downloads or CubeMX generation are required.

**Tested:** Linux (Parrot OS), the B-L475E-IOT01A2, and the Debug firmware. Debug and Release builds and host tests pass. A hardware button-controlled recording produced a valid 12.07-second WAV with 193,120 samples, no transfer errors, and no clipping. Windows/macOS instructions below use the same tools but have not been tested on hardware.

## Quick start on Linux

### 1. Clone and prepare Python

```bash
git clone https://github.com/acilione/b-l475e-iot01a-audio-recording-example.git
cd b-l475e-iot01a-audio-recording-example
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r tools/requirements.txt
```

Keep this environment activated when running the receiver or tests. On Debian-based distributions, virtual-environment support may require the `python3-venv` package.

### 2. Connect the board and grant access

Connect the cable to **CN7 / ST-LINK**, not CN9 / USB OTG. Close any serial monitor or other receiver using the board.

If Linux reports `Permission denied` or libusb `errno=13`, run:

```bash
python tools/grant_board_access.py
```

Enter your sudo password in your own terminal. The script detects the connected board and grants **your user temporary read/write access** to its USB programming device and serial port. It needs the `setfacl` command (the `acl` package on Debian-based systems). Repeat after reconnecting the cable. It changes no groups or persistent rules. `--dry-run` previews the devices; `--revoke` removes the user ACL.

### 3. Build and flash

```bash
./tools/build.sh Debug --flash
```

Wait for **“Download verified successfully”**. Flashing replaces the application on the board. To compile without flashing, omit `--flash`; `Release` is also supported.

The build outputs remain named `microphone_prototype_1.elf` and `.bin` to preserve compatibility with the original Cube Project Manager project. They are written under `build/Debug/` or `build/Release/`.

### 4. Start the receiver

```bash
python tools/receive_audio.py
```

The receiver detects a single ST-LINK serial port and prints its output directory. To select a port or destination explicitly:

```bash
python tools/receive_audio.py --port /dev/ttyACM0 --output ./my-recordings
```

### 5. Record

1. Leave the receiver running. The green **LD2** should be off while idle and connected.
2. Hold the **blue USER button (B2)** for **2 seconds**, then release it. LD2 stays on while recording.
3. Speak near the board.
4. Hold USER again for **1 second**, then release it.
5. Wait for `Saved: ...wav` in the receiver terminal. Open the file in an audio player.

Repeat to create another recording. Press **Ctrl+C** to exit the receiver. The black button resets the board; it is not the recording control.

**Default save location:** the `recordings/` folder inside this project, regardless of the directory from which you start the script. Names look like `recording_20260908_144131_367847.wav`. Recordings are excluded from Git.

The file is written to the PC during recording, then finalized at stop. The PC receiver must be running: the board does not keep an entire recording in RAM or save it autonomously.

## Windows and macOS

Install the same build tools and make them available on `PATH`. Use a terminal to build and flash without the Linux shell helper:

```text
cmake --preset Debug
cmake --build --preset Debug
STM32_Programmer_CLI -c port=SWD -w build/Debug/microphone_prototype_1.elf -v -rst
```

On Windows, prepare and run Python from PowerShell:

```powershell
py -3 -m venv .venv
.venv\Scripts\python.exe -m pip install -r tools/requirements.txt
.venv\Scripts\python.exe tools/receive_audio.py --port COM3
```

Replace `COM3` with the ST-LINK virtual COM port shown in Device Manager. Install ST's ST-LINK driver if necessary.

On macOS, use `python3 -m venv .venv`, install the requirements, and run `.venv/bin/python tools/receive_audio.py`. Use `--port /dev/cu.usbmodem...` if automatic detection fails. The Linux ACL helper and udev rules do not apply to Windows or macOS.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Board lights up but no ST-LINK is detected | Use CN7 and a known USB **data** cable. On Linux, check `lsusb` for `0483:374b`. |
| libusb or serial `Permission denied` | Run `python tools/grant_board_access.py` after reconnecting. Both USB and serial access are needed. |
| Port is busy or recordings behave inconsistently | Close serial monitors and other receiver instances. Run only one receiver. |
| LD2 gives one short flash per second | The board has not received the PC receiver's heartbeat. Start the receiver. |
| LD2 flashes rapidly for two seconds | Start was attempted without a receiver, or a recording failed. Check the receiver output. |
| LD2 flashes rapidly continuously | Peripheral initialization failed. Reflash the intended firmware and inspect the hardware configuration. |
| `PARTIAL: ...partial.wav` | The transfer was interrupted or failed validation. The received prefix is retained where possible. Restart the receiver and make a new recording. |
| Zero samples and an unresponsive stop button | Rebuild **and reflash** this version. An older build used an incorrect DMA handler name. Restarting Python alone cannot update firmware. |
| A short press does nothing | This is intentional: start needs 2 seconds, stop needs 1 second, and the button must be released between actions. |

For persistent Linux permissions, an optional [udev rule](tools/70-microphone-stlink.rules) is included. It grants the `plugdev` group access to ST-LINK/V2.1 devices (`0483:374b`). If your user belongs to that group, install it with:

```bash
sudo install -m 0644 tools/70-microphone-stlink.rules /etc/udev/rules.d/70-microphone-stlink.rules
sudo udevadm control --reload-rules
```

Reconnect the board afterward. If you newly add group membership, log out and back in. The temporary per-user helper is sufficient for trying this example.

## Development and tests

This is a CMake project originally created with STM32Cube Project Manager for VS Code. It has no `.ioc` file. Peripheral setup lives in C source; application build additions live in `cmake/audio.cmake`. Preserve its include in the top-level `CMakeLists.txt` if regenerating project files.

```bash
./tools/build.sh Debug
./tools/build.sh Release
./tools/test.sh
```

Host tests need a native C compiler (`cc`/`gcc`) and the Python requirements. They cover button timing, packet validation, partial-file recovery, C/Python protocol compatibility, and the receiver CLI over a simulated serial connection. Every firmware link checks the actual interrupt vector entries, preventing a silently unconnected DMA handler.

VS Code tasks provide build, flash, receiver, and test commands on Linux. Activate `.venv` in a terminal before invoking Python tools, or use `.venv/bin/python` directly.

| File | Responsibility |
| --- | --- |
| `Src/board.c` | Clock, USER button, LD2, and USART1 setup |
| `Src/button.c` | Debounce and long-press timing |
| `Src/audio.c` | Microphone filtering, circular DMA, and PCM queue |
| `Src/recorder.c` | Start, stop, queue draining, and errors |
| `Src/transport.c` | Framed PCM transfer and receiver heartbeat |
| `tools/receive_audio.py` | Serial reception and WAV saving |

See [implementation and wire-protocol notes](docs/design.md) for pin assignments, buffer ownership, clock calculations, and the packet format.

## Scope and limitations

The PC receiver must remain running during recording. There is no retransmission or automatic gain control. Sample rate is nominal and follows the internal oscillator's tolerance. The first 100 ms is discarded for microphone/filter settling. Standard WAV files have a 4 GiB limit, approximately 37 hours at this format. Abrupt PC power loss can leave an unfinished WAV header.

## License and references

Original application code and documentation are available under the [MIT license](LICENSE). STMicroelectronics and Arm files retain their own notices and licenses; see [third-party notices](THIRD_PARTY_NOTICES.md) and [dependency versions](Drivers/README.md).

Hardware configuration follows the [ST board manual (UM2153)](https://www.st.com/resource/en/user_manual/um2153-discovery-kit-for-iot-node-multichannel-communication-with-stm32l4-stmicroelectronics.pdf), [ST board support source](https://github.com/STMicroelectronics/b-l475e-iot01a-bsp/blob/2717974e7ac9670a8821caac9261d0b4ade63078/stm32l475e_iot01.c), and [ST's DFSDM audio example](https://github.com/STMicroelectronics/STM32CubeL4/blob/master/Projects/32L496GDISCOVERY/Examples/DFSDM/DFSDM_AudioRecord/Src/main.c).
