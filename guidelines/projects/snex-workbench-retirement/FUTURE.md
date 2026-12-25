# Outstanding work - snex-workbench-retirement

### Outstanding notes

- Retain `nested_inline.h` as an unresolved interpreter versus JIT comparison with input 4 and explicit Inlining. An aggregate run with default optimizations cannot close it. The historical nested-inline interpreter report is not a retirement gate and does not require a live session cutover.

## compatibility-baseline - Establish the compatibility baseline

- Start with representative existing source-backed networks, not newly generated artifacts. Map each reachable legacy UI entry to shared registrations, listeners, previews, tests and runtime code. Include restored workspace panels and alternative editor routes.
- Confirm actual shaper registrations and target guards before classifying `SnexShaper.h` as live or removable. Distinguish source/class creation and schema editing from ordinary value changes and data binding.
- Record valid, invalid and missing-source behavior. Capture target, channel and voice settings and determine supported export paths per legacy type.
- Establish repeatable regression fixtures for the concrete consumers in `hi_scripting/scripting/scriptnode/snex_nodes/`.

### Acceptance

- Produce a consumer map and repeatable fixtures recording node IDs, source selection, expected compile status, parameter/default and external slot layout, audio or modulation output, save/reopen behavior and supported exports.
- `SnexNode.h` and `SnexSource.cpp`: exercise block and frame processing, event input and optional modulation/plot outputs. Compile valid source, then an invalid variant, then repair externally and reopen. Check errors and successful recovery, including handler reset, active channel mismatch checks, object storage initialization and ordered rebinding of callbacks, parameters and complex data.
- `SnexOscillator.cpp`: establish display buffer and audio behavior for `process(OscProcessData&)` and `tick(double)`, which renders one sample through `process`.
- `SnexTimer.cpp`: check `getTimerValue()` in SNEX mode and unaffected Ping, Toggle and Random modes. Check compilation with `HISE_INCLUDE_SNEX` off.
- For reachable shapers, cover prepare/reset, external data, block and frame support without requiring unsupported event or modulation callbacks.

## retire-authoring - Retire authoring without disconnecting the processor

- Remove dedicated code creation, editing and debugging routes for identified legacy nodes. Trace `SnexMenuBar` file creation, parameter and data definition edits, debug toggle, workbench selection and `SnexEditorPanel` activation separately from stored-class loading.
- Preserve load-time resolution, useful error reporting, existing parameter operation and required previews. Separate debug pointer setup from runtime rebinding in `SnexSource.cpp::recompiled` rather than deleting the listener.
- Verify old workspace layouts when the editor is unavailable, including opening, closing and restoring affected UI. Keep IDE-only changes behind backend guards.
- Compare behavior against the baseline before removing deeper infrastructure.

### Acceptance

- Old nodes still compile and respond without a replacement editor or silent source regeneration. No legacy authoring route remains exposed.
- Opening, closing and restoring affected UI leaves no stale workbench callbacks or listeners.
- Verify `SnexOscillator.cpp` display buffer and audio after disconnecting its menu bar, including display errors from compile results.

## prune-and-verify - Prune only proven dead dependencies and verify compatibility

- Account for queued compilation, active execution and object lifetime before detaching handlers. Preserve the previous path wherever removal would discard a required runtime or export service. Document why remaining support code survives.
- Check direct execution and failed suspension; task kind alone does not guarantee that voices stopped.
- Keep standalone playground, shared editor/debugger, direct expression execution, command-line tests, CI fixtures and network test paths independent. Check compile supersession of queued tests and pause/wake before replacing state.
- Record maintainer-observed HISE build, HISE test, live UI and exported target results separately from source review and automated fixture coverage.

### Acceptance

- Reopen existing networks without a `.snob`. Compare mono/stereo block and frame callback selection where applicable, repeated instances sharing a file, oscillator/timer behavior, events, reset and modulation.
- Change a parameter and replace external data, save and reload, then check the same mappings and output. Verify invalid source remains diagnosable without the editor. Compare supported exports and frontend behavior.
- Exercise teardown with pending compilation, failed compilation and class changes. No posted callback may reach an old owner. Clear and reattach external data, including empty slots and display buffers. Verify one bad node cannot publish old callbacks into a different instance.
- Check independence of the standalone playground, shared editor/debugger, direct `core.expr` / `JitExpression`, `JitFileTestCase`, CI fixtures and `DspNetwork::createTest()` / `ScriptNetworkTest`.
- Retain command-line expected-error tests and `tools/snex_playground/test_files/regression/channel_overload_deduction.h` and `tools/snex_playground/test_files/regression/channel_template_deduction.h`. An unsupported `JitFileTestCase::prepareSessionCompilation` fixture is not a passing UI test. Generated wrapper tests in `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp` cover oscillator exclusions, timer-specific dispatch and backend switches, not legacy source rebinding.
