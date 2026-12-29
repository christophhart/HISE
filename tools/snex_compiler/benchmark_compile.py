"""Measure fresh Release CLI compiles. Keep inputs and raw reports outside the checkout."""

import argparse
import hashlib
import json
import platform
import random
import shutil
import statistics
import subprocess
import tempfile
import time
import xml.etree.ElementTree as ET
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1]
FLAGS = ['--optimizations:O3', '--agent']
PHASES = ('type registration', 'frontend compilation', 'MIR compilation')


def prepare(folder, suite='baseline'):
    if suite == 'networks':
        return prepare_networks(folder)
    if suite == 'depth':
        return prepare_depth(folder, (0, 4, 8, 12, 16, 20, 24, 32))

    for name in ('DriveVolume', 'NestedRanges'):
        shutil.copy(TOOLS / 'snex_playground' / 'network_fixtures' / (name + '.xml'), folder)
    for name, libs in [('Empty', []), ('WithCore', ['core']), ('WithMath', ['math']),
                       ('WithBoth', ['core', 'math']),
                       ('WithAll', ['core', 'math', 'parameter', 'container', 'wrap'])]:
        source = ''.join(f'#include <{lib}>\n' for lib in libs)
        source += f'template <int NV> struct {name} {{ SNEX_NODE({name}); '
        source += ('void reset() {} void prepare(PrepareSpecs ps) {} void process(ProcessData<2>& data) {} '
                   'void processFrame(span<float, 2>& data) {} void handleHiseEvent(HiseEvent& e) {} };')
        (folder / (name + '.snex')).write_text(source, encoding='ascii')

    return prepare_depth(folder, (0, 1, 2, 4, 8, 12, 16, None))


def prepare_depth(folder, depths):
    gain = ('<Node ID="gainNode" FactoryPath="core.gain"><Parameters>'
            '<Parameter ID="Gain" MinValue="-24" MaxValue="24" Automated="1"/>'
            '<Parameter ID="Smoothing" Value="10"/><Parameter ID="ResetValue" Value="0"/>'
            '</Parameters></Node>')
    for depth in depths:
        name = 'Wide16' if depth is None else f'Gain{depth}'
        node = gain
        if depth is None:
            # Match Gain16's node count, not its type mix. Empty chains are ineligible.
            sibling = gain.replace('Automated="1"', 'Value="0"')
            for i in range(16):
                node += sibling.replace('gainNode', f'sibling{i}')
        else:
            for i in range(depth):
                node = f'<Node ID="inner{i}" FactoryPath="container.chain"><Nodes>{node}</Nodes></Node>'
        xml = (f'<Network ID="{name}" CompileChannelAmount="2"><Node ID="{name}" FactoryPath="container.chain">'
               f'<Nodes>{node}</Nodes><Parameters><Parameter ID="Amount" MinValue="0" MaxValue="1" Value="0.5">'
               '<Connections><Connection NodeId="gainNode" ParameterId="Gain"/></Connections>'
               '</Parameter></Parameters></Node></Network>')
        (folder / (name + '.xml')).write_text(xml, encoding='ascii')
    return sorted(folder.glob('*.xml')) + sorted(folder.glob('*.snex'))


def prepare_networks(folder):
    # Eight serial stages, each with four gain/shaper pairs. Keep all leaf IDs stable.
    for name, grouped, dense in [('Flat64', False, False), ('Rack8x8', True, False),
                                 ('Routed64', False, True), ('Routed8x8', True, True)]:
        xml = ET.Element('Network', ID=name, CompileChannelAmount='2')
        root = ET.SubElement(xml, 'Node', ID=name, FactoryPath='container.chain')
        nodes = ET.SubElement(root, 'Nodes')
        params = ET.SubElement(root, 'Parameters')
        for stage in range(8):
            children = nodes
            if grouped:
                group = ET.SubElement(nodes, 'Node', ID=f'stage{stage}', FactoryPath='container.chain')
                children = ET.SubElement(group, 'Nodes')
            macro = ET.SubElement(params, 'Parameter', ID=f'Drive{stage}', MinValue='0', MaxValue='1', Value='0.5')
            targets = ET.SubElement(macro, 'Connections')
            for i in range(4):
                index = stage * 4 + i
                gain = ET.SubElement(children, 'Node', ID=f'gain{index}', FactoryPath='core.gain')
                controls = ET.SubElement(gain, 'Parameters')
                level = ET.SubElement(controls, 'Parameter', ID='Gain', MinValue='-24', MaxValue='24')
                if dense or i == 0:
                    level.set('Automated', '1')
                    ET.SubElement(targets, 'Connection', NodeId=gain.get('ID'), ParameterId='Gain')
                else:
                    level.set('Value', '0')
                ET.SubElement(controls, 'Parameter', ID='Smoothing', Value='10')
                ET.SubElement(controls, 'Parameter', ID='ResetValue', Value='0')
                shape = ET.SubElement(children, 'Node', ID=f'shape{index}', FactoryPath='math.tanh')
                ET.SubElement(ET.SubElement(shape, 'Parameters'), 'Parameter', ID='Value', Value='1')
        ET.ElementTree(xml).write(folder / (name + '.xml'))

    for name, nested, fixed in [('DirectBus', False, False), ('NestedBus', True, False),
                                ('FixBus', False, True), ('NestedFixBus', True, True)]:
        (folder / (name + '.snex')).write_text(bus_source(name, nested, fixed), encoding='ascii')
    return sorted(folder.iterdir())


