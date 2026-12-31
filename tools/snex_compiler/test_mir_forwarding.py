"""Exercise generated calls too large for the bundled MIR inliner, even at SNEX O0."""

import json
from pathlib import Path
import tempfile
import unittest

import test_cli_additions as cli


def capture(root):
    runner = cli.CliAdditions()
    runner.setUpClass()
    runner.root = root
    # Each dependent update needs at least one instruction. MIR's inline limit is 200.
    updates = '\n'.join(f'x = (x + {i}) % 997;' for i in range(1, 225))
    source = runner.write('Forward.snex', '''
#pragma snexclusive
int bias = 3;
struct Pair { int first = 0; int second = 0; };
Pair compute(int x)
{
    UPDATES
    Pair p;
    p.first = x;
    p.second = bias;
    return p;
}
struct Inner
{
    int offset = 7;
    int run(int x)
    {
        UPDATES
        auto p = compute(x);
        return p.first + p.second + offset;
    }
};
struct Outer
{
    int prefix = 11;
    Inner child;
    int run(int x) { return child.run(x) + prefix; }
};
Outer root;
int main(int x) { return root.run(x); }
'''.replace('UPDATES', updates))
    report = json.loads(runner.cli('compile', '--input:' + source.name, '--optimizations:O0', '--dump-mir', '--agent'))
    mir = report['mir']
    (root / 'Forward.mir').write_text(mir, encoding='ascii')
    # Verify the argument order as well as executing a global read through both calls.
    runner.assertRegex(mir, r'compute_pi:\s+func\s+rblk:8\(return_block\), i64:_instance_, i64:compute_')
    runner.assertRegex(mir, r'Inner_run_ii:\s+func\s+i64, i64:_instance_, i64:_this_, i64:Inner_')
    runner.assertRegex(mir, r'compute_pi, rblk:8\(\w+\), _instance_, Inner_')
    runner.assertRegex(mir, r'Inner_run_ii, \w+, _instance_, \w+, Outer_')
    expected = (12 + 2 * sum(range(1, 225))) % 997 + 3 + 7 + 11
    args = ['--function:main', '--args:12']
    result = runner.cli('run', '--input:Forward.snex', '--backend:jit', '--optimizations:O0', *args)
    runner.assertRegex(result, rf'Output: {expected}\b')
    source.rename(root / 'Forward.source')
    runner.assertRegex(runner.cli('run', '--input:Forward.snob', *args), rf'Output: {expected}\b')
    runner.write('Native.snex', 'double main(double x) { return Math.sin(x); }')
    native = json.loads(runner.cli('compile', '--input:Native.snex', '--optimizations:O0', '--dump-mir', '--agent'))
    runner.assertRegex(native['mir'], r'proto d, d:Math_sin_')
    runner.assertRegex(native['mir'], r'Math_sin_dd, \w+, main_')


class MirForwarding(unittest.TestCase):
    def test_qualified_roots(self):
        runner = cli.CliAdditions()
        runner.setUpClass()
        with tempfile.TemporaryDirectory() as folder:
            runner.root = Path(folder)
            source = runner.write('Qualified.snex', '''#pragma snexclusive
struct Foo { int v = 1; Foo() { v = 7; } };
namespace A { int n = 2; Foo x; }
namespace B { int n = 3; }
int A_n = 5;
int main(int x)
{
    A::n += x;
    return A::x.v * 1000 + A::n * 100 + B::n * 10 + A_n;
}
''')
            args = ['--function:main', '--args:1']
            self.assertRegex(runner.cli('run', '--input:Qualified.snex', '--backend:jit', *args), r'Output: 7335\b')
            runner.cli('compile', '--input:Qualified.snex')
            source.unlink()
            self.assertRegex(runner.cli('run', '--input:Qualified.snob', *args), r'Output: 7335\b')

    def test_root_parameter_targets(self):
        # Two constructor-bound native children and a null target exercise full-width pointer members.
        fixture = Path(__file__).resolve().parents[1] / 'snex_playground/test_files/inheritance/template_plain_parameter.h'
        runner = cli.CliAdditions()
        runner.setUpClass()
        with tempfile.TemporaryDirectory() as folder:
            runner.root = Path(folder)
            for preset in ('O0', 'O3'):
                with self.subTest(preset=preset):
                    source = runner.write('Links.snex', fixture.read_text(encoding='ascii'))
                    flags = ['--input:Links.snex', '--optimizations:' + preset]
                    args = ['--function:main', '--args:12']
                    self.assertRegex(runner.cli('run', *flags, '--backend:jit', *args), r'Output: 32\b')
                    runner.cli('compile', *flags)
                    source.unlink()
                    self.assertRegex(runner.cli('run', '--input:Links.snob', *args), r'Output: 32\b')

    def test_large_calls(self):
        with tempfile.TemporaryDirectory() as folder:
            capture(Path(folder))
