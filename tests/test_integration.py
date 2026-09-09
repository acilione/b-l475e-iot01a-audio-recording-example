import os
from pathlib import Path
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unittest
import wave
from tools.receive_audio import encode_packet, START, AUDIO, END

ROOT = Path(__file__).resolve().parents[1]
PCM = struct.pack('<160h', *range(-80, 80))

class IntegrationTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('gcc'), 'host GCC required')
    def test_real_c_transport_matches_python_protocol(self):
        for rate in (16000, 24000, 32000):
            with self.subTest(rate=rate), tempfile.TemporaryDirectory() as tmp:
                self.check_transport(rate, tmp)

    def check_transport(self, rate, tmp):
        exe = Path(tmp) / 'transport'
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                        f'-DAUDIO_RATE={rate}',
                        '-Itests/fakes', '-IInc', 'tests/test_transport.c',
                        'Src/transport.c', '-o', str(exe)], cwd=ROOT, check=True)
        actual = subprocess.check_output([str(exe)])
        expected = (encode_packet(START, 0, struct.pack('<IIII', rate, 1, 16, 160)) +
                    encode_packet(AUDIO, 1, PCM) +
                    encode_packet(END, 2, struct.pack('<II', 160, 0)))
        self.assertEqual(actual, expected)

    @unittest.skipUnless(os.name == 'posix', 'POSIX serial simulation')
    def test_cli_receives_serial_stream_and_saves_wav(self):
        import pty
        try:
            import serial  # noqa: F401
        except ImportError:
            self.skipTest('pyserial required')
        master, slave = pty.openpty()
        with tempfile.TemporaryDirectory() as tmp:
            process = subprocess.Popen([sys.executable, '-u', str(ROOT / 'tools/receive_audio.py'),
                                        '--port', os.ttyname(slave), '--output', tmp,
                                        '--stop-file', str(Path(tmp) / 'stop')],
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            try:
                ready, _, _ = select.select([master], [], [], 5)
                self.assertTrue(ready, 'receiver did not start its heartbeat')
                self.assertIn(b'H', os.read(master, 100))
                os.write(master, encode_packet(START, 0, struct.pack('<IIII', 32000, 1, 16, 160)))
                for seq in range(1, 201):
                    os.write(master, encode_packet(AUDIO, seq, PCM))
                    time.sleep(0.005)  # Real-time 32 kHz stream, one 5 ms block.
                os.write(master, encode_packet(END, 201, struct.pack('<II', 32000, 0)))
                deadline = time.monotonic() + 5
                files = []
                while time.monotonic() < deadline:
                    files = [p for p in Path(tmp).glob('*.wav') if '.partial.' not in p.name]
                    if files: break
                    time.sleep(0.02)
                self.assertEqual(len(files), 1)
                with wave.open(str(files[0]), 'rb') as wav:
                    self.assertEqual(wav.getframerate(), 32000)
                    self.assertEqual(wav.getnframes(), 32000)
                    self.assertEqual(wav.readframes(32000), PCM * 200)
                (Path(tmp) / 'stop').touch()
                output = process.communicate(timeout=5)[0].decode()
                self.assertEqual(process.returncode, 0, output)
                self.assertIn('Saved:', output)
                self.assertIn('Receiver stopped by request.', output)
            finally:
                if process.poll() is None:
                    process.kill(); process.communicate()
                os.close(master); os.close(slave)
