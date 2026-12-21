"""Debug-only structural checks against the builtin recipes in StaticNodeWrappers.cpp.

Uses the existing CDB dump, not a live HISE instance or an executable SNOB.
"""

import difflib
import math
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET


HERE = Path(__file__).resolve().parent


def expand(path):
    result = subprocess.run(
        ['cdb', '-g', '-G', '-o', shutil.which('snex_compiler'), 'expand', f'--input:{path}', '-DHI_QUALITY=1'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
    log = result.stdout
    xml = re.search(r'<Network .*?</Network>', log, re.S)
    dsl = re.search(r'^(?:define @|network ).*?^};', log, re.M | re.S)
    assert 'Assertion failure' not in log and 'SNEX generation not implemented' in log, log[-1200:]
    assert xml and dsl, log[-1200:]
    return xml[0], dsl[0]


def children(node, *paths):
    nodes = node.findall('./Nodes/Node')
    actual = [n.get('FactoryPath') for n in nodes]
    assert actual == list(paths), (node.get('ID'), actual, paths)
    return nodes


def parameter(node, name):
    p = node.find(f'./Parameters/Parameter[@ID="{name}"]')
    assert p is not None, (node.get('ID'), name)
    return p


def prop(node, name):
    return node.find(f'./Properties/Property[@ID="{name}"]').attrib['Value']


def connections(parent, *targets):
    actual = [(c.get('NodeId'), c.get('ParameterId')) for c in parent.findall('Connection')]
    expected = [(node.get('ID'), key) for node, key in targets]
    assert actual == expected, (actual, expected)
    for node, key in targets:
        if key != 'Bypassed':
            assert parameter(node, key).get('Automated') == '1'


def macro(node, name, maximum, *targets, minimum=0, step=0):
    p = parameter(node, name)
    assert [float(p.attrib[k]) for k in ('MinValue', 'MaxValue', 'StepSize')] == [minimum, maximum, step]
    connections(p.find('Connections'), *targets)
    return p


def switches(node, targets):
    slots = node.findall('./SwitchTargets/SwitchTarget/Connections')
    assert len(slots) == int(prop(node, 'NumParameters')) == len(targets)
    for slot, target in zip(slots, targets):
        connections(slot, target)


def check_factory(name, node):
    chain = 'container.chain'
    if name == 'mid_side':
        assert node.get('FactoryPath') == chain
        _, multi, _ = children(node, 'routing.ms_decode', 'container.multi', 'routing.ms_encode')
        for branch in children(multi, chain, chain):
            children(branch, 'math.mul')
    elif name == 'dry_wet':
        assert node.get('FactoryPath') == 'container.split'
        dry, wet = children(node, chain, chain)
        xf, a = children(dry, 'control.xfader', 'core.gain')
        _, b = children(wet, 'math.mul', 'core.gain')
        macro(node, 'DryWet', 1, (xf, 'Value'))
        switches(xf, [(a, 'Gain'), (b, 'Gain')])
    elif name == 'feedback_delay':
        assert node.get('FactoryPath') == 'container.fix32_block'
        recv, _, send = children(node, 'routing.receive', 'core.fix_delay', 'routing.send')
        assert float(parameter(recv, 'Feedback').get('Value')) == 0.4
        assert prop(send, 'Connection') == recv.get('ID')
    elif name == 'bipolar_mod':
        assert node.get('FactoryPath') == 'container.modchain'
        signal, _, peak, bipolar, pma = children(
            node, chain, 'math.sig2mod', 'core.peak', 'control.bipolar', 'control.pma')
        ramp, = children(signal, 'core.ramp')
        assert float(parameter(ramp, 'PeriodTime').get('Value')) == 1000
        connections(peak.find('ModulationTargets'), (bipolar, 'Value'))
        connections(bipolar.find('ModulationTargets'), (pma, 'Add'))
        macro(node, 'Value', 1, (pma, 'Value'))
        macro(node, 'Intensity', 1, (bipolar, 'Scale'))
    elif name.startswith('freq_split'):
        count = int(name[-1])
        assert node.get('FactoryPath') == 'container.split'
        bands = children(node, *([chain] * count))
        filters = [children(b, *(['jdsp.jlinkwitzriley'] * (count - 1)), 'math.mul')[:-1] for b in bands]
        for i, column in enumerate(zip(*filters)):
            targets = [(f, 'Frequency') for f in column]
            p = macro(node, f'Band {i + 1}', 20000, *targets, minimum=20)
            skew = math.log(0.5) / math.log(980 / 19980)
            assert math.isclose(float(p.get('SkewFactor')), skew)
            expected = 20 + 19980 * ((i + 1) / (count + 1)) ** (1 / skew)
            assert math.isclose(float(p.get('Value')), expected)
            for band, f in enumerate(column):
                mode = 0 if band == i else 1 if band == i + 1 else 2
                assert float(parameter(f, 'Type').get('Value')) == mode
    else:
        assert name.startswith('softbypass_switch') and node.get('FactoryPath') == chain
        count = int(name[-1])
        xf, group = children(node, 'control.xfader', chain)
        assert prop(group, 'IsVertical') == '0' and prop(xf, 'Mode') == 'Switch'
        macro(node, 'Switch', count - 1, (xf, 'Value'), step=1)
        bypasses = children(group, *(['container.soft_bypass'] * count))
        switches(xf, [(b, 'Bypassed') for b in bypasses])
        for b in bypasses:
            children(b, 'math.mul')


def main():
    if not shutil.which('cdb') or not shutil.which('snex_compiler'):
        raise SystemExit('Put CDB and the Debug snex_compiler on PATH')
    recipes = sorted((HERE / 'templates').glob('*.snex'))
    assert len(recipes) == 15
    with tempfile.TemporaryDirectory() as work:
        for path in recipes + sorted(HERE.glob('*.snex')):
            print(path.stem, flush=True)
            xml, dsl = expand(path)
            root = ET.fromstring(xml).find('Node')
            ids = [node.get('ID') for node in root.iter('Node')]
            assert len(ids) == len(set(ids))
            if path in recipes:
                recipe, = root.findall('./Nodes/Node')
                check_factory(path.stem, recipe)
            if path.stem == 'ComponentEndpoints':
                offline, choice = children(root, 'container.offline', 'container.branch')
                empty, serial, direct = children(choice, 'container.chain', 'container.chain', 'math.mul')
                children(empty)
                voice, level = children(serial, 'container.chain', 'math.mul')
                osc, env, life = children(voice, 'core.oscillator', 'envelope.ahdsr', 'envelope.voice_manager')
                assert float(parameter(osc, 'Freq Ratio').get('Value')) == 1.5
                connections(parameter(voice, 'Ratio').find('Connections'), (osc, 'Freq Ratio'))
                cv, gate = env.findall('./SwitchTargets/SwitchTarget/Connections')
                connections(cv)
                connections(gate, (life, 'Kill Voice'))
                xf, = children(offline, 'control.xfader')
                switches(xf, [(level, 'Value'), (direct, 'Value')])
            if path.stem == 'TemplateComposition':
                assert len(root.findall('.//Node[@FactoryPath="filters.one_pole"]')) == 8
                mod, stereo = children(root, 'container.modchain', 'container.multi')
                pma = mod.find('./Nodes/Node[@FactoryPath="control.pma"]')
                connections(pma.find('ModulationTargets'), (stereo, 'Mix'))
                left, right = children(stereo, 'container.split', 'container.split')
                macro(stereo, 'Mix', 1, (left, 'Mix'), (right, 'Mix'))
                for band in (left, right):
                    dry, wet = children(band, 'container.chain', 'container.chain')
                    xf, dry_gain = children(dry, 'control.xfader', 'core.gain')
                    _, wet_gain = children(wet, 'container.chain', 'core.gain')
                    switches(xf, [(dry_gain, 'Gain'), (wet_gain, 'Gain')])
            canonical = Path(work) / path.name
            canonical.write_text('#graph\n' + dsl + '\n#endgraph\n', encoding='ascii')
            for before, after in zip((xml, dsl), expand(canonical)):
                if before != after:
                    diff = difflib.unified_diff(before.splitlines(), after.splitlines())
                    raise AssertionError('\n'.join(diff)[:1500])
    print('All builtin recipe checks and canonical round trips passed.')


if __name__ == '__main__':
    main()
