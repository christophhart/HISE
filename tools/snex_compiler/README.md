# snex_compiler Debug workflow

From the repository root, build the existing Projucer project with:

```sh
python tools/snex_compiler/buildandtest.py --build-only
```

Use `python3` on macOS. With no arguments or `--build`, the script also builds only.
It performs an incremental Debug build, streams compiler diagnostics, and checks that
there is an executable at the expected location. It does not regenerate projects,
build HISE, or select a Release configuration.

- Windows: Visual Studio 2026 with C++ tools. The script locates MSBuild with `vswhere.exe`
  or on PATH and builds `Builds/VisualStudio2026/snex_compiler.sln` for Debug/x64.
  Output: `Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_compiler.exe`.
- macOS: Xcode with `xcodebuild` available. The script builds the `snex_compiler - ConsoleApp`
  target in `Builds/MacOSX/snex_compiler.xcodeproj`. Output: `Builds/MacOSX/build/Debug/snex_compiler`.

If the project is missing, resave `tools/snex_compiler/snex_compiler.jucer` in Projucer first.

When the SNEX dev extension is installed, successful Debug builds also refresh its private
`extensions/work/snex/bin/` copy under `%LOCALAPPDATA%/Zed` or `~/Library/Application Support/Zed`.
Restart the language server to use the update. Zed no longer needs the compiler on PATH.
CLI tests still use the original build output.

## Language server development

`snex_compiler --lsp` starts the standalone JSON-RPC server over stdio. Use the flag alone. Stdout is
reserved for protocol frames. The server accepts full document updates with UTF-16 positions. It parses
unsaved editor text after 200 ms of inactivity. If there are no blocking parser errors, a separate compiler
checks function bodies after 500 ms of inactivity. Save flushes both stages. The server publishes the first
strict error without discarding the recoverable symbol tree.

Validation stops before function compilation and root constructors. It uses two channels and the stock CLI
callable signatures. Fixture scripts are not executed, so names supplied only by JavaScript (such as `Probe`
in `Timeline.snex`) may be unresolved.

Request completion explicitly or type `.` or `::`. Completion uses the recoverable parser even after strict
validation fails. Clients supporting snippets can tab through function arguments and template parameters.
Lookup supports locals, simple receivers and qualified names, not arbitrary chains such as `analyser.get<0>().`.
Hover, go-to-definition and document symbols are not yet exposed over LSP.

Build first, then test the exact Debug executable with no running HISE or editor:

```sh
python tools/snex_compiler/buildandtest.py --build-only
python tools/snex_compiler/test_lsp.py -v
```

The harness does not rebuild or search PATH for `snex_compiler`. A normal client sends `shutdown`, waits
for the null result, then sends `exit`. Exit without shutdown, unexpected EOF and broken framing return 1.

## Run FFT examples

```sh
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
python tools/snex_compiler/buildandtest.py --test:TransportPlayer --backend:jit --optimizations:O0
```

`IdentityPlayer` requires a stereo WAV at `examples/wave_files/beat.wav` by default.
`TransportPlayer` generates its own input. Use block sizes above 1:
the FFT player does not implement frame processing. See [examples/Readme.md](examples/Readme.md).

## Run a focused example

```sh
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:Timeline --backend:jit --block-size:fruity-loops --seed:42
python tools/snex_compiler/buildandtest.py --test:simulator/Timeline --backend:jit --optimizations:O3
```

`--test` selects one `.snex` file by unique name or path relative to `examples/`.
The script builds first, then invokes `process` with the exact Debug executable, not
an installation on PATH. It stops on build failure and propagates the build or CLI exit code.
Defaults: `--backend:debug --optimizations:O0 --block-size:64`. O3 changes SNEX passes,
not the native build configuration. Do not use Debug timings for performance comparisons.

Add `--dry-run` to resolve paths and print commands without building or running examples.
Use `--help` for all options. See [examples/Readme.md](examples/Readme.md) for running
examples separately with an existing executable.
