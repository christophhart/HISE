"""Build and check the existing MCP playground project on macOS or Windows."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parent
BUILDS = ROOT / "Builds"
LOGS = BUILDS / "logs"
ERROR = re.compile(r"\berror\b|\bfailed\b|undefined symbols|^ld:|unresolved external", re.I)


def find_msbuild():
    base = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
    vswhere = base / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.is_file():
        query = subprocess.run(
            [str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.Component.MSBuild",
             "-property", "installationPath", "-utf8"], capture_output=True, encoding="utf-8-sig", errors="replace"
        )
        if query.returncode == 0 and query.stdout.strip():
            msbuild = Path(query.stdout.strip()) / "MSBuild/Current/Bin/MSBuild.exe"
            if msbuild.is_file():
                return str(msbuild)
    msbuild = shutil.which("MSBuild.exe")
    if not msbuild:
        raise RuntimeError("MSBuild not found. Use a VS2026 Developer Command Prompt.")
    return msbuild


def build_command(config, no_build):
    if sys.platform == "darwin":
        project = BUILDS / "MacOSX/mcp_playground.xcodeproj"
        executable = project.parent / "build" / config / "mcp_playground"
        command = ["xcodebuild", "-project", str(project), "-target", "mcp_playground - ConsoleApp",
                   "-configuration", config, f"CONFIGURATION_BUILD_DIR={executable.parent}",
                   "OTHER_CPLUSPLUSFLAGS=$(inherited) -DHISE_INCLUDE_MCP_SERVER=1 -DHISE_INCLUDE_EMBEDDED_AGENT=1",
                   "build"]
    elif sys.platform == "win32":
        project = BUILDS / "VisualStudio2026/mcp_playground.sln"
        executable = project.parent / "x64" / config / "ConsoleApp/mcp_playground.exe"
        command = [] if no_build else [find_msbuild(), str(project), "/m", "/nologo", "/v:minimal",
                   f"/p:Configuration={config}", "/p:Platform=x64"]
    else:
        raise RuntimeError("Only macOS and Windows are supported.")
    if not project.exists():
        raise RuntimeError(f"Missing {project}. Resave mcp_playground.jucer in the bundled Projucer.")
    return command, executable


def run(command, log, verbose, timeout=None):
    with log.open("wb") as output:
        try:
            result = subprocess.run(command, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT, timeout=timeout)
        except subprocess.TimeoutExpired as exc:
            raise RuntimeError(f"Timed out after {timeout}s. See {log}") from exc
    text = log.read_text(encoding="utf-8", errors="replace")
    if verbose:
        print(text, end="")
    if result.returncode:
        if not verbose:
            lines = text.splitlines()
            errors = [line[:500] for line in lines if ERROR.search(line)]
            print("\n".join(errors[:15] or lines[-15:]), file=sys.stderr)
        raise RuntimeError(f"Exit code {result.returncode}. See {log}")
    return text.splitlines()


def check(config, args):
    command, executable = build_command(config, args.no_build)
    if not args.no_build:
        print(f"Building {config}...", flush=True)
        run(command, LOGS / f"{config}-build.log", args.verbose)
    if not executable.is_file():
        raise RuntimeError(f"Missing executable: {executable}")

    log = LOGS / f"{config}-test.log"
    print(f"Running {config}...", flush=True)
    lines = run([str(executable)], log, args.verbose, timeout=60)
    if not args.verbose:
        for line in lines:
            if line.startswith(("mcp_playground:", "JSON Validator tests:", "JSON Schema tests:")):
                print(line)
    enabled = int(config == "Debug")
    if not any(line.startswith("mcp_playground:") and line.endswith(f"HI_RUN_UNIT_TESTS={enabled}") for line in lines):
        raise RuntimeError(f"Wrong or missing test configuration. See {log}")
    for name in ("JSON Validator tests", "JSON Schema tests"):
        if f"{name}: registrations={enabled}" not in lines:
            raise RuntimeError(f"Unexpected registration count for {name}. See {log}")
        summary = rf"{name}: sections=[1-9]\d* passes=[1-9]\d* failures=0"
        if enabled and not any(re.fullmatch(summary, line) for line in lines):
            raise RuntimeError(f"Missing passing summary for {name}. See {log}")
    if "PASS" not in lines:
        raise RuntimeError(f"Missing PASS marker. See {log}")
    if enabled:
        command = [sys.executable, str(ROOT / 'check_server.py'), str(executable), *args.sdk_python]
        results = run(command, LOGS / 'Debug-server.log', args.verbose, timeout=30 + 45 * len(args.sdk_python))
        if not args.verbose:
            print('\n'.join(results))
    print(f"{config}: PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", choices=("Debug", "Release", "both"), default="Debug")
    parser.add_argument("--no-build", action="store_true", help="Run an already current executable")
    parser.add_argument("--verbose", action="store_true", help="Print complete logs after each step")
    parser.add_argument('--sdk-python', action='append', default=[],
                        help='Debug: Python executable with mcp 1.26.0 or 2.4.1 installed (repeat for both)')
    args = parser.parse_args()
    try:
        LOGS.mkdir(parents=True, exist_ok=True)
        for config in (("Debug", "Release") if args.config == "both" else (args.config,)):
            check(config, args)
    except (OSError, RuntimeError) as exc:
        print(f"mcp_playground: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
