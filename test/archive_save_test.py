#!/usr/bin/env python3
"""Exercise the shipped CLI with independently generated, original-writer journals."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
CONVERTER = ROOT / 'tools/convert_archive_save.py'
FIXTURES = ROOT / 'test/fixtures/native_archive'


def journal(origin):
    return bytes.fromhex((FIXTURES / (origin + '.hex')).read_text())


class ArchiveConversion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.reader = Path(cls.tmp.name) / 'reader'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu99', '-ffunction-sections',
                        '-Wl,--gc-sections', '-Icore', 'test/archive_save_probe.c',
                        'core/mx_meta.c', '-lm', '-o', cls.reader], cwd=ROOT, check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.input = Path(tmp.name) / 'archive'
        self.output = Path(tmp.name) / 'converted'

    def run_tool(self, data, origin, success, output=None):
        self.input.write_bytes(data)
        cmd = [sys.executable, CONVERTER]
        if origin:
            cmd.extend(['--source', origin])
        run = subprocess.run(cmd + [self.input, output or self.output], capture_output=True)
        self.assertEqual(run.returncode == 0, success, run.stderr.decode())
        self.assertEqual(self.input.read_bytes(), data)
        return run

    def test_console_files_are_readable_by_current_native_core(self):
        for origin in ('pr58', 'pr59'):
            record = journal(origin)
            raw = record[8:-4]
            cart = raw.ljust(8192, b'\xf9')
            vmu = record.ljust((len(record) + 511) // 512 * 512, b'\0')
            for kind, source, size in [('payload', raw, 8192), ('cartridge', cart, 8192),
                                       ('3ds', record, 8040), ('vmu', vmu, 8192)]:
                with self.subTest(origin=origin, kind=kind):
                    self.run_tool(source, origin, True)
                    result = self.output.read_bytes()
                    self.output.unlink()
                    self.assertEqual(len(result), size)
                    if kind in ('3ds', 'vmu'):
                        self.assertEqual(result[:8], record[:8])
                        self.assertEqual(result[8040:], bytes(size - 8040))
                    elif kind == 'cartridge':
                        self.assertEqual(result[8028:], cart[8028:])
                    subprocess.run([self.reader, origin], input=result, check=True)

    def test_invalid_inputs_leave_no_output(self):
        record = journal('pr58')
        raw = record[8:-4]
        bad_raw = raw[:-1] + bytes([raw[-1] ^ 1])
        nested_bad = record[:8] + bad_raw
        nested_bad += struct.pack('<I', zlib.crc32(nested_bad))
        invalid = [(record, None), (raw, 'pr59'), (journal('pr59'), 'pr58'),
                   (bad_raw, 'pr58'), (nested_bad, 'pr58'),
                   (record[:-1] + bytes([record[-1] ^ 1]), 'pr58'),
                   (record[:-1], 'pr58'), (record + b'\0', 'pr58'),
                   (record.ljust(512, b'X'), 'pr58'), (raw + b'trailer', 'pr58'),
                   (b'container' + raw, 'pr58'), (raw[:-4], 'pr58')]
        # Legal sizes and valid CRCs alone cannot make an unknown version or
        # unrepresentable option a genuine archive file.
        for offset, value in ((4, 3), (5, 82), (9, 255), (66, 4), (-1, 128)):
            modified = bytearray(raw[:-4])
            modified[offset] = value
            invalid.append((modified + struct.pack('<I', zlib.crc32(modified)), 'pr58'))
        invalid.append((raw.ljust(8193, b'\0'), 'pr58'))
        self.run_tool(raw, 'pr58', True)
        current = self.output.read_bytes()
        self.output.unlink()
        invalid.append((current, 'pr58'))
        for i, (data, origin) in enumerate(invalid):
            with self.subTest(case=i):
                self.run_tool(data, origin, False)
                self.assertFalse(self.output.exists())

    def test_never_overwrites(self):
        record = journal('pr59')
        self.output.write_bytes(b'my current progress')
        self.run_tool(record, 'pr59', False)
        self.assertEqual(self.output.read_bytes(), b'my current progress')
        self.run_tool(record, 'pr59', False, self.input)
        self.output.unlink()
        os.link(self.input, self.output)
        self.run_tool(record, 'pr59', False)
        self.assertEqual(self.output.read_bytes(), record)


if __name__ == '__main__':
    unittest.main()
