"""Exercise qualified DSL records separately from handwritten native imports."""
from collections import Counter, defaultdict
import csv
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from roundtrip import convert


INVENTORY = (Path(__file__).resolve().parents[3] / 'guidelines/projects/snex-scriptnode-metadata'
             / 'reference/native-factories.csv')


def check_graphs_and_imports(root):
    # The independent source audit is a test oracle only. Verify real CLI lookup, not just CSV counts.
    families = defaultdict(list)
    imports = defaultdict(list)
    containers = set()
    with INVENTORY.open(encoding='ascii', newline='') as file:
        for row in csv.DictReader(file):
            family = row['factoryPath'].split('.')[0]
            if row['JIT'] != 'missing':
                assert row['JIT'] == row['native'], row
                suffix = '<1>' if row['JIT'].startswith('POLY/') else ''
                imports[family].append(row['factoryPath'].replace('.', '::') + suffix)
            if family == 'container' and row['DSL'] not in ('deferred clone', 'network container'):
                containers.add(row['factoryPath'])
            if row['DSL'] == 'record' and family != 'container':
                families[family].append(row['factoryPath'])
    assert sum(map(len, families.values())) == 147
    for family, ids in families.items():
        graph = ' -> '.join(ids)
        path = root / (family + 'Graph.snex')
        path.write_text('#graph\nexport { Graph:' + graph + '; };\n#endgraph\n', encoding='ascii')
        xml = ET.fromstring(convert('snex_compiler', path))
        actual = [n.get('FactoryPath') for n in xml.iter('Node') if n.get('FactoryPath', '').startswith(family + '.')]
        assert Counter(actual) == Counter(ids), (family, actual)
    # The cable countdown requires rendered samples even though the legacy wrapper is no_processing.
    path = root / 'Delayed.snex'
    path.write_text('#graph\nexport { Graph:core.peak => @delay.Value -> '
                    'control.delay_cable[@delay, DelayTimeSamples:128] => @level.Value -> math.mul[@level]; };\n'
                    '#endgraph\n', encoding='ascii')
    xml = ET.fromstring(convert('snex_compiler', path))
    assert xml.find('./Node/Nodes/Node[@FactoryPath="control.delay_cable"]') is not None
    path.write_text('#graph\nexport { Graph:core.peak => control.delay_cable => @level.Value -> '
                    'math.mul[@level]; };\n#endgraph\n', encoding='ascii')
    result = subprocess.run(['snex_compiler', 'convert', f'--input:{path}', '--stdout'],
                            capture_output=True, encoding='utf-8', timeout=30)
    assert result.returncode and 'Not an inline control node: control.delay_cable' in result.stderr, result

    terms = ['(math.abs + math.tanh)', '(math.abs | math.tanh)', '(math.abs ? math.tanh)',
             'modchain:core.peak', 'offline:control.xfader', 'soft_bypass:math.tanh',
             'oversample[Factor:4, Dynamic:true]:math.tanh']
    for wrapper, sizes in [('fix_block', (8, 16, 32, 64, 128, 256)), ('frame', (1, 2)),
                           ('oversample', (2, 4, 8, 16))]:
        terms.extend(f'{wrapper}<{size}>:math.abs' for size in sizes)
    path = root / 'Containers.snex'
    path.write_text('#graph\nexport { Graph:' + ' -> '.join(terms) + '; };\n#endgraph\n', encoding='ascii')
    xml = ET.fromstring(convert('snex_compiler', path))
    actual = {n.get('FactoryPath') for n in xml.iter('Node') if n.get('FactoryPath', '').startswith('container.')}
    assert actual == containers, actual ^ containers

    # Compile all imports, even host-bound sources that cannot run with a fake provider.
    assert sum(map(len, imports.values())) == 69
    for family, types in imports.items():
        path = root / (family + 'Imports.snex')
        declarations = '\n'.join(f'{t} n{i};' for i, t in enumerate(types))
        path.write_text(f'''#include <{family}>
{declarations}
void prepare(PrepareSpecs ps) {{}}
void process(ProcessData<2>& data) {{}}
void processFrame(span<float, 2>& data) {{}}
void reset() {{}}
void handleHiseEvent(HiseEvent& e) {{}}
''', encoding='ascii')
        run(root, 'compile', f'--input:{path}', f'--output:{path.with_suffix(".snob")}')
    return families


