"""Project-aware CLI paths. Build the Debug executable with buildandtest.py first."""

import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import wave
import xml.etree.ElementTree as ET

from buildandtest import debug_build


class ProjectContext(unittest.TestCase):
    wildcard = '{PROJECT_FOLDER}Foo.snex'

    @classmethod
    def setUpClass(cls):
        cls.exe = debug_build()[1]
        if not cls.exe.is_file():
            raise RuntimeError('Run buildandtest.py --build-only first')

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix='SNEX tests ')
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.root = self.base / 'My Project'
        self.root.mkdir()
        (self.root / 'project_info.xml').touch()
        self.source = self.root / 'DspNetworks/Networks/Foo.snex'
        self.tests = self.root / 'DspNetworks/Tests'
        self.metadata = self.tests / 'Metadata/Foo.js'

    def cli(self, command, *args, cwd=None, fail=False):
        # Keep the process working directory distinct from the effective --cwd.
        cmd = [self.exe, command, f'--cwd:{cwd or self.root}', *args]
        result = subprocess.run(cmd, cwd=self.base, text=True, capture_output=True,
                                encoding='utf-8', errors='replace', timeout=30)
        message = f'{cmd}\n{result.stdout}\n{result.stderr}'
        self.assertEqual(result.returncode != 0, fail, message)
        self.assertNotIn('Assertion failure', result.stderr, message)
        return result.stdout + result.stderr if fail else result.stdout

    @staticmethod
    def signal(path, length):
        path.write_text('var TestSignal = {sampleRate:44100, data:[Signal.silence(%d)]};' % length,
                        encoding='ascii')

    def create_node(self):
        self.cli('create', '--output:' + self.wildcard, '--js')
        self.assertTrue(self.source.is_file())
        self.assertTrue(self.metadata.is_file())
        self.assertFalse(self.source.with_suffix('.js').exists())
        self.signal(self.metadata, 64)

    def test_cable_sweeps(self):
        file = self.root / 'Cables.snex'
        file.write_text('''#graph <Cables>
const sweep normal {0.0, 0.5, 1.0};
const sweep inv {1.0, 0.5, 0.0};
using Inverter = { 1.0 - input };
run normal => Inverter => inv? => { $gain -> $db } => {0.0, -6.02, -100.0} ~0.01?;
run normal => control.xfader[Mode:Linear] => (inv? | normal?);
run normal => control.xfader[Mode:Linear] => (_ | normal?);
run normal => ({ *= 0.5 } => {0.0, 0.25, 0.5}?, Inverter => /** Observe. */ ?);
run {1, 10, 100, 1000}[sampleRate:96000] => { $ms -> $samples } => {96, 960, 9600, 96000}?;
run 500 <=> { 30 .. 18000 $hz -> $ms } => 2?;
run 0 => 0.001?;
run 0 => 0.125 ~0.125?;
run normal => { $norm -> 0 .. 10 $db } => {0, 5, 10}?;
run {0, 5, 10} => { 0 .. 10 $db -> $norm } => normal?;
#endgraph
''', encoding='ascii')
        output = self.cli('test-cables', f'--input:{file}')
        self.assertIn('Cable tests passed: 10/10; assertions: 31/31', output)
        self.assertIn('Observe. = {1.0, 0.5, 0.0}', output)
        file.write_text('''#graph <Cables>
/** Check gain. */
run {0.0, 1.0} => {1.0 - input} => /** Inverted. */ {1.0, 0.2}?;
run 0.5 => 0.5?;
#endgraph
''', encoding='ascii')
        output = self.cli('test-cables', f'--input:{file}', fail=True)
        for part in ('Check gain.', 'Inverted.', 'sweep[1]', 'actual 0.0', 'Line 3(', 'passed: 1/2'):
            self.assertIn(part, output)

    def test_reject_legacy_cable_keyword(self):
        for name, start, end in (('Cables.snex', '#graph <Cables>', '#endgraph'),
                                 ('wire.1.0.0.snexlib', '#lib', '#endlib')):
            with self.subTest(name=name):
                file = self.root / name
                # A valid run prevents an ignored legacy statement from failing for lack of tests.
                file.write_text(f'{start}\nrun 0 => 0?;\ntest 1 => 1?;\n{end}\n', encoding='ascii')
                output = self.cli('test-cables', f'--input:{file}', fail=True)
                self.assertIn('Line 3(', output)

    def test_library_runs(self):
        file = self.root / 'LibraryTests.snexlib'
        fixture = (Path(__file__).parent / 'fixtures' / file.name).read_text()
        args = ('test-library', f'--input:{file}')
        file.write_text(fixture)
        for _ in range(2):
            self.assertIn('Library tests passed: 3/3; assertions: 4/4', self.cli(*args))
        self.assertIn('Cable tests passed: 1/1', self.cli('test-cables', args[1]))
        file.write_text(fixture.replace('== 42', '== 43').replace('== 100', '== 101')
                        .replace('== 1,', '== 2,').replace('=> 1.0?;', '=> 0.0?;'))
        output = self.cli(*args, fail=True)
        for part in ('Check construction and assignment', 'unit_tests::defaultValue: A new counter starts at 42.',
                     'unit_tests::assignment', 'Check shared state after the cable run.', 'unit_tests::runCount',
                     'passed: 0/3; assertions: 0/4'):
            self.assertIn(part, output)
        self.assertLess(output.index('unit_tests::assignment'), output.index('sweep[0]'))
        self.assertLess(output.index('sweep[0]'), output.index('unit_tests::runCount'))
        for number, line in enumerate(fixture.splitlines(), 1):
            if 'Console.expect(' in line:
                self.assertIn(f'Line {number}(', output)

    def test_library_validation(self):
        file = self.root / 'Standalone.snexlib'
        args = ('test-library', f'--input:{file}')
        source = 'namespace internal { struct Private { int n = 123; }; }\n#lib\n#endlib\n'
        file.write_text(source)
        self.assertIn('passed: 0/0', self.cli(*args))
        file.write_text(source.replace('123', 'missingValue'))
        self.assertIn('missingValue', self.cli(*args, fail=True))
        body = '''#test
        enum unit_tests { value = 7 };
        void helper() { Console.expect(0, unit_tests::value); }
        void check() { internal::Private v; Console.expect(v.n == 123, unit_tests::value); }
        #endtest
'''
        good = source.replace('#lib\n', body + '#lib\nrun check();\n')
        file.write_text(good)
        self.assertIn('passed: 1/1; assertions: 1/1', self.cli(*args))
        for before, after, error in [('check();', 'missing();', 'Expected void missing()'),
                                     ('check();', 'check(1);', 'take no arguments'),
                                     ('void check()', 'void check(int n)', 'Expected void check()'),
                                     ('void check()', 'int check()', 'return'),
                                     ('123;', 'unit_tests::value;', "value can't be resolved"),
                                     ('run check();', 'run helper();', 'helper() / unit_tests::value'),
                                     ('run check();', 'export namespace missing;', 'Missing namespace block')]:
            with self.subTest(after=after):
                file.write_text(good.replace(before, after))
                self.assertIn(error, self.cli(*args, fail=True))

    def test_conditional_library_code(self):
        file = self.root / 'Conditions.snexlib'
        args = ('test-library', f'--input:{file}')
        production = '''namespace libtest
{
    struct Counter
    {
        int n = 0;
        #test
        int inspect() { return n; }
        #endtest
    };
}
libtest::Counter counter;
void increment() { counter.n++; }
'''
        runs = '#lib\nexport namespace libtest;\nrun increment();\n#endlib\n'
        file.write_text('void increment() {}\n#lib\nrun increment();\n#endlib\n')
        self.assertIn('passed: 1/1; assertions: 0/0', self.cli(*args))
        tests = '''#if 0
#test
#include "inactive.snex"
#endtest
#endif
#test
enum unit_tests { state };
#if ENABLE_CHECK
void verify() { Console.expect(counter.inspect() == 1, unit_tests::state); }
#endif
#endtest
'''
        file.write_text(production + tests + runs.replace('#endlib', 'run verify();\n#endlib'))
        self.assertIn('passed: 2/2; assertions: 1/1', self.cli(*args, '-DENABLE_CHECK=1'))
        self.assertIn('Expected void verify()', self.cli(*args, '-DENABLE_CHECK=0', fail=True))
        file.write_text(production.replace('counter.n++;', 'counter.inspect();') + runs)
        self.assertIn('inspect', self.cli(*args, fail=True))

    def test_library_include_locations(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'base.snexlib').write_text('namespace util { struct Value { int n = 7;\n'
                                           '#test\nvoid hidden() { unresolved(); }\n#endtest\n}; }\n'
                                           '#test\n#include "notImported.snex"\n#endtest\n'
                                           '#lib\nexport namespace util; run notImported();\n#endlib\n')
        file = libs / 'suite.snexlib'
        file.write_text('''#include <base>
#test
enum unit_tests { first, second };
#include "included.snex"
void last() { Console.expect(0, unit_tests::second); }
#endtest
#lib
run included();
run last();
#endlib
''')
        (libs / 'included.snex').write_text('void included()\n{\n    util::Value v;\n'
                                            '    Console.expect(v.n == 9, unit_tests::first);\n}\n')
        output = self.cli('test-library', f'--input:{file}', fail=True)
        self.assertIn('included.snex: Line 4(', output)
        self.assertIn('suite.snexlib: Line 5(', output)
        self.assertIn('assertions: 0/2', output)

    def test_cable_library_import(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'wire.1.0.0.snexlib').write_text(
            '#lib\nusing Inv = { 1.0 - input }; run 0.5 => Inv => 0.1?;\n#endlib\n', encoding='ascii')
        root = libs / 'wire.2.0.0.snexlib'
        root.write_text('#lib\nimport :1.0.0 as prev; run 0.2 => prev::Inv => 0.8?;\n#endlib\n', encoding='ascii')
        output = self.cli('test-cables', f'--input:{root}')
        self.assertIn('Cable tests passed: 1/1', output)

    def test_graph_observations_are_not_exported(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        library = libs / 'wire.snexlib'
        source = self.root / 'Wire.snex'
        network = source.with_suffix('.xml')
        body = '''#lib
using Level { Graph:math.mul[@m]; Parameters:{ Mix => { *= 0.5 } => ? => @m; }; };
export Level;
#endlib
'''
        graph = '''#graph <Wire>
import wire;
export { Graph:wire::Level[@left] -> wire::Level[@right] -> control.pma[@meter] => ?;
         Parameters:{ Mix => ? => (@left.Mix, @right.Mix, @meter); }; };
#endgraph
'''

        def convert(declaration, consumer):
            library.write_text(declaration, encoding='ascii')
            source.write_text(consumer, encoding='ascii')
            self.cli('convert', f'--input:{source}', f'--output:{network}')
            xml = network.read_text(encoding='utf-8')
            network.unlink()
            self.assertNotIn('cable_probe', xml)
            return xml

        observed = convert(body, graph)
        plain = convert(body.replace('? => ', ''), graph.replace('? => ', '').replace(' => ?;', ';'))
        self.assertEqual(observed, plain)

    def test_library_observation_in_cable_run(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'wire.snexlib').write_text('''#lib
using Inv = { 1.0 - input } => /** Inside Inv. */ ?;
export Inv;
#endlib
''', encoding='ascii')
        source = self.root / 'Wire.snex'
        source.write_text('''#graph <Wire>
import wire;
run 0.25 => wire::Inv => 0.75? => wire::Inv => 0.25?;
#endgraph
''', encoding='ascii')
        output = self.cli('test-cables', f'--input:{source}')
        self.assertIn('Cable tests passed: 1/1; assertions: 2/2', output)
        self.assertIn('Inside Inv. = 0.75', output)
        self.assertIn('Inside Inv. = 0.25', output)

    def test_cable_audio_target(self):
        # The root must not inject NV into the similarly named Wire_impl::CableStage template.
        source = self.root / 'Wire.snex'
        network = source.with_suffix('.xml')
        source.write_text('''#graph <Wire>
export { Graph:math.mul[@m] -> math.mul[@n];
         Parameters:{ Mix => { *= 0.5 } => control.xfader[Mode:Linear] => (@m | @n); }; };
#endgraph
''', encoding='ascii')
        self.cli('convert', f'--input:{source}', f'--output:{network}')
        source.with_suffix('.js').write_text('var TestSignal = {sampleRate:44100, '
                                             'data:[Signal.silence(64),Signal.silence(64)]};', encoding='ascii')
        self.cli('process', f'--input:{network}', '--backend:jit')

    def test_effective_cwd_and_agent(self):
        self.create_node()
        report = json.loads(self.cli('process', '--input:' + self.wildcard, '--agent'))
        self.assertEqual(report['project']['name'], self.root.name)
        self.assertEqual(Path(report['project']['root']), self.root)

        child = self.root / 'child'
        child.mkdir()
        self.cli('create', '--output:Local.snex', '--js', cwd=child)
        report = json.loads(self.cli('process', '--input:Local.snex', '--agent', cwd=child))
        self.assertNotIn('project', report)
        for cwd in (child, self.base):
            with self.subTest(cwd=cwd):
                for command, option in [('process', '--input:'), ('create', '--output:')]:
                    error = self.cli(command, option + self.wildcard, cwd=cwd, fail=True)
                    self.assertIn('project', error.lower())
                self.assertFalse((cwd / self.wildcard).exists())

    def test_metadata_lookup_and_priority(self):
        self.create_node()
        for path in (self.wildcard, self.source.relative_to(self.root), self.source):
            with self.subTest(path=path):
                self.assertIn('numSamples: 64', self.cli('process', f'--input:{path}'))

        self.signal(self.source.with_suffix('.js'), 96)
        self.signal(self.root / 'Override.js', 128)
        args = ('process', '--input:' + self.wildcard)
        self.assertIn('numSamples: 96', self.cli(*args))
        self.assertIn('numSamples: 128', self.cli(*args, '--js:Override.js'))
        self.cli(*args, '--js:missing.js', fail=True)

    def test_audio_and_process_artifacts(self):
        self.create_node()
        audio = self.root / 'AudioFiles/tone.wav'
        audio.parent.mkdir(exist_ok=True)
        with wave.open(str(audio), 'wb') as stream:
            stream.setparams((1, 2, 44100, 0, 'NONE', 'not compressed'))
            stream.writeframes(bytes(192))
        self.metadata.write_text('var TestSignal = {file:"{PROJECT_FOLDER}tone.wav"};', encoding='ascii')
        self.cli('process', '--input:' + self.wildcard, '--block-size:32', '--output:default',
                 '--export-metadata', '--trace:foo.csv')
        renders = list((self.tests / 'renders').glob('*.wav'))
        self.assertEqual(len(renders), 1)
        self.assertGreater(renders[0].stat().st_size, 0)
        replay = list((self.tests / 'Replay').glob('*.json'))
        self.assertEqual(len(replay), 1)
        self.assertEqual(json.loads(replay[0].read_text())['NumSamples'], 96)
        trace = (self.tests / 'dumps/foo.csv').read_text()
        self.assertIn('host,', trace)
        self.assertFalse((self.root / 'foo.csv').exists())

    def test_export_default_and_explicit_directory(self):
        self.source.parent.mkdir(parents=True)
        self.source.write_text('int test(int x) { return x + 1; }', encoding='ascii')
        args = ('export', '--input:' + self.wildcard, '--name:RunFoo', '--agent',
                f'--hise-path:{Path(__file__).resolve().parents[2]}')
        for options, folder in [((), self.tests / 'Binaries/RunFoo'), (('--output:custom',), self.root / 'custom')]:
            report = json.loads(self.cli(*args, *options))
            self.assertEqual(report['project']['name'], self.root.name)
            self.assertEqual(Path(report['projectFile']), folder / 'RunFoo.jucer')
            self.assertTrue(Path(report['projectFile']).is_file())

    def test_glob_and_explicit_paths(self):
        self.create_node()
        self.metadata.write_text('''var TestSignal = {sampleRate:44100, data:[Signal.silence(64)]};
File.dumpCSV(TestSignal.data[0], "signal.csv");''', encoding='ascii')
        text = self.cli('process', '--input:{PROJECT_FOLDER}*.snex', '--output:custom.wav', '--trace:./local.csv')
        self.assertEqual(text.count('Using HISE project'), 1)
        self.assertTrue((self.root / 'custom.wav').is_file())
        self.assertTrue((self.root / 'local.csv').is_file())
        self.assertTrue((self.tests / 'dumps/signal.csv').is_file())
        self.cli('compile', '--input:' + self.wildcard)
        self.assertTrue(self.source.with_suffix('.snob').is_file())
        report = json.loads(self.cli('validate', '--input:{PROJECT_FOLDER}Foo.snob', '--agent'))
        self.assertEqual(report['project']['name'], self.root.name)

    def test_graph_library_binding(self):
        self.create_node()
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(exist_ok=True)
        self.source.write_text('#graph\nimport tone; export tone::Gain;\n#endgraph\n', encoding='ascii')
        (libs / 'tone.1.1.0.snexlib').write_text(
            '#lib\nimport :1.0.0 as prev; export prev::Helper as Gain;\n#endlib\n', encoding='ascii')
        for command, path in [('compile', self.wildcard), ('process', '{PROJECT_FOLDER}*.snex')]:
            error = self.cli(command, '--input:' + path, fail=True)
            self.assertIn('Missing release: tone:1.0.0', error)
        standalone = self.cli('compile', '--input:' + str(self.source), cwd=self.base, fail=True)
        self.assertNotIn('Missing release', standalone)
        (libs / 'tone.1.0.0.snexlib').write_text('#lib\nusing Helper = math.clear;\n#endlib\n', encoding='ascii')
        error = self.cli('compile', '--input:' + self.wildcard, fail=True)
        self.assertIn('SNEX generation not implemented', error)
        self.assertFalse(self.source.with_suffix('.snob').exists())

    def test_library_placement_callstack(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'types.snexlib').write_text('namespace util { struct Value { int n = 0; }; }\n'
                                           '#lib\nexport namespace util;\n#endlib\n')
        (libs / 'analog.snexlib').write_text('#lib\ntemplate Level<T> = T[Gain:-3]; export Level;\n#endlib\n')
        (self.root / 'Stereo.snex').write_text('#include <types>\n#graph\nimport analog;\n'
                                               'using Left = Level<core.gain>;\nusing Right = Level<math.clear>;\n'
                                               'export Left -> Right;\n#endgraph\n')
        output = self.cli('expand', '--input:Stereo.snex', fail=True)
        self.assertIn('analog.snexlib: Line 2(', output)
        self.assertIn('in Right at line 5(', output)
        self.assertNotIn('in Left', output)

    def test_native_parity(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        shutil.copy(Path(__file__).parent / 'fixtures/native_parity/replicas.snexlib', libs)
        source = self.root / 'Test.snex'

        def compare(native, replica, trace, probes, setup=''):
            # Count mismatches at each transition so errors cannot cancel out.
            lines = ['#include <replicas>', f'{native} a;', f'replicas::{replica} b;',
                     setup, 'int test() { int mismatches = 0;']
            for operation in [''] + trace:
                checks = list(probes)
                if operation.startswith('?'):
                    checks.insert(0, operation[1:])
                elif operation:
                    lines.extend(f'{name}.{operation};' for name in ('a', 'b'))
                for probe in checks:
                    left, right = (probe.replace('$', name) for name in ('a', 'b'))
                    lines.append(f'mismatches += ({left} != {right});')
            source.write_text('\n'.join(lines + ['return mismatches;', '}']))
            for level in ('O0', 'O3'):
                with self.subTest(native=native, level=level):
                    output = self.cli('run', '--input:Test.snex', '--function:test', '--backend:jit',
                                      '--optimizations:' + level)
                    self.assertEqual(int(output.split('Output: ')[1].split()[0]), 0)

        for scalar, suffix in [('float', 'f'), ('double', '')]:
            compare('s' + scalar, f'Ramp<{scalar}>', [
                f'set(0.25{suffix})', 'prepare(1000.0, 4.0)', f'set(1.0{suffix})', '?$.advance()',
                f'set(-0.25{suffix})', *['?$.advance()'] * 5, f'set(0.5{suffix})', 'reset()',
                'prepare(0.0, 2.0)', f'set(0.0{suffix})', 'prepare(1000.0, 2.5)', f'set(1.0{suffix})',
                '?$.advance()', '?$.advance()', 'prepare(1000.0, 3.0)', f'set(0.0{suffix})',
                *['?$.advance()'] * 4], ['$.get()', '$.isActive()'])
        compare('ModValue', 'Modulation', ['?$.getChangedValue($out)', 'setModValue(0.1)',
                'setModValueIfChanged(0.1)', '?$.getChangedValue($out)', '?$.getChangedValue($out)',
                'setModValueIfChanged(0.10000000001)', '?$.getChangedValue($out)',
                'setModValue(0.1)', '?$.getChangedValue($out)', 'setModValueIfChanged(-0.75)',
                '?$.getChangedValue($out)'], ['$.getModValue()', '$out'], 'double aout = 9.0; double bout = 9.0;')
        compare('FFTInfo', 'Spectrum', ['fftSize = 1024', 'sampleRate = 48000.0', 'inputPosition = 512.0',
                'outputPosition = 768.0', 'inputDelta = 128.0'], ['$.getBinFrequency(3)', '$.getBinIndex(440.0)',
                '$.getFrequencyResolution()', '$.getExpectedPhaseAdvance(7)', '$.getInputTime()', '$.getOutputTime()'])
        compare('PrepareSpecs', 'Specs', ['sampleRate = 44100.0', 'blockSize = 32', 'numChannels = 2'],
                ['$.sampleRate', '$.blockSize', '$.numChannels'])
        compare('OscProcessData', 'Oscillator', ['delta = 0.125', 'uptime = 1.5', 'data.referTo(samples, 2, 0)'],
                ['$.uptime', '$.delta', '$.data.size()'], 'span<float, 2> samples = { 0.5f };')

    def test_local_library_reductions(self):
        # Keep raw export checking enabled. No library lookup or namespace is required to trigger these.
        cases = {
            'Frame': '''struct Gain {
    void processFrame(span<float, 2>& frame) { for (auto& sample : frame) sample *= 2.0f; }
};
Gain a; Gain b;
int test() { span<float, 2> f = { 1.0f, 2.0f }; a.processFrame(f); b.processFrame(f);
             return (int)(f[0] + f[1]); }''',
            'Copy': '''template <typename T> struct Stack {
    span<T, 2> data;
    void push(T value) { data[0] = value; }
};
Stack<span<float, 2>> stack;
int test() { span<float, 2> f = { 1.0f, 2.0f }; stack.push(f); f[0] = 9.0f;
             return (int)(stack.data[0][0] + stack.data[0][1]); }''',
            'Clamp': '''template <typename T> struct Stack {
    span<T, 2> data;
    void push(T value) { index::clamped<2, false> i; i = 3; data[i] = value; }
};
Stack<int> stack;
int test() { stack.push(3); return stack.data[1]; }''',
        }
        for name, code in cases.items():
            file = self.root / (name + '.snex')
            file.write_text(code)
            for backend in ('interpreter', 'jit', 'snob'):
                for level in ('O0', 'O3'):
                    with self.subTest(case=name, backend=backend, level=level):
                        result = self.cli('run', f'--input:{file}', '--function:test',
                                          f'--backend:{backend}', f'--optimizations:{level}')
                        self.assertIn('Output: ' + ('12' if name == 'Frame' else '3') + '\n', result)

    def test_native_namespaces(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        for version in [2, 10]:
            (libs / f'base.{version}.0.0.snexlib').write_text(
                'namespace util { struct Value { int n = ' + str(version) + '; }; }\n'
                '#lib\nexport namespace util;\n#endlib\n')
        (libs / 'other.snexlib').write_text('#include <base>\n#lib\n#endlib\n')
        (libs / 'stack.snex').write_text('template <typename T> struct midi_stack { span<T, 128> data; };\n')
        entry = (libs / 'containers.snexlib')
        library = '''#include <base>
namespace internal { struct Private { int n = 2; }; }
namespace storage
{
#include "stack.snex"
}
namespace midi { struct EventIndex { util::Value v; }; }
#lib
export namespace storage;
export namespace midi;
#endlib
'''
        entry.write_text(library)
        source = self.root / 'Test.snex'
        args = ('run', '--input:Test.snex', '--function:test', '--backend:jit')
        consumer = '''template <int NV> struct Node
{
    storage::midi_stack<span<float, 2>> stack;
    midi::EventIndex index;
};
Node<1> node;
util::Value value;
int test() { node.stack.data[1][0] = 3.0f; return (int)node.stack.data[1][0] + node.index.v.n + value.n; }
'''
        raw = '#include <containers>\n#include <other>\n#include <containers>\n' + consumer
        source.write_text(raw)
        self.assertIn('Output: 23', self.cli(*args))
        source.write_text('#pragma snexclusive\nnamespace util { struct Value { int n = 10; }; }\nnamespace storage {\n' +
                          (libs / 'stack.snex').read_text() + '}\nnamespace midi { struct EventIndex { util::Value v; }; }\n' +
                          consumer)
        self.assertIn('Output: 23', self.cli(*args))
        source.write_text(raw.replace('util::Value value;', 'internal::Private value;'))
        self.cli(*args, fail=True)
        source.write_text(raw)
        for text, error in [(library.replace('namespace midi {', 'namespace hidden {'), 'Missing namespace block'),
                            ('namespace midi {}\n' + library, 'Duplicate namespace block'),
                            ('#include <containers>\n' + library, 'cycle'),
                            (library.replace('namespace midi {', 'namespace util {}\nnamespace midi {').replace(
                                'export namespace midi;', 'export namespace util; export namespace midi;'),
                             'Conflicting namespace')]:
            entry.write_text(text)
            self.assertIn(error, self.cli(*args, fail=True))

    def test_linked_source_locations(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        entry = libs / 'types.1.0.0.snexlib'
        entry.write_text('// release\nnamespace util\n{\n#include "Value.snex"\n}\n'
                         '#lib\nexport namespace util;\n#endlib\n')
        member = libs / 'Value.snex'
        source = self.root / 'Test.snex'
        code = '#include <types>\nutil::Value value;\nint test() { return value.get(); }\n'
        source.write_text(code)
        args = ('run', '--input:Test.snex', '--function:test', '--backend:jit')
        body = 'struct Value\n{\n    int get() { return missing; }\n};\n'
        member.write_text(body)
        self.assertIn('Value.snex (3)', self.cli(*args, fail=True))
        member.write_text(body.replace('missing', '42'))
        source.write_text(code.replace('value.get()', 'missing'))
        self.assertIn('Test.snex (3)', self.cli(*args, fail=True))
        source.write_text(code)
        entry.write_text(entry.read_text().replace('#include "Value.snex"', body))
        self.assertIn('types.1.0.0.snexlib (6)', self.cli(*args, fail=True))

    def test_native_namespace_cpp_export(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'base.snexlib').write_text('namespace detail { struct State { int n = INITIAL; }; }\n'
                                           '#lib\nexport namespace detail;\n#endlib\n')
        entry = libs / 'containers.snexlib'
        library = '''#include <base>
namespace storage
{
    namespace nested { struct Item { int x = 1; }; }
    template <typename T> struct Counter
    {
        detail::State state;
        T next() { state.n += 1; return (T)state.n; }
    };
}
#lib
export namespace storage;
#endlib
'''
        # Discovery, imports and both C++ exports must ignore the entire authoring block.
        tests = '#test\n#include "missing.snex"\nvoid brokenSuite() { missingCall(); }\n#endtest\n'
        library = library.replace('#lib\n', tests + '#lib\nrun brokenSuite();\n')
        entry.write_text(library)
        self.assertIn('missing.snex', self.cli('test-library', f'--input:{entry}', '-DINITIAL=123', fail=True))
        entry.write_text(library.replace('#include "missing.snex"\n', ''))
        self.assertIn('missingCall', self.cli('test-library', f'--input:{entry}', '-DINITIAL=123', fail=True))
        entry.write_text(library)
        source = self.root / 'Test.snex'
        raw = '#include <containers>\nstorage::Counter<int> counter;\nint test() { return counter.next(); }\n'
        source.write_text(raw)
        args = ('run', '--input:Test.snex', '--function:test', '-DINITIAL=123')
        for backend in ('jit', 'interpreter', 'snob'):
            self.assertIn('Output: 124', self.cli(*args, '--backend:' + backend))

        def check_header(header):
            before, after = header.split('struct RawProgram', 1)
            self.assertEqual(before.count('namespace storage'), 1)
            self.assertLess(before.index('namespace detail'), before.index('namespace storage'))
            self.assertIn('namespace nested', before)
            self.assertIn('int n = 123;', before)
            self.assertNotIn('namespace storage', after)
            self.assertIn('storage::Counter<int> counter;', after)
            self.assertNotIn('#include <containers>', header)
            for private in ('libtest', 'brokenSuite', 'missing.snex', 'missingCall'):
                self.assertNotIn(private, header)

        check_header(self.cli(*args, '--dump-cpp'))
        hise = Path(__file__).resolve().parents[2]
        self.cli('export', '--input:Test.snex', '--output:built', '--name:Probe', '-DINITIAL=123',
                 '--hise-path:' + str(hise))
        check_header(next((self.root / 'built/Source').glob('Object_*.h')).read_text())
        registry = (self.root / 'built/Source/EmbeddedData.h').read_text()
        self.assertIn('"detail,storage"', registry)
        for name in ('storage', 'local'):
            source.write_text(raw + 'namespace ' + name + ' { struct Other {}; }\n')
            self.assertIn('#pragma snexclusive', self.cli(*args, fail=True))
        source.write_text('#pragma snexclusive\n' + raw)
        self.assertIn('Remove #pragma snexclusive', self.cli(*args, '--dump-cpp', fail=True))
        source.write_text(raw)
        for declaration in ('int shared = 0;', 'detail::State shared;'):
            entry.write_text(library.replace('namespace nested {', 'namespace nested { ' + declaration))
            self.assertIn('namespace state', self.cli(*args, fail=True))

    def test_wrapped_library(self):
        self.create_node()
        libs = self.root / 'DspNetworks/Libraries/nlib'
        libs.mkdir(parents=True)
        (libs / 'nlib.snexlib').write_text('#include "N1.snex"\n#include "N2.snex"\n'
            '#lib\nimport N1; import N2; using Both = N1 -> N2; export N1; export Both;\n#endlib\n')
        (libs / 'common.snex').write_text('struct State { int count = 0; };\n')
        node = '''#include "common.snex"
template <int NV> struct NodeId
{
    SNEX_NODE(NodeId);
    State state;
    int tick() { state.count += 1; return state.count * NV; }
    float level = 1.0f;
    template <int P> void setParameter(double value) { if (P == Parameters::Level) level = (float)value; }
    void prepare(PrepareSpecs ps) {}
    void reset() {}
    void setExternalData(const ExternalData& d, int index) {}
    void handleHiseEvent(HiseEvent& e) {}
    template <typename T> void processFrame(T& f) { f[0] *= level; }
    template <typename T> void process(T& d) { for (auto c : d) d.toChannelData(c) *= level; }
};
#parameters <NodeId>
export { Level[0 .. 2 $gain, DefaultValue:1]; };
#endparameters
'''
        for name in ['N1', 'N2']:
            (libs / (name + '.snex')).write_text(node.replace('NodeId', name))
        entry = libs / 'nlib.snexlib'
        self.assertIn('passed: 0/0', self.cli('test-library', f'--input:{entry}'))
        entry.write_text(entry.read_text().replace('#lib\n', '''#test
enum unit_tests { privateNode };
void checkTick() { N2<1> n; Console.expect(n.tick() == 1, unit_tests::privateNode); }
#endtest
#lib
run checkTick();
'''))
        self.assertIn('passed: 1/1; assertions: 1/1', self.cli('test-library', f'--input:{entry}'))
        self.source.write_text('#graph\nimport nlib; export nlib::Both -> nlib::N1[Level:0.5];\n#endgraph\n')
        self.cli('convert', '--input:' + self.wildcard, '--output:wrapped.xml')
        network = ET.parse(self.root / 'wrapped.xml').getroot()
        paths = [n.get('FactoryPath') for n in network.iter('Node') if not n.findall('Nodes/Node')]
        self.assertEqual(len(paths), 3)
        self.assertEqual(paths[0], paths[2])
        self.assertNotEqual(paths[0], paths[1])
        self.source.write_text('#graph\nimport nlib; export nlib::N2;\n#endgraph\n')
        self.assertIn('No public member', self.cli('convert', '--input:' + self.wildcard, '--stdout', fail=True))
        raw = ('#include <nlib>\n#include <nlib>\nnlib::N1<1> a; nlib::N1<4> b; nlib::N1<1> c;\n'
               'int test() { a.setParameter<0>(0.5); span<float, 1> frame = { 2.0f }; '
               'a.processFrame(frame); c.processFrame(frame); a.tick(); return a.tick() + b.tick() + (int)frame[0]; }\n')
        self.source.write_text(raw)
        args = ('run', '--input:' + self.wildcard, '--function:test')
        for backend in ['jit', 'interpreter', 'snob']:
            self.assertIn('Output: 7', self.cli(*args, '--backend:' + backend))
        impl = libs / 'N1.snex'
        original = impl.read_text()
        impl.write_text(original.replace('return state.count * NV;', 'return missing;'))
        for backend in ['jit', 'interpreter', 'snob']:
            self.assertIn('N1.snex (6)', self.cli(*args, '--backend:' + backend, fail=True))
        impl.write_text(original)
        self.source.write_text(raw.replace('nlib::N1', 'nlib::\nN1', 1).replace('return a.tick()', 'return missing'))
        self.assertIn('Foo.snex (5)', self.cli(*args, '--backend:jit', fail=True))
        self.source.write_text(raw)
        self.cli('expand', '--input:' + self.wildcard, '--output:linked.snexpanded')
        expanded = (self.root / 'linked.snexpanded').read_text()
        self.assertNotIn('#include <nlib>', expanded)
        self.assertIn('HiseLib_', expanded)
        for invalid in ['N1', 'nlib::N2', 'nlib::Both']:
            self.source.write_text(raw.replace('nlib::N1', invalid))
            self.cli(*args, '--backend:jit', fail=True)

        (libs / 'common.snex').write_text('#include "N1.snex"\n')
        self.source.write_text(raw)
        self.assertIn('Include cycle', self.cli(*args, '--backend:jit', fail=True))

    def test_library_versions(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(parents=True)
        (libs / 'compat.snexlib').write_text('#lib\nimport vendor:1.0.0 as old; import vendor:2.0.0 as current; '
            'export old::Filter as Legacy; export current::Filter as Modern; export old as previous;\n#endlib\n')
        for version in [1, 2]:
            (libs / f'vendor.{version}.0.0.snexlib').write_text(f'#include "v{version}.snex"\n'
                '#lib\nimport Filter; export Filter;\n#endlib\n')
            (libs / f'v{version}.snex').write_text('template <int NV> struct Filter { SNEX_NODE(Filter); '
                f'int get() {{ return {version} * NV; }} }};\n')
        raw = '#include <compat>\ncompat::Legacy<1> a; compat::Modern<4> b; int test() { return a.get() + b.get(); }'
        (self.root / 'Test.snex').write_text(raw)
        args = ('run', '--input:Test.snex', '--function:test', '--backend:jit')
        self.assertIn('Output: 9', self.cli(*args))
        (self.root / 'Test.snex').write_text(raw.replace('compat::Legacy', 'compat::previous::Filter'))
        self.assertIn('Output: 9', self.cli(*args))
        (libs / 'core.snexlib').write_text('#lib\n#endlib\n')
        (self.root / 'Test.snex').write_text('#include <core>\nint test() { return 1; }')
        self.assertIn('conflicts with builtin', self.cli(*args, fail=True))

    def test_library_network_transfer(self):
        self.create_node()
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(exist_ok=True)
        analog = libs / 'analog.snexlib'
        helper = '#if HI_QUALITY\nusing Drive = math.tanh;\n#else\nusing Drive = math.abs;\n#endif\nexport Drive;'
        entry = '#lib\nimport filters as impl; using Saturator = core.gain -> impl::Drive; export Saturator;\n#endlib\n'
        analog.write_text('#lib <filters>\n' + helper + '\n#endlib\n' + entry, encoding='ascii')
        (libs / 'mylib.1.5.0.snexlib').write_text(
            '#lib\ntemplate myNodeT<T> = core.gain -> T; using myNode = myNodeT<math.add>; '
            'using meter = math.abs; export myNode; export meter;\n#endlib\n', encoding='ascii')
        (libs / 'mylib.1.5.1.snexlib').write_text(
            '#lib\nimport :1.5.0 as previous; using myNode = previous::myNodeT<math.clear>; '
            'export previous::*; export myNode;\n#endlib\n', encoding='ascii')
        self.source.write_text('#graph\nimport analog; import mylib:1.5.0 as old; import mylib:1.5.1 as current; '
                               'using OldChain = old::myNode; using NewChain = current::myNode; '
                               'export Saturator -> OldChain -> NewChain -> current::meter;\n#endgraph\n',
                               encoding='ascii')

        def convert(root):
            target = root / 'network.xml'
            self.cli('convert', '--input:' + self.wildcard, '--output:' + str(target), '--force',
                     '-DHI_QUALITY=1', cwd=root)
            network = ET.parse(target).getroot()
            paths = [n.get('FactoryPath') for n in network.iter('Node') if not n.findall('Nodes/Node')]
            self.assertEqual(paths, ['core.gain', 'math.tanh', 'core.gain', 'math.add',
                                     'core.gain', 'math.clear', 'math.abs'])
            return ET.tostring(network)

        expected = convert(self.root)
        analog.unlink()
        package = libs / 'analog'
        package.mkdir()
        (package / analog.name).write_text(entry, encoding='ascii')
        (package / 'filters.snexlib').write_text('#lib\n' + helper + '\n#endlib\n', encoding='ascii')
        self.assertEqual(convert(self.root), expected)
        second = self.base / 'Second'
        second.mkdir()
        (second / 'project_info.xml').touch()
        shutil.copytree(self.root / 'DspNetworks', second / 'DspNetworks')
        self.assertEqual(convert(second), expected)
        self.source.write_text('#graph\nimport analog; export analog::Drive;\n#endgraph\n', encoding='ascii')
        error = self.cli('convert', '--input:' + self.wildcard, '--stdout', '-DHI_QUALITY=1', fail=True)
        self.assertIn('No public member', error)

    def test_launch_compare_inherits_project(self):
        self.create_node()
        self.metadata.write_text('''var CommandLineConfig = {"default":{mode:"compare", backends:"jit,debug"}};
var TestSignal = {sampleRate:44100, data:[Signal.silence(64)]};''', encoding='ascii')
        js = '--input:{PROJECT_FOLDER}Foo.js'
        self.assertEqual(list(json.loads(self.cli('launch', js, '--list-configs'))), ['default'])
        self.assertEqual(self.cli('launch', js).count('Using HISE project'), 1)
        report = json.loads(self.cli('launch', '--input:' + self.wildcard, '--output:default', '--agent'))
        self.assertTrue(report['passed'])
        self.assertEqual(len(report['backends']), 2)
        for backend in report['backends']:
            render = Path(backend['outputFile'])
            self.assertEqual(render.parent, self.tests / 'renders')
            self.assertTrue(render.is_file())


if __name__ == '__main__':
    unittest.main()
