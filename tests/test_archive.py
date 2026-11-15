# SPDX-License-Identifier: MIT
import importlib.util
import pathlib
import struct
import tempfile
import unittest
import sys
sys.dont_write_bytecode = True
import wave
from unittest import mock

spec = importlib.util.spec_from_file_location("archive_sample", "scripts/archive-sample.py")
archive_sample = importlib.util.module_from_spec(spec)
spec.loader.exec_module(archive_sample)


class ArchiveTest(unittest.TestCase):
    def test_collision_never_replaces_existing_pair(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = root / "staging" / "sample.bin"
            source.parent.mkdir()
            source.write_bytes(struct.pack("<8sIIQ", b"MBSAMP1\0", 48000, 0, 2)
                               + struct.pack("<4f", 0.25, -0.25, 0.5, -0.5))
            with mock.patch.object(archive_sample.secrets, "choice", return_value="cedar"), \
                 mock.patch.object(archive_sample.secrets, "token_hex", side_effect=["same", "same", "new"]), \
                 mock.patch.object(archive_sample.datetime, "datetime") as clock:
                clock.now.return_value.strftime.return_value = "261115-120000"
                archive_sample.archive(source, root)
                existing = root / "261115-120000-cedar-same.bin"
                before = existing.read_bytes()
                archive_sample.archive(source, root)
                self.assertEqual(existing.read_bytes(), before)
                self.assertEqual(len(list(root.glob("*.bin"))), 2)
                self.assertEqual(len(list(root.glob("*.wav"))), 2)
                with wave.open(str(root / "261115-120000-cedar-new.wav"), "rb") as output:
                    self.assertEqual(output.getnchannels(), 2)
                    self.assertEqual(output.getframerate(), 48000)
                    self.assertEqual(output.getnframes(), 2)
                    self.assertEqual(struct.unpack("<4h", output.readframes(2)), (8192, 16384, -8192, -16384))

    def test_failed_conversion_publishes_nothing(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = root / "staging" / "invalid.bin"
            source.parent.mkdir()
            source.write_bytes(b"not a sample")
            with self.assertRaises(Exception):
                archive_sample.archive(source, root)
            self.assertEqual(list(root.glob("*.bin")), [])
            self.assertEqual(list(root.glob("*.wav")), [])


if __name__ == "__main__":
    unittest.main()
