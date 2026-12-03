# Portable SNEX AST-to-MIR migration plan

## Status and objective

This migration takes priority over the unfinished stages of
[PORTABLE_MIR_BACKEND_PLAN.md](PORTABLE_MIR_BACKEND_PLAN.md). Do not implement
Stage 3a, Stage 4, or Stage 5 from that roadmap during this migration. Keep the
current binary-MIR implementation as the working baseline until the replacement
passes its scoped tests. After the migration, review and revise those stages
before resuming them; their artifact, linking, and export assumptions may no
longer hold.

The current `.snob` format contains bounded, compressed binary MIR. The backend
exports it and the minimal runtime reads, links, and JITs it. The fixed native
maps and lazy node metadata already exist. Supported scalar fixtures previously
verified 307 Windows-produced and 307 macOS-produced artifacts in both
directions; this is a functional baseline, not complete fixture coverage or a
security guarantee. `HISE_INCLUDE_SNEX=0` with `HISE_MINIMAL_SNEX_RUNTIME=1`
has now been validated as the standalone `tools/snex_minimal_runner` target on
macOS and Windows (M0). M1 shared-lowerer implementation and macOS verification
are complete; maintainer review and Windows M1 verification are pending. See
[the M1 review record](../../tools/snex_minimal_runner/M1_REVIEW.md). Per-instance
HiseScript callable binding is still a later stage.

Replace externally supplied binary MIR with a versioned portable AST artifact.
The full SNEX compiler converts its resolved AST and complex-type layouts to a
small, compiler-independent representation (Pass 1). A shared, independently
validated lowerer (Pass 2) turns that representation into MIR text and JIT
code in either build. Keep the full compiler, interpreter, `TypeInfo`,
`FunctionData`, `ComplexType`, and SNEX source parser out of the minimal target.
Keep ordinary `BackendSnexObject`, SNEX-to-C++ generation, and the HiseScript
`bindCallback()`/`finalise()` API unchanged. Portable-only restrictions apply
only to `.snob` export and loading, not to ordinary SNEX or C++ output.

This is a restricted portable execution contract and defense in depth, not a
promise that native MIR, host callbacks, or untrusted expansions are sandboxed.
No new per-access bounds check is to be inserted into the DSP hot path. Existing
`index::` policies retain their existing runtime costs. Reject portable code
whose memory-access safety cannot be established under the chosen contract.

## Isolated macOS workflow and stop policy

Work in a separate worktree based on the agreed repository state. Keep generated
Projucer/Xcode output, test artifacts, and temporary files inside that
worktree. Do not copy over or reset edits in the maintainer's main checkout.
Inspect submodule availability and project-level preprocessor flags before
building; the MIR C translation units do not include `hi_snex.h`. Do not run
HISE IDE, frontend, exported-plugin, or project-DLL builds. Extend the scoped
`tools/snex_playground/buildandtest.py` workflow and its README for any new
portable CLI target so that all agent-led builds remain inside the documented
playground exception. Use the existing macOS playground build and the new
minimal CLI as separate executables.

Proceed through compile errors, missing dependencies, failing fixtures, and
ordinary lowerer refactors without interrupting the maintainer. Record
coverage changes and the reason for every portable-only rejection. Stop and
ask only when (1) a result requires another operating system to verify, or
(2) a necessary solution changes architecture outside this MirBuilder/portable
artifact migration, such as the native object ABI, HiseScript callback
contract, audio-thread ownership, or a full process/memory sandbox. Do not
silently relax validation or modify unrelated code to make a test green.

## Target boundary

```text
Full SNEX: source -> existing resolved SNEX AST
                  -> Pass 1: canonical portable AST + user layouts
                  -> portable export check -> .snob v2
                  -> Pass 2 (shared) -> MIR text -> MIR JIT

Minimal CLI: .snob v2 -> bounded decode -> authoritative portable validation
                      -> host native layouts/import resolution
                      -> Pass 2 (shared) -> MIR text -> MIR JIT
```

Pass 1 consumes the existing resolved `ValueTree` AST and the result of
`NamespaceHandler::createDataLayouts()`. It converts type and function data
into a versioned set of primitive types, explicit call signatures, member
identities, index policies, and compiler-independent layout descriptors. It
must not serialize live function/object addresses. Split user-defined layouts
from native/library layouts. The artifact identifies required native types;
the host supplies their actual layouts, sizes, alignment, and functions at
load time. Extend the lightweight host registries where their current
size/alignment/parameter/function metadata is insufficient; do not smuggle
compiler-owned `ComplexType` objects into the runtime.

Pass 2 consumes only the canonical representation and host-supplied tables.
Refactor `MirBuilder`, `MirState`, `MirInstructions`, `MirInliners`,
`MirHelpers`, and the necessary `MirCompiler` plumbing, instead of copying a
second lowering implementation. The current AST path produces MIR text and
calls `MIR_scan_string()`; enable the scanner consistently for the minimal MIR
C units when this path is ready. Remove runtime dependencies on
`SimpleTypeParser`, `TypeInfo`, `FunctionData`, `GlobalScope`, and
`MirFunctionCollection` through explicit portable descriptors and instance-
safe MIR ownership. Do not add process-wide mutable resolver state.

The portable validator runs at `.snob` export for immediate diagnostics and
again after bounded decode in the minimal runtime before generating MIR text.
Only the runtime check is authoritative for externally supplied artifacts.
Validate the exact representation consumed by Pass 2: allowed nodes and
properties, tree depth/size, canonical IDs and literal encodings, function
signatures and direct call targets, layout sizes/alignment/member bounds,
reference origins and lifetimes, and native ABI matches. Never trust a
producer-supplied native offset or a string that becomes unescaped MIR text.
Reject unknown constructs, fabricated process pointers, unchecked pointer
arithmetic, integer-to-pointer conversion, and unvalidated direct memory
operands. Validate inliner and native import effects, not only `Subscript` and
`Dot`. Keep existing restrictions on unaudited `data`, `container`, `wrap`,
bound objects, and unsupported signatures until specifically reviewed.

