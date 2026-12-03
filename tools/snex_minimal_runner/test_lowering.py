"""M1 shared-lowerer parity. Only trusted, locally generated snapshots are replayed."""

import math
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

DIRECTORY = Path(__file__).resolve().parent
PLAYGROUND = DIRECTORY.parent / "snex_playground"
sys.path.insert(0, str(PLAYGROUND))
from buildandtest import parse_portable_fixture, portable_executable
from test_runner import RUNNER

EXPECTED_REJECTIONS = {
    "basic/return_complex_type.h": "Unsupported portable MIR function signature: getData",
    "vop/vop8.h": "Unsupported portable MIR function signature: tick1",
}


def execute(command):
    result = subprocess.run(command, cwd=DIRECTORY, capture_output=True, text=True, timeout=120)
    output = result.stdout + result.stderr
    if result.returncode or "JUCE Assertion failure" in output or "Leaked objects detected" in output:
        raise RuntimeError(output.strip() or f"Exit code {result.returncode}")
    return output


def check_result(output, spec):
    match = re.search(r"(?m)^Result:\s*(.*?)\s*$", output)
    if match is None:
        raise RuntimeError("No scalar result: " + output)
    actual = match[1].rstrip("fF")
    if spec["ret"] == "int":
        passed = re.fullmatch(r"[+-]?\d+", actual) and int(actual) == int(spec["expected"])
    else:
        value = float(actual)
        tolerance = 1e-4 if spec["ret"] == "float" else 1e-8
        passed = math.isfinite(value) and math.isclose(
            value, float(spec["expected"]), rel_tol=tolerance, abs_tol=tolerance,
        )
    if not passed:
        raise RuntimeError(f"Expected {spec['expected']}, got {actual}")


def main():
    exporter = portable_executable(None)
    if exporter is None or not exporter.is_file() or not RUNNER.is_file():
        print("Build the full playground and minimal runner first", file=sys.stderr)
        return 2
    origin = "mac" if sys.platform == "darwin" else "win"
    output_dir = DIRECTORY / "m1_parity" / origin
    output_dir.mkdir(parents=True, exist_ok=True)
    skips = Counter()
    failures = []
    passed = unchanged = 0
    for source in sorted((PLAYGROUND / "test_files").rglob("*.h")):
        relative = source.relative_to(PLAYGROUND / "test_files")
        spec, reason = parse_portable_fixture(source)
        if reason:
            skips[reason] += 1
            continue
        baseline = source.with_name(source.stem + "_" + origin + ".snob")
        artifact = (output_dir / relative).with_suffix(".snob")
        snapshot = artifact.with_suffix(".m1")
        artifact.parent.mkdir(parents=True, exist_ok=True)
        # Never mistake an earlier successful snapshot for current output.
        artifact.unlink(missing_ok=True)
        snapshot.unlink(missing_ok=True)
        try:
            try:
                execute([str(exporter), "--compile", f"--input:{source}", f"--output:{artifact}",
                         f"--lowering-output:{snapshot}", "--O:NoDebugCalls"])
            except RuntimeError as error:
                expected_rejection = EXPECTED_REJECTIONS.get(relative.as_posix())
                if baseline.is_file() or expected_rejection is None or expected_rejection not in str(error):
                    raise
                # Only the two documented pre-M1 rejections can be skipped. Missing
                # artifacts or a different diagnostic must not turn a regression green.
                skips["baseline exporter rejection"] += 1
                print(f"SKIP {relative}: {error}")
                continue
            if baseline.is_file():
                if artifact.read_bytes() != baseline.read_bytes():
                    raise RuntimeError("v1 binary MIR differs from the pre-M1 producer artifact")
                unchanged += 1
            arguments = ["--run", f"--file:{artifact}", f"--entry:{spec['function']}", f"--args:{spec['args']}"]
            check_result(execute([str(exporter), *arguments]), spec)
            check_result(execute([str(RUNNER), *arguments]), spec)
            # This path lowers descriptors again in the minimal target, compares exact MIR
            # text with full output before scanning, then links/JITs and checks the result.
            check_result(execute([str(RUNNER), *arguments, f"--lowering-input:{snapshot}"]), spec)
            passed += 1
            print(f"PASS {relative}: full replay, minimal replay, shared lowering, exact MIR text")
        except (RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
            failures.append(f"{relative}: {error}")
    for reason, count in sorted(skips.items()):
        print(f"SKIP {count}: {reason}")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"M1 {origin}: {passed} passed, {unchanged} byte-identical v1 artifacts, "
          f"{sum(skips.values())} skipped, {len(failures)} failed")
    return 1 if failures or not passed else 0


if __name__ == "__main__":
    sys.exit(main())
