"""Export once outside the measured processes, then compare independent SNOB loads."""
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
        rows = []
        for trial in range(5):
            output = subprocess.check_output([executable, '--benchmark-instances', artifact], cwd=folder, text=True)
            header, data = output.strip().splitlines()
            if not trial:
                print(header)
            print(data, flush=True)
            rows.append([float(value) for value in data.split()])
        print('median:', *(f'{median(col):.10g}' for col in zip(*rows)))


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve())
