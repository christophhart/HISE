"""Generate a mixed SnexRunner fixture. --build opts into the maintainer's native Debug smoke test."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

from buildandtest import debug_build


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True, help="Dedicated project directory, retained after testing")
    parser.add_argument("--build", action="store_true", help="Build and run the native Debug project")
    args = parser.parse_args()
    compiler = debug_build()[1]
    output = args.output.resolve()
    root = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory(prefix="SNEX source ") as tmp:
        sources = Path(tmp)
        for folder, offset in (("one", 1), ("two", 2)):
            (sources / folder).mkdir()
            (sources / folder / "Calc.snex").write_text(
                "struct Helper { int get(int x) { return Probe.echo(x); } };\n"
                "Helper helper;\n"
                f"int test(int x) {{ return helper.get(x) + OFFSET + {offset}; }}\n", encoding="ascii")
            (sources / folder / "Calc.js").write_text(
                'var RuntimeCallables = [{signature:"int Probe.echo(int)", callback:function(x){return x;}}];',
                encoding="ascii")
        subprocess.run([compiler, "create", "--output:Node.snex", "--js", "--parameters:Gain:1", "--wrap-node"],
                       cwd=tmp, check=True)
        command = [compiler, "export", "--input:**/*.snex", "--wrap-node:Node.snex", "-DOFFSET=4",
                   "--optimizations:O0", f"--output:{output}", f"--hise-path:{root}", "--build-config:Debug"]
        if args.build:
            command.append("--build")
        subprocess.run(command, cwd=tmp, check=True)

    # The source tree no longer exists. Check the registry and the factory independently on each backend.
    if not args.build:
        print(f"Generated {output}. Pass --build to run the native smoke test.")
        return
    if sys.platform == "win32":
        formats = ET.parse(output / "SnexRunner.jucer").getroot().find("EXPORTFORMATS")
        vs = next(e for e in formats if e.tag.startswith("VS"))
        runner = output / vs.get("targetFolder") / "x64/Debug/ConsoleApp/SnexRunner.exe"
    else:
        runner = output / "Builds/MacOSX/build/Debug/SnexRunner"
    for backend in ("cpp", "jit", "debug"):
        for folder, expected in (("one", 8), ("two", 9)):
            result = subprocess.run([runner, "run", f"--input:{folder}/Calc.snex", f"--backend:{backend}",
                                     "--function:test", "--args:3", "--agent"], cwd=output, stdout=subprocess.PIPE,
                                    check=True, timeout=60)
            logs = json.loads(result.stdout)["logs"]
            if not any(item["errorMessage"] == f"Output: {expected}" for item in logs):
                raise RuntimeError(f"{backend} {folder}: unexpected result: {logs}")
        subprocess.run([runner, "process", "--input:Node.snex", f"--backend:{backend}"],
                       cwd=output, check=True, timeout=60)
    print(f"Native, JIT and interpreter smoke tests passed: {runner}")


if __name__ == "__main__":
    main()
