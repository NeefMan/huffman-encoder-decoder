import os
from pathlib import Path
import random
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


class HuffmanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build_dir = tempfile.TemporaryDirectory()
        cls.program = Path(cls.build_dir.name) / "huffman"
        subprocess.run(
            ["cc", "-std=c99", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
             str(ROOT / "HuffmanEncoderDecoder.c"), "-o", str(cls.program)],
            check=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.build_dir.cleanup()

    def setUp(self):
        self.work_dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.work_dir.cleanup)
        self.work = Path(self.work_dir.name)

    def run_program(self, *args, success=True):
        result = subprocess.run(
            [str(self.program), *map(str, args)], cwd=self.work,
            capture_output=True, text=True,
        )
        if success:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
        return result

    def round_trip(self, data):
        source = self.work / "source.bin"
        archive = self.work / "archive.huf"
        restored = self.work / "restored.bin"
        source.write_bytes(data)
        self.run_program("encode", source, archive)
        self.assertEqual(archive.read_bytes()[:4], b"HUF1")
        self.run_program("decode", archive, restored)
        self.assertEqual(restored.read_bytes(), data)

    def test_repository_samples(self):
        for name in ("sample3.txt", "test.txt"):
            with self.subTest(name=name):
                self.round_trip((ROOT / name).read_bytes())

    def test_empty_single_symbol_binary_and_padding(self):
        for data in (b"", b"\x00" * 17, bytes(range(256)) * 3,
                     b"abcaba", random.Random(42).randbytes(100000)):
            with self.subTest(size=len(data)):
                self.round_trip(data)

    def test_codes_longer_than_machine_word(self):
        frequencies = [1, 1]
        for _ in range(32):
            frequencies.append(frequencies[-1] + frequencies[-2])
        data = b"".join(bytes([i]) * count for i, count in enumerate(frequencies))
        self.round_trip(data)

    def test_malformed_archives(self):
        source = self.work / "source"
        archive = self.work / "archive"
        source.write_bytes(b"A")
        self.run_program("encode", source, archive)
        valid = archive.read_bytes()
        cases = {
            "empty": b"",
            "short header": valid[:20],
            "wrong magic": b"BAD!" + valid[4:],
            "short body": valid[:-1],
            "extra body": valid + b"\x00",
            "nonzero padding": valid[:-1] + b"\x01",
            "wrong count": valid[:12 + 8 * 65] + b"\x02" + valid[12 + 8 * 65 + 1:],
        }
        for name, data in cases.items():
            with self.subTest(name=name):
                broken = self.work / "broken"
                broken.write_bytes(data)
                self.run_program("decode", broken, self.work / "result", success=False)

    def test_defaults_and_same_file_protection(self):
        source = self.work / "source"
        source.write_bytes(b"hello\n")
        self.run_program("encode", source)
        self.run_program("decode", "output.txt")
        self.assertEqual((self.work / "decoded_output.txt").read_bytes(), b"hello\n")
        self.run_program("encode", source, source, success=False)
        self.assertEqual(source.read_bytes(), b"hello\n")
        alias = self.work / "alias"
        os.link(source, alias)
        self.run_program("encode", source, alias, success=False)
        self.assertEqual(source.read_bytes(), b"hello\n")


if __name__ == "__main__":
    unittest.main()
