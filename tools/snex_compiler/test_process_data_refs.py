"""ProcessData reference policy. Build the Debug executable with buildandtest.py first."""

from pathlib import Path
import subprocess
import tempfile
import unittest

from buildandtest import debug_build


class ProcessDataRefs(unittest.TestCase):
    types = ('ProcessData<2>', 'ProcessDataDyn')

    @classmethod
    def setUpClass(cls):
        cls.exe = debug_build()[1]
        if not cls.exe.is_file():
            raise RuntimeError('Run buildandtest.py --build-only first')

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix='SNEX tests ')
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def compile_node(self, body, fail=False):
        source = ('template <int NV> struct Probe {\nvoid prepare(PrepareSpecs ps) {}\n'
                  'void reset() {}\n' + body + '\n};')
        (self.root / 'Probe.snex').write_text(source, encoding='ascii')
        result = subprocess.run([self.exe, 'compile', '--input:Probe.snex', '--wrap-node'],
                                cwd=self.root, text=True, capture_output=True, encoding='utf-8',
                                errors='replace', timeout=30)
        message = f'{source}\n{result.stdout}\n{result.stderr}'
        self.assertEqual(result.returncode != 0, fail, message)
        self.assertNotIn('Assertion failure', result.stderr, message)
        return result.stdout + result.stderr

    def test_reference_helpers(self):
        for data in self.types:
            with self.subTest(data=data):
                self.compile_node(f'''
                    int count(const {data}& input) {{ return input.getNumSamples(); }}
                    void edit({data}& output) {{
                        const {data}& view = output;
                        if (count(view) > 0) output[0][0] = 0.5f;
                    }}
                    void process({data}& d) {{ auto& alias = d; edit(alias); }}
                ''')

    def test_reference_views(self):
        self.compile_node('''
            void edit(ProcessData<2>& d) { d[0][0] = 0.5f; }
            void process(ProcessDataDyn& d) {
                if (d.getNumChannels() == 2) {
                    auto& stereo = d.as<ProcessData<2>>();
                    edit(stereo);
                }
            }
        ''')

    def test_reject_values(self):
        for data in self.types:
            for declaration in ('void helper(TYPE d) {}', 'void helper(const TYPE d) {}',
                                'TYPE stored;', 'void helper() { TYPE local; }',
                                'void helper(TYPE& d) { auto copy = d; }',
                                'void helper(TYPE& d) { TYPE copy = d; }',
                                'void helper(TYPE& a, TYPE& b) { a = b; }',
                                'auto helper(TYPE& d) { return d; }'):
                with self.subTest(data=data, declaration=declaration):
                    message = self.compile_node(declaration.replace('TYPE', data) +
                                                f'\nvoid process({data}& d) {{}}', fail=True)
                    self.assertIn('reference-only', message.lower())

    def test_const_cannot_bind_mutable(self):
        for data in self.types:
            with self.subTest(data=data):
                self.compile_node(f'''
                    void edit({data}& output) {{ output[0][0] = 0.5f; }}
                    void read(const {data}& input) {{ edit(input); }}
                    void process({data}& d) {{ read(d); }}
                ''', fail=True)

    def test_connection_remains_opaque(self):
        connection = 'runtime_target::connection'
        self.compile_node(f'''
            void forward(const {connection}& c) {{}}
            void connectToRuntimeTarget(bool add, const {connection}& c) {{ forward(c); }}
        ''')
        for helper in ('void helper(C& c) {}', 'void helper(const C& c) { const auto& alias = c; }',
                       'void helper(const C& c) { c.getHash(); }'):
            with self.subTest(helper=helper):
                self.compile_node(helper.replace('C', connection) + '\nvoid process(ProcessDataDyn& d) {}',
                                  fail=True)


if __name__ == '__main__':
    unittest.main()
