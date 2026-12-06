# M1 shared MIR lowerer - review gate

Historical record: the maintainer confirmed the complete Windows M1 gate after
review; M0 and M1 passed on both platforms. The commands and temporary snapshot
APIs below describe that committed stage. M2 replaces the snapshot route and
removes its macro/CLI/API; see README.md for the current Windows gate. No M2 safety
claim should be inferred from these historical M1 results.

## Boundary and dependency inventory

The full compiler now converts its resolved AST, data layouts, function map,
and initializer records through `snex_MirCompilerAdapter.cpp`. It uses the
existing compiler parser there, before Pass 2. The resulting `LoweringInput`
owns only ValueTrees and small descriptors defined in `snex_MirDescriptors.h`.

| Previous lowerer dependency | Replacement |
| --- | --- |
| `SimpleTypeParser` / `TypeParserBase` | Pre-resolved `LoweringTypeUse` table; no parser in Pass 2 |
| `TypeInfo` / `ComplexType` | Primitive ID, qualifiers, explicit complex/base identities |
| `jit::Symbol` | `LoweringSymbol` with explicit ID and type |
| `FunctionData` | `LoweringFunction` with arguments, complex argument identities, plain signature and inliner layout |
| `InitValueParser` | Typed initializer entries with explicit expression indices, not fabricated pointer values |
| `JitTokens` | Operator tokens in compiler-independent emission code |
| `MirCompiler` static native maps | Input-owned signature/object table and compiler-instance function map |
| Process-wide mutable import resolution | Scoped thread-local borrow of an instance-owned immutable import table |
| `GlobalScope` / `MirFunctionCollection` | Full compiler adapter only; runtime owns its own MIR context and generated code/data |
| MIR context inside the lowerer | Removed; `MirBuilder` consumes descriptors/layouts and emits text only |

`MirBuilder`, `MirState`, `MirInstructions`, `MirInliners`, and `MirHelpers` are
one shared implementation included by `hi_snex_62.cpp`. The full compiler uses
it before the minimal target. `MIR_NO_SCAN=0` is consistent across the MIR C
units and C++ declarations. `Compiler::compileJitObject()` and the combined
JIT/interpreter path supply their own native function maps on every compilation;
callers no longer set a global map. Existing full-compiler bound-object calls
are preserved. Portable export continues to reject emitted process pointers.

MIR identifier/function label formatting is shared with the full compiler's
`FunctionData`, so native registration and descriptor lowering cannot diverge
into separate mangling implementations.

The runtime text and binary paths converge before native import checking,
linking and JIT generation. Each load prepares a new owned state; failure leaves
existing code alive. No linking, parsing or generation runs on the audio thread.
No interpreter execution-time methods or DSP hot paths changed.

## Deliberate M1 compatibility bridge

M1 retains the existing resolved ValueTree node/property representation. Types
and functions referred to by those properties are resolved to descriptor tables
by the full compiler. Table lookup is not a request to parse source syntax.
The tables also retain the existing trusted layout/inliner metadata. This is
not yet M2's canonical external schema, host-native layout resolution, or
reference/index safety validation. Do not treat trusted M1 snapshots as `.snob`
v2 or accept them from untrusted producers.

The test workflow writes a separate `.m1` sidecar, never a new `.snob` payload.
It contains the descriptors, resolved AST/layouts, and expected full-build MIR
text. Unused bound-object entries are omitted; used bound objects cannot pass
existing portable export. The minimal runner's explicit `--lowering-input:` test
option re-lowers these descriptors, compares exact MIR text before scanning,
then loads/JITs with the accompanying v1 artifact's metadata. A mismatch fails;
there is no fallback to binary replay.

Snapshot serialization, test-only loading and retained compiler snapshots are
guarded by `SNEX_MIR_LOWERING_TESTS`. It defaults on for playground/unit tests
and is enabled explicitly only in the minimal runner project. Production builds
do not acquire the trusted snapshot API or retain snapshot copies.

## macOS results

The baseline full playground suite passed before changes. After the refactor:

- Complete playground suite passed, including repeated descriptor lowering,
  independent runtime instances, failed-load preservation, nested/exceptional
  resolver restoration, parallel resolver tables, and alternating full compiler
  instances with different bound host objects.
- `--lowering-parity`: 307 passed, 307 byte-identical v1 artifacts, 89 skipped,
  zero failures. Every supported source is compiled by the full playground,
  replayed in both executables, lowered independently in the minimal target,
  compared against exact full-build MIR text, and checked against fixture output.
- `--portable-verify` using the full playground: 307 Windows-produced and 307
  macOS-produced v1 artifacts passed, 91 skips, zero failures.
- `--portable-verify` using the minimal runner: the same 614 passes, 91 skips,
  zero failures.
- 16 smoke tests passed: the eight existing CLI/runtime tests run through both
  binary replay and descriptor lowering/text scanning, including native-node,
  missing-import, corruption, channel, source-hash, and scalar-ABI checks.
- Minimal executable symbol inspection found `MirBuilder::parse()` and
  `MIR_scan_string`, but no compiler/interpreter, `TypeInfo`, `FunctionData`,
  `ComplexType`, `GlobalScope`, `TypeParserBase`, or `MirFunctionCollection` methods.

No fixture eligibility rule or expected result changed. The only two
scalar-metadata export rejections remain `basic/return_complex_type.h`
(`getData`) and `vop/vop8.h` (`tick1`), both unsupported non-scalar exported
signatures from M0. The parity script allows only those exact existing
rejections, never a new failure on an existing producer artifact. The remaining
87 export skips are the existing metadata exclusions. Verification instead
counts the two missing artifacts for each producer, explaining its 91 skips.

Local logs: `m1-tests.log`, `m1-parity.log`, `m1-smoke.log`,
`m1-full-verify.log`, `m1-minimal-verify.log`, and build logs. Baseline copies
remain in ignored `m1_baseline/`; generated sidecars stay in ignored
`m1_parity/mac/`. No commits were made by the agent.

## Windows review recipe

Use the scoped workflow, from the checkout root:

```text
python tools/snex_playground/buildandtest.py --build-only
python tools/snex_playground/buildandtest.py --build-minimal-runner
python tools/snex_playground/buildandtest.py --no-cdb
python tools/snex_playground/buildandtest.py --test-minimal-runner
python tools/snex_playground/buildandtest.py --lowering-parity
python tools/snex_playground/buildandtest.py --portable-verify
python tools/snex_playground/buildandtest.py --portable-verify --exe:tools/snex_minimal_runner/Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_minimal_runner.exe
```

Expected: full suite and 16 smoke tests pass; parity reports 307 passes and 307
byte-identical Windows v1 artifacts with no new skips; each verifier reports
307 passes per producer. Windows-generated trusted sidecars stay under
`m1_parity/win/`. Report actual counts and diagnostics before closing M1.
M2 and the paused later MIR roadmap stages have not been started. Backend,
frontend/plugin and project-DLL builds remain maintainer-owned follow-ups.
