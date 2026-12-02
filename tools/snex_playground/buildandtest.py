import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(r"D:\Development\HISE modules")
PLAYGROUND_DIR = ROOT / "tools" / "snex_playground"
SOLUTION = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "snex_playground.sln"
EXE = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "x64" / "Debug" / "App" / "snex_playground.exe"
VSWHERE = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe")


def find_msbuild():
    if not VSWHERE.is_file():
        raise RuntimeError(f"Visual Studio Locator not found: {VSWHERE}")

    result = subprocess.run(
        [str(VSWHERE), "-latest", "-products", "*", "-requires", "Microsoft.Component.MSBuild", "-property", "installationPath"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0 or not result.stdout.strip():
        raise RuntimeError("vswhere could not locate a Visual Studio installation with MSBuild")

    msbuild = Path(result.stdout.strip()) / "MSBuild" / "Current" / "Bin" / "MSBuild.exe"
    if not msbuild.is_file():
        raise RuntimeError(f"MSBuild not found: {msbuild}")
    return msbuild


def report_build_failure(output):
    lines = output.splitlines()
    diagnostic = re.compile(r"\berror\b|: error", re.IGNORECASE)
    indices = [i for i, line in enumerate(lines) if diagnostic.search(line)]
    if indices:
        selected = set()
        for i in indices:
            selected.update(range(max(0, i - 1), min(len(lines), i + 2)))
        for i in sorted(selected):
            print(lines[i])
    else:
        print("Build failed. Last build output:")
        print("\n".join(lines[-30:]))


def report_test_failure(output):
    lines = output.splitlines()
    report_start = next((i for i, line in enumerate(lines) if "<<<" in line), None)
    if report_start is not None:
        report_end = next(
            (i for i in range(report_start, len(lines)) if ">>>" in lines[i]),
            len(lines) - 1,
        )
        starting_tests = [line for line in lines[:report_start] if "Starting test:" in line]
        if starting_tests:
            print(starting_tests[-1].strip())
        print("\n".join(lines[report_start:report_end + 1]))
        summary = re.compile(r"!!! Test|FAILED!!|Number of tests that passed|All tests completed", re.IGNORECASE)
        for line in lines[report_end + 1:]:
            if summary.search(line):
                print(line)
        return

    crash_lines = [i for i, line in enumerate(lines) if "Access violation" in line]
    if crash_lines:
        last_crash = crash_lines[-1]
        starting_tests = [
            line for line in lines[:last_crash]
            if "Starting test:" in line
        ]
        if starting_tests:
            print(starting_tests[-1].strip())

        print("Access violation and exception details:")
        start = next(
            (i for i in range(last_crash, len(lines)) if "ExceptionAddress:" in lines[i]),
            last_crash,
        )
        for line in lines[start:]:
            if line.strip() == "quit:":
                break
            if re.search(r"ExceptionAddress:|ExceptionCode:|Parameter\[|Attempt to read|RetAddr|snex_playground!|KERNEL32!|ntdll!", line):
                print(line.rstrip())
        return

    named_failures = [line.strip() for line in lines if "SNEX FAIL:" in line]
    if named_failures:
        for line in named_failures:
            print(line)
        return

    failure = re.compile(r"Expected:|Actual:|FAILED|!!! Test|jassert|Assertion|test.*failed", re.IGNORECASE)
    indices = [i for i, line in enumerate(lines) if failure.search(line)]
    if indices:
        last_failure = indices[0]
        starting_tests = [line for line in lines[:last_failure] if "Starting test:" in line]
        if starting_tests:
            print(starting_tests[-1].strip())

        selected = set()
        for i in indices:
            selected.update(range(max(0, i - 3), min(len(lines), i + 4)))
        for i in sorted(selected):
            print(lines[i])
        return

    print("cdb did not produce a recognized test failure or crash report.")
    print("Last debugger output:")
    print("\n".join(lines[-40:]))


def main():
    options = sys.argv[1:]
    build_only = "--build-only" in options
    use_cdb = "--no-cdb" not in options
    selections = [option for option in options if option.startswith("--test:") or option == "--parser"]
    backends = [option for option in options if option.startswith("--backend:")]
    invalid = [option for option in options if option not in ("--build-only", "--no-cdb")
               and option not in selections and option not in backends]

    if (invalid or len(selections) > 1 or len(backends) > 1
            or (backends and backends[0] not in ("--backend:JIT", "--backend:interpreter"))
            or (build_only and (not use_cdb or selections or backends))):
        print("Usage: buildandtest.py [--build-only | --no-cdb] "
              "[--test:test_files|parser|parser_core|diagnostics|integration|language | --parser] "
              "[--backend:JIT|interpreter]", file=sys.stderr)
        return 2

    if not SOLUTION.is_file():
        print(f"Solution not found: {SOLUTION}", file=sys.stderr)
        return 2
    if not EXE.is_file():
        print(f"Playground executable not found: {EXE}", file=sys.stderr)
        return 2

    if use_cdb and not build_only:
        cdb = shutil.which("cdb.exe") or shutil.which("cdb")
        if not cdb:
            print("cdb was not found on PATH", file=sys.stderr)
            return 2

    try:
        msbuild = find_msbuild()
    except RuntimeError as exc:
        print(str(exc), file=sys.stderr)
        return 2

    print("Compiling Debug/x64...", flush=True)
    build = subprocess.run(
        [str(msbuild), str(SOLUTION), "/m", "/nologo", "/v:q", "/p:Configuration=Debug", "/p:Platform=x64"],
        cwd=str(PLAYGROUND_DIR),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if build.returncode != 0:
        print("Debug build failed:")
        report_build_failure(build.stdout + "\n" + build.stderr)
        return build.returncode

    print("Compiled OK", flush=True)
    if build_only:
        return 0

    print("Running test suite...", flush=True)
    command = [str(EXE), "--unittest", *selections, *backends]
    if use_cdb:
        command = [cdb, "-c", 'sxe -c ".exr -1; .ecxr; kb 40; q" av; g', *command]

    try:
        test = subprocess.run(
            command,
            cwd=str(EXE.parent),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=900,
        )
    except subprocess.TimeoutExpired as exc:
        print("SNEX unit tests exceeded the 15-minute timeout.")
        partial_output = exc.stdout or ""
        if isinstance(partial_output, bytes):
            partial_output = partial_output.decode("utf-8", errors="replace")
        report_test_failure(partial_output)
        return 124

    output = test.stdout + "\n" + test.stderr
    failure = re.search(
        r"Access violation|ExceptionCode:\s*c0000005|JUCE Assertion failure|Leaked objects detected|"
        r"Expected:|Actual:|FAILED!!|!!! Test",
        output,
        re.IGNORECASE,
    )

    # cdb can exit with code 30 after the test process finishes successfully.
    normal_debugger_exit = (
        use_cdb and test.returncode in (30, 0x8007001E)
        and "All tests completed successfully" in output and not failure
    )

    if (test.returncode != 0 and not normal_debugger_exit) or failure:
        runner = "debugger exit code" if use_cdb else "exit code"
        location = " under cdb" if use_cdb else ""
        print(f"SNEX unit tests failed{location} ({runner} {test.returncode}):")
        report_test_failure(output)
        return test.returncode or 1

    print("Debug build succeeded. SNEX unit tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
