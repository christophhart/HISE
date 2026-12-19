"""Report median MIR traversal times for synthetic root functions in the Debug CLI."""

import json
from pathlib import Path
from statistics import median
import subprocess
import tempfile

from buildandtest import debug_build


def measure(exe, directory, count, statements):
    body = "x = x + 1; " * statements
    source = "".join(f"int f{i}(int x) {{ {body}return x + {i}; }}\n" for i in range(count))
    (directory / "Scale.snex").write_text(source, encoding="ascii")
    samples = []
    for _ in range(3):
        result = subprocess.run([exe, "run", "--input:Scale.snex", "--function:f0", "--args:2",
                                 "--backend:jit", "--time-report", "--agent"], cwd=directory,
                                stdout=subprocess.PIPE, check=True, timeout=120)
        rows = json.loads(result.stdout)["profiles"]
        samples.append(next(r["duration"] for r in rows if r["errorMessage"] == "MIR tree traversal"))
    return median(samples)


if __name__ == "__main__":
    compiler = debug_build()[1]
    with tempfile.TemporaryDirectory(prefix="SNEX MIR scaling ") as tmp:
        print("functions,extra_statements_per_function,median_traversal_ms")
        for n in (4, 8, 16, 32, 64, 128):
            for size in (0, 128 // n):
                print(f"{n},{size},{measure(compiler, Path(tmp), n, size):.3f}", flush=True)
