"""Generate a mixed SnexRunner fixture. --build opts into the maintainer's native Debug smoke test."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

from buildandtest import debug_build


def debug_runner(output):
    if sys.platform == "win32":
        formats = ET.parse(output / "SnexRunner.jucer").getroot().find("EXPORTFORMATS")
        vs = next(e for e in formats if e.tag.startswith("VS"))
        return output / vs.get("targetFolder") / "x64/Debug/ConsoleApp/SnexRunner.exe"
    return output / "Builds/MacOSX/build/Debug/SnexRunner"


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
        with (sources / "Node.js").open("a", encoding="ascii") as script:
            script.write('\nvar CommandLineConfig = {sweep:{mode:"compare", backends:"jit,cpp,debug", '
                         'scenarios:[{CASE:1},{CASE:2},{CASE:1}]}};\n')
        command = [compiler, "export", "--input:**/*.snex", "--wrap-node:Node.snex", "-DOFFSET=4",
                   "--optimizations:O0", f"--output:{output}", f"--hise-path:{root}", "--build-config:Debug"]
        if args.build:
            command.append("--build")
        subprocess.run(command, cwd=tmp, check=True)

    # The source tree no longer exists. Check the registry and the factory independently on each backend.
    if not args.build:
        print(f"Generated {output}. Pass --build to run the native smoke test.")
        return
    runner = debug_runner(output)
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
    def agent(*tokens, fail=False):
        result = subprocess.run([runner, *tokens, "--agent"], cwd=output, stdout=subprocess.PIPE, timeout=90)
        if result.returncode != int(fail):
            raise RuntimeError(f"{tokens}: unexpected exit {result.returncode}: {result.stdout!r}")
        return json.loads(result.stdout)

    registry = agent("list")
    raw = ["one/Calc.snex", "two/Calc.snex"]
    if sorted(registry["inputs"]) != ["Node.snex", *raw] or set(registry["backends"]) != {"jit", "cpp", "debug"}:
        raise RuntimeError(f"Unexpected registry: {registry}")
    compare = ["compare", "--function:test", "--args:3", "--tolerance:0"]
    runs = agent(*compare, "--input:**/Calc.snex")["runs"]
    if [r["input"] for r in runs] != raw or any([b["backend"] for b in r["backends"]] != ["jit", "cpp"] for r in runs):
        raise RuntimeError(f"Unexpected wildcard comparison: {runs}")
    changed = agent(*compare, "--input:one/Calc.snex", "-DOFFSET=5", fail=True)["backends"]
    if [b["definitions"]["OFFSET"] for b in changed] != [5, 4] or changed[1]["maxError"] != 1:
        raise RuntimeError(f"Native definition override was not isolated: {changed}")
    sweep = agent("launch", "--input:Node.snex", "--config:sweep", "--profile", "--time-report", "--no-output")
    calls = lambda name: sum(p["calls"] for p in sweep["profiles"] if p["errorMessage"] == name)
    if calls("compilation") != 2 or calls("binding native instance") != 3:
        raise RuntimeError(f"Expected two compilations and three native instances: {sweep['profiles']}")
    if len(sweep["scenarios"]) != 3 or any(len(s["backends"]) != 3 for s in sweep["scenarios"]):
        raise RuntimeError(f"Incomplete audio sweep: {sweep}")
    print(f"Native, JIT and interpreter smoke tests and comparisons passed: {runner}")


if __name__ == "__main__":
    main()