def bus_source(name, nested, fixed):
    # Same eight mapped gain endpoints in a flat fan-out or four two-way subchains.
    shape = 'wrap::fix<2, math::tanh<NV>>' if fixed else 'math::tanh<NV>'
    branch = 'parameter::chain<ranges::Identity, Level<NV>, Level<NV>>' if nested else 'Level<NV>'
    cables = ', '.join([branch] * (4 if nested else 8))
    stages = ', '.join(['Stage<NV>'] * 7)
    lines = []
    for i in range(8):
        lines.append(f'\t\tauto& gain{i} = this->get<{i}>().get<0>();')
        target = f'bus.get<{i // 2}>()' if nested else 'bus'
        lines.append(f'\t\t{target}.connect<{i % 2 if nested else i}>(gain{i});')
        lines.append(f'\t\tgain{i}.setParameter<1>(10.0);')
        lines.append(f'\t\tthis->get<{i}>().get<1>().setParameter<0>(1.0);')
    body = '\n'.join(lines)
    return f'''#include <core>
#include <math>
#include <parameter>
#include <container>
#include <wrap>
#parameters <{name}>
export {{ Drive[0.0 .. 1.0, DefaultValue:0.5]; }};
#endparameters
namespace Rack
{{
DECLARE_PARAMETER_RANGE(DriveRange, -12.0, 12.0);
template <int NV> using Level = parameter::from0To1<core::gain<NV>, 0, DriveRange>;
template <int NV> using Bus = parameter::chain<ranges::Identity, {cables}>;
template <int NV> using Stage = container::chain<parameter::empty, wrap::fix<2, core::gain<NV>>, {shape}>;
template <int NV> using Root = container::chain<Bus<NV>, wrap::fix<2, Stage<NV>>, {stages}>;
}}
template <int NV> struct {name}: public Rack::Root<NV>
{{
\tSNEX_NODE({name});
\t{name}()
\t{{
\t\tauto& bus = this->getParameter<Parameters::Drive>();
{body}
\t\tthis->setParameter<Parameters::Drive>(0.5);
\t}}
}};
'''


def summarize(report):
    rows = report['profiles']
    paths = {(*r['callstack'], r['errorMessage']): r for r in rows}
    if len(paths) != len(rows):
        raise ValueError('Expected grouped profile paths')
    result = {'total runtime': paths[('total runtime',)]['duration']}
    for phase in PHASES:
        scopes = [r for p, r in paths.items() if p[-1] == phase and phase not in p[:-1]]
        if not scopes:
            raise ValueError('Missing phase: ' + phase)
        result[phase] = sum(r['duration'] for r in scopes)
    for name in ('type registration', 'instantiate template class'):
        result[name + ' calls'] = sum(r['calls'] for p, r in paths.items() if p[-1] == name)
    return result


def run(exe, source, dest, profiled, extra_flags=()):
    cmd = [str(exe), 'compile', '--input:' + source.name, *FLAGS, *extra_flags]
    if profiled:
        cmd.append('--time-report')
    start = time.perf_counter()
    proc = subprocess.run(cmd, cwd=source.parent, capture_output=True, timeout=120)
    elapsed = (time.perf_counter() - start) * 1000
    dest.write_bytes(proc.stdout)
    if proc.stderr:
        dest.with_suffix('.stderr').write_bytes(proc.stderr)
    proc.check_returncode()
    report = json.loads(proc.stdout)
    if 'formatVersion' not in report:
        raise ValueError(f'No compiled artifact reported: {dest}')
    if not profiled:
        return {'wall ms': elapsed}
    sample = summarize(report)
    hottest = sorted(report['profiles'], key=lambda row: row['selfTime'], reverse=True)[:10]
    dest.with_suffix('.hotspots.json').write_text(json.dumps(hottest, indent=2))
    return sample


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('release', type=Path, help='Explicit path to a Release snex_compiler')
    parser.add_argument('--suite', choices=('baseline', 'networks', 'depth'), default='baseline')
    args = parser.parse_args()
    exe = args.release.resolve(strict=True)
    if 'debug' in (part.lower() for part in exe.parts):
        parser.error('Debug binaries are not suitable for timing')
    folder = Path(tempfile.mkdtemp(prefix='snex-compile-'))
    print(folder, flush=True)
    sources = prepare(folder, args.suite)
    flags = {s.name: ['--wrap-node'] if args.suite == 'networks' and s.suffix == '.snex' else [] for s in sources}
    cpu = platform.processor()
    if platform.system() == 'Darwin':
        cpu = subprocess.check_output(['sysctl', '-n', 'machdep.cpu.brand_string'], text=True).strip()
    meta = {'suite': args.suite, 'extraFlags': flags,
            'checkout': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=TOOLS, text=True).strip(),
            'binary': str(exe), 'sha256': hashlib.sha256(exe.read_bytes()).hexdigest(),
            'cpu': cpu, 'platform': platform.platform(), 'flags': FLAGS, 'profileFlag': '--time-report'}
    (folder / 'metadata.json').write_text(json.dumps(meta, indent=2))
    results = {s.stem: [] for s in sources}
    rng = random.Random(42)
    for i in range(5):
        rng.shuffle(sources)
        for j, source in enumerate(sources):
            prefix = f'{i+1}-{j+1:02}-{source.stem}'
            sample = run(exe, source, folder / (prefix + '-profile.json'), True, flags[source.name])
            sample.update(run(exe, source, folder / (prefix + '-plain.json'), False, flags[source.name]))
            results[source.stem].append(sample)
            (folder / 'samples.json').write_text(json.dumps(results, indent=2))
    summary = {}
    for name, samples in results.items():
        summary[name] = {}
        for key in samples[0]:
            values = [s[key] for s in samples]
            summary[name][key] = dict(min=min(values), median=statistics.median(values), max=max(values))
        print(name, {k: round(v['median'], 3) for k, v in summary[name].items()})
    (folder / 'summary.json').write_text(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
