import math
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PLAYGROUND_DIR = ROOT / "tools" / "snex_playground"
SOLUTION = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "snex_playground.sln"
EXE = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "x64" / "Debug" / "App" / "snex_playground.exe"
RELEASE_EXE = PLAYGROUND_DIR / "Builds" / "VisualStudio2026" / "x64" / "Release" / "App" / "snex_playground.exe"
VSWHERE = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe")
XCODE_PROJECT = PLAYGROUND_DIR / "Builds" / "MacOSX" / "snex_playground.xcodeproj"
MAC_BUILD_DIR = XCODE_PROJECT.parent / "build" / "Debug"
MAC_APP_EXE = Path("snex_playground.app") / "Contents" / "MacOS" / "snex_playground"
MAC_EXE = MAC_BUILD_DIR / MAC_APP_EXE
MAC_RELEASE_EXE = MAC_BUILD_DIR.parent / "Release" / MAC_APP_EXE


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
    if any(option in options for option in ("--build-minimal-runner", "--test-minimal-runner",
                                           "--test-portable-v2", "--portable-v2-coverage")):
        if options == ["--build-minimal-runner"]:
            return build_minimal_runner()
        if options == ["--test-minimal-runner"]:
            return subprocess.run(
                [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_runner.py")], cwd=ROOT,
            ).returncode
        if options == ["--portable-v2-coverage"]:
            return subprocess.run(
                [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_v2_coverage.py")], cwd=ROOT,
            ).returncode
        if options == ["--test-portable-v2"]:
            return subprocess.run(
                [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_v2.py")], cwd=ROOT,
            ).returncode
        print("Usage: buildandtest.py --build-minimal-runner|--test-minimal-runner|"
              "--test-portable-v2|--portable-v2-coverage", file=sys.stderr)
        return 2
    if len(options) == 1 and options[0].startswith("--portable-verify-origin:"):
        origin = options[0].split(":", 1)[1]
        if origin not in ("mac", "win"):
            print("Origin must be mac or win", file=sys.stderr)
            return 2
        return subprocess.run(
            [sys.executable, str(ROOT / "tools" / "snex_minimal_runner" / "test_v2_coverage.py"),
             "--verify-origin", origin], cwd=ROOT,
        ).returncode
    build_only = "--build-only" in options
    release_only = "--test-release" in options
    regenerate_index_samples = "--regenerate-index-samples" in options
    use_cdb = "--no-cdb" not in options
    script_options = {"--build-only", "--no-cdb", "--test-release", "--regenerate-index-samples"}
    test_options = [option for option in options if option not in script_options]

    if ((build_only and (not use_cdb or test_options or regenerate_index_samples or release_only))
            or (release_only and regenerate_index_samples)
            or any(not option.startswith("--") for option in test_options)):
        print("Usage: buildandtest.py [--build-only | --no-cdb | --test-release] [--regenerate-index-samples] "
              "[playground --unittest options, e.g. --test:cpp_exporter --solo:testing-xxx]",
              file=sys.stderr)
        return 2

    if sys.platform not in ("win32", "darwin"):
        print("Supported platforms are Windows and macOS.", file=sys.stderr)
        return 2

    is_macos = sys.platform == "darwin"
    use_cdb = use_cdb and not is_macos
    if is_macos:
        executable = MAC_RELEASE_EXE if release_only else MAC_EXE
    else:
        executable = RELEASE_EXE if release_only else EXE
    project = XCODE_PROJECT if is_macos else SOLUTION
    if not project.exists():
        print(f"Build project not found: {project}", file=sys.stderr)
        return 2

    if use_cdb and not build_only:
        cdb = shutil.which("cdb.exe") or shutil.which("cdb")
        if not cdb:
            print("cdb was not found on PATH", file=sys.stderr)
            return 2

    if release_only:
        build_command = None
    elif is_macos:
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

    if build_command is not None:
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
    else:
        print(f"Using prebuilt Release executable: {executable}", flush=True)

    if not executable.is_file():
        print(f"Playground executable not found after build: {executable}", file=sys.stderr)
        return 2

    print("Release executable found" if release_only else "Compiled OK", flush=True)
    if build_only:
        return 0

    # Sampling is expensive. Request it explicitly when refreshing the local
    # templates; ordinary test runs reuse the last generated files.
    if regenerate_index_samples:
        print("Generating index MIR verification fixtures...", flush=True)
        sampling = subprocess.run(
            [sys.executable, str(PLAYGROUND_DIR / "sample_index_mir.py"), "--exe", str(executable)],
            cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace",
        )
        if sampling.returncode != 0:
            print(sampling.stdout + "\n" + sampling.stderr)
            return sampling.returncode
        print("Index MIR fixtures regenerated successfully.", flush=True)

    print("Running test suite...", flush=True)
    command = [str(executable), "--unittest", *test_options]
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

    for line in output.splitlines():
        if "SNEX PROFILE: " in line:
            print(line.split("SNEX PROFILE: ", 1)[1])

    count = re.search(r"Number of test results:\s*(\d+)", output)
    if count is None or int(count.group(1)) == 0:
        print("SNEX unit tests produced no test results.")
        report_test_failure(output)
        return 1

    num_cases = int(count.group(1))
    mode = "Release test run" if release_only else "Debug build"
    print(f"{mode} succeeded. {num_cases} SNEX test case{'s' if num_cases != 1 else ''} passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