For portable subscripts, permit statically proven accesses or suitable
`index::` policies. Reject unchecked dynamic `int` and `index::unsafe` paths;
check a fixed wrapper's bound against its actual container. For a dynamic
`dyn`, a `wrapped<0>`-style policy uses the live size; handle empty buffers
explicitly. A member access is valid only when its base is a verified live
object and its member fits the trusted actual allocation. Treat references to
host-supplied audio, external-data buffers, and native object fields as
runtime-owned descriptors with explicit size/lifetime contracts; validating
the byte layout of a pointer-bearing struct alone does not validate the
allocation it references. If a necessary access cannot be proved under this
contract without a new hot-path check, reject it or report an architectural
stop rather than pretending it is isolated.

## Execution milestones

### M0. Minimal-only binary-replay baseline

- Create a separate JUCE CLI under `tools/snex_playground/` with its own
  `.jucer` and generated macOS project. Do not change the existing playground
  configuration. Set project-level `HISE_INCLUDE_SNEX=0` and
  `HISE_MINIMAL_SNEX_RUNTIME=1` for all module and MIR C translation units.
- Implement the same scalar `.snob` `--run --file: --entry: --args:` contract as
  the playground, with deterministic output and failure codes. Link only the
  runtime, required host maps, and their actual dependencies. Fix minimal-only
  compile/link issues without adding the full SNEX compiler.
- Add a build command for this CLI to the existing scoped Python workflow.
  Export v1 artifacts with the unchanged full playground and run verification
  with `--portable-verify --exe:<minimal-cli>`. Include corruption, missing
  import, channel, and native-node smoke tests. Establish and record actual
  fixture counts and macOS results before modifying the artifact format.

### M1. Shared Pass 2 without behavior changes

- Inventory every compiler-only type and parser reference in the current MIR
  lowerer; define small descriptors at the Pass 1/Pass 2 boundary. Use
  minimal-only compilation errors as an inventory tool, not as evidence of
  semantic correctness. Preserve MIR text and results from the full build as
  a comparison baseline.
- Split the lowerer once and make the full compiler use it first. Compare
  MIR text or normalized instruction output and run the complete playground
  suite. Then enable `MIR_NO_SCAN=0` for both MIR C units in the minimal build,
  reuse that same lowerer there, and rerun full/minimal tests.
- Keep source-to-C++ and ordinary SNEX compilation behavior unchanged. Make
  import resolution and compiled code/data ownership suitable for independent
  instances; never perform linking or generation on the audio thread.

### M2. Portable schema, validation, and artifact v2

- Version the `.snob` payload for the canonical AST, user layouts, required
  host-native identities, ABI and channel contracts, ordered compiler settings,
  and source hash. Reuse bounded framing, zstd, and integrity checks where
  appropriate. A checksum or source hash is not publisher authentication.
- Generate v2 only from the opt-in SNEX-to-`.snob` exporter. Check the same
  portable policy at export and in the minimal CLI before MIR text generation.
  Preserve v1 solely as a clearly separated migration/test baseline; do not
  silently execute a v1 binary MIR artifact under the v2 safety policy or
  downgrade to v1 when validation fails.
- Test deliberately forged nodes, type labels, native layouts, member offsets,
  index wrappers/lengths, pointer origins, function signatures/imports, raw
  MIR-text injection attempts, empty dynamic buffers, oversized trees, and
  truncated artifacts. Include successful host-native layout resolution and
  direct internal-function calls. No test should need to execute malicious
  generated code to establish rejection.

### M3. Parity and cross-platform handoff

- Regenerate artifacts in the worktree and run the existing scalar fixture
  metadata verification through the separate CLI, comparing full-SNEX results
  and minimal results. Unsupported metadata, expected compile failures, and
  non-scalar CLI signatures remain explicit skips. Track changes from the M0
  supported baseline separately from deliberate portable-policy rejections;
  never hide a regression by broadening the skip list.
- Run macOS complete playground tests, portable negative tests, and repeated
  export/load/reinitialization and concurrent native registration checks.
  Measure stripped CLI size, compressed artifact sizes, peak temporary
  memory, and off-audio-thread load/JIT times against the M0 baseline. These
  are measurements, not fixed size or speed promises.
- Prepare the same scoped runner for Windows. The only expected OS handoff is
  running the Windows minimal CLI and producing/verifying Windows v2 artifacts
  against macOS output, then reporting producer-specific pass/fail/skip counts.
  Do not claim bidirectional v2 verification until that handoff completes.

## Completion and roadmap review gate

Completion requires the standalone minimal-only target, shared Pass 2, strict
v2 validation, supported macOS functional parity, explicit changes in fixture
coverage, negative/rejection tests, and a Windows verification recipe. Mark
cross-OS validation pending until it actually runs. A green scalar suite does
not establish a sandbox, prove native callback safety, or validate HISE
backend/frontend/plugin targets; those remain maintainer-owned follow-ups.

After the migration succeeds, review the paused MIR roadmap before starting
another phase. In particular revise Stage 3a expression artifacts; Stage 4
per-instance HiseScript callable metadata, ownership, signatures, and binding
through the shared lowerer; Stage 5 project files, plugin embedding, freshness,
and v1/v2 compatibility; the minimal runtime's text-scanner and module
boundaries; and host-native type layout coverage. Update milestone acceptance
and test fixtures to describe AST v2 rather than binary MIR replay. Do not
resume those stages automatically or treat their old checklist entries as
passing under the new architecture.
