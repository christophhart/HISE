"""Capture pre-change SNOB v10 fixtures once, or replay without compiling source."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import wave


HERE = Path(__file__).resolve().parent
CASES = ('Raw.snex', 'DriveVolume.snex', 'RuntimeTargets.xml', 'InstanceEcho.snex')
FRAMES = 2049
DRIVE = '''var TestSignal = {file:"input.wav"};
var ParameterEvents = [{ID:"Drive", Timestamp:641, Value:12}, {ID:"Volume", Timestamp:1280, Value:-12}];
var HiseEvents = [{Type:"NoteOn", Number:60, Value:96, Timestamp:1280},
                  {Type:"NoteOff", Number:60, Value:0, Timestamp:1537}];
'''
NETWORK = '''var TestSignal = {file:"input.wav"};
var pitch = [], extra = [], globalSignal = [];
for (var i = 0; i < 2049; i += 8) {
    pitch.push(1 + i / 8192);
    extra.push(i / 4096);
    globalSignal.push(1 - i / 4096);
}
var RuntimeTargets = {
    GlobalCables: {VolumeCable:0.25, Other:0.5},
    PitchModulation:pitch,
    ExtraModulators:[{index:0, signal:extra}],
    GlobalModulators:[{index:0, signal:globalSignal}]
};
var GlobalCableEvents = [{ID:"VolumeCable", Timestamp:512, Value:0.75},
                         {ID:"VolumeCable", Timestamp:1536, Value:0.5}];
var ParameterEvents = [{ID:"Amount", Timestamp:1024, Value:0.875}];
'''


def cli(folder, *args, reject=False):
    result = subprocess.run([compiler, *args], cwd=folder, capture_output=True, text=True, timeout=60)
    output = result.stdout + result.stderr
    if reject:
        if result.returncode <= 0 or 'Unsupported SNOB version' not in output:
            raise RuntimeError(f'Expected version rejection: {output}')
        return output
    if result.returncode:
        raise RuntimeError(f'{args}: {output}')
    return result.stdout.strip()


def save(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + '\n', encoding='ascii')


def inventory(root):
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.glob('*/*') if p.is_file()}


def render(folder, name, output, backend, *flags):
    cli(folder, 'process', '--input:' + name, '--backend:' + backend, '--block-size:64',
        '--output:' + output, *flags)
    return pcm(folder / output)


def pcm(path):
    with wave.open(str(path), 'rb') as audio:
        data = audio.readframes(FRAMES)
        if audio.getparams()[:4] != (2, 3, 48000, FRAMES) or len(data) != FRAMES * 6 or not any(data):
            raise ValueError(f'Invalid or silent render: {path}')
        return data


def run_raw(folder, name, *flags):
    args = json.loads((folder / 'args.json').read_text())
    results = []
    for x in args:
        report = json.loads(cli(folder, 'run', '--input:' + name, '--function:calculate',
                                '--args:' + str(x), '--agent', *flags))
        output, = [log['errorMessage'] for log in report['logs'] if log['errorMessage'].startswith('Output: ')]
        results.append(int(output.split(':')[1]))
    return results


def capture(root):
    root.mkdir(parents=True, exist_ok=False)
    for name in CASES:
        folder = root / Path(name).stem
        folder.mkdir()
        source = folder / name
        flags = ['--optimizations:O3']
        if name == 'Raw.snex':
            source.write_text('int bias = 7;\nint calculate(int x) { return x * 3 + bias; }\n')
            save(folder / 'args.json', [0, 5, 23])
            results = run_raw(folder, name, *flags)
            if results != [7, 22, 76]:
                raise ValueError(f'Unexpected source results: {results}')
            save(folder / 'expected.json', results)
        else:
            if source.suffix == '.snex':
                fixture = HERE / 'graph_tests/handwritten' / name
                shutil.copyfile(fixture, source)
                flags.append('--wrap-node')
                script = DRIVE if name == 'DriveVolume.snex' else fixture.with_suffix('.js').read_text()
            else:
                shutil.copyfile(HERE.parent / 'snex_playground/network_fixtures' / name, source)
                script = NETWORK
            source.with_suffix('.js').write_text(script)
            with wave.open(str(folder / 'input.wav'), 'wb') as audio:
                audio.setparams((2, 2, 48000, 0, 'NONE', ''))
                pattern = struct.pack('<8h', 8192, -16384, -4096, 1024, 0, 4096, 16384, -8192)
                audio.writeframes((pattern * (FRAMES // 4 + 1))[:FRAMES * 4])
            data = render(folder, name, 'jit.wav', 'jit', *flags)
            if source.suffix == '.xml':
                # Identical input frames must respond to both VolumeCable changes.
                if len({data[i*6:i*6+6] for i in (0, 512, 1536)}) != 3:
                    raise ValueError('Missing cable response')
                flags.append('--dump-source:generated.snex')
        cli(folder, 'compile', '--input:' + name, *flags)
        artifact = source.with_suffix('.snob')
        blob = artifact.read_bytes()
        metadata = inspect(folder, artifact.name)
        if blob[:6] != b'SNOB\x0a\x00' or metadata['formatVersion'] != 10:
            raise ValueError('Capture requires SNOB v10')
        save(folder / 'metadata.json', metadata)
        (folder / 'v9.snob').write_bytes(blob[:4] + struct.pack('<H', 9) + blob[6:])
        error = cli(folder, 'validate', '--input:v9.snob', '--agent', reject=True)
        (folder / 'rejection.txt').write_text(error)
    save(root / 'sha256.json', inventory(root))


def inspect(folder, name):
    return json.loads(cli(folder, 'validate', '--input:' + name, '--agent'))


def replay(root, retain=False, windows_m0=False):
    if inventory(root) != json.loads((root / 'sha256.json').read_text()):
        raise ValueError('Fixture inventory changed')
    for source in CASES:
        folder = root / Path(source).stem
        artifact = folder.name + '.snob'
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            for name in (artifact, 'v9.snob', 'args.json', 'input.wav', folder.name + '.js'):
                if (folder / name).exists():
                    shutil.copyfile(folder / name, work / name)
            if inspect(work, artifact) != json.loads((folder / 'metadata.json').read_text()):
                raise ValueError(f'{artifact}: metadata changed')
            cli(work, 'validate', '--input:v9.snob', '--agent', reject=True)
            if source == 'Raw.snex':
                actual = run_raw(work, artifact)
                if actual != json.loads((folder / 'expected.json').read_text()):
                    raise ValueError(f'Raw results changed: {actual}')
                print(artifact, actual)
            else:
                actual = render(work, artifact, 'snob.wav', 'snob')
                if windows_m0 and source == 'DriveVolume.snex':
                    # Confirm the exact independent Windows M0 result, not a per-sample tolerance.
                    digest = hashlib.sha256(actual).hexdigest()
                    if digest != '2319b575126c1903b1cefd01a583e2ce2e706ea688da6d88bb16902a8eeae85f':
                        raise ValueError(f'{artifact}: Windows M0 PCM mismatch: {digest}')
                    print(artifact, 'Windows M0 PCM SHA-256:', digest,
                          'archive match:', actual == pcm(folder / 'snob.wav'))
                    continue
                if actual != pcm(folder / 'jit.wav'):
                    raise ValueError(f'{artifact}: JIT PCM mismatch')
                if retain:
                    shutil.copyfile(work / 'snob.wav', folder / 'snob.wav')
                if actual != pcm(folder / 'snob.wav'):
                    raise ValueError(f'{artifact}: retained PCM mismatch')
                print(artifact, 'PCM SHA-256:', hashlib.sha256(actual).hexdigest())
    if retain:
        save(root / 'sha256.json', inventory(root))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['capture', 'replay'])
    parser.add_argument('root', type=Path)
    parser.add_argument('--compiler', type=Path)
    parser.add_argument('--windows-m0', action='store_true',
                        help='Replay against the independent Windows M0 PCM hash for DriveVolume only')
    args = parser.parse_args()
    if args.windows_m0 and args.action != 'replay':
        parser.error('--windows-m0 is only valid for replay')
    if args.compiler is None:
        from buildandtest import debug_build
        args.compiler = debug_build()[1]
    compiler = args.compiler.resolve()
    root = args.root.resolve()
    if args.action == 'capture':
        capture(root)
    replay(root, retain=args.action == 'capture', windows_m0=args.windows_m0)