def run(root, command, *args):
    result = subprocess.run(['snex_compiler', command, *args], cwd=root, capture_output=True, text=True, timeout=60)
    if result.returncode:
        raise RuntimeError(f'{command} {args} exited {result.returncode}: {result.stdout}\n{result.stderr}')


def process(root, channels, family, types):
    nodes = [('n' + str(i), t) for i, t in enumerate(types)]
    declarations = '\n'.join(f'{family}::{t} {name};' for name, t in nodes)
    prepare = '\n'.join(f'{name}.prepare(ps);' for name, _ in nodes)
    reset = '\n'.join(f'{name}.reset();' for name, _ in nodes)
    block = '\n'.join(f'{name}.process(audio);' for name, _ in nodes)
    frame = '\n'.join(f'{name}.processFrame(audio);' for name, _ in nodes)
    path = root / (family + '.snex')
    path.write_text(f'''#include <{family}>
SNEX_NODE(FamilyProbe);
static constexpr bool isModNode() {{ return false; }}
static constexpr bool isPolyphonic() {{ return false; }}
static constexpr bool hasTail() {{ return false; }}
static constexpr bool isSuspendedOnSilence() {{ return false; }}
static constexpr bool isProcessingHiseEvent() {{ return false; }}
static constexpr bool isNormalisedModulation() {{ return false; }}
static constexpr int getFixChannelAmount() {{ return {channels}; }}
{declarations}
void prepare(PrepareSpecs ps) {{ {prepare} }}
void reset() {{ {reset} }}
void process(ProcessData<{channels}>& audio) {{ {block} }}
void processFrame(span<float, {channels}>& audio) {{ {frame} }}
void handleHiseEvent(HiseEvent& event) {{}}
int handleModulation(double& value) {{ return 0; }}
void setExternalData(const ExternalData& data, int index) {{}}
''', encoding='ascii')
    signals = ', '.join(['Signal.fromArray(input)'] * channels)
    stimulus = -0.5 if family == 'math' else 0.0
    check = ''
    if family == 'math':
        check = '''for (var c = 0; c < result.numChannels; ++c)
        Test.expectSignalEquals(result.data[c], squared, 0.00001, "Squared input");'''
    path.with_suffix('.js').write_text(f'''
var input = [];
var squared = [];
for (var i = 0; i < 512; ++i) {{ input.push({stimulus}); squared.push(0.25); }}
var TestSignal = {{ sampleRate: 48000, data: [{signals}] }};
var Listeners = {{ onFinish: function(result) {{
    Test.expectEquals(result.numSamples, 512, "Processed full input");
    Test.expectEquals(result.numChannels, {channels}, "Channel count");
    {check}
}} }};
''', encoding='ascii')
    for size in (64, 1):
        run(root, 'process', f'--input:{path}', '--backend:jit', f'--block-size:{size}',
            f'--output:{family}{channels}_{size}.wav')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        families = check_graphs_and_imports(root)
        process(root, 1, 'core', ['fm', 'ramp<1>', 'phasor<1>', 'phasor_fm<1>', 'smoother<1>', 'peak_unscaled'])
        process(root, 2, 'core', ['granulator', 'file_player<1>', 'fix_delay', 'mono2stereo'])
        process(root, 2, 'math', ['abs<1>', 'square<1>', 'map'])
        process(root, 2, 'fx', ['phase_delay<1>', 'bitcrush<1>', 'sampleandhold<1>', 'haas<1>', 'reverb'])
        process(root, 2, 'routing', ['selector<1>', 'ms_encode', 'ms_decode'])
        process(root, 2, 'filters', [name.split('.')[1] + '<1>' for name in families['filters']
                                     if name != 'filters.convolution'])
        process(root, 2, 'dynamics', ['comp', 'envelope_follower<1>', 'gate', 'limiter', 'updown_comp'])
        process(root, 2, 'jdsp', ['jchorus', 'jcompressor', 'jdelay<1>', 'jdelay_cubic<1>', 'jdelay_thiran<1>',
                                  'jlinkwitzriley', 'jpanner<1>'])
        print('Native family graph expansion and handwritten block/frame processing passed.')
