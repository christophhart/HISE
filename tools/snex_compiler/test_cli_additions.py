"""Focused CLI regression tests. Build the Debug executable with buildandtest.py first."""

import hashlib
import json
import math
import struct
import os
import sys
from pathlib import Path
import subprocess
import tempfile
import unittest
import wave
import xml.etree.ElementTree as ET

from buildandtest import debug_build
from graph_tests.roundtrip import compare_networks, convert, roundtrip


class CliAdditions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exe = debug_build()[1]
        if not cls.exe.is_file():
            raise RuntimeError("Run buildandtest.py --build-only first")

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="SNEX tests ")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def cli(self, *args, fail=False):
        result = subprocess.run([self.exe, *args], cwd=self.root, text=True, capture_output=True,
                                encoding="utf-8", errors="replace", timeout=30)
        message = f"{args}\n{result.stdout}\n{result.stderr}"
        self.assertEqual(result.returncode != 0, fail, message)
        self.assertNotIn("Assertion failure", result.stderr, message)
        # The macOS Debug JUCE banner is not part of an agent's JSON error response.
        if (fail and '--agent' in args and result.stderr.strip().startswith('JUCE v')
                and len(result.stderr.splitlines()) == 1):
            return result.stdout
        return result.stdout + result.stderr if fail else result.stdout

    def write(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(data, encoding="ascii")
        return path

    def test_processing_capabilities(self):
        self.frames = 8
        self.write_chain_input(2)
        self.write('Probe.js', 'var TestSignal = {file:"input.wav"};')
        stereo = 'void processFrame(span<float, 2>& f) { f[0] = 0.25f; f[1] = 0.5f; }'
        mono = 'void processFrame(span<float, 1>& f) { f[0] = 0.25f; }'
        block = 'void process(ProcessData<2>& d) { d[0][0] = 0.5f; }'
        dynamic = 'void process(ProcessDataDyn& d) { d[0][0] = 0.5f; }'
        dynamic_frame = 'void processFrame(dyn<float>& f) { f[0] = 0.25f; }'
        self.write('Stereo.js', 'var TestSignal = {sampleRate:48000, data:[Signal.silence(64), Signal.silence(64)]};')
        cases = [(stereo, (0, 2), 2, 1), (block, (2, 0), 2, 64), (block + mono, (2, 1), 1, 1),
                 (dynamic + mono, (4, 1), 2, 64), (dynamic_frame, (0, 4), 2, 1), ('', (0, 0), 2, 64)]
        for body, masks, channels, size in cases:
            with self.subTest(masks=masks):
                self.write('Probe.snex', 'template <int NV> struct Probe { void prepare(PrepareSpecs ps) {} '
                           'void reset() {} ' + body + ' };')
                for command, path, flags in [('compile', 'Probe.snex', ['--wrap-node']),
                                             ('validate', 'Probe.snob', [])]:
                    report = json.loads(self.cli(command, '--input:' + path, '--agent', *flags))
                    self.assertEqual((report['blockChannelMask'], report['frameChannelMask']), masks)
                for backend in ('debug', 'jit', 'snob'):
                    path = 'Probe.snob' if backend == 'snob' else 'Probe.snex'
                    flags = [] if backend == 'snob' else ['--wrap-node']
                    if any(masks):
                        samples = self.render_chain(path, channels, backend, size, *flags)
                        self.assertAlmostEqual(samples[0], 0.5 if size == 64 else 0.25, delta=0.00001)
                        if masks == (0, 2):
                            self.assertAlmostEqual(samples[1], 0.5, delta=0.00001)
                    for mask, invalid_size in zip(masks, (64, 1)):
                        if not (mask & 6):  # Neither stereo nor dynamic.
                            result = self.cli('process', '--input:' + path, '--backend:' + backend, '--js:Stereo.js',
                                              '--block-size:' + str(invalid_size), '--output:blocked.wav',
                                              *flags, fail=True)
                            self.assertFalse((self.root / 'blocked.wav').exists())
                            frame = invalid_size == 1
                            mode = 'frame' if frame else 'block'
                            self.assertIn(f'Missing required stereo {mode}-processing callback', result)
                            self.assertIn('void processFrame(span<float, 2>& data)' if frame else
                                          'void process(ProcessData<2>& data)', result)
                            available = result.split('Available processing callbacks:')[1]
                            if not any(masks):
                                self.assertIn('none', available)
                            if masks[0] == 2:
                                self.assertIn('void process(ProcessData<2>& data)', available)

    def test_fixed_channels_constrain_dynamic_callback(self):
        self.write('Fixed.snex', '''template <int NV> struct Fixed
{
    static constexpr int getFixChannelAmount() { return 1; }
    void prepare(PrepareSpecs ps) {}
    void reset() {}
    void process(ProcessDataDyn& d) {}
};''')
        self.write('Fixed.js', 'var TestSignal = {sampleRate:48000, data:[Signal.silence(64), Signal.silence(64)]};')
        self.cli('compile', '--input:Fixed.snex', '--wrap-node')
        for backend in ('debug', 'jit', 'snob'):
            path = 'Fixed.snob' if backend == 'snob' else 'Fixed.snex'
            flags = [] if backend == 'snob' else ['--wrap-node']
            result = self.cli('process', '--input:' + path, '--backend:' + backend, *flags, fail=True)
            self.assertIn('Channel mismatch: expected 1, got 2', result)

    def test_fixed_channels_missing_callback_at_prepare(self):
        self.write('Fixed.snex', '''template <int NV> struct Fixed {
            static constexpr int getFixChannelAmount() { return 2; }
            void prepare(PrepareSpecs ps) {} void reset() {}
            void process(ProcessData<1>& d) {}
        };''')
        self.write('Fixed.js', 'var TestSignal = {sampleRate:48000, data:[Signal.silence(64), Signal.silence(64)]};')
        self.cli('compile', '--input:Fixed.snex', '--wrap-node')
        for backend in ('debug', 'jit', 'snob'):
            path = 'Fixed.snob' if backend == 'snob' else 'Fixed.snex'
            flags = [] if backend == 'snob' else ['--wrap-node']
            result = self.cli('process', '--input:' + path, '--backend:' + backend, '--block-size:64',
                              *flags, fail=True)
            self.assertIn('void process(ProcessData<2>& data)', result)
            self.assertIn('void process(ProcessData<1>& data)', result)

    def test_reserved_callback_signatures(self):
        for invalid in ('int processFrame(span<float, 2>& f) { return 1; }',
                        'void processFrame(span<float, 2> f) {}', 'void process(int x) {}',
                        'void processFrame(const span<float, 2>& f) {}', 'void handleHiseEvent(int e) {}'):
            for wrapped in (True, False):
                with self.subTest(callback=invalid, wrapped=wrapped):
                    body = ('void prepare(PrepareSpecs ps) {} void reset() {} '
                            'void process(ProcessData<2>& d) {} ' + invalid)
                    self.write('Probe.snex', 'template <int NV> struct Probe {' + body + '};' if wrapped else body)
                    flags = ['--wrap-node'] if wrapped else []
                    result = self.cli('compile', '--input:Probe.snex', *flags, fail=True)
                    self.assertIn('Invalid callback signature', result)
                    self.assertIn('Expected:', result)

    def test_cable_without_audio_callbacks(self):
        self.write('Cable.snex', '''#include <math>
#include <parameter>
#include <routing>
template <int NV> struct Cable
{
    math::mul<1> target;
    routing::global_cable<SN_RUNTIME_TARGET(65), parameter::plain<math::mul<1>, 0>> cable;
    Cable() { cable.getParameter().connect<0>(target); }
    void connectToRuntimeTarget(bool add, const runtime_target::connection& c)
    {
        cable.connectToRuntimeTarget(add, c);
    }
    void prepare(PrepareSpecs ps) { cable.prepare(ps); }
    void reset() {}
};''')
        report = json.loads(self.cli('compile', '--input:Cable.snex', '--wrap-node', '--agent'))
        loaded = json.loads(self.cli('validate', '--input:Cable.snob', '--agent'))
        self.assertEqual(loaded['functions'], report['functions'])
        self.assertEqual((loaded['blockChannelMask'], loaded['frameChannelMask']), (0, 0))
        self.assertTrue({'snexCableBind0', 'snexCableValue0', 'connectToRuntimeTarget'}.issubset(
            f['id'] for f in loaded['functions']))

    def test_block_only_modulation(self):
        self.write('Meter.snex', '''#include <math>
#include <parameter>
#include <core>
#include <wrap>
template <int NV> struct Meter
{
    wrap::mod<parameter::plain<math::mul<1>, 0>, core::peak> meter;
    math::mul<1> mul;
    Meter() { meter.getParameter().connect<0>(mul); }
    void prepare(PrepareSpecs ps) { meter.prepare(ps); mul.prepare(ps); }
    void reset() { meter.reset(); mul.reset(); }
    void process(ProcessData<2>& d) { meter.process(d); mul.process(d); }
};''')
        self.write('Meter.js', 'var TestSignal = {file:"input.wav"};')
        self.frames = 128
        self.inputs = [(16384, 16384)] * 64 + [(8192, 8192)] * 64
        self.write_chain_input(2)
        self.cli('compile', '--input:Meter.snex', '--wrap-node')
        for backend in ('debug', 'jit', 'snob'):
            path = 'Meter.snob' if backend == 'snob' else 'Meter.snex'
            flags = [] if backend == 'snob' else ['--wrap-node']
            samples = self.render_chain(path, 2, backend, 64, *flags)
            for i, sample in enumerate(samples):
                self.assertAlmostEqual(sample, 0.25 if i < 128 else 0.0625, delta=0.00001)

    def test_wrapped_inherited_chain(self):
        source = self.write('Network.snex', '''#include <math>
#include <parameter>
#include <container>

template <int NV> struct Network: public container::chain<parameter::empty, math::add<NV>> {};
''')
        for poly in (False, True):
            flags = ['--poly'] if poly else []
            report = json.loads(self.cli('compile', '--input:Network.snex', '--wrap-node',
                                         '--optimizations:O3', '--agent', *flags))
            self.assertEqual(report['nodeProperties']['isPolyphonic'], poly)
            self.assertEqual([f['id'] for f in report['functions']].count('reset'), 1)
            for callback in ('process', 'processFrame'):
                self.assertEqual([f['id'] for f in report['functions']].count(callback), 2)
        source.unlink()
        mono = json.loads(self.cli('validate', '--input:Network.snob', '--agent'))
        self.assertFalse(mono['nodeProperties']['isPolyphonic'])
        loaded = json.loads(self.cli('validate', '--input:Network_poly.snob', '--agent'))
        self.assertEqual(loaded['functions'], report['functions'])
        self.assertEqual(loaded['nodeProperties'], report['nodeProperties'])

    def test_project_variant_publication(self):
        self.write('project_info.xml', '<ProjectSettings/>')
        self.cli('create', '--output:{PROJECT_FOLDER}Probe.snex')
        source = self.root / 'DspNetworks/Networks/Probe.snex'
        self.assertIn('template <int NV> struct Probe', source.read_text())
        args = ['compile', '--input:' + str(source), '--agent']
        self.cli(*args, '--poly')
        mono, poly = source.with_suffix('.snob'), source.with_name('Probe_poly.snob')
        for path, expected in ((mono, False), (poly, True)):
            info = json.loads(self.cli('validate', '--input:' + str(path), '--agent'))
            self.assertEqual(info['nodeProperties']['isPolyphonic'], expected)
        original = (mono.read_bytes(), poly.read_bytes())
        text = source.read_text()
        source.write_text('void reset() {}', encoding='ascii')
        self.cli(*args, '--poly', fail=True)
        self.assertEqual((mono.read_bytes(), poly.read_bytes()), original)
        source.write_text('''template <int NV> struct Probe {
            void prepare(PrepareSpecs ps) {}
            void reset() {}
            static constexpr int getFixChannelAmount() { return NV; }
        };''', encoding='ascii')
        self.assertIn('SNOB specialization changed getFixChannelAmount', self.cli(*args, '--poly', fail=True))
        self.assertEqual((mono.read_bytes(), poly.read_bytes()), original)
        source.write_text(text, encoding='ascii')
        self.cli(*args)
        self.assertTrue(mono.is_file())
        self.assertFalse(poly.exists())

    def test_variant_output_collisions(self):
        self.write('Probe.snex', 'template <int NV> struct Probe { void prepare(PrepareSpecs ps) {} void reset() {} };')
        args = ['compile', '--input:Probe.snex']
        self.assertIn('reserved _poly', self.cli(*args, '--output:Alt_poly.snob', fail=True))
        sibling = self.write('Alt_poly.snob', 'unrelated')
        self.cli(*args, '--output:Alt.snob', '--poly', fail=True)
        self.assertEqual(sibling.read_text(), 'unrelated')
        self.assertFalse((self.root / 'Alt.snob').exists())
        sibling.unlink()
        self.cli(*args, '--output:Alt.snob', '--poly')
        self.assertTrue(sibling.is_file())
        self.assertTrue((self.root / 'Alt.snob').is_file())

    def test_wrapped_inherited_parameters(self):
        fixture = Path(__file__).parent / 'graph_tests/handwritten/DriveVolume.snex'
        source = self.write(fixture.name, fixture.read_text(encoding='ascii'))
        args = ['compile', '--input:DriveVolume.snex', '--wrap-node', '--optimizations:O3', '--agent']
        for flags in ([], ['--poly']):
            report = json.loads(self.cli(*args, *flags))
            self.assertEqual(report['parameterIds'], ['Drive', 'Volume'])
            setters = [f['id'] for f in report['functions'] if f['id'].startswith('setParameter')]
            self.assertEqual(setters, ['setParameter0', 'setParameter1'])

        # A local declaration hides the base setter even if its signature is wrong.
        source.write_text(source.read_text().replace('DriveVolume()',
                          'template <int P> void setParameter(float value) {}\n\tDriveVolume()'))
        self.assertIn('no valid setParameter callback', self.cli(*args, fail=True))

        source.write_text('''#parameters <DriveVolume>
export { Drive[0 .. 1, DefaultValue:0]; };
#endparameters
template <int NV> struct Base { template <int P> void setParameter(float value) {} };
template <int NV> struct DriveVolume: public Base<NV> { SNEX_NODE(DriveVolume); };
''')
        self.assertIn('no valid setParameter callback', self.cli(*args, fail=True))

    def drive_volume_script(self):
        self.write('DriveVolume.js', '''var TestSignal = {file:"input.wav"};
var ParameterEvents = [{ID:"Drive", Timestamp:641, Value:12}, {ID:"Volume", Timestamp:1280, Value:-12}];
var HiseEvents = [{Type:"NoteOn", Number:60, Value:96, Timestamp:1280},
                  {Type:"NoteOff", Number:60, Value:0, Timestamp:1537}];
var order = "";
var Listeners = {
    onPrepare: function(specs) { order = order + "prepare,"; },
    onReset: function() { order = order + "reset,"; },
    onParameterChange: function(id, value) { order = order + id + ","; },
    onFinish: function(result) { Test.expectEquals(order, "prepare,reset,Drive,Volume,", "callback order"); }
};
''')

    frames = 2049
    inputs = [(8192, -16384), (-4096, 1024), (0, 4096), (16384, -8192)]

    def write_chain_input(self, channels):
        with wave.open(str(self.root / 'input.wav'), 'wb') as audio:
            audio.setparams((channels, 2, 48000, 0, 'NONE', ''))
            audio.writeframes(b''.join(struct.pack('<' + 'h' * channels, *self.inputs[i % len(self.inputs)][:channels])
                                       for i in range(self.frames)))

    def render_chain(self, path, channels, backend, block, *options):
        self.write_chain_input(channels)
        output = self.root / f'{backend}-{channels}-{block}.wav'
        output.unlink(missing_ok=True)
        self.cli('process', '--input:' + path, '--backend:' + backend, '--block-size:' + str(block),
                 '--output:' + output.name, *options)
        with wave.open(str(output), 'rb') as audio:
            self.assertEqual(audio.getparams()[:4], (channels, 3, 48000, self.frames))
            data = audio.readframes(self.frames)
        return [int.from_bytes(data[i:i+3], 'little', signed=True) / 8388608
                for i in range(0, len(data), 3)]

    def check_chain_samples(self, samples, channels, gains):
        # Reset to unity, then linear amplitude ramps over 10 ms. Changes are at least 480 samples apart.
        start = (1.0, 1.0)
        for i in range(self.frames):
            if i in gains:
                if i:
                    start = target
                target = tuple(10 ** (db / 20) for db in gains[i])
                change = i
            fraction = min((i - change) / 480, 1.0)
            pre, post = (a + (b - a) * fraction for a, b in zip(start, target))
            for ch in range(channels):
                expected = math.tanh(self.inputs[i % 4][ch] / 32768 * pre) * post
                self.assertAlmostEqual(samples[i * channels + ch], expected, delta=0.00002,
                                       msg=f'{channels} channels, frame {i}, channel {ch}')

    # Timestamp 641 aligns to the standard 8-sample raster.
    drive_gains = {0: (6, -6), 640: (12, -6), 1280: (12, -12)}

    def test_instance_echo_deployment(self):
        folder = Path(__file__).parent / 'graph_tests/handwritten'
        for name in ('InstanceEcho.js', 'InstanceEcho.snex'):
            source = self.write(name, (folder / name).read_text(encoding='ascii'))
        options = ['--wrap-node', '--optimizations:O3']
        original = self.render_chain(source.name, 2, 'jit', 64, *options)
        self.cli('compile', '--input:' + source.name, *options)
        source.unlink()
        for block in (1, 64, 128):
            self.assertEqual(self.render_chain('InstanceEcho.snob', 2, 'snob', block), original)

        # Independent delay recurrence, including feedback changes between block boundaries.
        for channel, (delay, wet) in enumerate(((37, 0.25), (37, 0.125))):
            history = [0.0] * delay
            for i in range(self.frames):
                feedback = 0.5 if i < 656 else 0.25 if i < 1280 else 0.75
                dry = self.inputs[i % len(self.inputs)][channel] / 32768
                delayed = history[i % delay]
                history[i % delay] = dry + delayed * feedback
                self.assertAlmostEqual(original[2 * i + channel], dry * 0.5 + wet * delayed,
                                       delta=3 / 8388608, msg=f'frame {i}, channel {channel}')

    def test_drive_volume_deployment(self):
        fixture = Path(__file__).parent / 'graph_tests/handwritten/DriveVolume.snex'
        source = self.write(fixture.name, fixture.read_text(encoding='ascii'))
        self.drive_volume_script()
        options = ['--wrap-node', '--optimizations:O3']
        original = {n: self.render_chain(source.name, n, 'jit', 64, *options) for n in (1, 2)}
        for n in (1, 2):
            self.assertEqual(self.render_chain(source.name, n, 'debug', 64, *options), original[n])
        self.cli('compile', '--input:' + source.name, *options)
        source.unlink()
        for n in (1, 2):
            for block in (1, 64, 128):
                self.assertEqual(self.render_chain('DriveVolume.snob', n, 'snob', block), original[n])
            self.check_chain_samples(original[n], n, self.drive_gains)

    def network_xml(self, name):
        folder = Path(__file__).resolve().parents[1] / 'snex_playground/network_fixtures'
        return (folder / (name + '.xml')).read_text(encoding='ascii')

    def check_xml_deployment(self, name, channels, ids, gains):
        self.write_chain_input(channels)
        xml = ET.fromstring(self.network_xml(name))
        xml.set('CompileChannelAmount', str(channels))
        source = self.write(name + '.xml', ET.tostring(xml, encoding='unicode'))
        artifact = source.with_suffix('.snob')
        dump = self.root / 'generated source.snex'
        options = ['--optimizations:O3', '--dump-source:' + dump.name]
        # Neither --wrap-node nor --channels: use the network root and CompileChannelAmount.
        args = ['--input:' + source.name, '--agent', *options]
        checked = json.loads(self.cli('validate', *args))
        self.assertFalse(artifact.exists())
        code = dump.read_text(encoding='ascii')
        self.assertIn(f'#parameters <{name}>', code)
        self.assertIn(f'SNEX_NODE({name})', code)
        self.assertIn(f'wrap::fix<{channels},', ''.join(code.split()))
        dump.unlink()
        report = json.loads(self.cli('compile', *args))
        self.assertTrue(artifact.is_file())
        self.assertEqual(dump.read_text(encoding='ascii'), code)
        dump.unlink()
        self.assertEqual(report['numChannels'], channels)
        self.assertEqual(report['parameterIds'], ids)
        self.assertEqual(report['parameterEnums'], {name: ids})
        self.assertEqual(report['parameterUnits'], ['none'] * len(ids))
        self.assertTrue(report['nodeProperties']['hasTail'])
        self.assertFalse(report['nodeProperties']['isSuspendedOnSilence'])
        callbacks = [f['id'] for f in report['functions']]
        for callback in ('prepare', 'reset', 'process', 'processFrame'):
            self.assertIn(callback, callbacks)
        self.assertEqual([f for f in callbacks if f.startswith('setParameter')],
                         [f'setParameter{i}' for i in range(len(ids))])

        original = self.render_chain(source.name, channels, 'jit', 64, *options)
        self.check_chain_samples(original, channels, gains)
        self.assertEqual(dump.read_text(encoding='ascii'), code)
        dump.unlink()
        self.assertEqual(self.render_chain(source.name, channels, 'debug', 64, *options), original)
        dump.unlink()
        source.unlink()
        self.assertFalse(list(self.root.glob('*.snex')))
        capacity = f'--channels:{channels}'
        loaded = json.loads(self.cli('validate', '--input:' + artifact.name, capacity, '--agent'))
        for field in ('numChannels', 'parameterIds', 'parameterEnums', 'parameterUnits', 'nodeProperties', 'functions'):
            self.assertEqual(checked[field], report[field], field)
            self.assertEqual(loaded[field], report[field], field)
        for block in (1, 64, 128):
            self.assertEqual(self.render_chain(artifact.name, channels, 'snob', block, capacity), original)
        artifact.unlink()
        return original

    def test_xml_drive_volume_deployment(self):
        self.drive_volume_script()
        for channels in (1, 2):
            with self.subTest(channels=channels):
                samples = self.check_xml_deployment('DriveVolume', channels, ['Drive', 'Volume'], self.drive_gains)
                fixture = Path(__file__).parent / 'graph_tests/handwritten/DriveVolume.snex'
                reference = self.write(fixture.name, fixture.read_text(encoding='ascii'))
                self.assertEqual(self.render_chain(reference.name, channels, 'jit', 64,
                                                   '--wrap-node', '--optimizations:O3'), samples)
                reference.unlink()

    def test_xml_nested_ranges_deployment(self):
        self.write('NestedRanges.js', '''var TestSignal = {file:"input.wav"};
var ParameterEvents = [{ID:"Amount", Timestamp:641, Value:0.75}, {ID:"Amount", Timestamp:1280, Value:0.25}];
''')
        # Fan out the same normalised control to [-24, 24] and [-24, 0] dB respectively.
        gains = {i: (-24 + 48 * x, -24 + 24 * x) for i, x in [(0, 0.5), (640, 0.75), (1280, 0.25)]}
        self.check_xml_deployment('NestedRanges', 2, ['Amount'], gains)

    def test_xml_renamed_input_and_output(self):
        source = self.write('Renamed.xml', self.network_xml('DriveVolume'))
        dump = self.root / 'Inspect.snex'
        report = json.loads(self.cli('compile', '--input:' + source.name, '--output:Explicit.snob',
                                     '--dump-source:' + dump.name, '--optimizations:O3', '--agent'))
        self.assertEqual(report['parameterEnums'], {'DriveVolume': ['Drive', 'Volume']})
        self.assertIn('SNEX_NODE(DriveVolume)', dump.read_text(encoding='ascii'))
        self.assertEqual(list(self.root.glob('*.snob')), [self.root / 'Explicit.snob'])
        source.unlink()
        dump.unlink()
        loaded = json.loads(self.cli('validate', '--input:Explicit.snob', '--agent'))
        self.assertEqual(loaded['parameterEnums'], report['parameterEnums'])

    def test_serial_amount_transition(self):
        # Independent serial oracle, not an extension of the network XML allowlist.
        source = self.write('Serial.snex', '''#include <math>
#include <parameter>
#include <container>
#parameters <Serial>
export { Amount[0 .. 1, DefaultValue:0]; };
#endparameters
template <int NV> struct Serial: public container::chain<parameter::empty, math::add<NV>, math::mul<NV>>
{
    SNEX_NODE(Serial);
    template <int P> void setParameter(double v)
    {
        get<0>().setParameter<0>(v);
        get<1>().setParameter<0>(2.0 * v);
    }
};
''')
        self.write('Serial.js', '''var TestSignal = {sampleRate:48000, data:[Signal.silence(513), Signal.silence(513)]};
var ParameterEvents = [{ID:"Amount", Timestamp:128, Value:0.25}];
''')
        flags = ['--wrap-node', '--optimizations:O3']
        self.cli('compile', '--input:' + source.name, *flags)
        for backend, block in (('debug', 64), ('jit', 64), ('snob', 1), ('snob', 64)):
            if backend == 'snob':
                source.unlink(missing_ok=True)
                flags = []
            target = f'serial-{backend}-{block}.wav'
            path = 'Serial.snob' if backend == 'snob' else source.name
            self.cli('process', '--input:' + path, '--backend:' + backend, f'--block-size:{block}',
                     '--output:' + target, *flags)
            with wave.open(str(self.root / target), 'rb') as audio:
                self.assertEqual(audio.getparams()[:4], (2, 3, 48000, 513))
                # 0.125 serial, not the 0.25 sum of parallel branches.
                self.assertEqual(audio.readframes(513), bytes(128 * 6) + (1 << 20).to_bytes(3, 'little') * (385 * 2))

    def test_xml_network_boundaries(self):
        source = self.write('Effect.v1.xml', self.network_xml('DriveVolume'))
        self.write('Effect.v1.js', 'var TestSignal = {sampleRate:48000, data:[Signal.silence(64)]};')
        for mode, option, expected in [('compile', '--channels:1', 'CompileChannelAmount'),
                                       ('process', '--output:bad.wav', 'CompileChannelAmount'),
                                       ('compile', '--output:' + source.name, 'overwrite'),
                                       ('validate', '--dump-source:bad.xml', '.snex'),
                                       ('compile', '--poly', 'Polyphonic')]:
            with self.subTest(mode=mode, option=option):
                result = self.cli(mode, '--input:' + source.name, option, '--agent', fail=True)
                self.assertIn(expected, result)
                self.assertFalse(list(self.root.glob('*.snob')))
                self.assertFalse(list(self.root.glob('*.wav')))
        self.assertEqual(source.read_text(), self.network_xml('DriveVolume'))
        self.cli('compile', '--input:' + source.name)
        artifact = source.with_suffix('.snob')
        before = artifact.read_bytes()
        # Valid XML and structural IDs, but a reserved SNEX type cannot name a wrapped node.
        source.write_text(self.network_xml('DriveVolume').replace('DriveVolume', 'int'))
        for mode in ('validate', 'compile'):
            failure = json.loads(self.cli(mode, '--input:' + source.name, '--agent', fail=True))
            self.assertTrue(failure['errors'])
            self.assertEqual(artifact.read_bytes(), before)

    def test_xml_network_errors(self):
        xml = self.network_xml('DriveVolume')
        self.write('Bad.js', 'var TestSignal = {sampleRate:48000, data:[Signal.silence(64), Signal.silence(64)]};')
        cases = [
            ('<Parameters/>', 'Network'),
            ('<Network>', 'XML'),
            (self.network_xml('MissingClass'), 'core.snex_node'),
            (xml.replace('container.chain', 'container.split'), 'container.chain'),
            (xml.replace('math.tanh', 'math.table'), 'math.table'),
            (xml.replace('math.tanh', 'control.xfader'), 'control.xfader'),
            (xml.replace('</Nodes>', '</Nodes><ModulationTargets/>'), 'ModulationTargets'),
            (xml.replace('ID="post"', 'ID="post" Bypassed="1"'), 'Bypass'),
            (xml.replace('CompileChannelAmount="2"', 'CompileChannelAmount="4"'), 'mono or stereo'),
            (xml.replace('ID="Drive"', 'ID="Volume"'), 'Invalid public parameter: Volume'),
            (xml.replace('Value="6"', 'Value="25"'), 'Invalid range or default for Drive'),
            (xml.replace('ID="Drive"', 'ID="Drive" SkewFactor="2"'), 'SkewFactor'),
            (xml.replace('NodeId="pre"', 'NodeId="missing"'), 'missing.Gain'),
            (xml.replace('ParameterId="Gain"', 'ParameterId="Unknown"'), 'pre.Unknown'),
        ]
        for text, expected in cases:
            self.write('Bad.xml', text)
            for mode in ('validate', 'compile', 'process'):
                with self.subTest(mode=mode, expected=expected):
                    flags = ['--output:Bad.wav'] if mode == 'process' else []
                    report = json.loads(self.cli(mode, '--input:Bad.xml', '--dump-source:Bad.snex',
                                                 '--agent', *flags, fail=True))
                    messages = '\n'.join(e['errorMessage'] for e in report['errors'])
                    self.assertIn(expected.lower(), messages.lower())
                    for suffix in ('*.snob', '*.snex', '*.wav'):
                        self.assertFalse(list(self.root.glob(suffix)), suffix)

    def test_wrapped_inherited_properties(self):
        self.write('Derived.snex', '''template <int NV> struct Base
{
    static constexpr bool hasTail() { return false; }
    static constexpr int NumTables = 2;
    void prepare(PrepareSpecs ps) {}
    void reset() {}
    void handleHiseEvent(HiseEvent& e) {}
    template <int C> void process(ProcessData<C>& d) {}
    template <int C> void processFrame(span<float, C>& f) {}
};
template <int NV> struct Derived: public Base<NV>
{
    void reset() {}
};
''')
        report = json.loads(self.cli('compile', '--input:Derived.snex', '--wrap-node', '--agent'))
        self.assertFalse(report['nodeProperties']['hasTail'])
        self.assertEqual(report['nodeProperties']['NumTables'], 2)
        self.assertEqual([f['id'] for f in report['functions']].count('reset'), 1)

    def test_convert_snapshot(self):
        xml = self.write('visual.xml', '''<Network ID="script_fx" NumTables="1">
  <Node ID="script_fx" FactoryPath="container.chain" Bypassed="0">
    <Nodes>
      <Node ID="xf" FactoryPath="control.xfader">
        <Properties><Property ID="Mode" Value="Linear"/></Properties>
        <SwitchTargets>
          <SwitchTarget><Connections><Connection NodeId="wet" ParameterId="Value"/></Connections></SwitchTarget>
          <SwitchTarget><Connections><Connection NodeId="dry" ParameterId="Value"/></Connections></SwitchTarget>
        </SwitchTargets>
      </Node>
      <Node ID="split" FactoryPath="container.split"><Nodes>
        <Node ID="wet" FactoryPath="math.mul"/>
        <Node ID="dry" FactoryPath="math.mul"/>
      </Nodes></Node>
      <Node ID="curve" FactoryPath="control.cable_table">
        <ComplexData><Tables><Table Index="0"/></Tables></ComplexData>
      </Node>
    </Nodes>
    <Parameters><Parameter ID="Mix" DefaultValue="0" Value="0.25"><Connections>
      <Connection NodeId="xf" ParameterId="Value"/>
    </Connections></Parameter></Parameters>
  </Node>
  <Bookmarks/>
</Network>''')
        before = xml.read_bytes()
        args = ['convert', '--input:visual.xml']
        source = self.cli(*args, '--stdout')
        target = xml.with_suffix('.snex')
        self.assertFalse(target.exists())
        self.assertTrue(source.startswith('#graph <script_fx>\n'))
        self.assertTrue(source.rstrip().endswith('#endgraph'))
        for part in ('Mix[Value:0.25] => @xf', '(@wet | @dry)', 'Tables[0] => @curve[0]', 'NumTables:1'):
            self.assertIn(part, source)
        self.cli(*args)
        self.assertEqual(target.read_text(), source)
        self.assertIn('SNEX generation not implemented', self.cli('expand', '--input:visual.snex', fail=True))
        target.write_text('keep')
        report = json.loads(self.cli(*args, '--agent', fail=True))
        self.assertIn('--force', report['errors'][0]['errorMessage'])
        self.assertEqual(target.read_text(), 'keep')
        self.cli(*args, '--force')
        self.assertEqual(target.read_text(), source)
        other = self.root / 'other file.snex'
        self.cli(*args, '--output:' + other.name, '--agent')
        self.assertEqual(other.read_text(), source)
        self.cli(*args, '--output:visual.xml', '--force', fail=True)
        self.assertEqual(xml.read_bytes(), before)
        xml.write_bytes(before.replace(b'0.25', b'0.75'))
        self.assertIn('Value:0.75', self.cli(*args, '--stdout'))
        for bad in (b'<Network', b'<Other/>', before.replace(b'Index="0"', b'Index="-1" Data="embedded"'),
                    before.replace(b'NodeId="wet"', b'NodeId="missing"')):
            xml.write_bytes(bad)
            self.assertTrue(json.loads(self.cli(*args, '--force', '--agent', fail=True))['errors'])
            self.assertEqual(target.read_text(), source)
            result = subprocess.run([self.exe, *args, '--stdout'], cwd=self.root, capture_output=True, timeout=30)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b'')
            self.assertTrue(result.stderr)

    def test_convert_snapshot_defaults(self):
        network = '''<Network ID="Defaults" AllowCompilation="0" HasTail="1" SuspendOnSilence="0"
                     ModulationBlockSize="0" CompileChannelAmount="2" AllowPolyphonic="0">
  <Node ID="Defaults" FactoryPath="container.chain" ShowParameters="0" Locked="0">
    <Properties><Property ID="IsVertical" Value="1"/></Properties>
    <Nodes>
      <Node ID="xf" FactoryPath="control.xfader">
        <Properties><Property ID="Mode" Value="Linear"/></Properties>
        <Parameters><Parameter ID="Value" Automated="1" DefaultValue="0"/></Parameters>
      </Node>
      <Node ID="reverb" FactoryPath="fx.reverb">
        <Parameters><Parameter ID="Damping" Value="0.5"/></Parameters>
      </Node>
      <Node ID="gain" FactoryPath="core.gain">
        <Parameters><Parameter ID="Smoothing" Value="20" MinValue="0" MaxValue="1000"
                     SkewFactor="0.3010300099849701" StepSize="0.1"/></Parameters>
      </Node>
    </Nodes>
    <Parameters><Parameter ID="Mix" DefaultValue="0" Value="0.25"><Connections>
      <Connection NodeId="xf" ParameterId="Value"/>
    </Connections></Parameter></Parameters>
  </Node>
</Network>'''
        def convert(text):
            self.write('Defaults.xml', text)
            return self.cli('convert', '--input:Defaults.xml', '--stdout')

        source = convert(network)
        for field in ('AllowCompilation', 'HasTail', 'SuspendOnSilence', 'ModulationBlockSize',
                      'CompileChannelAmount', 'ShowParameters', 'Locked', 'IsVertical', 'Mode:',
                      'Damping', 'Smoothing', 'DefaultValue'):
            self.assertNotIn(field, source)
        self.assertIn('AllowPolyphonic:false', source)
        self.assertIn('Mix[Value:0.25] <=> @xf', source)
        changed = convert(network.replace('Linear', 'RMS').replace('HasTail="1"', 'HasTail="0"')
                          .replace('StepSize="0.1"', 'StepSize="0.1001"')
                          .replace('Value="0.5"', 'DefaultValue="0.5" Value="0.51"')
                          .replace('DefaultValue="0" Value="0.25"', 'DefaultValue="0.1" Value="0.25"'))
        for field in ('Mode:RMS', 'HasTail:false', 'Interval:0.1001', 'Damping:0.51', 'DefaultValue:0.1'):
            self.assertIn(field, changed)

    def test_convert_graph(self):
        graph = '#graph\nexport { Graph:math.mul; };\n#endgraph\n'
        named = graph.replace('#graph', '#graph <Named>')
        source = self.write('Original.snex', graph)
        args = ['convert', '--input:Original.snex']
        target = source.with_suffix('.xml')
        xml = self.cli(*args, '--stdout', '--agent')
        self.assertEqual(ET.fromstring(xml).get('ID'), 'Original')
        source.write_text(graph.replace('math.mul', 'math::mul'))
        self.assertEqual(self.cli(*args, '--stdout', '--agent'), xml)
        source.write_text(graph)
        self.assertFalse(target.exists())
        self.cli(*args)
        self.assertEqual(target.read_text(), xml)
        self.cli(*args, '--output:other.xml')
        self.assertEqual((self.root / 'other.xml').read_text(), xml)
        source.write_text('#if ENABLE\n' + graph + '#endif\n' + named)
        self.assertIn('--force', self.cli(*args, '-DENABLE=0', fail=True))
        self.assertEqual(target.read_text(), xml)
        self.cli(*args, '-DENABLE=0', '--force')
        self.assertEqual(ET.parse(target).getroot().get('ID'), 'Named')
        before = target.read_bytes()
        for text, error in ((graph + named, 'Multiple active'), ('// empty', 'No active'),
                            (graph.replace('math.mul', ''), 'sn_graph error')):
            source.write_text(text)
            report = json.loads(self.cli(*args, '--force', '--agent', fail=True))
            self.assertIn(error, report['errors'][0]['errorMessage'])
            result = subprocess.run([self.exe, *args, '--stdout'], cwd=self.root, capture_output=True, timeout=30)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b'')
            self.assertIn(error.encode(), result.stderr)
            self.assertEqual(target.read_bytes(), before)
        source.write_text(graph)
        self.write('wrong.txt', graph)
        for name, output in [('Original.snex', 'Original.snex'), ('Original.xml', 'bad.xml'),
                             ('wrong.txt', 'Original.xml'), ('Original.snex', 'bad.txt')]:
            self.cli('convert', '--input:' + name, '--output:' + output, '--force', fail=True)
        self.cli(*args, '--output:Original.xml', '--stdout', '--force', fail=True)
        self.assertEqual(source.read_text(), graph)
        self.assertEqual(target.read_bytes(), before)

    def test_convert_structural_roundtrip(self):
        fixtures = Path(__file__).resolve().parent / 'graph_tests'
        for name in ('ExternalSlots', 'WetDry', 'Matching'):
            with self.subTest(name=name):
                xml = convert(self.exe, fixtures / (name + '.snex'))
                source = roundtrip(self.exe, xml)
                if name == 'WetDry':
                    self.assertIsNotNone(ET.fromstring(xml).find('.//Property[@ID="Mode"][@Value="Linear"]'))
                    self.assertNotIn('Mode:Linear', source)
                if name == 'Matching':
                    tree = ET.fromstring(xml)
                    links = tree.findall('./Node/Parameters/Parameter[@ID="Both"]/Connections/Connection')
                    self.assertEqual([link.get('NodeId') for link in links], ['left', 'right'])
                    links[1].set('NodeId', 'left')
                    with self.assertRaisesRegex(AssertionError, 'NodeId'):
                        compare_networks(xml, ET.tostring(tree))

    def test_expand_graph_preprocessor(self):
        source = self.write("Example.snex", "// #graph\n#include <math>\n#if ENABLE\n#graph\n"
                            "export { Graph:; };\n#endgraph\n#endif\nint test() { return VALUE; }\n")
        output = source.with_suffix(".snexpanded")
        self.cli("expand-graph", "--input:Example.snex", "-DENABLE=0", "-DVALUE=42")
        expanded = output.read_text()
        self.assertIn("#include <math>", expanded)
        self.assertIn("return 42;", expanded)
        self.assertNotIn("export", expanded)
        self.cli("expand", "--input:Example.snex", "--output:other.snexpanded", "-DENABLE=0", "-DVALUE=42")
        self.assertEqual(expanded, (self.root / "other.snexpanded").read_text())
        self.assertIn("Cannot overwrite", self.cli("expand", "--input:Example.snex",
                                                   "--output:Example.snex", fail=True))
        # Only the active malformed graph should fail. Never replace a previous good expansion.
        message = self.cli("expand", "--input:Example.snex", "-DENABLE=1", fail=True)
        self.assertRegex(message, r"Line 5\(\d+\): sn_graph error:")
        report = json.loads(self.cli("expand", "--input:Example.snex", "-DENABLE=1", "--agent", fail=True))
        error = report["errors"][0]
        self.assertTrue(error["filePath"].endswith("Example.snex"))
        self.assertEqual(error["processorId"], "snex_compiler")
        self.assertTrue(error["errorMessage"].startswith("sn_graph error:"))
        self.assertEqual(output.read_text(), expanded)

    def test_expand_graph_source_roundtrip(self):
        self.cli("create", "--output:Node.snex", "--wrap-node", "--parameters:Gain:1", "--js")
        self.cli("expand-graph", "--input:Node.snex")
        (self.root / "Node.snex").unlink()
        expanded = self.root / "Node.snexpanded"
        self.assertIn('#parameters <Node>', expanded.read_text())
        self.assertNotIn('enum Parameters', expanded.read_text())
        self.cli("compile", "--input:Node.snexpanded", "--wrap-node")
        expanded.unlink()
        info = json.loads(self.cli('validate', '--input:Node.snob', '--agent'))
        self.assertEqual(info['parameterIds'], ['Gain'])
        self.cli('process', '--input:Node.snob')

    def test_graph_scope_and_imports(self):
        node = 'template <int NV> struct Filter { SNEX_NODE(Filter); };\n'
        for body, helper, expected in [
            ('import Filter; export Filter;', node, 'SNEX generation not implemented'),
            ('import Filter; export empty;', node, 'unused import Filter'),
            ('import Filter; export Filter;', 'SNEX_NODE(Filter);', 'Unknown import Filter'),
            ('import Filter; export Filter;', node.replace('SNEX_NODE', 'DECLARE_NODE'), 'SNEX generation not implemented'),
            ('import Filter; export Filter;', '#if 0\n' + node + '#endif\n', 'Unknown import Filter'),
            ('export Filter;', node, 'Unknown node or reference'),
            ('import Filter; export project.Filter;', node, 'unqualified name'),
            ('import Filter; import Filter; export Filter;', node, 'Duplicate import'),
            ('network Old { Graph:empty; };', '', 'Expected const'),
            ('export empty; export empty;', '', 'Duplicate graph export'),
            ('using X = empty;', '', 'Missing graph export'),
        ]:
            self.write('Effect.snex', '#graph <Effect>\n' + body + '\n#endgraph\n' + helper)
            self.assertIn(expected, self.cli('expand', '--input:Effect.snex', fail=True))

    def test_expand_graph_boundaries(self):
        for source, error in [("#graph\n", "Missing #endgraph"), ("#endgraph\n", "Unexpected #endgraph"),
                              ("#graph\n#graph\n", "Nested #graph"),
                              ("#graph\n#if 1\n#endgraph\n#endif\n", "Missing #endif"),
                              ("#if 1\n#graph\n#endif\n#endgraph\n", "Conditional crosses")]:
            self.write("Bad.snex", source)
            self.assertIn(error, self.cli("expand-graph", "--input:Bad.snex", fail=True))
            self.assertFalse((self.root / "Bad.snexpanded").exists())

    def test_compare_functions_and_batches(self):
        self.write("fx/a.snex", "int test(int x) { return x + AMOUNT; }")
        self.write("fx/b.snex", "double test(double x) { return x / x; }")
        self.write("fx/sub/a.snex", "int test(int x) { return AMOUNT - x; }")
        opts = ["--function:test", "--args:0", "-DAMOUNT=7", "--agent"]
        args = ["compare", "--input:fx/**/*.snex", *opts, "--tolerance:0", "--profile"]
        runs = json.loads(self.cli(*args, fail=True))["runs"]
        self.assertEqual([r["input"] for r in runs], ["fx/a.snex", "fx/b.snex", "fx/sub/a.snex"])
        self.assertEqual([r["exitCode"] for r in runs], [0, 1, 0])
        self.assertTrue(runs[1]["backends"][1]["nonFinite"])
        self.assertEqual(len(json.loads(self.cli(*args, "--fail-fast", fail=True))["runs"]), 2)
        a, b = runs[0]["backends"]
        self.assertEqual((a["backend"], b["backend"], b["maxError"], b["rmsError"]), ("jit", "debug", 0, 0))
        self.assertEqual(a["definitions"], {"AMOUNT": 7})
        self.assertEqual(a["value"], 7)
        self.assertGreaterEqual(a["executionMs"], 0)
        self.assertEqual(len(json.loads(self.cli("run", "--input:fx/*a.snex", *opts))["runs"]), 1)
        for bad in ("--tolerance:-1", "--tolerance:nan", "--backends:jit", "--backends:debug,interpreter",
                    "--backends:jit,cpp", "--backend:jit", "--unknown"):
            self.cli("compare", "--input:fx/a.snex", *opts, bad, fail=True)
        self.assertIn("No inputs matched", self.cli("compare", "--input:missing/*.snex", *opts, fail=True))

    def test_compare_audio(self):
        self.cli("create", "--output:Node.snex")
        path = self.root / "Node.snex"
        path.write_text(path.read_text().replace("void process(ProcessData<1>& pd)\n{",
            "void process(ProcessData<1>& pd)\n{\nProbe.mark(1);\n"
            "for (auto& s : pd[0]) s = (float)Probe.read(0) * 0.125f;"))
        # A stripped debug callback deliberately makes the interpreter disagree with optimized JIT.
        self.write("Node.js", '''var flag = 0;
var RuntimeCallables = [
    {signature:"void Probe.mark(int)", isDebugCall:true, callback:function(i) { flag = i; }},
    {signature:"int Probe.read(int)", callback:function(i) { return flag; }}];
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};''')
        args = ["compare", "--input:Node.snex", "--agent", "--optimizations:O3", "--backends:debug,jit"]
        good = json.loads(self.cli(*args, "--tolerance:0.125"))
        self.assertEqual(good["reference"], "debug")
        self.assertTrue(good["passed"])
        self.cli(*args, "--no-output", "--output:ignored.wav", fail=True)
        self.assertFalse(list(self.root.rglob("*.wav")))
        bad = json.loads(self.cli(*args, fail=True))["backends"]
        self.assertEqual(bad[1]["firstMismatch"], "channel 0 sample 0")
        self.assertEqual((bad[1]["maxError"], bad[1]["rmsError"]), (0.125, 0.125))
        for backend in bad:
            self.assertTrue(Path(backend["outputFile"]).is_file())
        diff = Path(bad[1]["differenceFile"]).read_bytes()
        fmt = diff.index(b"fmt ") + 8
        self.assertEqual(diff[fmt:fmt+2], b"\x03\x00")  # WAVE_FORMAT_IEEE_FLOAT
        self.assertEqual(diff[fmt+14:fmt+16], b"\x20\x00")
        data = diff.index(b"data") + 8
        self.assertEqual(diff[data:data+128], b"\x00\x00\x00\xbe" * 32)  # candidate - reference
        self.cli(*args, "--tolerance:1", "--output:out-{backend}.wav")
        self.assertEqual(len(list(self.root.glob("out-*.wav"))), 2)

    def test_process_wildcard_metadata_and_destinations(self):
        self.cli("create", "--output:Node.snex")
        source = (self.root / "Node.snex").read_text()
        for folder, length in (("a", 32), ("b", 64)):
            self.write(f"fx/{folder}/Node.snex", source)
            self.write(f"fx/{folder}/Node.js", "var TestSignal = {sampleRate:44100, "
                       f"data:[Signal.silence({length})]}};")
        args = ["process", "--input:fx/**/*.snex", "--agent"]
        self.cli(*args, "--output:shared.wav", fail=True)
        self.assertFalse((self.root / "shared.wav").exists())
        result = json.loads(self.cli(*args, "--output:default"))
        self.assertEqual(len(result["runs"]), 2)
        renders = list((self.root / "renders").glob("*.wav"))
        self.assertEqual(len(renders), 2)
        self.assertNotEqual(renders[0].stat().st_size, renders[1].stat().st_size)

    def test_compare_scenarios(self):
        self.cli("create", "--output:Node.snex")
        self.write("Node.js", '''var CommandLineConfig = {"default": {mode:"compare",
    scenarios:[{N:1},{N:2},{N:1}], backends:"jit,debug", tolerance:0}};
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var Listeners = {onFinish:function(result) { Test.expect(Preprocessors.N != 2, "middle failure"); }};''')
        args = ["launch", "--input:Node.snex", "--agent", "--time-report", "--no-output"]
        result = json.loads(self.cli(*args, fail=True))
        self.assertEqual([r["exitCode"] for r in result["scenarios"]], [0, 1, 0])
        self.assertEqual(sum(p["calls"] for p in result["profiles"] if p["errorMessage"] == "compilation"), 2)
        self.assertEqual(len(json.loads(self.cli(*args, "--fail-fast", fail=True))["scenarios"]), 2)
        self.assertEqual(len(json.loads(self.cli("launch", "--input:*.snex", "-MN=1", "--agent"))["runs"]), 1)

    def test_project_export(self):
        root = Path(__file__).resolve().parents[2]
        code = "int test(int x) { return x + AMOUNT; }\n"
        self.write("fx/Sub dir/Calc.snex", code)
        self.write("fx/Calc.snex", code)
        self.write("fx/Calc.js", 'var message = "hello";')
        self.write("fx/Calc.xml", 'Not a parameter file; must be ignored')
        build = self.root / "build output"
        opts = ["export", "--output:build output", "--name:Sweep", "--agent", "-DAMOUNT=7", f"--hise-path:{root}"]
        args = [*opts, "--input:fx/**/*.snex"]
        report = json.loads(self.cli(*args))
        self.assertEqual(report["inputs"], ["fx/Calc.snex", "fx/Sub dir/Calc.snex"])
        self.assertTrue(Path(report["buildScript"]).is_file())
        project = ET.parse(report["project"]).getroot()
        self.assertIn("SNEX_CLI_EMBEDDED=1", project.get("defines"))
        self.assertEqual({f.get("name") for f in project.iter("FILE") if f.get("compile") == "1"},
                         {"Main.cpp", "snex_objects.cpp"})
        for f in project.iter("FILE"):
            self.assertTrue((build / f.get("file")).is_file(), f.get("file"))
        registry = (build / "Source/EmbeddedData.h").read_text()
        self.assertIn("fx/Sub dir/Calc.snex", registry)
        self.assertNotIn("xml0[]", registry)
        self.assertIn("js0[]", registry)
        self.assertNotIn(str(self.root), registry)
        headers = list(build.glob("Source/Object_*.h"))
        self.assertEqual(len(headers), 2)
        for uri in report["inputs"]:
            self.assertEqual(sum(f'cd.getUri() != "{uri}"' in h.read_text() for h in headers), 1)
        cache = self.write("build output/Builds/cache", "keep")
        def snapshot():
            return {p: (p.stat().st_mtime_ns, p.read_bytes()) for p in build.rglob("*") if p.is_file()}
        before = snapshot()
        self.cli(*args)
        self.assertEqual(snapshot(), before)
        self.write("fx/Sub dir/Calc.snex", "#pragma snexclusive\n" + code)
        self.assertIn("#pragma snexclusive", self.cli(*args, fail=True))
        self.assertEqual(snapshot(), before)
        self.cli(*opts, "--input:fx/*.snex")
        self.assertEqual(sum(h.exists() for h in headers), 1)
        self.assertEqual(cache.read_text(), "keep")
        self.assertIn("No inputs matched", self.cli(*opts, "--input:fx/absent*.snex", fail=True))
        self.assertIn("Invalid project name", self.cli(*args, "--name:../oops", fail=True))
        self.assertIn("absolute", self.cli(*args, "--hise-path:.", fail=True))
        path = self.write("unrelated/Source/Main.cpp", "keep")
        self.assertIn("collision", self.cli(*opts, "--input:fx/Calc.snex", "--output:unrelated", fail=True))
        self.assertEqual(path.read_text(), "keep")
        self.assertFalse((path.parents[1] / "Sweep.jucer").exists())
        self.write("build output/Source/Main.cpp", "edited")
        self.assertIn("modified", self.cli(*opts, "--input:fx/Calc.snex", fail=True))

    def test_mixed_export(self):
        root = Path(__file__).resolve().parents[2]
        self.cli("create", "--output:Node.snex", "--wrap-node", "--js", "--parameters:Gain:1")
        self.cli("create", "--output:Plain.snex", "--js", "--parameters:Mix:0.5")
        plain = self.root / "Plain.snex"
        self.write(plain.name, plain.read_text().replace("#pragma snexclusive", ""))
        self.write("Calc.snex", "int test(int x) { return x; }")
        args = ["export", "--input:./Calc.snex,Node.snex,Plain.snex", "--output:mixed", f"--hise-path:{root}"]
        self.assertIn("--wrap-node", self.cli(*args, fail=True))
        report = json.loads(self.cli(*args, "--wrap-node:Node.snex", "--agent"))
        self.assertEqual(report["inputs"], ["./Calc.snex", "Node.snex", "Plain.snex"])
        folder = self.root / "mixed/Source"
        headers = [h.read_text() for h in folder.glob("Object_*.h")]
        self.assertEqual(len(headers), 3)
        self.assertEqual(sum("bindScriptnode(*this)" in h for h in headers), 2)
        self.assertEqual(sum("registerCallback<int, int>" in h for h in headers), 1)
        self.assertEqual(sum("Node<Voices> node" in h for h in headers), 1)
        self.assertEqual(sum('struct Parameters' in h for h in headers), 2)
        self.assertTrue(any('static constexpr int Gain = 0;' in h for h in headers))
        self.assertTrue(any('static constexpr int Mix = 0;' in h for h in headers))
        self.assertTrue(any('cd.getUri() != "./Calc.snex"' in h for h in headers))

    def test_export_script_with_standins(self):
        # Never launch a real build here. Exercise the generated script and CLI child process end to end.
        self.write("Raw.snex", "int test(int x) { return x; }")
        root = Path(__file__).resolve().parents[2]
        env = os.environ.copy()
        if os.name == "nt":
            stub = self.write("tool stub.cmd", '@echo off\necho MOCK %*\nif "%~1"=="--resave" echo edited > "%~2"\n'
                              'exit /b %MOCK_STATUS%\n')
        else:
            stub = self.write("tool stub.sh", '#!/bin/sh\necho MOCK "$@"\nif [ "$1" = --resave ]; then echo edited > "$2"; fi\n'
                              'exit "$MOCK_STATUS"\n')
            stub.chmod(0o755)
        env.update(SNEX_PROJUCER=str(stub), SNEX_MSBUILD=str(stub), SNEX_XCODEBUILD=str(stub))
        for status in (0, 7):
            env["MOCK_STATUS"] = str(status)
            result = subprocess.run([self.exe, "export", "--input:Raw.snex", "--output:build dir", "--build",
                                     "--build-config:Debug", "--agent", f"--hise-path:{root}"], cwd=self.root,
                                    env=env, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, status, result.stdout)
            data = json.loads(result.stdout)
            self.assertEqual(data["buildExitCode"], status)
            self.assertEqual(data["buildConfig"], "Debug")
            self.assertEqual(ET.parse(data["project"]).getroot().get("name"), "SnexRunner")
            self.assertIn("MOCK --resave", data["buildOutput"])
            if status == 0 and not sys.platform.startswith("linux"):
                self.assertIn("Debug", data["buildOutput"])
            self.assertTrue((self.root / "build dir/Source/snex_objects.cpp").is_file())
        if os.name == "nt":
            project = ET.parse(data["project"]).getroot()
            vs = next(e for e in project.find("EXPORTFORMATS") if e.tag.startswith("VS"))
            binary = self.write("build dir/" + vs.get("targetFolder") + "/x64/Debug/ConsoleApp/SnexRunner.exe", "ok")
            env.update(MOCK_STATUS="0", MOCK_EXE=str(binary))
            env["SNEX_MSBUILD"] = str(self.write("fail.cmd", '@echo off\necho broken > "%MOCK_EXE%"\n'
                                                'echo native diagnostics\nexit /b 9\n'))
            result = subprocess.run([self.exe, "export", "--input:Raw.snex", "--output:build dir", "--build",
                                     "--build-config:Debug", "--agent", f"--hise-path:{root}"], cwd=self.root,
                                    env=env, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 9, result.stdout)
            self.assertIn("native diagnostics", json.loads(result.stdout)["buildOutput"])
            self.assertEqual(binary.read_text(), "ok")

    def test_time_report(self):
        self.write("Calc.snex", "int test(int x) { return x + 1; }\n")
        run = ("run", "--input:Calc.snex", "--function:test", "--args:2")
        self.assertFalse(json.loads(self.cli(*run, "--agent")).get("profiles"))
        self.assertNotIn("[PROFILE]", self.cli(*run))
        self.assertIn("[PROFILE] total runtime:", self.cli(*run, "--time-report"))
        self.cli("create", "--output:Node.snex", "--js")
        for args in (run, ("compile", "--input:Calc.snex"), ("process", "--input:Node.snex")):
            with self.subTest(mode=args[0]):
                output = json.loads(self.cli(*args, "--time-report", "--agent"))
                if args[0] == "compile":
                    self.assertIn("formatVersion", output)
                self.assertFalse(any(m["errorType"] == "profile" for m in output.get("logs", [])))
                rows = output["profiles"]
                paths = {(*r["callstack"], r["errorMessage"]): r for r in rows}
                self.assertEqual(len(paths), len(rows))
                root = paths[("total runtime",)]
                self.assertAlmostEqual(root["percentage"], 100.0)
                self.assertTrue(any(p[:2] == ("total runtime", "compilation") and
                                    p[-1] == "frontend compilation" for p in paths))
                self.assertTrue(any(p[-1] == "native code generation" for p in paths))
                if args[0] == "process":
                    self.assertTrue(any(r["calls"] > 1 for r in rows))
                for path, row in paths.items():
                    self.assertEqual(row["errorType"], "profile")
                    self.assertEqual(row["sourceType"], "profiling")
                    self.assertGreaterEqual(row["calls"], 1)
                    self.assertGreaterEqual(row["selfTime"], 0)
                    if len(path) > 1:
                        self.assertIn(path[:-1], paths)
                    children = sum(r["duration"] for p, r in paths.items() if p[:-1] == path)
                    self.assertAlmostEqual(row["duration"], row["selfTime"] + children, places=5)
        failed = self.cli("compile", "--input:Missing.snex", "--time-report", fail=True)
        self.assertIn("[PROFILE] total runtime:", failed)

    def test_mir_function_indexes(self):
        # Root labels depend on resolved argument types, not parameter names or declaration order.
        types = ["ProcessDataDyn", "ProcessData<2>", "ProcessData<1>"]
        def labels(order):
            self.write("Roots.snex", "".join(f"void process({t}& data{i}) {{}}\n" for i, t in enumerate(order)))
            output = json.loads(self.cli("compile", "--input:Roots.snex", "--dump-mir", "--agent"))
            self.assertCountEqual([f["signature"] for f in output["functions"]], [f"void({t}*)" for t in types])
            return [line.split()[1] for line in output["mir"].splitlines() if line.strip().startswith("export process_")]

        original = labels(types)
        self.assertEqual(len(set(original)), 3)
        self.assertEqual(labels(reversed(types)), original[::-1])

        # Registration order differs from sorted label order. Repeated calls must reuse the first prototype.
        self.write("Calls.snex", "int z(int x) { return x * 2; }\n"
                   "int a(int x) { return z(x) + 1; }\nint test(int x) { return a(x) + z(x); }\n")
        output = json.loads(self.cli("compile", "--input:Calls.snex", "--time-report", "--agent"))
        profile = {(*r["callstack"], r["errorMessage"]): r["calls"] for r in output["profiles"]}
        traversals = [p for p in profile if p[-1] == "MIR tree traversal"]
        self.assertTrue(traversals)
        for path in traversals:
            self.assertEqual(profile[path + ("root function indexing",)], profile[path])
        for file, backend in [("Calls.snex", "jit"), ("Calls.snob", "snob")]:
            self.assertIn("Output: 13", self.cli("run", f"--input:{file}", f"--backend:{backend}",
                                                "--function:test", "--args:3"))

    def test_type_lookup(self):
        # Distinguish qualified records, a span alias, and a record shadowing the built-in ChannelData alias.
        self.write("Lookup.snex", '''#pragma snexclusive
namespace A { struct Item { int x = 4; }; }
namespace B { struct Item { int x = 7; }; }
struct ChannelData { int value = 2; };
using Bank = span<A::Item, 2>;
Bank items;
B::Item other;
ChannelData channel;
int test(int x) { return x + items[0].x + other.x + channel.value; }
''')
        for level in ("O1", "O3"):
            self.assertIn("Output: 16", self.cli("run", "--input:Lookup.snex", "--function:test", "--args:3",
                                                "--backend:jit", f"--optimizations:{level}"))

    def test_cpp_compatibility(self):
        run = ["run", "--input:Raw.snex", "--function:test", "--args:1"]
        for declaration, expression in [("int gain = 5;", "gain"),
                                        ("int gain() { return 5; }", "gain()"),
                                        ("span<int, 2> data = { 5 };", "data[0]")]:
            code = declaration + "\nstruct Helper { int get() { return " + expression + "; } };\n" \
                   "Helper h; int test(int x) { return x + h.get(); }"
            self.write("Raw.snex", code)
            self.assertIn("#pragma snexclusive", self.cli(*run, fail=True))
        for code in ("using namespace Foo;", "int gain = 5; static int test(int x) { return x + gain; }",
                     "int gain() { return 5; } static int test(int x) { return x + gain(); }"):
            self.write("Raw.snex", code)
            self.assertIn("#pragma snexclusive", self.cli(*run, fail=True), code)
        self.write("Raw.snex", '''static constexpr int offset = 1;
static int add(int x) { return x + offset; }
struct Helper { int gain = 4; int get() { return add(gain); } };
Helper h;
int test(int x) { return h.get() + x; }''')
        self.assertIn("Output: 6", self.cli(*run))
        code = "namespace A { struct Gain { int value = 5; }; }\nA::Gain g; int test(int x) { return g.value + x; }"
        self.write("Raw.snex", code)
        self.assertIn("#pragma snexclusive", self.cli("compile", "--input:Raw.snex", fail=True))
        self.write("Raw.snex", "#pragma snexclusive\n" + code)
        for backend in ("jit", "debug"):
            self.assertIn("Output: 6", self.cli(*run, "--backend:" + backend))
        self.cli("compile", "--input:Raw.snex")
        self.assertIn("Output: 6", self.cli("run", "--input:Raw.snob", *run[2:]))
        self.write("Raw.snex", "int gain = 5; int test(int x) { return x + gain; }")
        self.assertIn("Output: 6", self.cli(*run))

    def test_native_export(self):
        self.write("Proxy.js", '''var RuntimeCallables = [
    {signature:"int Probe.read(int)", callback:function(i) { return i; }},
    {signature:"double Probe.read(double)", callback:function(d) { return d; }},
    {signature:"void Probe.trace(int)", isDebugCall:true, callback:function(i) {}}
];''')
        self.write("Proxy.snex", '''struct Helper { int get(int x) { return Probe.read(x); } };
Helper h;
int test(int x) { Probe.trace(x); return h.get(x) + Probe.read(x); }''')
        args = ["run", "--input:Proxy.snex", "--function:test", "--args:1", "--dump-cpp", "--agent"]
        def dump(level):
            return json.loads(self.cli(*args, "--optimizations:" + level))["cpp"]
        debug = dump("O0")
        self.assertEqual(debug.count("SN_RUNTIME_DISPATCH_1("), 1)
        self.assertNotIn("double Probe.read", debug)
        self.assertIn("SN_RUNTIME_DISPATCH_VOID_1", debug)
        release = dump("O3")
        self.assertIn("SN_RUNTIME_NOOP_VOID_1(unused, trace, int, arg0)", release)
        self.assertIn("hasDebugCalls() const override { return false; }", release)
        self.assertIn("hasDebugCalls() const override { return true; }", debug)
        self.assertIn('buildIndexes({ "int Probe.read(int)" })', release)
        self.assertLess(release.index("SN_END_RUNTIME_CLASS"), release.index("struct Helper"))
        self.assertIn("RequiresRuntimeContext = true", release)
        self.write("Proxy.snex", "int test(int x) { Probe.trace(x); return x; }")
        self.assertIn("RequiresRuntimeContext = false", dump("O3"))
        self.write("Proxy.snex", "int test(int x) { return (int)Probe.read(2.0) + Probe.read(x); }")
        self.assertEqual(dump("O1").count("SN_RUNTIME_DISPATCH_1("), 2)
        self.write("Proxy.snex", '''#if CHOICE
int test(int x) { return x; }
#else
int test(int x) { return Probe.read(x); }
#endif''')
        cpp = json.loads(self.cli(*args, "-DCHOICE=1"))["cpp"]
        self.assertNotIn("Probe.read", cpp)
        self.assertNotIn("#if CHOICE", cpp)
        self.assertIn("RequiresRuntimeContext = false", cpp)

    def test_templates(self):
        for wrapped, verbose in [(False, False), (True, True), (True, False), (False, True)]:
            name = f"Template{int(wrapped)}{int(verbose)}"
            flags = ["--wrap-node"] if wrapped else []
            self.cli("create", f"--output:{name}.h", "--js", "--parameters:Level:0.25", *flags,
                     *(["--verbose"] if verbose else []))
            js = (self.root / (name + ".js")).read_text()
            source = (self.root / (name + ".h")).read_text()
            self.assertEqual("/*" in js or "//" in js, verbose)
            self.assertEqual("Callback definitions" in source, verbose)
            self.assertEqual("#pragma snexclusive" in source, not wrapped)
            self.assertIn('ID: "Level"', js)
            self.assertIn("// Level", source)
            process = ["process", f"--input:{name}.h", *flags]
            self.cli(*process)
            if not wrapped:
                self.assertIn("#pragma snexclusive", self.cli(*process, "--dump-cpp", fail=True))
                plain = source.replace("#pragma snexclusive", "")
                self.write(name + ".h", "namespace Scratch {}\n" + plain)
                self.assertIn("#pragma snexclusive", self.cli(*process, fail=True))
                self.write(name + ".h", plain)
            else:
                self.write(name + ".h", "namespace Helpers { struct Value { int x = 1; }; }\n" + source)
            cpp = json.loads(self.cli(*process, "--dump-cpp", "--agent"))["cpp"]
            self.assertNotIn("__internal_property", cpp)
            self.assertEqual("Adapter<NUM_POLYPHONIC_VOICES>" in cpp, wrapped)
            self.assertIn("template setParameter<0>" if wrapped else "setParameter0(value)", cpp)
            self.assertIn("RequiresRuntimeContext = false", cpp)
        self.cli("create", "--output:Empty.snex", "--js")
        self.assertIn("var ParameterEvents = [];", (self.root / "Empty.js").read_text())
        self.assertIn("parameterId", self.cli("--help", "--js"))
        empty = json.loads(self.cli("compile", "--input:Empty.snex", "--agent"))
        self.assertEqual(empty["preprocessors"], {})
        self.cli("create", "--output:Plain.h", "--wrap-node", "--verbose", "--js")
        self.cli("process", "--input:Plain.h", "--wrap-node")

    def test_parameter_contracts(self):
        self.cli('create', '--output:Filter.snex', '--wrap-node', '--parameters:Gain:1')
        source = self.root / 'Filter.snex'
        _, body = source.read_text().split('#endparameters')
        self.assertIn('P == Parameters::Gain', body)
        args = ['compile', '--input:Filter.snex', '--wrap-node']
        def block(rows, name='Filter'):
            return f'\n#parameters <{name}>\nexport {{ {rows} }};\n#endparameters\n'
        default = block('Gain[0 .. 10, Interval:2];')
        source.write_text(body + default)
        self.assertIn('Missing default value for parameter Gain', self.cli(*args))
        for text, expected in [
            (body + default + default, 'Duplicate #parameters'),
            (body + block('Gain[0 .. 1];', 'Missing'), 'No SNEX_NODE'),
            (body + block('Gain[0 .. 1, DefaultValue:2];'), 'default outside range'),
            (body + block('Gain[0 .. 1, Value:1];'), 'Value'),
            (body + block('NumParameters[0 .. 1];'), 'reserved'),
            (body + block('Gain[0 .. 1] => @other;'), 'Connections'),
            (body.replace('void setParameter(', 'void other(') + default, 'setParameter callback'),
            (body.replace('setParameter(double', 'setParameter(float') + default, 'setParameter callback'),
        ]:
            source.write_text(text)
            self.assertIn(expected, self.cli(*args, fail=True))
        source.write_text(body.replace('Parameters::Gain', '0'))
        self.assertIn('setParameter defined but no parameters declared', self.cli(*args))

    def test_multi_node_enum_reload(self):
        self.cli('create', '--output:MainNode.snex', '--wrap-node', '--parameters:Volume:0', '--channels:1')
        source = self.root / 'MainNode.snex'
        helper = '''#parameters <Trim>
export { Bypass[0 .. 1, DefaultValue:0]; InputGain[0 .. 1 $gain, ID:"Input Gain", DefaultValue:1]; };
#endparameters
template <int NV> struct Trim
{
    SNEX_NODE(Trim);
    float level = 0.0f;
    template <int P> void setParameter(double value)
    {
        if (P == Parameters::InputGain) level = (float)value;
    }
    void update(double value) { setParameter<Parameters::InputGain>(value); }
};
'''
        code = source.read_text().replace('SNEX_NODE(MainNode);', 'SNEX_NODE(MainNode);\nTrim<NV> trim;')
        code = code.replace('// Volume\n\t\t{', '// Volume\n\t\t{\n\t\t\ttrim.update(newValue);')
        self.assertIn('trim.update(newValue);', code)
        code = code.replace('void process(ProcessData<1>& pd)\n\t{',
                            'void process(ProcessData<1>& pd)\n\t{\n\t\tfor (auto& s : pd[0]) s = trim.level;')
        self.assertIn('s = trim.level;', code)
        source.write_text(helper + code)
        self.write('MainNode.js', '''var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var ParameterEvents = [{ID:"Volume", Timestamp:1, Value:0.25}];
var Listeners = {onFinish: function(result) {
    Test.expectEquals(result.channels[0].magnitude, 0.25, "Wrapped helper gain");
}};''')
        self.cli('compile', '--input:MainNode.snex', '--wrap-node', '--channels:1')
        source.unlink()
        args = ['--input:MainNode.snob', '--channels:1']
        info = json.loads(self.cli('validate', *args, '--agent'))
        self.assertEqual(info['formatVersion'], 10)
        self.assertEqual(info['parameterIds'], ['Volume'])
        self.assertEqual(info['parameterEnums'], {'Trim': ['Bypass', 'InputGain'], 'MainNode': ['Volume']})
        self.assertIn('1 tests passed', self.cli('process', *args))

    def test_replay_metadata(self):
        self.cli('create', '--output:Probe.h', '--parameters:Gain:0')
        self.write('Probe.js', '''var TestSignal = {sampleRate:48000, data:[Signal.silence(23)]};
var ParameterEvents = [{ID:"Gain", Timestamp:12, Value:0.5}, {ID:"Gain", Timestamp:5, Value:0.25},
                       {ID:"Gain", Timestamp:22, Value:0.75}];
var HiseEvents = [{Type:"NoteOn", Number:60, Channel:2, Value:96, Timestamp:9, TransposeAmount:-1},
                  {Type:"NoteOff", Number:60, Channel:2, Value:0, Timestamp:15}];''')
        args = ['process', '--input:Probe.h', '--block-size:16', '--export-metadata']
        self.assertIn('--output', self.cli(*args, fail=True))
        self.cli(*args, '--output:probe.wav')
        data = json.loads((self.root / 'probe.json').read_text())
        self.assertEqual([data[k] for k in ('SampleRate', 'BlockSize', 'NumChannels', 'NumSamples', 'EventRaster')],
                         [48000, 16, 1, 23, 8])
        self.assertEqual(data['ParameterEvents'], [{'ID': 'Gain', 'Timestamp': t, 'Value': v}
                                                   for t, v in [(8, 0.5), (8, 0.25), (16, 0.75)]])
        self.assertEqual(data['HiseEvents'], [
            {'Type': 'NoteOn', 'Number': 60, 'Channel': 2, 'Value': 96, 'Timestamp': 8, 'TransposeAmount': -1},
            {'Type': 'NoteOff', 'Number': 60, 'Channel': 2, 'Value': 0, 'Timestamp': 16, 'TransposeAmount': 0}])
        self.write('Probe.js', 'var TestSignal = {sampleRate:48000, data:[[2.5, -1.5]]};')
        self.cli(*args, '--output:empty.wav')
        data = json.loads((self.root / 'empty.json').read_text())
        self.assertEqual((data['ParameterEvents'], data['HiseEvents']), ([], []))
        audio = (self.root / 'empty.wav').read_bytes()
        self.assertEqual(struct.unpack_from('<ff', audio, audio.index(b'data') + 8), (2.5, -1.5))

    def test_parameter_ids(self):
        self.cli("create", "--output:Node.h", "--parameters:First:0,Second:0")
        self.assertFalse((self.root / 'Node.xml').exists())
        source = self.root / "Node.h"
        header, body = source.read_text().split('#endparameters')
        self.assertIn('#parameters', header)
        source.write_text('#parameters\nexport { Second[0 .. 1, DefaultValue:0]; '
                          'First[0 .. 1 $gain, DefaultValue:0]; };\n#endparameters' + body)
        code = source.read_text().replace("SNEX_NODE(Node);", "SNEX_NODE(Node);\ndouble level = 0.0;")
        code = code.replace("// Second", "level = newValue;")
        code = code.replace("void process(ProcessData<1>& pd)\n{",
                            "void process(ProcessData<1>& pd)\n{\nfor (auto& s : pd[0]) s = (float)level;")
        source.write_text(code)
        self.write("Node.js", '''var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var ParameterEvents = [{ID:"First", Timestamp:1, Value:0.25}];
var Listeners = {
    onParameterChange: function(id, value) { Test.expectEquals(id, "First", "ID"); },
    onFinish: function(result) { Test.expectEquals(result.channels[0].magnitude, 0.25, "Callback 1"); }
};''')
        self.assertIn("2 tests passed", self.cli("process", "--input:Node.h"))
        self.cli("compile", "--input:Node.h")
        info = json.loads(self.cli("validate", "--input:Node.snob", "--agent"))
        self.assertEqual(info["parameterIds"], ["Second", "First"])
        self.assertEqual(info['parameterUnits'], ['none', 'gain'])
        self.assertEqual(info['parameterEnums'], {'global': ['Second', 'First']})
        source.unlink()
        self.assertIn("2 tests passed", self.cli("process", "--input:Node.snob"))
        for field, expected in [('ID:"Third"', 'Available parameters: Second, First'),
                                ('Index:0', 'Replace Index'), ('ID:""', 'ID')]:
            self.write("Node.js", 'var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};\n'
                       'var ParameterEvents = [{' + field + ', Timestamp:0, Value:1}];')
            self.assertIn(expected, self.cli("process", "--input:Node.snob", fail=True))

    def test_snob_mixed_external_data(self):
        source = self.write("Slots.snex", '''SNEX_NODE(Slots);
static constexpr int NumTables = 2;
static constexpr int NumSliderPacks = 1;
static constexpr int NumAudioFiles = 1;
static constexpr int NumFilters = 1;
static constexpr int NumDisplayBuffers = 1;
int received = 0;
void prepare(PrepareSpecs ps) {}
void reset() {}
void setExternalData(const ExternalData& ed, int index)
{
    if (ed.dataType == 0 && index == 0) received += 1;
    if (ed.dataType == 0 && index == 1) received += 2;
    if (ed.dataType == 1 && index == 0 && ed.numSamples == 8)
    {
        block sliders;
        ed.referBlockTo(sliders, 0);
        if (sliders[ed.numSamples - 1] == 0.75f) received += 4;
    }
    if (ed.dataType == 2 && index == 0 && ed.numSamples == 17) received += 8;
    if (ed.dataType == 3 && index == 0) received += 16;
    if (ed.dataType == 4 && index == 0) received += 32;
}
void process(ProcessData<1>& pd) { for (auto& s : pd[0]) s = (float)received / 64.0f; }
void processFrame(span<float, 1>& frame) {}
''')
        self.cli("compile", "--input:Slots.snex")
        source.unlink()
        info = json.loads(self.cli("validate", "--input:Slots.snob", "--agent"))
        for name, count in [("Tables", 2), ("SliderPacks", 1), ("AudioFiles", 1),
                            ("Filters", 1), ("DisplayBuffers", 1)]:
            self.assertEqual(info["nodeProperties"]["Num" + name], count)
        self.write("Slots.js", '''var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var ExternalData = [
    {DataType:"Table", index:1}, {DataType:"Table", index:0},
    {DataType:"SliderPack", index:0, data:[[0, 0, 0, 0, 0, 0, 0, 0.75]]},
    {DataType:"AudioFile", index:0, data:[Signal.silence(17)]},
    {DataType:"Filter", index:0}, {DataType:"DisplayBuffer", index:0}
];
var Listeners = {onFinish: function(result) {
    Test.expectEquals(result.channels[0].magnitude, 63 / 64, "Mixed external data slots");
}};''')
        self.assertIn("1 tests passed", self.cli("process", "--input:Slots.snob"))

    def test_preprocessor_replacements(self):
        (self.root / "Macros.snex").write_text("""#define COUNT 3
#define SCALE(x) ((x) * COUNT)
#if 0
excluded \u00e9 \u266b text
#endif
int test(int x)
{
    // \u00e9 COUNT
    return SCALE(x) + COUNT /* \u266b */ + SCALE(2);
}
""", encoding="utf-8")
        self.assertIn("Output: 21", self.cli("run", "--input:Macros.snex", "--function:test", "--args:4",
                                            "--backend:jit"))

    def test_generic_chain_and_events_reload(self):
        fixtures = Path(__file__).resolve().parents[1] / 'snex_playground/test_files/regression'
        for name, argument, expected in [('chain_generic_channels', 12, 1221), ('event_message_holder', 60, 1)]:
            code = (fixtures / (name + '.h')).read_text(encoding='ascii')
            for marker in (['SNEX_NODE', 'DECLARE_NODE'] if name == 'chain_generic_channels' else ['SNEX_NODE']):
                source = self.write(name + '.snex', code.replace('SNEX_NODE', marker))
                self.cli('compile', '--input:' + source.name, '--optimizations:O3')
                source.unlink()
                output = self.cli('run', '--input:' + name + '.snob', '--function:main', f'--args:{argument}')
                self.assertRegex(output, rf'Output: {expected}\b')

    def test_snob_scalar_dispatch(self):
        source = self.write("Dispatch.snex", """int test() { return 12; }
int main(int x) { return test() + x; }
double mix(int x, float y, double z) { return (double)x + (double)y + z; }
void nothing(int x) {}
""")
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        self.cli("compile", "--input:Dispatch.snex")
        source.unlink()
        target = "--input:Dispatch.snob"
        info = json.loads(self.cli("validate", target, "--agent"))
        self.assertEqual(info["hash"], digest)
        self.assertEqual(info["formatVersion"], 10)
        self.assertIn("channel capacity mismatch", self.cli("validate", target, "--channels:1", fail=True))
        self.assertIn("Output: 12", self.cli("run", target, "--function:test"))
        self.assertIn("Output: 9", self.cli("run", target, "--function:main", "--args:-3"))
        self.assertIn("Output: 3.5", self.cli("run", target, "--function:mix", "--args:-2,1.5f,4.0"))
        self.cli("run", target, "--function:nothing", "--args:1")
        self.assertIn("argument amount mismatch", self.cli("run", target, "--function:mix", "--args:2,1.5f", fail=True))
        self.assertIn("Can't find function", self.cli("run", target, "--function:missing", fail=True))

    def test_snob_source_recompilation(self):
        cases = [
            ("Loop", "struct S { int v = 2; int add(int x) { v += x; return v; } }; S s; "
             "int test(int x) { int sum = 0; for (int i = 0; i < x; ++i) "
             "{ if (i == 2) continue; sum += s.add(i); } return sum; }", 4, 11),
            ("Large", "span<int, 20000> a = { 7 }; int test(int x) { return a[19999] + x; }", 5, 12),
            ("Peak", "#include <core>\ncore::peak peak; "
             "int test(int x) { span<float,2> frame = {0.25f,-0.75f}; "
             "peak.processFrame(frame); double value = 0.0; peak.handleModulation(value); "
             "return (int)(value * 100.0); }", 0, 75),
            ("Wrapped", "span<float,4> a = {1.f,2.f,3.f,4.f}; "
             "int test(int x) { index::wrapped<4,false> i(x); return (int)a[i]; }", 5, 2),
        ]
        for name, code, argument, expected in cases:
            with self.subTest(name=name):
                source = self.write(name + ".snex", code)
                self.cli("compile", f"--input:{source.name}", "--optimizations:O3")
                source.unlink()
                output = self.cli("run", f"--input:{name}.snob", "--function:test", f"--args:{argument}")
                self.assertIn(f"Output: {expected}", output)

    def test_snob_index_frames(self):
        # Equal padded strides must not merge different logical frame widths.
        source = self.write("Frames.snex", """using Coordinate = index::normalised<float,index::clamped<2,false>>;
index::lerp<Coordinate> idx;
span<span<float,3>,2> a = {{1.f,2.f,3.f},{5.f,6.f,7.f}};
span<span<float,4>,2> b = {{1.f,2.f,3.f,4.f},{5.f,6.f,7.f,8.f}};
float test(float x) { idx = x; return a[idx][2] + b[idx][3]; }
""")
        self.cli("compile", f"--input:{source.name}", "--optimizations:O3")
        source.unlink()
        self.assertIn("Output: 11", self.cli("run", "--input:Frames.snob", "--function:test", "--args:0.25f"))

    def test_snob_runtime_preprocessing(self):
        self.write("Runtime.snex", '''#define MODE RUNTIME_MODE
#define SIZE RUNTIME_MAX_BLOCKSIZE
int test(int x)
{
#if 0
    return RUNTIME_UNUSED;
#elif MODE == 1
    #if ENABLED
        return x + SIZE; // RUNTIME_NOT_A_DEPENDENCY
    #else
        return RUNTIME_EXCLUDED;
    #endif
#elif MODE == 2
    return x /* RUNTIME_IGNORED */ + 2;
#else
    return x - 1;
#endif
}
''')
        for mode, expected in [(1, 67), (2, 5), (3, 2)]:
            flags = ["-DENABLED=1", f"-DRUNTIME_MODE={mode}", "-DRUNTIME_MAX_BLOCKSIZE=64"]
            for backend in ["jit", "snob"]:
                self.assertIn(f"Output: {expected}", self.cli("run", "--input:Runtime.snex", "--function:test",
                                                          "--args:3", f"--backend:{backend}", *flags))
        self.assertIn("Output: 515", self.cli("run", "--input:Runtime.snex", "--function:test", "--args:3",
                                              "--backend:snob", "-DENABLED=1", "-DRUNTIME_MODE=1"))
        self.assertIn("RUNTIME_MODE", self.cli("compile", "--input:Runtime.snex", "-DENABLED=1", fail=True))
        report = json.loads(self.cli("compile", "--input:Runtime.snex", "--agent", "-DENABLED=1", "-DRUNTIME_MODE=1"))
        self.assertCountEqual(report["runtimePreprocessors"], ["RUNTIME_MODE", "RUNTIME_MAX_BLOCKSIZE"])
        (self.root / "Runtime.snex").unlink()
        for mode, expected in [(1, 131), (2, 5), (3, 2)]:
            self.assertIn(f"Output: {expected}", self.cli("run", "--input:Runtime.snob", "--function:test",
                                                       "--args:3", f"-DRUNTIME_MODE={mode}", "-DRUNTIME_MAX_BLOCKSIZE=128"))

    def test_snob_specialized_include(self):
        source = self.write("Conditional.snex", '''#if RUNTIME_SAMPLE_RATE > 48000
#include <core>
core::peak meter;
#endif
int test(int x)
{
#if RUNTIME_SAMPLE_RATE > 48000
    meter.reset();
    return x + 1;
#else
    return x;
#endif
}
''')
        info = json.loads(self.cli("compile", "--input:Conditional.snex", "--agent"))
        self.assertEqual(info["runtimePreprocessors"], ["RUNTIME_SAMPLE_RATE"])
        self.assertNotIn("core", info["includedLibraries"])
        source.unlink()
        for rate, expected in [(44100, 2), (96000, 3)]:
            self.assertIn(f"Output: {expected}", self.cli("run", "--input:Conditional.snob", "--function:test",
                                                       "--args:2", f"-DRUNTIME_SAMPLE_RATE={rate}"))

    def test_snob_stripped_debug_binding(self):
        source = self.write("NoDebug.snex", "int test(int x) { Probe.trace(x); return x; }\n")
        script = self.write("NoDebug.js", '''var RuntimeCallables = [{ signature:"void Probe.trace(int)",
    isDebugCall:1, realtimeSafe:0, callback:function(x) {} }];''')
        info = json.loads(self.cli("compile", "--input:NoDebug.snex", "--optimizations:O3", "--agent"))
        self.assertIn("Inlining", info["optimizations"])
        self.assertIn("NoDebugCalls", info["optimizations"])
        self.assertNotIn("AsmOptimisation", info["optimizations"])
        self.assertNotIn("AutoVectorisation", info["optimizations"])
        source.unlink()
        script.unlink()
        self.assertIn("Output: 2", self.cli("run", "--input:NoDebug.snob", "--function:test", "--args:2"))

    def test_snob_runtime_interface(self):
        self.write("Changed.snex", '''#if RUNTIME_MODE
int test(int x) { return x; }
#else
float test(float x) { return x; }
#endif
''')
        self.cli("compile", "--input:Changed.snex", "-DRUNTIME_MODE=1")
        (self.root / "Changed.snex").unlink()
        error = self.cli("run", "--input:Changed.snob", "--function:test", "--args:2", "-DRUNTIME_MODE=0", fail=True)
        self.assertIn("changed SNOB function: test", error)

        for declaration, message in [
            ("SNEX_NODE(Changed);\nstatic constexpr int NumTables = RUNTIME_MODE;", "external data slots"),
            ("static constexpr bool hasTail() { return RUNTIME_MODE; }", "changed hasTail"),
            ("static constexpr int getFixChannelAmount() { return RUNTIME_MODE; }", "changed getFixChannelAmount"),
            ("#if RUNTIME_MODE\nvoid setParameter1(double value) {}\n#endif", "changed SNOB function: setParameter1"),
        ]:
            with self.subTest(declaration=declaration):
                self.write("Changed.snex", declaration + "\nint test(int x) { return x; }\n")
                self.cli("compile", "--input:Changed.snex", "-DRUNTIME_MODE=1")
                error = self.cli("run", "--input:Changed.snob", "--function:test", "--args:2",
                                 "-DRUNTIME_MODE=0", fail=True)
                self.assertIn(message, error)

    def test_snob_prepared_payload(self):
        try:
            from train_snob_dictionary import current_dictionary, payload
        except ModuleNotFoundError as e:
            if e.name not in ("compression", "compression.zstd"):
                raise
            self.skipTest("Python 3.14 required for independent zstd inspection")
        import hashlib
        import struct
        self.write("Private.snex", '''// PrivateComment
#if 0
ExcludedSource
#endif
int privateGlobal = 4;
int test(int privateArg)
{
    int v0 = 7;
#if RUNTIME_MODE
    int privateResult = privateArg + privateGlobal;
    return privateResult + v0;
#else
    int alternativeResult = privateArg /* private note */ - v0;
    return alternativeResult;
#endif
}
''')
        info = json.loads(self.cli("compile", "--input:Private.snex", "--agent", "-DRUNTIME_MODE=1"))
        dictionary = current_dictionary()
        self.assertEqual(info["dictionaryId"], dictionary.dict_id)
        data = (self.root / "Private.snob").read_bytes()
        code = payload(data, dictionary).decode("utf-8")
        for name in ["PrivateComment", "ExcludedSource", "privateGlobal", "privateArg", "privateResult",
                     "private note", "alternativeResult"]:
            self.assertNotIn(name, code)
        self.assertIn("RUNTIME_MODE", code)
        (self.root / "Private.snex").unlink()
        for mode, expected in [(1, 13), (0, -5)]:
            self.assertIn(f"Output: {expected}", self.cli("run", "--input:Private.snob", "--function:test",
                                                       "--args:2", f"-DRUNTIME_MODE={mode}"))
        # Alter the frame ID, recomputing the container checksum to exercise the dictionary check.
        damaged = bytearray(data)
        start = 52 + struct.unpack_from('<I', data, 8)[0]
        index = data.index(struct.pack('<I', dictionary.dict_id), start, start + 18)
        damaged[index] ^= 1
        damaged[20:52] = hashlib.sha256(damaged[52:]).digest()
        (self.root / "Wrong.snob").write_bytes(damaged)
        self.assertIn("dictionary mismatch", self.cli("validate", "--input:Wrong.snob", fail=True))

    def test_definitions_and_snob(self):
        self.write("Calc.snex", '''int test(int x)
{
#if ENABLED
    return x + VALUE;
#else
    return x - VALUE;
#endif
}
''')
        self.write("Calc.js", '''Test.expectEquals(Preprocessors.SAMPLE, "a b.wav", "name");
Test.expectEquals(Preprocessors.VALUE, 12, "number");
Preprocessors.VALUE = 99;''')
        definitions = ["-DVALUE=12", "-DEPS=1e-5", "-DNEG=-2", "-MSAMPLE=a b.wav"]
        for backend in ["debug", "jit", "snob"]:
            for enabled, expected in [("-DENABLED", 14), ("-DENABLED=0", -10)]:
                out = self.cli("run", "--input:Calc.snex", "--function:test", "--args:2",
                               f"--backend:{backend}", enabled, *definitions)
                self.assertIn(f"Output: {expected}", out)
        self.cli("compile", "--input:Calc.snex", "-DENABLED", *definitions)
        info = json.loads(self.cli("validate", "--input:Calc.snob", "--agent"))
        self.assertEqual(info["formatVersion"], 10)
        self.assertEqual(info["parameterIds"], [])
        self.assertEqual(info['parameterEnums'], {})
        self.assertEqual(info["abiVersion"], 1)
        self.assertEqual(info["preprocessors"], {"ENABLED": 1, "VALUE": 12, "EPS": 1e-5, "NEG": -2})
        self.assertIn("Output: 14", self.cli("run", "--input:Calc.snob", "--function:test", "--args:2",
                                             "-DENABLED=0", *definitions))
        data = (self.root / "Calc.snob").read_bytes()
        for broken in [data[:4] + b'\x06' + data[5:], data[:-1], data[:-1] + bytes([data[-1] ^ 1])]:
            (self.root / "bad.snob").write_bytes(broken)
            self.cli("validate", "--input:bad.snob", fail=True)

    def test_conditional_callable_and_decoupled_js(self):
        self.write("src/Call.snex", '''int test(int x)
{
#if ENABLED
    return Probe.echo(x);
#else
    return x;
#endif
}
''')
        self.write("fixtures.js", '''var CommandLineConfig = {
    "default": {"mode":"compile", "input":"src/Call.snex", "preprocessors":{"ENABLED":1}},
    "call": {"mode":"run", "input":"src/Call.snex", "function":"test", "args":"5"}
};
var RuntimeCallables = [{ signature:"int Probe.echo(int)", isDebugCall:0, realtimeSafe:0,
    callback:function(x) { return x + 3; } }];''')
        report = json.loads(self.cli("launch", "--input:fixtures.js", "--agent"))
        self.assertEqual(report["preprocessors"], {"ENABLED": 1})
        for enabled, expected in [(0, 5), (1, 8)]:
            args = ["launch", "--input:src/Call.snex", "--js:fixtures.js", "--config:call", f"-DENABLED={enabled}"]
            for backend in ["jit", "snob"]:
                self.assertIn(f"Output: {expected}", self.cli(*args, f"--backend:{backend}"))

    def test_invalid_definitions(self):
        for args in [("-DVALUE=bad",), ("-DVALUE=1+2",), ("-DVALUE=nan",), ("-DVALUE=1e9999",),
                     ("-DVALUE=",), ("-D1X=2",), ("-DX", "-DX"), ("-MX", "-DX"), ("-MX=1", "-MX=2")]:
            output = self.cli("compile", "--input:missing.snex", *args, fail=True)
            self.assertNotIn("does not exist", output)

    def test_discovery_and_overrides(self):
        self.cli("create", "--output:Node.h")
        self.write("Node.js", '''var CommandLineConfig = {
    "default": {"mode":"process", "profile":false, "seed":0, "metadata":{"SAMPLE":"absent.wav"}},
    "missing": {"mode":"process", "input":"nothing.snex"},
    "recurse": {"mode":"launch"},
    "bad": {"mode":"process", "profile":"false"},
    "unknown": {"mode":"process", "oops":true},
    "invalid": {"mode":"process", "preprocessors":{"X":"text"}}
};
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var ExternalData = [{DataType:"AudioFile", index:0, file:Preprocessors.SAMPLE}];
Test.expectEquals(Preprocessors.SAMPLE, "real file.wav", "CLI override");''')
        config = json.loads(self.cli("launch", "--input:Node.js", "--list-configs"))
        self.assertIs(config["default"]["profile"], False)
        self.assertEqual(config["default"]["seed"], 0)
        with wave.open(str(self.root / "real file.wav"), "wb") as audio:
            audio.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
            audio.writeframes(bytes(128))
        for entry in ["Node.js", "Node.h"]:
            out = self.cli("launch", f"--input:{entry}", "-MSAMPLE=real file.wav", "--backend:interpreter")
            self.assertIn("64 samples", out)
        for name in ["absent", "bad", "recurse", "unknown", "invalid"]:
            self.cli("launch", "--input:Node.js", f"--config:{name}", fail=True)

    def test_launch_scenarios(self):
        self.cli("create", "--output:Node.snex")
        source = self.root / "Node.snex"
        code = source.read_text().replace("SNEX_NODE(Node);", "SNEX_NODE(Node);\nint counter = 2;")
        code = code.replace("void process(ProcessData<1>& pd)\n{",
                            "void process(ProcessData<1>& pd)\n{\n++counter;\n"
                            "for (auto& s : pd[0]) s = (float)counter * 0.125f;")
        source.write_text(code)
        self.write("Node.js", '''var runs = [{CASE:0}, {CASE:1}, {CASE:0}];
if (Preprocessors.QUICK == 1) runs = [{CASE:0}, {CASE:1}];
var CommandLineConfig = {"default": {mode:"process", scenarios:runs, metadata:{CASE:99, LEVEL:7}}};
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var Listeners = {onFinish:function(result) {
    Test.expectEquals(result.channels[0].magnitude, 0.375, "fresh globals");
    Test.expectEquals(Preprocessors.LEVEL, 4, "override");
    Test.expect(Preprocessors.CASE < 2, "scenario overrides default");
    Test.expect(Preprocessors.CASE != Preprocessors.FAIL, "middle failure");
}};''')
        self.cli("compile", "--input:Node.snex")
        for file, backend in [("Node.snex", "jit"), ("Node.snex", "debug"), ("Node.snob", "snob")]:
            args = ["launch", "--input:" + file, "--backend:" + backend, "-MLEVEL=4", "-MFAIL=9"]
            report = json.loads(self.cli(*args, "--time-report", "--agent"))
            self.assertEqual([s["exitCode"] for s in report["scenarios"]], [0, 0, 0])
            self.assertEqual([p["calls"] for p in report["profiles"] if p["errorMessage"] == "compilation"], [1])
        args = ["launch", "--input:Node.snex", "-MLEVEL=4"]
        config = json.loads(self.cli(*args, "--list-configs", "-MQUICK=1"))
        self.assertEqual(len(config["default"]["scenarios"]), 2)
        for extra, count in [([], 3), (["--fail-fast"], 2)]:
            out = self.cli(*args, "-MFAIL=1", *extra, fail=True)
            self.assertIn("Failed ", out)
            self.assertEqual(out.count("Processing "), count)
        for opt in ["--trace:shared.csv", "--output:shared.wav", "-DCASE=3"]:
            self.cli(*args, opt, fail=True)
        self.assertFalse((self.root / "shared.wav").exists())
        self.assertFalse((self.root / "shared.csv").exists())

    def test_scenario_callbacks_and_files(self):
        self.cli("create", "--output:Node.snex")
        source = self.root / "Node.snex"
        code = '#include <core>\ncore::peak peak;\n' + source.read_text()
        code = code.replace("void process(ProcessData<1>& pd)\n{",
                            "void process(ProcessData<1>& pd)\n{\n"
                            "span<float, 2> frame = {0.25f, -0.75f}; peak.processFrame(frame);\n"
                            "double level = 0.0; peak.handleModulation(level);\n"
                            "for (auto& s : pd[0]) s *= (float)(level * Probe.gain());")
        source.write_text(code)
        for name, value in [("a", 4096), ("b", 8192)]:
            with wave.open(str(self.root / (name + ".wav")), "wb") as audio:
                audio.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
                audio.writeframes(value.to_bytes(2, "little") * 64)
        self.write("Node.js", '''var CommandLineConfig = {"default": {mode:"process", scenarios:[
    {GAIN:1, FILE:"a.wav"}, {GAIN:2, FILE:"b.wav"}, {GAIN:1, FILE:"a.wav"}]}};
var TestSignal = {file:Preprocessors.FILE};
var RuntimeCallables = [{signature:"double Probe.gain()", realtimeSafe:true,
    callback:function() { return Preprocessors.GAIN; }}];''')
        self.cli("compile", "--input:Node.snex", "-MFILE=a.wav", "-MGAIN=1")
        for ext in ("snex", "snob"):
            self.cli("launch", "--input:Node." + ext, "--output:" + ext + "-{scenario}.wav")
        for i, (name, value) in enumerate([("a", 1), ("b", 2), ("a", 1)]):
            self.cli("process", "--input:Node.snex", "-MFILE=" + name + ".wav", "-MGAIN=" + str(value),
                     f"--output:single-{i}.wav")
            for ext in ("snex", "snob"):
                self.assertEqual((self.root / f"single-{i}.wav").read_bytes(),
                                 (self.root / f"{ext}-{i}.wav").read_bytes())
        self.assertNotEqual((self.root / "snex-0.wav").read_bytes(), (self.root / "snex-1.wav").read_bytes())

    def test_scenario_batch_and_callback_contract(self):
        for name in ("One", "Two"):
            self.cli("create", "--output:" + name + ".snex")
        self.write("fixtures/batch.js", '''var CommandLineConfig = {"default":{mode:"process",
    input:["../One.snex", "../Two.snex"], scenarios:[{N:0},{N:1},{N:0}]}};
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var RuntimeCallables = [{signature:Preprocessors.N == 1 ? "int Probe.get(int)" : "int Probe.get()",
    callback:function(x) { return 1; }}];''')
        args = ["launch", "--input:fixtures/batch.js", "--agent", "--time-report"]
        def reports(*extra):
            result = subprocess.run([self.exe, *args, *extra], cwd=self.root, capture_output=True, timeout=30)
            self.assertEqual(result.returncode, 1, result.stderr)
            return json.loads(result.stdout)["runs"]
        runs = reports()
        self.assertEqual([Path(r["input"]).stem for r in runs], ["One", "Two"])
        for run in runs:
            self.assertEqual([s["exitCode"] for s in run["scenarios"]], [0, 1, 0])
            self.assertIn("changed runtime callable", str(run["scenarios"][1]["errors"]))
            self.assertEqual([r["calls"] for r in run["profiles"] if r["errorMessage"] == "compilation"], [1])
        short = reports("--fail-fast")
        self.assertEqual(len(short), 1)
        self.assertEqual(len(short[0]["scenarios"]), 2)

    def test_explicit_metadata_and_resource_paths(self):
        self.cli("create", "--output:Node.snex", "--js")
        args = ("process", "--input:Node.snex")
        self.assertIn("Missing Javascript metadata", self.cli(*args, "--js:missing.js", fail=True))
        self.write("fixtures/Override.js", 'var TestSignal = {file:"tone.wav"};')
        with wave.open(str(self.root / "fixtures/tone.wav"), "wb") as audio:
            audio.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
            audio.writeframes(bytes(128))
        self.assertIn("numSamples: 64", self.cli(*args, "--js:fixtures/Override.js"))
        (self.root / "fixtures/tone.wav").unlink()
        self.cli(*args, "--js:fixtures/Override.js", fail=True)

    def test_invalid_scenarios(self):
        for value in ("[]", "{}", "[1]", "[{A:[1]}]", "[{A:{}}]", '[{"invalid-key":2}]'):
            self.write("Broken.js", 'var CommandLineConfig = {"default":{mode:"process",scenarios:' + value + '}};')
            out = self.cli("launch", "--input:Broken.js", fail=True)
            self.assertIn("scenario", out)
            self.assertNotIn("Missing input", out)

    def test_batch_source_parameters(self):
        for name in ["One", "Two"]:
            self.cli("create", f"--output:{name}.snex", "--parameters:Gain:0.25")
        self.write("fixtures/batch.js", '''var CommandLineConfig = {
    "default": {"mode":"process", "input":["../One.snex", "../Two.snex"]}
};
var TestSignal = {sampleRate:44100, data:[Signal.silence(32)]};
var ParameterEvents = [{ID:"Gain", Timestamp:1, Value:0.25}];
var Listeners = {onParameterChange: function(id, value) { Test.expectEquals(id, "Gain", "ID"); }};''')
        args = ["launch", "--input:fixtures/batch.js"]
        self.assertIn("2 passed, 0 failed", self.cli(*args))
        source = self.root / 'Two.snex'
        source.write_text(source.read_text().replace('Gain[', 'Mix['))
        out = self.cli(*args, fail=True)
        self.assertIn("Available parameters: Mix", out)
        self.assertIn("1 passed, 1 failed", out)

    def test_batch(self):
        self.write("fixtures/src/a.snex", "int test(int n) { return n + VALUE; }\n")
        self.write("fixtures/src/b.snex", "int test(int n) { return n - VALUE; }\n")
        self.write("fixtures/tests.js", '''var CommandLineConfig = {
    "default": {"mode":"run", "input":["src/a.snex", "src/b.snex"], "function":"test", "args":"5",
                "preprocessors":{"VALUE":1}, "profile":true},
    "partial": {"mode":"run", "input":["src/a.snex", "src/b.snex"], "function":"test", "args":"3"},
    "collision": {"mode":"compile", "input":["src/a.snex", "src/b.snex"], "output":"shared.snob"}
};''')
        args = ["launch", "--cwd:fixtures", "--input:tests.js"]
        out = self.cli(*args, "--args:10", "-DVALUE=4")
        self.assertLess(out.index("Output: 14"), out.index("Output: 6"))
        self.assertIn("2 passed, 0 failed", out)
        reports = json.loads(self.cli(*args, "--agent"))["runs"]
        self.assertEqual([r["exitCode"] for r in reports], [0, 0])
        self.assertIn("overwrite", self.cli(*args, "--config:collision", fail=True))
        self.assertFalse((self.root / "fixtures/shared.snob").exists())
        self.write("fixtures/src/a.snex", "int test(int n) { return unknown_symbol; }\n")
        out = self.cli(*args, "--config:partial", "-DVALUE=2", fail=True)
        self.assertIn("Output: 1", out)
        self.assertIn("1 passed, 1 failed", out)


if __name__ == "__main__":
    unittest.main()
