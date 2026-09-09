#!/usr/bin/env python3
"""Measure PCM16 WAV levels without changing the recording."""
import argparse
import math
from pathlib import Path
import struct
import wave


class Levels:
    def __init__(self):
        self.count = self.peak = self.clipped = self.squares = 0

    def feed(self, pcm):
        for (sample,) in struct.iter_unpack('<h', pcm):
            self.count += 1
            self.peak = max(self.peak, abs(sample))
            self.clipped += sample in (-32768, 32767)
            self.squares += sample * sample

    def report(self):
        def db(value):
            return 20 * math.log10(value / 32768) if value else float('-inf')
        rms = math.sqrt(self.squares / self.count) if self.count else 0
        percent = 100 * self.clipped / self.count if self.count else 0
        return (f'peak {db(self.peak):.1f} dBFS; RMS {db(rms):.1f} dBFS; '
                f'clipped {percent:.3f}% ({self.clipped}/{self.count})')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path)
    args = parser.parse_args()
    for path in args.files:
        with wave.open(str(path), 'rb') as wav:
            if wav.getsampwidth() != 2 or wav.getcomptype() != 'NONE':
                parser.error(f'{path}: expected uncompressed PCM16')
            levels = Levels()
            while pcm := wav.readframes(8192):
                levels.feed(pcm)
            print(f'{path.name}: {wav.getframerate()} Hz, '
                  f'{wav.getnframes() / wav.getframerate():.2f} s; {levels.report()}')


if __name__ == '__main__':
    main()
