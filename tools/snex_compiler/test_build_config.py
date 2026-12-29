"""BuildConfig resolution with the Debug CLI."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from buildandtest import debug_build


class BuildConfig(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.js = self.root / 'Foo.js'
        self.cli('create', '--output:Foo.snex', '--wrap-node', '--js')

    def cli(self, *args, fail=False):
        result = subprocess.run([debug_build()[1], *args], cwd=self.root, capture_output=True,
                                text=True, timeout=30)
        report = result.stdout + result.stderr
        self.assertEqual(result.returncode != 0, fail, report)
        self.assertNotIn('Assertion failure', report)
        return report

    def test_defaults(self):
        literal = self.js.read_text().split('var BuildConfig = ', 1)[1].split(';', 1)[0]
        self.assertEqual(json.loads(literal), dict(NumChannels=2, Optimizations='O2',
                                                  Preprocessors={}, Polyphonic=False))

    def test_definitions_before_js(self):
        self.js.write_text('''// var BuildConfig = {Invalid:true};
var TestSignal = {sampleRate:44100, data:[Signal.silence(Preprocessors.A + Preprocessors.B)]};
var BuildConfig = {Preprocessors:{A:32, B:16}, Optimizations:"O0"};
''')
        self.assertIn('numSamples: 48', self.cli('process', '--input:Foo.snex', '--wrap-node'))
        self.assertIn('numSamples: 80', self.cli('process', '--input:Foo.snex', '--wrap-node', '-DA=64'))

    def test_publication(self):
        self.js.write_text('var BuildConfig = {Polyphonic:true};')
        self.cli('compile', '--input:Foo.snex')
        self.assertTrue((self.root / 'Foo_poly.snob').exists())

    def test_invalid(self):
        for field in ('WrapNode:true', 'NumChannels:0', 'Optimizations:"bad"', 'Preprocessors:{A:"bad"}',
                      'Polyphonic:1', 'NumChannels:Preprocessors.A'):
            with self.subTest(field=field):
                self.js.write_text('var BuildConfig = {' + field + '};')
                self.assertIn('BuildConfig', self.cli('compile', '--input:Foo.snex', fail=True))
