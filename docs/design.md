# Implementation notes

- `Src/button.c`: 25 ms debounce, hold timing, release latch, tick wrap handling. A single hold cannot start and then stop a recording. A button held at boot must first be released.
- `Src/audio.c`: PE9 clock / PE7 data (AF6), DFSDM channel 2 on the rising edge, filter 0, DMA1 channel 4/request 0. Captures one of the two onboard microphones. Circular DMA holds two 160-sample halves. Each 10 ms callback converts one half to PCM and publishes it to a 32-block queue (320 ms / 10,240 bytes). Interrupt handlers never transmit serial data or write files.
- `Src/recorder.c`: start, stop, drain and failure handling. Stop completes at the next DMA half boundary, adding at most approximately 10 ms, then drains queued audio before END.
- `Src/transport.c`: framed UART output via USART1 PB6/PB7, ST-LINK VCP, 1,000,000 baud, 8N1. Each 340-byte audio frame takes 3.4 ms on the wire. The main loop uses a bounded 20 ms transmit timeout while capture DMA continues. UART DMA and an RTOS are unnecessary at this rate.
- `tools/receive_audio.py`: validates packet CRCs, sequence numbers and final sample count; writes the WAV on the PC.

Clock calculation: MSI nominal 48 MHz / 24 = 2 MHz microphone clock; Sinc3 fast continuous filter / 125 with integrator oversampling 1 = **16 kHz nominal**. MSI oscillator tolerance affects the actual rate; it is not externally calibrated in this POC. The signed DFSDM data occupies bits 31:8. Sinc3 gain is 125³; division by 64, a simple DC blocker and saturation produce PCM16. The first 100 ms of each capture is discarded for settling. This is a voice POC, with no AGC or calibrated sensitivity.

Only the bounded DMA/PCM queues live on the board. Audio streams to disk during recording, so duration is not limited by board RAM. The file remains `recording_<timestamp>.partial.wav` until a valid successful END finalizes it as `.wav`. A missing/corrupt packet ends that recording as partial and the receiver waits for a fresh START. Disconnect, reset, timeout and Ctrl+C finalize the received prefix where possible. Disk errors leave a partial file; abrupt process termination or power loss may leave an unpatched WAV header. Standard WAV has a 4 GiB limit, approximately 37 hours at this format; the receiver stops at that limit.

The receiver sends `H` every 500 ms. Firmware requires a heartbeat within the last two seconds before starting and stops if the heartbeat disappears. There is no retransmission or autonomous recording when the PC is absent. Restart the receiver after a USB disconnect, allow the old session to time out, then start a fresh recording.

For the next stage, replace the transport calls in the recorder with an SD writer consuming the PCM queue. Port `audio.c` and `board.c` when changing MCU/microphone. SD latency will require new queue sizing and storage error handling. SD support, custom PCB peripherals, low-power modes and battery management are intentionally future work; the microphone clock currently remains enabled while idle.

## Wire format and tests

All integers are little-endian. Header `<4sIIII>`: `MIC1`, kind, sequence, payload byte length, CRC32. CRC uses the standard zlib/IEEE polynomial over the first 16 header bytes followed by payload. Sequence begins at zero for each START and increments for every packet.

| Kind | Payload |
| --- | --- |
| 1 START | Four uint32: 16000 Hz, 1 channel, 16 bits, 160 samples/block |
| 2 AUDIO | 160 signed little-endian int16 samples (320 bytes) |
| 3 END | Two uint32: total transmitted samples, status (0 = success) |

Status codes: 1 queue/DMA-buffer overrun, 2 DFSDM/DMA error, 3 host lost, 4 UART error, 5 stalled capture. An overrun stops capture rather than silently overwriting queued audio.

```sh
./tools/test.sh
```

Tests cover hold thresholds, debounce, release latching and tick wrap; bytewise packet reads, corrupt framing/CRC, sequence gaps, count mismatch, firmware errors, reset, timeout and repeated recordings; actual C transport bytes versus Python decoding; and a one-second serial stream through a Linux pseudo-terminal into the real receiver CLI, comparing saved PCM byte for byte. These host tests do not emulate DFSDM or verify physical microphone signals.

Every firmware link also runs `tools/check_vectors.py` (Python 3 required). It checks the actual binary vector entries and ELF symbols for SysTick, DMA1 channel 4 and DFSDM filter 0, rejecting weak/default handlers even if compilation and linking otherwise succeed.

Hardware references: [ST board manual UM2153](https://www.st.com/resource/en/user_manual/um2153-discovery-kit-for-iot-node-multichannel-communication-with-stm32l4-stmicroelectronics.pdf), [ST board support source (button polarity)](https://github.com/STMicroelectronics/b-l475e-iot01a-bsp/blob/2717974e7ac9670a8821caac9261d0b4ade63078/stm32l475e_iot01.c), [ST DFSDM audio example (DMA/filter setup)](https://github.com/STMicroelectronics/STM32CubeL4/blob/master/Projects/32L496GDISCOVERY/Examples/DFSDM/DFSDM_AudioRecord/Src/main.c). Dependency versions and licenses are in `Drivers/README.md`.
