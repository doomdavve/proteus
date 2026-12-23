"""Check the sample synthesis and that WAV export preserves its PCM."""

import math
from pathlib import Path
import struct
import tempfile
import unittest
import wave

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))  # The tool under test.
import generate_audio as audio


def spectral_power(sample, start, hz):
    frequency = 130.81 * (8363 * 2 ** (11 / 12)) / 16000
    count = round(8 * sample.rate / frequency)
    offset = round(start * sample.rate)
    window = [sample.pcm[offset + i] * (0.5 - 0.5 * math.cos(math.tau * i
              / (count - 1))) for i in range(count)]
    real = sum(x * math.cos(math.tau * hz * i / sample.rate)
               for i, x in enumerate(window))
    imag = sum(x * math.sin(math.tau * hz * i / sample.rate)
               for i, x in enumerate(window))
    return real * real + imag * imag


class AudioExportTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.samples = audio.make_samples()

    def test_deterministic_and_clean_boundaries(self):
        self.assertEqual(self.samples, audio.make_samples())
        for name in ("kick", "snare", "hat", "bass", "synth"):
            sample = self.samples[name]
            self.assertEqual((sample.rate, sample.bits), (44100, 16))
            self.assertEqual((sample.pcm[0], sample.pcm[-1]), (0, 0))
            self.assertGreater(max(map(abs, sample.pcm)), 1000)
            self.assertLess(max(map(abs, sample.pcm)), 32767)
            self.assertLess(abs(sum(sample.pcm) / len(sample.pcm)), 33)

    def test_melodic_pitch_and_closing_brightness(self):
        # C-4 must retain the old samples' audible fundamental after retuning.
        frequency = 130.81 * (8363 * 2 ** (11 / 12)) / 16000
        for name in ("bass", "synth"):
            with self.subTest(instrument=name):
                sample = self.samples[name]
                early = [spectral_power(sample, 0.015, frequency * h) for h in range(1, 13)]
                late = [spectral_power(sample, 0.28, frequency * h) for h in range(1, 13)]
                self.assertGreater(early[0], max(early[1:]))
                self.assertGreater(early[0], spectral_power(sample, 0.015, frequency * 0.9))
                self.assertGreater(early[0], spectral_power(sample, 0.015, frequency * 1.1))
                self.assertGreater(early[0], 10 * late[0])
                self.assertGreater(sum(early[2:]) / early[0], 2 * sum(late[2:]) / late[0])

    def test_wav_pcm(self):
        with tempfile.TemporaryDirectory() as directory:
            for name, sample in {**self.samples, "8bit": audio.Sample(
                    [-128, -1, 0, 1, 127], 16000, 8)}.items():
                path = Path(directory) / f"{name}.wav"
                audio.write_wav(path, sample)
                with wave.open(str(path), "rb") as wav:
                    self.assertEqual(wav.getnchannels(), 1)
                    self.assertEqual(wav.getsampwidth(), sample.bits // 8)
                    self.assertEqual(wav.getframerate(), sample.rate)
                    self.assertEqual(wav.getnframes(), len(sample.pcm))
                    data = wav.readframes(wav.getnframes())
                decoded = (list(struct.unpack(f"<{len(data) // 2}h", data))
                           if sample.bits == 16 else [x - 128 for x in data])
                self.assertEqual(decoded, sample.pcm)


if __name__ == "__main__":
    unittest.main()
