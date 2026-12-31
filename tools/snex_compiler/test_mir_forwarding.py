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
    (root / 'Forward.mir').write_text(report['mir'], encoding='ascii')
    expected = (12 + 2 * sum(range(1, 225))) % 997 + 3 + 7 + 11
    args = ['--function:main', '--args:12']
    runner.assertIn(f'Output: {expected}', runner.cli('run', '--input:Forward.snex', '--backend:jit',
                                                    '--optimizations:O0', *args))
    source.rename(root / 'Forward.source')
    runner.assertIn(f'Output: {expected}', runner.cli('run', '--input:Forward.snob', *args))


class MirForwarding(unittest.TestCase):
    def test_large_calls(self):
        with tempfile.TemporaryDirectory() as folder:
            capture(Path(folder))
