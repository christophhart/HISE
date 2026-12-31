"""Structural checks against the builtin recipes in StaticNodeWrappers.cpp."""

import math
from pathlib import Path
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET


from roundtrip import convert, roundtrip


HERE = Path(__file__).resolve().parent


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
    if not shutil.which('snex_compiler'):
        raise SystemExit('Put the Debug snex_compiler on PATH')
    recipes = sorted((HERE / 'templates').glob('*.snex'))
    assert len(recipes) == 15
    with tempfile.TemporaryDirectory() as work:
        for path in recipes + sorted(HERE.glob('*.snex')):
            print(path.stem, flush=True)
            if path.stem == 'clone':  # Pending clone authoring, not a supported fixture yet.
                continue
            xml = convert('snex_compiler', path, '-DHI_QUALITY=1')
            # Imported SNEX declarations are not stored in a network snapshot.
            if path.stem != 'Imports':
                dsl = roundtrip('snex_compiler', xml)
            root = ET.fromstring(xml).find('Node')
            ids = [node.get('ID') for node in root.iter('Node')]
            assert len(ids) == len(set(ids))
            if path in recipes:
                recipe, = root.findall('./Nodes/Node')
                check_factory(path.stem, recipe)
            if path.stem == 'Constants':
                os, note, gain = children(root, 'container.oversample4x', 'math.add', 'core.gain')
                mul, = children(os, 'math.mul')
                assert mul.get('Name') == 'Headroom' and mul.get('ShowParameters') == '1'
                value = parameter(mul, 'Value')
                assert [float(value.get(k)) for k in ('MinValue', 'MaxValue', 'Value')] == [-4, 4, 2]
                assert float(parameter(note, 'Value').get('StepSize', '0')) == 0
                macro(root, 'Note', 127, (note, 'Value'), step=1)
                assert float(parameter(gain, 'Gain').get('Value')) == -6
                assert 'const ' not in dsl and 'Bipolar' not in dsl
            if path.stem == 'Matching':
                nodes = {n.get('ID'): n for n in root.iter('Node')}
                reference = parameter(nodes['svf'], 'Frequency')
                fields = ('MinValue', 'MaxValue', 'StepSize', 'SkewFactor', 'DefaultValue', 'TextToValueConverter')
                assert reference.get('TextToValueConverter') == 'Frequency'
                for p in ([parameter(root, key) for key in ('Frequency', 'Cutoff', 'Inline')] +
                          [parameter(nodes[key], 'Value') for key in ('a', 'b', 'unscaler', 'unscaler1')]):
                    assert all(p.get(k) == reference.get(k) for k in fields), p.attrib
                assert float(parameter(root, 'Cutoff').get('Value')) == 500
                assert float(parameter(root, 'Inline').get('Value')) == 1000
                assert float(parameter(nodes['inlineTarget'], 'Frequency').get('Value')) == 880
                rate = macro(root, 'Rate', 20000, (nodes['converter'], 'Value'), minimum=20, step=0.1)
                assert math.isclose(float(rate.get('SkewFactor')), math.log(0.5) / math.log(980 / 19980))
                assert float(rate.get('DefaultValue')) == 20 and rate.get('TextToValueConverter') == 'Frequency'
                assert parameter(nodes['smoother'], 'SmoothingTime').get('TextToValueConverter') == 'Time'
                both = macro(root, 'Both', 10, (nodes['left'], 'Value'), (nodes['right'], 'Value'))
                assert float(both.get('DefaultValue')) == 4 and both.get('TextToValueConverter') == 'NormalizedPercentage'
                assert '<=> control.converter[Mode:Freq2Ms' in dsl and '=> @smoother.SmoothingTime' in dsl
                assert '<=> @b' in dsl and '<=> @other.Frequency' in dsl and dsl.count('<=> control.unscaler') == 3
                labels = parameter(root, 'Quality').get('TextToValueConverter')
                assert labels and labels == parameter(nodes['unscaler2'], 'Value').get('TextToValueConverter')
                assert '<=> @os.Factor' in dsl and '<=> @loopB' in dsl and ' => @loopA' in dsl
            if path.stem == 'Conversions':
                group = root.find('./Nodes/Node')
                converter, expr, norm = ('control.' + s for s in ('converter', 'cable_expr', 'normaliser'))
                nodes = children(group, converter, expr, converter, norm, expr, norm, 'control.minmax2norm',
                                 converter, 'control.minmax', expr, norm)
                rate = macro(root, 'Rate', 18000, (nodes[0], 'Value'), minimum=30)
                assert rate.get('TextToValueConverter') == 'Frequency'
                assert math.isclose(float(rate.get('SkewFactor')), math.log(0.5) / math.log(470 / 17970))
                assert [prop(nodes[i], 'Mode') for i in (0, 2, 7)] == ['Freq2Ms', 'Freq2Norm', 'Midi2Freq']
                assert prop(nodes[1], 'Code') == 'Math.min(input, (0.5))'
                assert prop(nodes[4], 'Code') == 'input / (20000)'
                assert float(parameter(nodes[6], 'Maximum').get('Value')) == 127
                assert float(parameter(nodes[8], 'Maximum').get('Value')) == 18000
                osc = root.find('./Nodes/Node[@ID="osc"]')
                connections(parameter(root, 'Volume').find('Connections'), (osc, 'Gain'))
            if path.stem == 'RawCables':
                group, xf, a, b, c, d, e = children(root, 'container.offline', 'control.xfader', *(['math.add'] * 5))
                raw, first, third = children(group, *(['control.unscaler'] * 3))
                macro(root, 'Raw', 1, (raw, 'Value'))
                one, empty, three = xf.findall('./SwitchTargets/SwitchTarget/Connections')
                connections(one, (first, 'Value'))
                connections(empty)
                connections(three, (third, 'Value'))
                connections(raw.find('ModulationTargets'), (a, 'Value'), (b, 'Value'))
                connections(first.find('ModulationTargets'), (c, 'Value'))
                connections(third.find('ModulationTargets'), (d, 'Value'), (e, 'Value'))
                assert dsl.count('|=>') == 2
            if path.stem == 'InlineExpressions':
                assert root.get('Locked') == '1'
                nodes = children(root, 'container.offline', 'math.add', 'math.mul', 'math.add', 'math.sub',
                                 'math.div', 'math.expr', *(['math.mul'] * 4))
                assert prop(nodes[6], 'Code') == 'Math.tanh(input * (4))'
                assert nodes[4].get('Folded') == '1' and nodes[4].get('Name') == '-0.125'
                assert nodes[5].get('Folded') == '1' and nodes[5].get('Name') == '/2'
                assert '{ *= 4.0 }' in dsl and '{ /= 2.0 }' in dsl and 'Interval:1.0 }' in dsl
                pma, raw, expr, norm = ('control.' + s for s in ('pma', 'pma_unscaled', 'cable_expr', 'minmax2norm'))
                stages = children(nodes[0], pma, pma, raw, raw, expr, norm, pma, expr, norm)
                assert float(parameter(stages[1], 'Multiply').get('Value')) == 0.5
                assert stages[1].get('Folded') == '1' and stages[1].get('Name') == '/2'
                assert stages[6].get('Folded') == '1' and stages[6].get('Name') == '*0.5'
                multiply = parameter(stages[2], 'Multiply')
                assert [float(multiply.get(k)) for k in ('MinValue', 'MaxValue', 'DefaultValue', 'Value')] == [-1, 4, 1, 4]
                assert float(parameter(stages[3], 'Add').get('MinValue')) == -2
                assert prop(stages[4], 'Code') == 'Math.tanh(input * (2))'
                assert float(parameter(stages[5], 'Step').get('Value')) == 1
                assert float(parameter(stages[8], 'Minimum').get('Value')) == -4
            if path.stem == 'ChoiceBindings':
                mix, split, ap = children(root, 'control.xfader', 'container.split', 'jdsp.jlinkwitzriley')
                assert prop(mix, 'Mode') == 'Cosine Half' and prop(mix, 'NumParameters') == '3'
                low, high = children(split, 'container.chain', 'container.chain')
                for branch, mode in [(low, 0), (high, 1)]:
                    filt, _ = children(branch, 'jdsp.jlinkwitzriley', 'math.mul')
                    assert float(parameter(filt, 'Type').get('Value')) == mode
                assert float(parameter(ap, 'Type').get('DefaultValue')) == 1
                assert float(parameter(ap, 'Type').get('Value')) == 2
                assert 'Mode:CosineHalf' in dsl and 'Type:HP' in dsl and 'Value:AP' in dsl
                assert len(mix.findall('./SwitchTargets/SwitchTarget')) == 3
                connections(mix.findall('./SwitchTargets/SwitchTarget/Connections')[1])
            if path.stem == 'Oversampling':
                fixed = 'container.oversample4x'
                dynamic = 'container.oversample'
                a, b, free, os, other, unity = children(root, fixed, fixed, dynamic, dynamic, dynamic, dynamic)
                for node in (a, b):
                    assert [p.get('ID') for p in node.findall('./Parameters/Parameter')] == ['FilterType']
                assert float(parameter(b, 'FilterType').get('Value')) == 1
                for node, exponent in [(free, 2), (os, 3), (unity, 0)]:
                    assert float(parameter(node, 'Oversampling').get('Value')) == exponent
                assert parameter(other, 'Oversampling').get('Value') is None
                macro(root, 'Filter', 1, (b, 'FilterType'), step=1)
                macro(root, 'Quality', 4, (os, 'Oversampling'), step=1)
                macro(root, 'Amount', 1, (other, 'Oversampling'))
                assert parameter(root, 'Quality').get('TextToValueConverter')
                assert float(parameter(root, 'Quality').get('DefaultValue')) == 1
                assert not parameter(root, 'Amount').get('TextToValueConverter')
                assert dsl.count('Dynamic:true') == 2 and '<=> @os.Factor' in dsl and '=> @other.Factor' in dsl
            if path.stem == 'EnvelopeEndpoints':
                env, level, life = children(root, 'envelope.ahdsr', 'math.mul', 'envelope.voice_manager')
                connections(parameter(root, 'Trigger').find('Connections'), (env, 'Gate'))
                cv, gate = env.findall('./SwitchTargets/SwitchTarget/Connections')
                connections(cv, (level, 'Value'))
                connections(gate, (life, 'Kill Voice'))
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
            if path.stem == 'TemplateEndpoints':
                links = root.findall('.//ModulationTargets/Connection')
                assert [(c.get('NodeId'), c.get('ParameterId')) for c in links] == [
                    (node, 'FreqRatio') for node in ('first', 'second', 'third')]
            if path.stem == 'Imports':
                left, right = children(root, 'project.Trimmer', 'project.Trimmer')
                macro(root, 'Volume', 2, (left, 'Level'), (right, 'Level'))
                assert parameter(root, 'Volume').get('TextToValueConverter') == 'Gain'
            if path.stem == 'DirectExport':
                _, gain = children(root, 'core.oscillator', 'core.gain')
                connections(parameter(root, 'Volume').find('Connections'), (gain, 'Gain'))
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
        # The root chain and its children cover every ordinary physical composition, including
        # both property/context forms whose factory identity must survive a fixed-value import.
        xml = convert('snex_compiler', Path(__file__).with_name('GraphWrappers.snex'))
        expected = {'chain', 'midichain', 'no_midi', 'sidechain', 'repitch', 'dynamic_blocksize', 'modchain',
                    'soft_bypass', 'framex_block', 'fix_blockx', 'frame1_block', 'frame2_block', 'oversample',
                    'offline', 'split', 'multi', 'branch'}
        expected.update(f'fix{size}_block' for size in (8, 16, 32, 64, 128, 256))
        expected.update(f'oversample{factor}x' for factor in (2, 4, 8, 16))
        factories = {n.get('FactoryPath') for n in ET.fromstring(xml).iter('Node')}
        assert {f for f in factories if f.startswith('container.')} == {'container.' + s for s in expected}
        roundtrip('snex_compiler', xml)

        # A stripped dynamic factory still means dynamic, even without the runtime exponent row.
        stripped = ET.fromstring(xml)
        params = stripped.find('.//Node[@FactoryPath="container.oversample"]/Parameters')
        params.remove(params.find('Parameter[@ID="Oversampling"]'))
        snapshot = Path(work) / 'Stripped.xml'
        ET.ElementTree(stripped).write(snapshot, encoding='utf-8')
        assert 'Dynamic:true' in convert('snex_compiler', snapshot)

        invalid = Path(work) / 'Invalid.snex'
        def reject(source, error):
            invalid.write_text('#graph\n' + source + '\n#endgraph\n', encoding='ascii')
            result = subprocess.run(['snex_compiler', 'expand', f'--input:{invalid}'],
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
            assert result.returncode and error in result.stdout, (source, result.stdout)

        def warnings(graph, expected):
            invalid.write_text('#graph\nexport { ' + graph + ' };\n#endgraph\n', encoding='ascii')
            result = subprocess.run(['snex_compiler', 'expand', f'--input:{invalid}'], stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True, timeout=30)
            assert 'SNEX generation not implemented' in result.stdout, result.stdout
            actual = [line for line in result.stdout.splitlines() if '[WARNING]' in line]
            assert len(actual) == len(expected), result.stdout
            for hint, line in zip(expected, actual):
                assert hint in line, (hint, line)

        warnings('Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime; };',
                 ['Insert { $hz -> $ms }'])
        warnings('Graph:math.mul[@m]; Parameters:{ X => { 0 .. 12 } => { 0 .. 12 } => @m; };',
                 ['redundant normalisation'])
        warnings('Graph:math.mul[@m]; Parameters:{ X => { 0 .. 12 } => { 0.2 .. 0.8 } => @m; };', [])
        warnings('Graph:core.peak => control.converter[Mode:Freq2Ms] => @d.DelayTime -> core.fix_delay[@d];', [])
        warnings('Graph:filters.svf[@f]; Parameters:{ X => { $hz -> $ms } => @f.Frequency; };',
                 ['expects $hz, received $ms'])
        warnings('Graph:core.oscillator[@o]; Parameters:{ X[$pitch] => @o.Gain; };', ['expects $gain'])
        warnings('Graph:core.oscillator[@o]; Parameters:{ X[$percent] => @o.Gain; };', [])
        warnings('Graph:core.fix_delay[@d]; Parameters:{ Fade[$ms] => @d.FadeTime; };',
                 ['Insert { $ms -> $samples }'])
        warnings('Graph:control.pma_unscaled[@p] => @f.Frequency -> filters.svf[@f]; '
                 'Parameters:{ X[$hz] => @p; Y[$ms] => @p.Add; };', ['Add expects $hz'])
        warnings('AllowCompilation:true; Graph:core.fix_delay[@d]; '
                 'Parameters:{ Rate[$hz] => { input * 2 } => @d.DelayTime; };', ['expects $ms, received $hz'])
        warnings('AllowCompilation:true; Graph:core.fix_delay[@d]; '
                 'Parameters:{ Rate[$hz] => { $hz -> input -> $any } => @d.DelayTime; };', [])

        for declaration, error in [
            ('const convert Bad { $hz -> $db };', 'Invalid conversion from $hz to $db'),
            ('const convert Bad { $any -> $ms };', '$any requires a custom expression'),
            ('const convert Bad { $midi -> $hz };', 'Invalid conversion from $midi to $hz'),
            ('const convert Bad { 0 .. 10 -> $hz };', 'Conversion requires a unit'),
            ('const range R = 0 .. N; const value N = 8;', 'Declare constant before use'),
            ('const value A = 4; const value B = A;', 'requires a literal'),
            ('const value A<N> = 4;', 'cannot take arguments'),
            ('const range R { 0 .. 10, Interval:0 };', 'interval must be positive'),
            ('const expr F = input;', 'Use a braced body'),
            ('const operator F { /= 0 };', 'Division by zero'),
            ('const operator F { *= 1 + 2 };', 'single arithmetic operand'),
        ]:
            reject(declaration + ' export { Graph:math.mul; };', error)
        for graph, error in [
            ('math.mul[@m]; Parameters:{ X => control.normaliser <=> @m; }', 'normaliser cannot have an outgoing <=>'),
            ('control.unscaler[@a] -> control.unscaler[@b]; Connections:{ @a <=> @b; @b <=> @a; }',
             'Matching cycle: @a.Value <=> @b.Value <=> @a.Value'),
            ('filters.svf[@f]; Parameters:{ X[Range:0 .. 1] <=> @f.Frequency; }', 'Conflicting matched range field'),
            ('filters.svf[@f]; Parameters:{ X <=> control.unscaler[Interval:1] <=> @f.Frequency; }',
             'Conflicting matched range field: Interval'),
            ('filters.svf[@f]; Parameters:{ X <=> (@f.Frequency, @f.Q); }', 'Incompatible target ranges'),
            ('math.add[@a, Unit:ms] -> math.add[@b, Unit:hz]; Parameters:{ X <=> (@a, @b); }',
             'Specify Unit for different target units'),
            ('math.add[@a, DefaultValue:0.1] -> math.add[@b, DefaultValue:0.2]; Parameters:{ X <=> (@a, @b); }',
             'Specify DefaultValue for different target defaults'),
            ('{ 0 .. 12 }', 'requires a cable or parameter context'),
            ('core.oscillator[Range:0 .. 1]', 'has no Value parameter'),
            ('{ Math.abs(input }', 'Unclosed expression delimiter'),
            ('math.mul[@m] -> control.unscaler[@u]; Parameters:{ X => { *= 2 } => (@m, @u); }',
             'Mixed arithmetic target scaling'),
            ('control.xfader[Mode:NotAMode]', 'Invalid Mode'),
            ('control.xfader[NumParameters:9]', 'expects an integer from 2 to 8'),
            ('control.xfader => (@a, @b) -> math.mul[@a] -> math.mul[@b]', 'expects an integer from 2 to 8'),
            ('control.xfader[NumParameters:3] => (@a | _) -> math.mul[@a]', 'does not match the output group'),
            ('jdsp.jlinkwitzriley[Type:Unknown]', 'Invalid choice for Type'),
            ('oversample<3>:math.tanh', 'Expected oversampling Factor'),
            ('oversample<1>:math.tanh', 'Factor 1 requires dynamic oversampling'),
            ('oversample[Dynamic:1]:math.tanh', 'Dynamic expects a boolean'),
            ('oversample[@os, Dynamic:false]:math.tanh; Parameters:{ X => @os.Factor; }',
             'Automated Factor requires dynamic oversampling'),
            ('offline:envelope.ahdsr', 'Not an offline control: envelope.ahdsr'),
            ('envelope.ahdsr => @a -> math.mul[@a]', 'Wrong number of outputs on envelope.ahdsr'),
            ('envelope.ahdsr[@e]; Connections:{ @e.Attack => @e.Gate; }', 'Unknown modulation output @e.Attack'),
            ('envelope.ahdsr[@e]; Parameters:{ Mod => @e.CV; }', 'Unknown parameter @e.CV'),
        ]:
            reject('export { Graph:' + graph + '; };', error)
    print('All builtin recipe checks, structural round trips and graph diagnostics passed.')


if __name__ == '__main__':
    main()
