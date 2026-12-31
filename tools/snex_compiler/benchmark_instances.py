"""Compare independent SNOB loads with explicit instances of one live program."""
import hashlib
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
        medians = {}
        for mode in ('independent', 'explicit'):
            rows = []
            for trial in range(5):
                output = subprocess.check_output([*command, mode, artifact], cwd=folder, text=True, timeout=60)
                header, data = output.strip().splitlines()
                if not trial:
                    print(mode, header)
                print(data, flush=True)
                rows.append([float(value) for value in data.split()])
            medians[mode] = dict(zip(header.split(), map(median, zip(*rows))))
            print('median:', *(f'{v:.10g}' for v in medians[mode].values()))
        ratio = medians['independent']['repeated_ms'] / medians['explicit']['repeated_ms']
        print(f'Repeated load / explicit instantiation: {ratio:.2f}x')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve())
