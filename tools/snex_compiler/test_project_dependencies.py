"""Dependency metadata preflight independent of native project type binding."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from buildandtest import debug_build


class Dependencies(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        (self.root / 'project_info.xml').touch()
        self.folder = self.root / 'DspNetworks/Networks'
        self.cli('create', '--output:{PROJECT_FOLDER}Root.snex')
        self.source = self.folder / 'Root.snex'
        self.args = ('compile', '--input:{PROJECT_FOLDER}Root.snex')
        self.cli(*self.args)
        self.base = self.source.with_suffix('.snob').read_bytes()

    def cli(self, *args, fail=False):
        result = subprocess.run([debug_build()[1], *args], cwd=self.root, timeout=30,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode != 0, fail, result.stdout + result.stderr)
        self.assertNotIn('Assertion failure', result.stderr)
        return result.stdout + result.stderr if fail else result.stdout

    def fixture(self, name, child):
        # Format 10: wrapped flag, direct IDs, empty parameter unit and enum counts.
        data = bytearray(self.base)
        size = struct.unpack_from('<I', data, 8)[0]
        end = 52 + size
        self.assertEqual(data[end-7:end], b'\x01' + bytes(6))
        dependency = struct.pack('<HH', 1, len(child)) + child.encode('ascii')
        data[end-6:end-4] = dependency
        struct.pack_into('<I', data, 8, size + len(dependency) - 2)
        data[20:52] = hashlib.sha256(data[52:]).digest()
        (self.folder / (name + '.snob')).write_bytes(data)

    def test_graph(self):
        self.fixture('A', 'B')
        info = json.loads(self.cli('validate', '--input:{PROJECT_FOLDER}A.snob', '--agent'))
        self.assertEqual(info['projectDependencies'], ['B'])
        self.source.write_text('project :: A<1> child;\n' + self.source.read_text())
        self.assertIn('Root -> A -> B', self.cli(*self.args, fail=True))
        self.fixture('B', 'A')
        self.assertIn('Root -> A -> B -> A', self.cli(*self.args, fail=True))
        self.cli('version')

    def test_non_node_qualification(self):
        (self.root / 'Raw.snex').write_text('#pragma snexclusive\nnamespace project { int helper() { return 12; } }\n'
                                           'int test() { return project::helper(); }')
        self.assertIn('Output: 12', self.cli('run', '--input:Raw.snex', '--function:test'))

    def test_preprocessing(self):
        self.source.write_text('// project::Comment\n#if ENABLE\nproject::Missing<1> child;\n#endif\n'
                               + self.source.read_text())
        info = json.loads(self.cli(*self.args, '-DENABLE=0', '--agent'))
        self.assertEqual(info['projectDependencies'], [])
        self.assertIn('Root -> Missing', self.cli(*self.args, '-DENABLE=1', fail=True))
