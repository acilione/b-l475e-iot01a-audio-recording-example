#!/usr/bin/env python3
"""Receive MIC1 frames from ST-LINK VCP and automatically finalize WAV files."""
import argparse
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
import os
import struct
import sys
import time
import wave
import zlib
try:
    from .analyze_audio import Levels
except ImportError:
    from analyze_audio import Levels

MAGIC = b'MIC1'
HEADER = struct.Struct('<4sIIII')
START, AUDIO, END = 1, 2, 3
LENGTHS = {START: 16, AUDIO: 320, END: 8}
REASONS = {1: 'audio buffer overrun', 2: 'DFSDM/DMA error',
           3: 'receiver heartbeat lost', 4: 'UART error', 5: 'microphone DMA stalled'}

@dataclass
class Packet:
    kind: int
    sequence: int
    payload: bytes

def encode_packet(kind, sequence, payload):
    """Also used by the simulated-board integration tests."""
    prefix = struct.pack('<4sIII', MAGIC, kind, sequence, len(payload))
    crc = zlib.crc32(payload, zlib.crc32(prefix))
    return prefix + struct.pack('<I', crc) + payload

class Parser:
    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data):
        """Yield packets or error strings in wire order; tolerate arbitrary reads."""
        self.buffer.extend(data)
        while len(self.buffer) >= 4:
            if self.buffer[:4] != MAGIC:
                pos = self.buffer.find(MAGIC, 1)
                discard = pos if pos >= 0 else len(self.buffer) - 3
                del self.buffer[:discard]
                yield 'lost packet framing'
                continue
            if len(self.buffer) < HEADER.size:
                return
            _, kind, seq, length, crc = HEADER.unpack_from(self.buffer)
            if LENGTHS.get(kind) != length:
                del self.buffer[0]
                yield 'invalid packet header'
                continue
            size = HEADER.size + length
            if len(self.buffer) < size:
                return
            payload = bytes(self.buffer[HEADER.size:size])
            actual = zlib.crc32(payload, zlib.crc32(self.buffer[:16]))
            if actual != crc:
                del self.buffer[0]
                yield 'packet CRC mismatch'
                continue
            del self.buffer[:size]
            yield Packet(kind, seq, payload)

class Receiver:
    def __init__(self, output, report=print):
        self.output = Path(output)
        self.output.mkdir(parents=True, exist_ok=True)
        self.report = report
        self.parser = Parser()
        self.wav = self.file = self.path = None
        self.samples = 0
        self.rate = 16000
        self.levels = Levels()
        self.next_sequence = 0
        self.last_packet = time.monotonic()

    def finish(self, problem=None):
        if self.wav is None:
            return
        wav, file, path = self.wav, self.file, self.path
        self.wav = self.file = self.path = None
        try:
            wav.close()  # Patch WAV sizes even for partial recordings.
            file.flush()
            os.fsync(file.fileno())
        finally:
            file.close()
        if problem:
            self.report(f'PARTIAL: {path} ({problem}; {self.samples} samples)')
        else:
            final = path.with_name(path.name.replace('.partial.wav', '.wav'))
            path.rename(final)
            self.report(f'Saved: {final} ({self.samples / self.rate:.2f} s; '
                        f'{self.rate} Hz; {self.levels.report()})')

    def feed(self, data):
        for event in self.parser.feed(data):
            if isinstance(event, str):
                self.finish(event)
                continue
            if event.kind == START:
                self.finish('new recording arrived before previous END')
                rate, channels, bits, block = struct.unpack('<IIII', event.payload)
                if (event.sequence != 0 or rate not in (16000, 24000, 32000) or
                        (channels, bits, block) != (1, 16, 160)):
                    self.report('Rejected unsupported recording format')
                    continue
                self.rate = rate
                stamp = datetime.now().strftime('%Y%m%d_%H%M%S_%f')
                self.path = self.output / f'recording_{stamp}.partial.wav'
                self.file = self.path.open('xb')
                self.wav = wave.open(self.file, 'wb')
                self.wav.setparams((1, 2, self.rate, 0, 'NONE', 'not compressed'))
                self.samples = 0
                self.levels = Levels()
                self.next_sequence = 1
                self.last_packet = time.monotonic()
                self.report(f'Recording: {self.path} ({self.rate} Hz)')
                continue
            if self.wav is None:
                continue  # Wait for a complete START after reconnect/corruption.
            if event.sequence != self.next_sequence:
                self.finish('missing or reordered audio packet')
                continue
            self.next_sequence += 1
            self.last_packet = time.monotonic()
            if event.kind == AUDIO:
                if (self.samples + 160) * 2 > 0xffffffff - 36:
                    raise OSError('WAV reached its 4 GiB size limit')
                self.wav.writeframesraw(event.payload)
                self.levels.feed(event.payload)
                self.samples += len(event.payload) // 2
            elif event.kind == END:
                count, status = struct.unpack('<II', event.payload)
                problem = REASONS.get(status, f'firmware error {status}') if status else None
                if count != self.samples:
                    problem = 'sample count mismatch'
                self.finish(problem)

    def check_timeout(self, now=None):
        if self.wav is not None and (time.monotonic() if now is None else now) - self.last_packet > 3:
            self.finish('no audio/END received for 3 seconds')


def select_port(explicit):
    from serial.tools import list_ports
    if explicit:
        return explicit
    ports = [p for p in list_ports.comports() if p.vid == 0x0483 and
             (p.pid in (0x374b, 0x374e, 0x374f, 0x3752) or
              'STLINK' in (p.description or '').upper().replace('-', ''))]
    if len(ports) != 1:
        raise OSError('Expected one ST-LINK serial port; connect CN7 with a data cable, '
                      'or specify --port /dev/ttyACM0 (Windows: COM3).')
    return ports[0].device


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--port', help='Serial port; default: detect a single ST-LINK')
    ap.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[1] / 'recordings')
    ap.add_argument('--stop-file', type=Path, help='Exit cleanly when this file exists (for background receivers)')
    args = ap.parse_args()
    try:
        import serial
    except ImportError:
        ap.exit(1, 'Install pyserial: python3 -m pip install -r tools/requirements.txt\n')
    receiver = None
    exit_code = 0
    try:
        port = select_port(args.port)
        with serial.Serial(port, 1000000, timeout=0.05, write_timeout=0.5) as connection:
            connection.reset_input_buffer()
            receiver = Receiver(args.output)
            print(f'Listening on {port}; WAV files in {args.output.resolve()}', flush=True)
            print('Hold USER for 2 s to start; release; hold for 1 s to stop. Ctrl+C to exit.', flush=True)
            heartbeat_at = 0
            while True:
                if args.stop_file and args.stop_file.exists():
                    print('Receiver stopped by request.', flush=True)
                    break
                now = time.monotonic()
                if now >= heartbeat_at:
                    connection.write(b'H')
                    heartbeat_at = now + 0.5
                data = connection.read(min(max(connection.in_waiting, 1), 4096))
                if data:
                    receiver.feed(data)
                receiver.check_timeout()
    except KeyboardInterrupt:
        print('\nReceiver stopped.')
    except (OSError, serial.SerialException, wave.Error) as exc:
        print(f'Error: {exc}', file=sys.stderr)
        exit_code = 1
    finally:
        if receiver:
            try:
                receiver.finish('receiver stopped or serial connection lost')
            except (OSError, wave.Error) as exc:
                print(f'Could not finalize partial WAV: {exc}', file=sys.stderr)
                exit_code = 1
    return exit_code

if __name__ == '__main__':
    sys.exit(main())
