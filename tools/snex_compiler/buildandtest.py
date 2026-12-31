"""Build Debug for development or build Release for a local compilation benchmark."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile


if sys.platform == "darwin":
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from snex_build_jobs import xcode_job_args


COMPILER = Path(__file__).resolve().parent
EXAMPLES = COMPILER / "examples"
BUILDS = COMPILER / "Builds"


def find_msbuild():
    installer = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
    vswhere = installer / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if vswhere.is_file():
        result = subprocess.run(
            [str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.Component.MSBuild",
             "-property", "installationPath", "-utf8"],
            capture_output=True, encoding="utf-8-sig", errors="replace",
        )
        if result.returncode == 0 and result.stdout.strip():
            msbuild = Path(result.stdout.strip()) / "MSBuild" / "Current" / "Bin" / "MSBuild.exe"
            if msbuild.is_file():
                return str(msbuild)

    msbuild = shutil.which("MSBuild.exe")
    if not msbuild:
        raise RuntimeError("MSBuild not found. Install Visual Studio C++ tools or use a Developer Command Prompt.")
    return msbuild


def debug_build():
    return compiler_build('Debug')


def compiler_build(configuration):
    if sys.platform == "win32":
        project = BUILDS / "VisualStudio2026" / "snex_compiler.sln"
        executable = project.parent / "x64" / configuration / "ConsoleApp" / "snex_compiler.exe"
        command = [find_msbuild(), str(project), "/m", "/nologo", "/v:minimal",
                   f"/p:Configuration={configuration}", "/p:Platform=x64"]
    elif sys.platform == "darwin":
        project = BUILDS / "MacOSX" / "snex_compiler.xcodeproj"
        executable = project.parent / "build" / configuration / "snex_compiler"
        xcodebuild = shutil.which("xcodebuild")
        if not xcodebuild:
            raise RuntimeError("xcodebuild not found. Select an Xcode installation with xcode-select.")
        command = [xcodebuild, *xcode_job_args(), "-project", str(project), "-target", "snex_compiler - ConsoleApp",
                   "-configuration", configuration, "-quiet", f"CONFIGURATION_BUILD_DIR={executable.parent}", "build"]
    else:
        raise RuntimeError("Supported platforms are Windows and macOS.")

    if not project.exists():
        raise RuntimeError(f"Missing generated project: {project}. Resave snex_compiler.jucer in Projucer.")
    return command, executable


def deploy_zed(executable, dry_run=False):
    if sys.platform == "win32":
        root = Path(os.environ["LOCALAPPDATA"]) / "Zed"
    else:
        root = Path.home() / "Library" / "Application Support" / "Zed"
    extensions = root / "extensions"
    if not (extensions / "installed" / "snex" / "extension.toml").is_file():
        return

    folder = extensions / "work" / "snex" / "bin"
    target = folder / executable.name
    print(f"Zed SNEX server: {target}", flush=True)
    if dry_run:
        return

    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.glob(f"{target.name}.*.old"):
        try:
            old.unlink()
        except PermissionError:
            pass  # Still serving an earlier Zed session.

    if target.is_file() and os.path.samestat(executable.stat(), target.stat()):
        raise RuntimeError(f"Zed requires an independent executable, not a link: {target}")
    if target.is_file() and (target.stat().st_mtime_ns, target.stat().st_size) == (
            executable.stat().st_mtime_ns, executable.stat().st_size):
        return

    with tempfile.TemporaryDirectory(dir=folder) as temp:
        staged = Path(temp) / executable.name
        shutil.copy2(executable, staged)
        try:
            staged.replace(target)
        except PermissionError:
            if sys.platform != "win32" or not target.is_file():
                raise
            # Windows permits renaming a running image but not overwriting it.
            previous = folder / f"{target.name}.{Path(temp).name}.old"
            target.rename(previous)
            try:
                staged.replace(target)
            except OSError:
                previous.rename(target)
                raise


def find_example(name):
    # Match either a unique stem or a relative path such as simulator/Timeline.snex.
    selector = Path(name)
    matches = [p for p in EXAMPLES.rglob("*.snex")
               if selector in (Path(p.stem), p.relative_to(EXAMPLES), p.relative_to(EXAMPLES).with_suffix(""))]
    if not matches:
        raise RuntimeError(f"No matching .snex example under {EXAMPLES}: {name}")
    if len(matches) > 1:
        paths = ", ".join(str(p.relative_to(EXAMPLES)) for p in sorted(matches))
        raise RuntimeError(f"Ambiguous example {name}. Specify one of: {paths}")
    return matches[0]


def run(command, dry_run):
    print(subprocess.list2cmdline(command) if sys.platform == "win32" else shlex.join(command), flush=True)
    if dry_run:
        return 0
    return subprocess.run(command, cwd=COMPILER).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--build-only", "--build", action="store_true", help="Build Debug only (default)")
    mode.add_argument("--test", metavar="EXAMPLE", help="Build and process one example, e.g. --test:Timeline")
    mode.add_argument("--benchmark", choices=("baseline", "depth", "networks", "instances"),
                      help="Build Release and run a local benchmark without deploying to Zed")
    parser.add_argument("--backend", choices=("debug", "jit"))
    parser.add_argument("--optimizations", choices=("O0", "O1", "O2", "O3"))
    parser.add_argument("--block-size", metavar="SIZE", help="Positive sample count or fruity-loops")
    parser.add_argument("--seed", type=int)
    parser.add_argument("--dry-run", action="store_true", help="Resolve paths and print commands without running them")
    # Accept the playground's --option:value syntax as well as argparse's --option value.
    args = parser.parse_args([arg.replace(":", "=", 1) if arg.startswith("--") and "=" not in arg else arg
                              for arg in sys.argv[1:]])
    if not args.test and any(v is not None for v in (args.backend, args.optimizations, args.block_size, args.seed)):
        parser.error("Processing options require --test:EXAMPLE")
    if args.seed is not None and not 0 <= args.seed < 10**18:
        parser.error("--seed must be a non-negative integer of up to 18 digits")
    size = args.block_size or "64"
    if size != "fruity-loops" and not (size.isascii() and size.isdigit() and 0 < int(size) <= 2147483647):
        parser.error("--block-size must be a positive integer or fruity-loops")

    try:
        example = find_example(args.test) if args.test is not None else None
        configuration = "Release" if args.benchmark else "Debug"
        command, executable = compiler_build(configuration)
        status = run(command, args.dry_run)
        if status != 0:
            return status
        if not args.dry_run and not executable.is_file():
            raise RuntimeError(f"{configuration} executable missing after build: {executable}")
        print(f"{configuration} executable: {executable}", flush=True)
        if args.benchmark == "instances":
            return run([sys.executable, str(COMPILER / "benchmark_instances.py"), str(executable)], args.dry_run)
        if args.benchmark:
            return run([sys.executable, str(COMPILER / "benchmark_compile.py"), str(executable),
                        "--suite", args.benchmark], args.dry_run)
        try:
            deploy_zed(executable, args.dry_run)
        except OSError as error:
            print(f"Warning: could not refresh the Zed SNEX server: {error}", file=sys.stderr)
        if example is None:
            return 0
        process = [str(executable), "process", f"--input:{example}", f"--backend:{args.backend or 'debug'}",
                   f"--optimizations:{args.optimizations or 'O0'}", f"--block-size:{size}"]
        if args.seed is not None:
            process.append(f"--seed:{args.seed}")
        return run(process, args.dry_run)
    except (OSError, RuntimeError) as error:
        print(error, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
