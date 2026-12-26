import math
import re
import shutil
import subprocess
import sys
from pathlib import Path

if sys.platform == "darwin":
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from snex_build_jobs import xcode_job_args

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


def playground_executable(override):
    if override:
        return Path(override).expanduser().resolve()
    if sys.platform == "win32":
        return EXE
    mac_builds = PLAYGROUND_DIR / "Builds" / "MacOSX"
    matches = [p for p in mac_builds.rglob("snex_playground")
               if p.parent.name == "MacOS" and p.parent.parent.name == "Contents"]
    matches.sort(key=lambda p: ("Debug" not in p.parts, str(p)))
    return matches[0] if matches else None


def main():
    options = sys.argv[1:]
    build_only = "--build-only" in options
    release_only = "--test-release" in options
    use_cdb = "--no-cdb" not in options
    script_options = {"--build-only", "--no-cdb", "--test-release"}
    test_options = [option for option in options if option not in script_options]

    if ((build_only and (not use_cdb or test_options or release_only))
            or any(not option.startswith("--") for option in test_options)):
        print("Usage: buildandtest.py [--build-only | --no-cdb | --test-release] "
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
            xcodebuild, *xcode_job_args(), "-project", str(project), "-target", "snex_playground - App",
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
