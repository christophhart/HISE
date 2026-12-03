import math
import re
import shutil
from collections import Counter
import subprocess
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PLAYGROUND_DIR = ROOT / "tools" / "snex_playground"
SOLUTION = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "snex_playground.sln"
EXE = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "x64" / "Debug" / "App" / "snex_playground.exe"
TEST_FILES = PLAYGROUND_DIR / "test_files"
VSWHERE = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe")
XCODE_PROJECT = PLAYGROUND_DIR / "Builds" / "MacOSX" / "snex_playground.xcodeproj"
MAC_BUILD_DIR = XCODE_PROJECT.parent / "build" / "Debug"
MAC_EXE = MAC_BUILD_DIR / "snex_playground.app" / "Contents" / "MacOS" / "snex_playground"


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

    print("No recognized test failure or crash report found.")
    print("Last test runner output:")
    print("\n".join(lines[-40:]))


NUMBER = re.compile(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?")
INTEGER = re.compile(r"[+-]?\d+")
SIMPLE_FIELDS = {"f", "ret", "args", "input", "output", "error", "filename"}


def parse_portable_fixture(path):
    source = path.read_text(encoding="utf-8-sig", errors="replace")
    match = re.search(r"\bBEGIN_TEST_DATA\b(.*?)\bEND_TEST_DATA\b", source, re.DOTALL)
    if match is None:
        return None, "no test metadata"

    fields = {}
    for line in match.group(1).splitlines():
        if not line.strip():
            continue
        key, separator, value = line.strip().partition(":")
        if not separator:
            return None, "malformed test metadata"
        fields[key.strip().lower()] = value.strip()

    extras = sorted(set(fields) - SIMPLE_FIELDS)
    if extras:
        return None, "unsupported metadata: " + ", ".join(extras)
    if any(field not in fields for field in ("f", "ret", "args", "input", "output", "error")):
        return None, "incomplete test metadata"
    if fields["error"].strip('"'):
        return None, "expected compilation error"
    if fields["f"] not in ("main", "test"):
        return None, "entry point is not main or test"
    if fields["ret"] not in ("int", "float", "double"):
        return None, "unsupported return type"

    types = fields["args"].split()
    values = fields["input"].split()
    if len(types) != len(values) or len(types) > 3 or any(t not in ("int", "float", "double") for t in types):
        return None, "unsupported argument signature"

    arguments = []
    for arg_type, value in zip(types, values):
        if arg_type == "int":
            if not INTEGER.fullmatch(value):
                return None, "non-integer input"
            arguments.append(value)
        else:
            if not NUMBER.fullmatch(value):
                return None, "non-numeric input"
            value = value.rstrip("fF")
            if "." not in value and "e" not in value.lower():
                value += ".0"
            arguments.append(value + ("f" if arg_type == "float" else ""))

    expected = fields["output"].rstrip("fF")
    if not NUMBER.fullmatch(fields["output"]):
        return None, "non-scalar expected result"
    if fields["ret"] == "int" and not INTEGER.fullmatch(expected):
        return None, "non-integer expected result"
    if fields["ret"] != "int" and not math.isfinite(float(expected)):
        return None, "non-finite expected result"

    return {"function": fields["f"], "ret": fields["ret"],
            "args": ",".join(arguments), "expected": expected}, None


def portable_executable(override):
    if override:
        return Path(override).expanduser().resolve()
    if sys.platform == "win32":
        return EXE
    mac_builds = PLAYGROUND_DIR / "Builds" / "MacOSX"
    matches = [p for p in mac_builds.rglob("snex_playground")
               if p.parent.name == "MacOS" and p.parent.parent.name == "Contents"]
    matches.sort(key=lambda p: ("Debug" not in p.parts, str(p)))
    return matches[0] if matches else None


def run_portable(mode, executable, selected_file):
    if executable is None or not executable.is_file():
        print("Playground executable not found. Pass --exe:/path/to/snex_playground.", file=sys.stderr)
        return 2

    if selected_file:
        path = (TEST_FILES / selected_file).resolve()
        try:
            path.relative_to(TEST_FILES.resolve())
        except ValueError:
            print("--portable-file must be inside test_files", file=sys.stderr)
            return 2
        if path.suffix != ".h" or not path.is_file():
            print(f"Test file not found: {path}", file=sys.stderr)
            return 2
        files = [path]
    else:
        files = sorted(TEST_FILES.rglob("*.h"))

    if mode == "export" and sys.platform not in ("win32", "darwin"):
        print("Portable export supports Windows and macOS only", file=sys.stderr)
        return 2
    origins = ("win", "mac") if mode == "verify" else ("win" if sys.platform == "win32" else "mac",)
    counts = Counter()
    skip_reasons = Counter()
    failures = []
    for path in files:
        relative = path.relative_to(PLAYGROUND_DIR).as_posix()
        spec, reason = parse_portable_fixture(path)
        if reason:
            skip_reasons[reason] += 1
            continue

        for origin in origins:
            target = path.with_name(path.stem + "_" + origin + ".snob")
            relative_target = target.relative_to(PLAYGROUND_DIR).as_posix()
            if mode == "verify" and not target.is_file():
                skip_reasons["no " + origin + " artifact"] += 1
                continue

            if mode == "export":
                # Never replace an existing artifact with a failed compilation.
                temporary = target.with_name(target.name + ".tmp-" + uuid.uuid4().hex)
                command = [str(executable), "--compile", f"--input:{relative}",
                           f"--output:{temporary.relative_to(PLAYGROUND_DIR).as_posix()}", "--O:NoDebugCalls"]
            else:
                command = [str(executable), "--run", f"--file:{relative_target}",
                           f"--entry:{spec['function']}", f"--args:{spec['args']}"]
            try:
                process = subprocess.run(command, cwd=PLAYGROUND_DIR, capture_output=True,
                                         text=True, encoding="utf-8", errors="replace", timeout=120)
            except subprocess.TimeoutExpired:
                if mode == "export":
                    temporary.unlink(missing_ok=True)
                failures.append(f"{relative_target}: timed out")
                continue

            output = (process.stdout + "\n" + process.stderr).strip()
            if mode == "export" and process.returncode != 0:
                temporary.unlink(missing_ok=True)
            if re.search(r"Leaked objects detected|JUCE Assertion failure|Access violation", output, re.I):
                if mode == "export":
                    temporary.unlink(missing_ok=True)
                failures.append(f"{relative_target}: assertion or leak: {output[-300:]}")
                continue
            if process.returncode != 0:
                message = output.splitlines()[-1] if output else f"exit {process.returncode}"
                if mode == "export" and process.returncode == 1:
                    skip_reasons["compiler/exporter rejected source"] += 1
                    print(f"SKIP {relative}: {message}")
                else:
                    failures.append(f"{relative_target}: {message}")
                continue

            if mode == "export":
                if not temporary.is_file():
                    failures.append(f"{relative_target}: exporter did not create an artifact")
                    continue
                for attempt in range(5):
                    try:
                        temporary.replace(target)
                        break
                    except PermissionError:
                        if attempt == 4:
                            failures.append(f"{relative_target}: could not replace artifact")
                        else:
                            time.sleep(0.2 * (attempt + 1))
                    except OSError as exc:
                        failures.append(f"{relative_target}: {exc}")
                        break
                if temporary.exists():
                    temporary.unlink(missing_ok=True)
                    continue
                counts[origin + " exported"] += 1
                print(f"EXPORTED {relative_target}")
                continue

            match = re.search(r"^Result:\s*(\S+)\s*$", output, re.MULTILINE)
            if match is None:
                failures.append(f"{relative_target}: missing scalar result: {output[-300:]}")
                continue
            actual = match.group(1).rstrip("fF")
            try:
                if spec["ret"] == "int":
                    passed = INTEGER.fullmatch(actual) is not None and int(actual) == int(spec["expected"])
                else:
                    actual_value = float(actual)
                    expected_value = float(spec["expected"])
                    tolerance = 1e-4 if spec["ret"] == "float" else 1e-8
                    passed = math.isfinite(actual_value) and math.isclose(
                        actual_value, expected_value, rel_tol=tolerance, abs_tol=tolerance)
            except ValueError:
                passed = False
            if passed:
                counts[origin + " passed"] += 1
                print(f"PASS {origin} {relative}: {actual}")
            else:
                failures.append(f"{relative_target}: expected {spec['expected']}, got {actual}")

    for reason, count in sorted(skip_reasons.items()):
        print(f"SKIP {count}: {reason}")
    for failure in failures:
        print(f"FAIL {failure}")
    for origin in origins:
        print(f"{origin}: {counts[origin + ' exported']} exported, {counts[origin + ' passed']} passed")
    print(f"Portable {mode}: {sum(skip_reasons.values())} skipped, {len(failures)} failed")
    tested = sum(counts[origin + " exported"] + counts[origin + " passed"] for origin in origins)
    return 1 if failures or not tested else 0


def build_minimal_runner():
    directory = ROOT / "tools" / "snex_minimal_runner"
    name = "snex_minimal_runner"
    if sys.platform == "darwin":
        projucer = ROOT / "JUCE" / "projucer" / "Projucer.app" / "Contents" / "MacOS" / "Projucer"
    elif sys.platform == "win32":
        projucer = ROOT / "JUCE" / "projucer" / "Projucer.exe"
    else:
        print("Supported platforms are Windows and macOS.", file=sys.stderr)
        return 2
    if not projucer.is_file():
        print(f"Projucer not found: {projucer}", file=sys.stderr)
        return 2
    generated = subprocess.run(
        [str(projucer), "--resave", str(directory / (name + ".jucer"))],
        cwd=ROOT, capture_output=True, text=True, errors="replace",
    )
    if generated.returncode:
        report_build_failure(generated.stdout + "\n" + generated.stderr)
        return generated.returncode
    if sys.platform == "darwin":
        build_dir = directory / "Builds" / "MacOSX" / "build" / "Debug"
        command = ["xcodebuild", "-project", str(directory / "Builds" / "MacOSX" / (name + ".xcodeproj")),
                   "-target", name + " - ConsoleApp", "-configuration", "Debug", "-quiet",
                   f"CONFIGURATION_BUILD_DIR={build_dir}", "build"]
        executable = build_dir / name
    else:
        command = [str(find_msbuild()), str(directory / "Builds" / "VisualStudio2026" / (name + ".sln")),
                   "/m", "/nologo", "/v:q", "/p:Configuration=Debug", "/p:Platform=x64"]
        executable = directory / "Builds" / "VisualStudio2026" / "x64" / "Debug" / "ConsoleApp" / (name + ".exe")
    print("Compiling minimal SNEX runner...", flush=True)
    build = subprocess.run(command, cwd=directory, capture_output=True, text=True, errors="replace")
    # Keep complete diagnostics inside the isolated checkout.
    (directory / "build.log").write_text(build.stdout + "\n" + build.stderr, encoding="utf-8")
    if build.returncode:
        report_build_failure(build.stdout + "\n" + build.stderr)
        return build.returncode
    if not executable.is_file():
        print(f"Minimal executable not found: {executable}", file=sys.stderr)
        return 2
    print(f"Compiled OK: {executable}")
    return 0


def main():
    options = sys.argv[1:]
    if any(option in options for option in ("--build-minimal-runner", "--test-minimal-runner", "--lowering-parity")):
        if options == ["--build-minimal-runner"]:
            return build_minimal_runner()
        if options == ["--test-minimal-runner"]:
            return subprocess.run(
                [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_runner.py")], cwd=ROOT,
            ).returncode
        if options == ["--lowering-parity"]:
            return subprocess.run(
                [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_lowering.py")], cwd=ROOT,
            ).returncode
        print("Usage: buildandtest.py --build-minimal-runner|--test-minimal-runner|--lowering-parity", file=sys.stderr)
        return 2
    portable_modes = [option for option in options if option in ("--portable-export", "--portable-verify")]
    portable_files = [option[len("--portable-file:"):] for option in options
                      if option.startswith("--portable-file:")]
    portable_exes = [option[len("--exe:"):] for option in options if option.startswith("--exe:")]
    if portable_modes:
        if (len(portable_modes) != 1 or len(portable_files) > 1 or len(portable_exes) > 1
                or any(option not in portable_modes and not option.startswith(("--portable-file:", "--exe:"))
                       for option in options)):
            print("Usage: buildandtest.py --portable-export|--portable-verify "
                  "[--portable-file:relative/test.h] [--exe:/path/to/snex_playground]", file=sys.stderr)
            return 2
        mode = "export" if portable_modes[0] == "--portable-export" else "verify"
        if mode == "export" and sys.platform == "win32" and not portable_exes:
            if not SOLUTION.is_file():
                print(f"Solution not found: {SOLUTION}", file=sys.stderr)
                return 2
            try:
                msbuild = find_msbuild()
            except RuntimeError as exc:
                print(str(exc), file=sys.stderr)
                return 2
            print("Compiling Debug/x64...", flush=True)
            build = subprocess.run(
                [str(msbuild), str(SOLUTION), "/m", "/nologo", "/v:q",
                 "/p:Configuration=Debug", "/p:Platform=x64"],
                cwd=PLAYGROUND_DIR, capture_output=True, text=True, encoding="utf-8", errors="replace",
            )
            if build.returncode != 0:
                report_build_failure(build.stdout + "\n" + build.stderr)
                return build.returncode
            print("Compiled OK", flush=True)
        return run_portable(mode, portable_executable(portable_exes[0] if portable_exes else None),
                            portable_files[0] if portable_files else None)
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

    if sys.platform not in ("win32", "darwin"):
        print("Supported platforms are Windows and macOS.", file=sys.stderr)
        return 2

    is_macos = sys.platform == "darwin"
    use_cdb = use_cdb and not is_macos
    executable = MAC_EXE if is_macos else EXE
    project = XCODE_PROJECT if is_macos else SOLUTION
    if not project.exists():
        print(f"Build project not found: {project}", file=sys.stderr)
        return 2

    if use_cdb and not build_only:
        cdb = shutil.which("cdb.exe") or shutil.which("cdb")
        if not cdb:
            print("cdb was not found on PATH", file=sys.stderr)
            return 2

    if is_macos:
        xcodebuild = shutil.which("xcodebuild")
        if not xcodebuild:
            print("xcodebuild was not found. Select an Xcode installation with xcode-select.", file=sys.stderr)
            return 2
        build_command = [
            xcodebuild, "-project", str(project), "-target", "snex_playground - App",
            "-configuration", "Debug", "-quiet", f"CONFIGURATION_BUILD_DIR={MAC_BUILD_DIR}", "build",
        ]
    else:
        try:
            msbuild = find_msbuild()
        except RuntimeError as exc:
            print(str(exc), file=sys.stderr)
            return 2
        build_command = [
            str(msbuild), str(project), "/m", "/nologo", "/v:q",
            "/p:Configuration=Debug", "/p:Platform=x64",
        ]

    print("Compiling Debug (Xcode)..." if is_macos else "Compiling Debug/x64...", flush=True)
    build = subprocess.run(
        build_command,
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

    if not executable.is_file():
        print(f"Playground executable not found after build: {executable}", file=sys.stderr)
        return 2

    print("Compiled OK", flush=True)
    if build_only:
        return 0

    print("Running test suite...", flush=True)
    command = [str(executable), "--unittest", *selections, *backends]
    if use_cdb:
        command = [cdb, "-c", 'sxe -c ".exr -1; .ecxr; kb 40; q" av; g', *command]

    try:
        test = subprocess.run(
            command,
            cwd=str(executable.parent),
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
        r"EXC_BAD_ACCESS|EXC_CRASH|Segmentation fault|Access violation|ExceptionCode:\s*c0000005|"
        r"JUCE Assertion failure|Leaked objects detected|"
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
