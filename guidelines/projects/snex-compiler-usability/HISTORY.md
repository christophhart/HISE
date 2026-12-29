# History - snex-compiler-usability

### Source-reported history

The project combines `guidelines/proposals/snex-cli-leniency.md` and `guidelines/proposals/snex-compiler-hise-project-context.md`. The discussion proposed M1-M5 as a unified roadmap for improving `snex_compiler` as a standalone DSP development environment while maintaining the distinction between offline experimentation and HISE deployment. No implementation or completion of these milestones was reported.

## M1 - Callback discovery

Source: `guidelines/proposals/snex-cli-leniency.md`.

Channel discovery currently requires both callbacks for a valid stereo configuration:

```cpp
auto stereoDefined =
    functions[(int)CallbackSlot::process2].second != nullptr &&
    functions[(int)CallbackSlot::processFrame2].second != nullptr;
```

A block-only smoke test failed because it lacked the unused stereo frame callback. The test used a peak detector to control a multiplier through a SNEX parameter connection:

```cpp
wrap::mod<parameter::plain<math::mul<1>, 0>, core::peak> meter;
math::mul<1> mul;
```

With the complete callback contract supplied, both consecutive 64-sample blocks produced their expected outputs on Interpreter, MIR JIT and reloaded SNOB. The source attributes the original failure to callback discovery and validation rather than modulation, parameter dispatch or backend execution.

- implemented: Independent block and frame discovery, mode-aware CLI validation and dispatch, and capability metadata are implemented. Block-only, frame-only, mixed-channel and cable-only nodes are supported. Existing paired-mask consumers and the SNOB binary format are preserved. Debug CLI built and all nine focused regressions passed. The block-only wrap::mod experiment produced 0.25 and 0.0625 across Interpreter, MIR JIT and reloaded SNOB. Updated HISE unit tests remain unrun.

- archive: Capability masks are derived from existing typed SNOB callback exports. Initialised callback collections are distinguished from legacy properties to preserve unrestricted legacy DLL compatibility without treating absent audio callbacks as unrestricted.

- accepted: Maintainer signed off M1 after review of independent callback capabilities, SNOB compatibility and nine passing Debug CLI regressions.

- Separate processing capability discovery from execution-context validation in `snex_Callable.cpp`.
- Represent block and frame processing capabilities independently for each channel count.
- Allow CLI block processing when `process` is available and CLI frame processing when `processFrame` is available, without requiring the unused callback.
- Evaluate independent capability flags and an execution-mode-aware channel validation function.
- Determine whether `FunctionCollection` can expose these capabilities without changing existing consumers.
- Resolve the CLI leniency policy and behavior when block and frame callbacks declare different channel counts.

### Acceptance

- A stereo block-processing experiment can run with only `void process(ProcessData<2>& data)`.
- A stereo frame-processing experiment can run with only `void processFrame(span<float, 2>& data)`.
- Preserve the observed `wrap::mod` smoke-test behavior for two consecutive 64-sample blocks: input `0.5` produces `0.25`, and input `0.25` produces `0.0625`, across Interpreter, MIR JIT and reloaded SNOB.

## M2 - Callback diagnostics and deployment validation

### Implementation reflection

#### Discoveries

- Block size 1 identifies a frame adapter but is also a valid host block size. Hardcoded block hosts request block processing explicitly; the envelope host also needs a frame at note-on.
- The full playground suite caught local and global ProcessData construction in two fixtures missed by focused CLI coverage. Both now use host-supplied data or avoid unused audio storage.

#### Dogfooding friction

- During callback diagnostic testing, the Debug snex_compiler asserted when an error already included a line number. The CLI error-reporting path was fixed and the focused regressions rerun successfully.

#### Friction

- The borrowing audit subagent stalled and stopped without returning findings or writing the audit file. The audit was completed directly instead.

<!-- end implementation reflection -->

Source: `guidelines/proposals/snex-cli-leniency.md`. The original smoke-test diagnostic did not identify the missing callback, making a configuration failure appear to be a compilation or execution problem.

- accepted: Maintainer signed off after all 1013 Debug SNEX playground cases and 27 focused CLI tests passed. Live HISE deployment not independently verified.

- Replace generic channel configuration failures with diagnostics identifying the exact required callback signature and available processing callbacks.
- Distinguish missing processing callbacks, incompatible channel counts, incorrect signatures, unsupported execution modes and incomplete deployment contracts where possible.
- Validate required capabilities at prepare time. Reject malformed reserved callback signatures at compile time, even when unused.
- Reuse the reference-only infrastructure for `ProcessData<N>` and `ProcessDataDyn`. Allow mutable and const references and member access without weakening opaque forwarding restrictions for `runtime_target::connection`.
- Audit SNEX-exposed API methods across the codebase, including parameter and return types. Check whether borrowing is intrinsic to the type or specific to a method before recommending a type-wide restriction.

### Acceptance

- Document audit coverage, candidate methods and types, recommended policies, rationale and compatibility risks for existing callers. Separate recommendations from migrations.
- Verify that by-value ProcessData parameters fail while reference-based helpers work and opaque connection restrictions remain intact.
- A nested preparation mismatch reaches the host through exception-safe `PrepareSpecs` reporting without a try/catch fallback and prevents processing across Interpreter, MIR and reloaded SNOB.
- A missing required stereo frame callback produces an actionable diagnostic identifying the expected signature and the available block callback, for example:

```text
Missing required stereo frame-processing callback:
    void processFrame(span<float, 2>& data)

Available processing callbacks:
    void process(ProcessData<2>& data)
```

- Sync progress: Design interview concluded. Implementation remains blocked on exception-safe preparation reporting.

- Sync progress: UndefinedMask can mean unknown legacy capabilities or known absence of audio callbacks. Review this distinction when implementing preparation-time validation.

## M3 - Optional project context and resource resolution

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The standalone compiler currently operates independently of HISE project structure. HISE already records its current working project in `projects.xml`.

## M4 - Project node discovery and factory integration

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The proposal builds on existing SNOB project integration conventions and the opaque project-node registration abstraction.

## M5 - Project-aware language services

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. Multiple projects may be open simultaneously in external editors, making implicit use of an unrelated last-opened HISE project a source of misleading diagnostics.
