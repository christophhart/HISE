"""Project discovery and metadata persistence using the Debug CLI."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from buildandtest import debug_build


class Inventory(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        (self.root / 'project_info.xml').touch()
        self.networks = self.root / 'DspNetworks/Networks'
        self.third = self.networks.parent / 'ThirdParty'
        self.third.mkdir(parents=True)
        self.cache = self.networks.parent / 'Tests/.snex-cache.json'
        self.mono = self.networks / 'Foo.snob'
        self.poly = self.networks / 'Foo_poly.snob'
        self.cli('create', '--output:{PROJECT_FOLDER}Foo.snex')
        self.cli('compile', '--input:{PROJECT_FOLDER}Foo.snex', '--poly')

    def cli(self, *args):
        result = subprocess.run([debug_build()[1], *args, '--agent'], cwd=self.root, timeout=30,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn('Assertion failure', result.stderr)
        return json.loads(result.stdout)

    def stats(self, *args):
        return self.cli('version', *args)['project']['cache']

    def test_cache(self):
        self.assertNotIn(str(self.root), self.cache.read_text())
        before = self.cache.stat().st_mtime_ns
        self.assertEqual(self.stats(), dict(hits=1, misses=0))
        self.assertEqual(before, self.cache.stat().st_mtime_ns)
        published = self.mono.stat().st_mtime_ns
        self.assertEqual(self.stats('--clear-cache')['misses'], 1)
        self.assertEqual(published, self.mono.stat().st_mtime_ns)
        os.utime(self.mono, (1000, 1000))
        self.assertEqual(self.stats()['misses'], 1)
        self.cache.write_text('broken')
        self.assertEqual(self.stats()['misses'], 1)
        self.poly.unlink()
        self.mono.unlink()
        self.stats()
        self.assertEqual(json.loads(self.cache.read_text())['records'], [])

    def test_broken_entries(self):
        size = self.poly.stat().st_size
        stamp = self.poly.stat().st_mtime_ns
        self.poly.write_bytes(b'bad')
        os.utime(self.poly, ns=(stamp, stamp))
        self.assertNotEqual(size, 3)
        self.assertIn('Foo_poly.snob', str(self.cli('version')['warnings']))
        self.mono.unlink()
        self.assertIn('Orphan', str(self.cli('version')['warnings']))

    def test_scope_and_duplicates(self):
        (self.third / 'Nested').mkdir()
        (self.third / 'Nested/Bad.snob').write_bytes(b'bad')
        (self.third / 'Source.snex').touch()
        self.assertEqual(self.stats(), dict(hits=1, misses=0))
        shutil.copy(self.mono, self.third / 'Foo.snob')
        self.assertIn('Duplicate', str(self.cli('version')['warnings']))
        item, = self.cli('project', '--errors', '--filter:ThirdParty/*', '--status')['nodes']
        self.assertIn('ThirdParty', item['conflictingPaths'][0])

    def test_cache_identity_and_bounded_reads(self):
        stamp = self.mono.stat().st_mtime_ns
        data = bytearray(self.mono.read_bytes())
        data[20] ^= 1
        self.mono.write_bytes(data)
        os.utime(self.mono, ns=(stamp, stamp))
        report = self.cli('version')
        self.assertEqual(report['project']['cache']['misses'], 1)
        self.assertIn('checksum mismatch', str(report['warnings']))
        with (self.third / 'Oversize.snob').open('wb') as stream:
            stream.truncate(66 * 1024 * 1024)
        self.assertIn('size limit', str(self.cli('version')['warnings']))

    def test_concurrency(self):
        self.cache.unlink()
        with ThreadPoolExecutor(max_workers=4) as pool:
            list(pool.map(lambda _: self.stats('--clear-cache'), range(8)))
        self.assertEqual(self.stats(), dict(hits=1, misses=0))
        self.assertEqual(len(json.loads(self.cache.read_text())['records']), 1)

    def test_warning(self):
        self.cache.unlink()
        self.cache.parent.rmdir()
        self.cache.parent.touch()
        self.assertTrue(self.cli('version')['warnings'])
