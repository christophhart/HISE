"""Structural network checks using only public snex_compiler convert output."""

from pathlib import Path
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET


def convert(exe, path, *options):
    result = subprocess.run([exe, 'convert', f'--input:{path}', '--stdout', *options],
                            capture_output=True, encoding='utf-8', timeout=30)
    if result.returncode or 'Assertion failure' in result.stderr:
        raise AssertionError(f'{path}: {result.stderr}')
    return result.stdout


def compare_networks(original, reconstructed):
    def visit(a, b, path):
        if a.tag != b.tag:
            raise AssertionError(f'{path}: {a.tag} != {b.tag}')
        if a.get('FactoryPath') == b.get('FactoryPath') == 'control.xfader':
            # Linear is the factory mode, omitted when emitting minimal DSL.
            for node in (a, b):
                properties = node.find('Properties')
                if properties is not None:
                    mode = properties.find('Property[@ID="Mode"]')
                    if mode is not None and mode.attrib == {'ID': 'Mode', 'Value': 'Linear'}:
                        properties.remove(mode)
                        if not len(properties) and not properties.attrib:
                            node.remove(properties)
        for key in a.attrib.keys() | b.attrib.keys():
            x, y = a.get(key), b.get(key)
            if x == y:
                continue
            # Metadata stores parameter intervals as floats, XML may print doubles.
            if a.tag == 'Parameter' and key == 'StepSize' and x and y:
                if struct.pack('f', float(x)) == struct.pack('f', float(y)):
                    continue
            raise AssertionError(f'{path}.{key}: {x!r} != {y!r}')
        if len(a) != len(b) or (a.text or '').strip() != (b.text or '').strip():
            raise AssertionError(f'{path}: different contents')
        for index, (left, right) in enumerate(zip(a, b)):
            visit(left, right, f'{path}/{left.tag}[{index}]')

    visit(ET.fromstring(original), ET.fromstring(reconstructed), 'Network')


def roundtrip(exe, xml):
    with tempfile.TemporaryDirectory(prefix='SNEX roundtrip ') as work:
        snapshot = Path(work) / 'Original.xml'
        snapshot.write_text(xml, encoding='utf-8')
        source = convert(exe, snapshot)
        graph = Path(work) / 'Snapshot.snex'
        graph.write_text(source, encoding='utf-8')
        compare_networks(xml, convert(exe, graph))
        return source
