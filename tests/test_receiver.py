import struct
import tempfile
import unittest
import wave
from pathlib import Path
from tools.receive_audio import Receiver, Parser, Packet, encode_packet, START, AUDIO, END

FORMAT = struct.pack('<IIII', 16000, 1, 16, 160)
PCM = struct.pack('<160h', *range(-80, 80))
def start(): return encode_packet(START, 0, FORMAT)
def audio(seq=1): return encode_packet(AUDIO, seq, PCM)
def end(seq=2, count=160, status=0):
    return encode_packet(END, seq, struct.pack('<II', count, status))

class ReceiverTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.messages = []
        self.rx = Receiver(self.root, self.messages.append)
    def tearDown(self):
        self.rx.finish('test cleanup')
        self.tmp.cleanup()
    def files(self): return sorted(self.root.glob('*.wav'))
    def check_file(self, partial, pcm=PCM):
        files = self.files()
        self.assertEqual(len(files), 1)
        self.assertEqual('.partial.wav' in files[0].name, partial)
        with wave.open(str(files[0]), 'rb') as wav:
            self.assertEqual((wav.getframerate(), wav.getnchannels(), wav.getsampwidth()), (16000, 1, 2))
            self.assertEqual(wav.readframes(wav.getnframes()), pcm)
    def test_bytewise_stream_and_exact_wav(self):
        for byte in start() + audio() + end(): self.rx.feed(bytes([byte]))
        self.check_file(False)
    def test_missing_packet_is_partial(self):
        self.rx.feed(start() + audio() + audio(3) + end(4, 480))
        self.check_file(True)
    def test_crc_error_is_partial(self):
        bad = bytearray(audio(2)); bad[-1] ^= 1
        self.rx.feed(start() + audio() + bad + end(3, 320))
        self.check_file(True)
    def test_header_corruption_is_partial(self):
        bad = bytearray(audio(2)); bad[12:16] = b'\xff' * 4
        self.rx.feed(start() + audio() + bad)
        self.check_file(True)
    def test_firmware_overflow_is_partial(self):
        self.rx.feed(start() + audio() + end(status=1))
        self.check_file(True)
    def test_count_mismatch_is_partial(self):
        self.rx.feed(start() + audio() + end(count=320))
        self.check_file(True)
    def test_timeout_finalizes_partial(self):
        self.rx.feed(start() + audio())
        self.rx.check_timeout(self.rx.last_packet + 4)
        self.check_file(True)
    def test_repeated_recordings_and_noise(self):
        self.rx.feed(b'boot noise' + start() + audio() + end() + start() + end(1, 0))
        self.assertEqual(len(self.files()), 2)
        self.assertFalse(any('.partial.' in p.name for p in self.files()))
    def test_reset_preserves_previous_partial(self):
        self.rx.feed(start() + audio() + start() + audio() + end())
        self.assertEqual(len(self.files()), 2)
        self.assertEqual(sum('.partial.' in p.name for p in self.files()), 1)
    def test_midrecording_connection_waits_for_start(self):
        self.rx.feed(audio() + end())
        self.assertEqual(self.files(), [])
    def test_unsupported_format_rejected(self):
        self.rx.feed(encode_packet(START, 0, struct.pack('<IIII', 48000, 1, 16, 160)))
        self.assertEqual(self.files(), [])
    def test_supported_rates_and_duration(self):
        for rate in (16000, 24000, 32000):
            with self.subTest(rate=rate):
                fmt = struct.pack('<IIII', rate, 1, 16, 160)
                self.rx.feed(encode_packet(START, 0, fmt) + audio() + end())
                path = self.files()[-1]
                with wave.open(str(path), 'rb') as wav:
                    self.assertEqual(wav.getframerate(), rate)
                    self.assertEqual(wav.getnframes(), 160)
                    self.assertEqual(wav.readframes(160), PCM)
                self.assertIn(f'{160 / rate:.2f} s; {rate} Hz', self.messages[-1])
    def test_wrong_block_or_channels_rejected_at_supported_rate(self):
        for channels, block in ((2, 160), (1, 320)):
            self.rx.feed(encode_packet(START, 0, struct.pack('<IIII', 32000, channels, 16, block)))
        self.assertEqual(self.files(), [])
    def test_clipping_statistics_reset_between_recordings(self):
        pcm = struct.pack('<160h', *([-32768, 32767] * 80))
        self.rx.feed(start() + encode_packet(AUDIO, 1, pcm) + end())
        self.assertIn('clipped 100.000%', self.messages[-1])
        self.rx.feed(start() + audio() + end())
        self.assertIn('clipped 0.000%', self.messages[-1])
    def test_parser_resynchronizes_without_unbounded_length(self):
        parser = Parser()
        frames = list(parser.feed(b'MIC1' + b'\xff' * 16 + b'x' * 10000 + start()))
        self.assertEqual(sum(isinstance(x, Packet) for x in frames), 1)
        self.assertLess(len(parser.buffer), 20)

if __name__ == '__main__': unittest.main()
