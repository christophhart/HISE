# Minimal SNEX runner

This standalone JUCE console application replays trusted v1 binary-MIR `.snob`
artifacts. It does not compile SNEX source and does not implement the future v2
portable AST contract. Do not load artifacts from untrusted producers.

The project was copied from `tools/snex_playground/snex_playground.jucer` with
only `Source/Main.cpp` retained as application code. It retains the existing
module dependencies for the host builtin and native-node maps. Project-level
`HISE_INCLUDE_SNEX=0` and `HISE_MINIMAL_SNEX_RUNTIME=1` apply to every translation
unit, including the two MIR C units. M0 used binary replay with the scanner
disabled. M1 now shares the descriptor-to-MIR lowerer with the full compiler and
enables the scanner. No full compiler or interpreter is linked into this runner.
See [M1_REVIEW.md](M1_REVIEW.md) for the architecture, results, and Windows gate.

## Build and verification

Run from the repository root in the isolated checkout:

```text
python3 tools/snex_playground/buildandtest.py --build-minimal-runner
python3 tools/snex_playground/buildandtest.py --test-minimal-runner
python3 tools/snex_playground/buildandtest.py --lowering-parity
python3 tools/snex_playground/buildandtest.py --portable-verify --exe:tools/snex_minimal_runner/Builds/MacOSX/build/Debug/snex_minimal_runner
```

The build command generates only this runner's projects using the bundled
Projucer. Smoke tests require an existing full playground executable and use it
only to export temporary v1 artifacts and trusted M1 descriptor sidecars. The
parity command requires the newly rebuilt playground and compares exact MIR
text plus execution results in both targets. Temporary files stay here; parity
outputs are retained under ignored `m1_parity/`.
Full diagnostics are retained in `build.log`.

Example CLI invocation:

```text
tools/snex_minimal_runner/Builds/MacOSX/build/Debug/snex_minimal_runner --run --file:tools/snex_playground/test_files/regression/for_loop_mac.snob --entry:test --args:4
```

Use the entry name recorded in each fixture's metadata. `--entry:` defaults to
`test`, then `main`. Arguments are comma-separated typed scalar literals: `4`,
`1.5f`, and `1.5` denote int, float, and double. At most three scalar arguments
are supported. Scalar and void returns are supported. Paths resolve from the
working directory. Optional `--channels:` checks the exported channel capacity;
`--source:` checks the original source hash. Return codes: 0 success, 1 artifact
or runtime failure, 2 invalid CLI input or unreadable file.

## Observed M0 macOS baseline

Apple Silicon Debug build and separate-process replay succeeded:

- Export through the unchanged full playground: 307 macOS artifacts, 89 skips,
  zero failures. All 307 regenerated artifacts were byte-identical to their
  pre-export copies.
- Minimal replay: 307 Windows-produced plus 307 macOS-produced artifacts passed,
  zero failures. The verifier reported 91 skips, including two missing artifacts
  per producer and existing unsupported fixture metadata/signatures.
- No fixture eligibility or skip rules were changed. No coverage regression or
  new portable-only rejection was introduced.
- Eight smoke tests passed: paths/negative arguments/source freshness; zero args
  and explicit entry; mixed three-scalar dispatch and argument errors; void
  entry; channels; corruption/truncation; native-node replay and missing native
  import rejection; CLI errors.
- The missing-import test removes native-node requirements from an exported
  `core::peak` artifact and recomputes framing/checksum, leaving MIR imports
  intact. It fails specifically with `Missing SNOB native import`.
- Generated Xcode and Visual Studio settings contain both project-level flags.
  Symbol inspection of the macOS binary found no `Compiler`, `TypeInfo`,
  `FunctionData`, or `GlobalScope` methods, and no `MIR_scan_string` symbol.
- No interpreter execution-time methods or DSP hot paths changed.

Logs from this run: `build-summary.log`, `build.log`, `export.log`, `verify.log`,
and `smoke.log`. Generated projects, binaries, and logs are ignored.

## M0 Windows verification

The Windows Debug/x64 minimal-only runner built successfully. All eight smoke
tests passed. Separate-process verification replayed 307 Windows-produced and
307 macOS-produced v1 artifacts with zero failures and 91 documented skips.
From the same checkout on Windows, repeat with:

```text
python tools/snex_playground/buildandtest.py --build-minimal-runner
python tools/snex_playground/buildandtest.py --test-minimal-runner
python tools/snex_playground/buildandtest.py --portable-verify --exe:tools/snex_minimal_runner/Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_minimal_runner.exe
```

Build the full playground first if needed for smoke-test export. The Windows
minimal executable has now replayed artifacts from both producers; this does
not validate the future AST format. M1 macOS results and the pending Windows M1
verification recipe are in [M1_REVIEW.md](M1_REVIEW.md). Artifact v2 has not been
started.
