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
    # The M1 root is a token, so output alone cannot detect a swapped or dropped argument.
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
    def test_large_calls(self):
        with tempfile.TemporaryDirectory() as folder:
            capture(Path(folder))
