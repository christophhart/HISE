"""Project node construction and loading with the Debug CLI."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from buildandtest import debug_build


class ProjectNodes(unittest.TestCase):
    def cli(self, *args, fail=False):
        result = subprocess.run([debug_build()[1], *args], cwd=self.root, timeout=60,
                                capture_output=True, text=True)
        report = result.stdout + result.stderr
        self.assertEqual(result.returncode != 0, fail, report)
        self.assertNotIn('Assertion failure', report)
        return report if fail else result.stdout

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        (self.root / 'project_info.xml').touch()
        self.networks = self.root / 'DspNetworks/Networks'
        self.child = self.create('Child', 'int counter = 0;', '',
                                 'counter++; for (auto& s : pd[0]) s = NV == 1 ? '
                                 '(float)counter * 0.125f : (float)counter * 0.25f;')
        self.parent = self.create('Parent', 'project::Child<NV> a; project::Child<NV> b;',
                                  'a.prepare(ps); b.prepare(ps);', 'a.process(pd); b.process(pd);')
        self.script = self.parent.with_suffix('.js')
        self.expect_peak(0.125)

    def create(self, name, members, prepare, process):
        self.cli('create', '--output:{PROJECT_FOLDER}' + name + '.snex')
        path = self.networks / (name + '.snex')
        text = path.read_text().replace('void prepare(PrepareSpecs ps)\n\t{',
                                       members + '\n\tvoid prepare(PrepareSpecs ps)\n\t{\n\t\t' + prepare)
        text = text.replace('void process(ProcessData<1>& pd)\n\t{',
                            'void process(ProcessData<1>& pd)\n\t{\n\t\t' + process)
        path.write_text(text)
        return path

    def expect_peak(self, peak):
        self.script.write_text('''var TestSignal = {sampleRate:44100, data:[Signal.silence(16)]};
var Listeners = {onFinish: function(result) {
    Test.expectEquals(result.channels[0].magnitude, %s, "independent project instances");
}};''' % peak)

    def publish(self, file, *args):
        return json.loads(self.cli('compile', '--input:' + str(file), '--agent', *args))

    def check_audio(self, file, *args):
        self.assertIn('1 tests passed', self.cli('process', '--input:' + str(file), *args))

    def test_library_voices(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(exist_ok=True)
        self.child.rename(libs / 'Child.snex')
        (libs / 'nlib.snexlib').write_text('#include "Child.snex"\n#lib\nimport Child; export Child;\n#endlib\n')
        self.parent.write_text('#include <nlib>\n' + self.parent.read_text().replace('project::', 'nlib::'))
        self.check_audio(self.parent)
        self.expect_peak(0.25)
        self.check_audio(self.parent, '--poly')
        info = self.publish(self.parent, '--poly')
        self.assertEqual(info['projectDependencies'], [])
        report = json.loads(self.cli('project', '--agent', '--verbose'))
        self.assertEqual(report['project']['sourceLibraries'], ['nlib'])
        self.assertEqual([node['id'] for node in report['nodes']], ['Parent'])
        self.assertFalse(self.child.with_suffix('.snob').exists())
        self.assertEqual(sorted(p.name for p in self.root.rglob('*.snob')), ['Parent.snob', 'Parent_poly.snob'])
        # Fresh CLI processes must load only the published artifacts, not recompile either source.
        shutil.rmtree(libs)
        self.parent.unlink()
        self.check_audio(self.networks / 'Parent_poly.snob', '--js:' + str(self.script), '--poly')
        self.expect_peak(0.125)
        self.check_audio(self.parent.with_suffix('.snob'), '--js:' + str(self.script))

    def test_library_dependency_freshness(self):
        libs = self.root / 'DspNetworks/Libraries'
        libs.mkdir(exist_ok=True)
        (libs / 'nlib.snexlib').write_text('#include "Voice.snex"\n#lib\nimport Voice; export Voice;\n#endlib\n')
        impl = libs / 'Voice.snex'
        impl.write_text(self.child.read_text().replace('Child', 'Voice'))
        consumer = self.parent.read_text().replace('Parent', 'Child').replace('project::Child', 'nlib::Voice')
        self.child.write_text('#include <nlib>\n' + consumer)

        def outdated():
            return json.loads(self.cli('project', '--agent', '--outdated', '--status'))['nodes']

        self.publish(self.parent)
        self.check_audio(self.parent)
        self.assertEqual(outdated(), [])
        impl.write_text(impl.read_text().replace('0.125f', '0.375f'))
        node, = outdated()
        self.assertEqual(node['id'], 'Child')
        self.assertIn('Changed linked source for mono SNOB', node['rebuildReasons'])
        self.publish(self.parent)
        self.expect_peak(0.375)
        self.check_audio(self.parent)
        self.assertEqual(outdated(), [])
        impl.unlink()
        self.assertTrue(outdated())
        self.cli('compile', '--input:' + str(self.parent), fail=True)

    def test_instances(self):
        self.publish(self.child)
        self.check_audio(self.parent)
        self.check_audio(self.parent, '--backend:debug')
        info = self.publish(self.parent)
        self.assertEqual(info['projectDependencies'], ['Child'])
        self.check_audio(self.parent.with_suffix('.snob'))

    def test_voices(self):
        self.publish(self.child)
        self.check_audio(self.parent, '--poly')
        self.publish(self.child, '--poly')
        self.check_audio(self.parent)
        self.expect_peak(0.25)
        self.check_audio(self.parent, '--poly')
        self.publish(self.parent, '--poly')
        self.check_audio(self.networks / 'Parent_poly.snob', '--js:' + str(self.script), '--poly')

    def test_block_only_with_one_sample_prepare(self):
        self.child.write_text('''template <int NV> struct Child
{
    SNEX_NODE(Child);
    void prepare(PrepareSpecs ps) {}
    void reset() {}
    void process(ProcessData<1>& pd) { for (auto& s : pd[0]) s = 0.125f; }
};''')
        self.parent.write_text(self.parent.read_text().replace('a.prepare(ps);', 'ps.blockSize = 1; a.prepare(ps);'))
        self.check_audio(self.parent)
        self.parent.write_text(self.parent.read_text().replace('a.process(pd);',
                               'span<float, 1> frame = {0.0f}; a.processFrame(frame);'))
        self.assertIn('processFrame', self.cli('compile', '--input:' + str(self.parent), fail=True))

    def test_nested_frame_only_and_reset(self):
        self.child.write_text('''template <int NV> struct Child
{
    SNEX_NODE(Child);
    int resets = 0;
    void prepare(PrepareSpecs ps) {}
    void reset() { resets++; }
    void processFrame(span<float, 1>& frame) { frame[0] = (float)resets * 0.125f; }
};''')
        self.parent.write_text(self.parent.read_text().replace('a.process(pd); b.process(pd);',
            'span<float, 1> frame = {0.0f}; a.processFrame(frame); for (auto& s : pd[0]) s = frame[0];'))
        self.check_audio(self.parent)
        self.publish(self.parent)
        self.check_audio(self.parent.with_suffix('.snob'))

    def test_parameter_forwarding(self):
        self.child.unlink()
        self.cli('create', '--output:{PROJECT_FOLDER}Child.snex', '--parameters:Volume:0')
        text = self.child.read_text().replace('SNEX_NODE(Child);', 'SNEX_NODE(Child); float gain = 0.0f;')
        text = text.replace('// Volume\n\t\t{', '// Volume\n\t\t{\n\t\t\tgain = (float)newValue;')
        text = text.replace('void process(ProcessData<1>& pd)\n\t{',
                            'void process(ProcessData<1>& pd)\n\t{\n\t\tfor (auto& s : pd[0]) s = gain;')
        self.child.write_text(text)
        self.publish(self.child)
        self.parent.write_text(self.parent.read_text().replace('a.process(pd); b.process(pd);',
                               'a.setVolume(0.25); b.setParameter<0>(0.5); a.process(pd);'))
        self.expect_peak(0.25)
        self.check_audio(self.parent)
        self.publish(self.parent)
        self.check_audio(self.parent.with_suffix('.snob'))

    def test_shared_ownership_rules(self):
        self.publish(self.child)
        file = self.root / 'Storage.snex'
        args = ('run', '--input:Storage.snex', '--function:test', '--optimizations:O0')
        for owner in ('heap<int>', 'project::Child<1>'):
            with self.subTest(owner=owner):
                file.write_text(owner + ' x = {}; int test() { return 12; }')
                self.cli(*args, fail=True)  # A malformed initializer must not leak the declaration.
                file.write_text(owner + ' x = { 1 }; int test() { return 12; }')
                self.assertIn('initialiser', self.cli(*args, fail=True))
                file.write_text('span<' + owner + ', 17> bank; int test() { for (auto v: bank) {} return 12; }')
                self.assertIn('by value', self.cli(*args, fail=True))
        file.write_text('span<project::Child<1>, 17> bank; int test() { '
                        'for (auto& v: bank) { v.reset(); } return 12; }')
        for backend in ('jit', 'debug'):
            self.assertIn('Output: 12', self.cli(*args, '--backend:' + backend))

    def test_no_stack_ownership(self):
        self.publish(self.child)
        for declaration in ('project::Child<1> local;', 'Container local;'):
            with self.subTest(declaration=declaration):
                file = self.root / 'Local.snex'
                file.write_text('struct Container { project::Child<1> member; };\n'
                                'int test() { ' + declaration + ' return 1; }')
                message = self.cli('run', '--input:Local.snex', '--function:test', fail=True)
                self.assertIn('persistent', message)
