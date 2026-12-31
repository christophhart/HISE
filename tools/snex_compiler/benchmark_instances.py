"""Compare independent SNOB loads, explicit instantiation and automatic program reuse."""
import hashlib
from itertools import permutations
from pathlib import Path
import shutil
from statistics import median
import subprocess
import sys
import tempfile


def main(executable):
    fixture = Path(__file__).parent / 'graph_tests' / 'handwritten' / 'InstanceEcho.snex'
    with tempfile.TemporaryDirectory() as folder:
        source = Path(shutil.copy(fixture, folder))
        subprocess.run([executable, 'compile', '--input:' + source.name, '--wrap-node', '--optimizations:O3'],
                       cwd=folder, check=True)
        artifact = source.with_suffix('.snob')
        print('executable_bytes', executable.stat().st_size, 'snob_bytes', artifact.stat().st_size,
              'source_sha256', hashlib.sha256(source.read_bytes()).hexdigest())
        source.unlink()
        command = [executable, '--benchmark-instances']
        subprocess.run([*command, 'check', artifact], cwd=folder, check=True, timeout=60)
        modes = ('independent', 'explicit', 'automatic')
        rows = {mode: [] for mode in modes}
        for trial, order in enumerate(permutations(modes), 1):
            for mode in order:
                output = subprocess.check_output([*command, mode, artifact], cwd=folder, text=True, timeout=60)
                header, data = output.strip().splitlines()
                if trial == 1 and mode == modes[0]:
                    print('trial mode', header)
                print(trial, mode, data, flush=True)
                rows[mode].append([float(value) for value in data.split()])

        medians = {}
        for mode in modes:
            medians[mode] = dict(zip(header.split(), map(median, zip(*rows[mode]))))
            print('median:', mode, *(f'{v:.10g}' for v in medians[mode].values()))
        independent, explicit, hit = (medians[mode]['repeated_ms'] for mode in modes)
        print('Cold medians (ms):', *(f"{mode}={medians[mode]['cold_ms']:.6g}" for mode in modes))
        print(f'Repeated load / explicit instantiation: {independent / explicit:.2f}x')
        print(f'Repeated load / automatic hit: {independent / hit:.2f}x')
        print(f'Automatic hit / explicit instantiation: {hit / explicit:.2f}x')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve())
