# Minimal SNEX portable runner

This standalone target uses HISE_INCLUDE_SNEX=0 and
HISE_MINIMAL_SNEX_RUNTIME=1. Build only through the scoped playground workflow.
Do not change the playground project or build other HISE targets.

## Milestone status: M2 complete

macOS and Windows native verification and both cross-OS consumption directions
have passed. Each corpus run reports 307 positive executions, four expected index
rejections, 87 individually listed exclusions and zero failures, using the full
and minimal consumers. The maintainer confirmed the Windows results; the local
Windows-to-macOS report also records the passing result.

The commands below remain the regression/verification procedure. Runtime Callable
binding and later integration work require a separate roadmap review before M3.

## Production path

The full compiler exports SNOB v4 containing LINP schema 7: ordinary resolved
LoweringInput, not binary MIR or a restricted portable AST. Both full and minimal
consumers decode the same input and use the ordinary MIR lowerer. The compiler,
parser, interpreter and compiler-side type system are absent from this target.

Native functions use the existing host maps. Registered native roots are
placement-constructed in aligned JIT-owned BSS and reverse-destroyed. Failed loads
preserve the live instance. Load/JIT/destruction must remain off the audio thread;
reload and execution require host coordination.

The scope is parity with existing guards, NOT a malicious-artifact sandbox.
Explicit known-allocation starting offsets are checked, not complete native access
extent or dynamic-index safety. The known unchecked dyn/dyn_access2.h fixture is
recorded in portable_corpus.json and each report: input 6 passes, but input 32 is
unsafe and is not executed. No general memory/lifetime proof is claimed.

--validate --file:program.snob decodes, lowers and scans without loading modules,
linking, generating machine code or executing payload code. Malformed code/receiver tests
use validation-only mode; CLI framing errors also test early --run failure. --run executes trusted artifacts. Old artifacts must be
regenerated; PAST, LAST and binary-MIR artifact formats/readers are removed.

## Windows verification

Run from the repository root with Python 3 and Visual Studio 2026 available.
The full build-and-test command regenerates ignored index MIR baselines/templates
before the C++ tests; no generated MIR files need to be copied from macOS. The
Python sampler tests independently regenerate their inputs in a temporary directory.


```text
python tools/snex_playground/buildandtest.py --no-cdb
python tools/snex_playground/buildandtest.py --build-minimal-runner
python tools/snex_playground/buildandtest.py --test-minimal-runner
python tools/snex_playground/buildandtest.py --test-portable-v2
python tools/snex_playground/buildandtest.py --portable-v2-coverage
python tools/snex_playground/test_index_samples.py
python tools/snex_playground/test_index_catalog_diagnostics.py
python tools/snex_playground/test_portable_cli.py
```

Expected: full unit suite passes, 8 smoke tests, 20 production portable tests,
9 sampler tests, 14 catalog-diagnostic tests, 5 portable CLI tests, and 307 positive corpus fixtures pass in
BOTH full and minimal consumers. Four unsafe index policies reject explicitly.
Frame-3/frame-4 interpolation passes. Of the original 307 sources, 303 execute
and four reject; unsupported unsafe policies are not admitted for parity.
The other 87 fixtures have individually listed expected-error or scalar CLI metadata
exclusions. Unexpected export/load/execution failures NEVER become skips.

The corpus command writes Windows artifacts and coverage.json under:

```text
tools/snex_minimal_runner/v2_artifacts/win/
```

The executable is:

```text
tools/snex_minimal_runner/Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_minimal_runner.exe
```

## Cross-OS checks

Current macOS-produced schema-6 artifacts are under:

```text
tools/snex_minimal_runner/v2_artifacts/mac/
```

Copy that complete directory to the same relative path on Windows, preserving
subdirectories. Then consume it without re-exporting:

```text
python tools/snex_playground/buildandtest.py --portable-verify-origin:mac
```

Expected: 307 positives pass in both Windows consumers, with four explicit producer
index rejections checked against the ledger/report and no artifacts for those paths.
Results go to v2_artifacts/mac/verified-on-win.json. Missing positive artifacts or
missing producer rejection evidence fail explicitly. Regenerate old artifact sets.

Return the complete Windows-produced v2_artifacts/win directory to macOS. Run:

```text
python3 tools/snex_playground/buildandtest.py --portable-verify-origin:win
```

That writes v2_artifacts/win/verified-on-mac.json. Both cross-OS directions and
Windows native verification have now passed, closing M2's cross-platform gate.
Retain the complete producer and consume-only reports when repeating these checks;
M0/M1 results are not substitutes for schema-6 verification.

## Verified M2 results

Full scoped playground suite, minimal build, 8 smoke tests, 20 production tests,
9 sampler tests, 14 catalog-diagnostic tests and 5 portable CLI tests pass on macOS.
The maintainer confirmed Windows native verification and macOS-to-Windows consumption.
Windows-to-macOS consumption also passes. Production corpus: 307 positives,
four explicit index rejections, 307/307 original accounted for (303 positives plus
four rejections), 87 individually listed metadata/negative-test exclusions.

The 126-entry catalog includes 48 generic frame interpolation helpers. They share
coordinate calculations across lanes and reuse existing scalar interpolation
methods, with distinct logical lane count/padded stride. All sample/probe checks
pass, plus 4,519,776 bitwise lane comparisons against native C++, ordinary getFrom
and production portable execution. Compressed payload is 106,674 bytes (104.2 KiB).
Old schema-5 artifacts must be regenerated.

The index boundary is fail-closed in export and load: no expanded getFrom body
may bypass opaque IndexAccess requests. Rejections are recorded separately from
passes in portable_corpus.json and coverage.json:

- dyn/dyn_wrap_3.h, index/index13.h, index/index8.h, span/span_double_index.h:
  unsafe index policy has no trusted helper.

The corpus command succeeds only when all positives and explicit rejection
reasons match the ledger. A newly admitted expected negative is also an error.

Additional C++ production tests compare repeated execution, initialization,
references, methods, constructors/destructors, large snapshots and independent
state against ordinary MIR after destroying the producer compiler. They also
cover repeated export/reload. Existing lifecycle tests cover failed-load
preservation, reverse destruction and nested/concurrent import resolvers.

The full design and wire format are documented in:

```text
hi_snex/snex_mir_runtime/PORTABLE_AST_V2.md
hi_snex/snex_components/PORTABLE_MIR_AST_MIGRATION_PLAN.md
```

M2_REIMPLEMENTATION_AUDIT.md records the completed cleanup. No commits or builds
outside the scoped workflow were made. Use python3 instead of python on macOS.
