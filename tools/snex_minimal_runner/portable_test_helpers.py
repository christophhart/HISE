"""Shared helpers for portable fixture CLI/result checks."""

import math
import re
import subprocess
import sys
from pathlib import Path

DIRECTORY = Path(__file__).resolve().parent
PLAYGROUND = DIRECTORY.parent / "snex_playground"
sys.path.insert(0, str(PLAYGROUND))
from buildandtest import parse_portable_fixture, portable_executable
from test_runner import RUNNER


def execute(command, expected_returncode=0):
    result = subprocess.run(command, cwd=DIRECTORY, capture_output=True, text=True, timeout=120)
    output = result.stdout + result.stderr
    if (result.returncode != expected_returncode or "JUCE Assertion failure" in output
            or "Leaked objects detected" in output):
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
