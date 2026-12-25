# snex-workbench-retirement - preserve existing nodes without the legacy editor

North Star: Retire legacy SNEX node editing while preserving source loading, compilation, playback and export.

Keep existing SNEX projects playable and exportable as HISE retires the legacy node editor and debugger.

## The decision that supersedes the old roadmap

Legacy `snex_node`, `snex_osc`, `snex_timer` and related consumers become read-only for code authoring.
Existing nodes load SNEX source and must continue to compile it. They predate SNOB; there is no compiled
artifact to fall back to. Retire the dedicated authoring and debugging experience, not execution or the
ability to operate existing controls, automation and data connections.

This replaces the live session cutover proposed in `WORKBENCH_REFACTOR.md` (W). Do not implement its
11-step replacement sequence, require a SnexSession per legacy node, migrate user projects to SNOB, or
introduce a new editing model here. Do not remove all code with workbench in its name. Delete only pieces
shown to have no remaining consumers. Keep existing project identities and stored source associations.

## Why hiding the editor and deleting the workbench are different changes

Inspection found two paths in use. Paths in this section are relative to `hi_scripting/scripting/`.

- `scriptnode/node_library/HiseNodeFactory.cpp` registers timer, oscillator and `core.snex_node` consumers.
  `scriptnode/snex_nodes/SnexShaper.h` also contains legacy code; confirm actual registrations and target
  guards before assuming the shaper is live or removable.
- `scriptnode/snex_nodes/SnexSource.h` resolves a stored class ID through `DspNetwork::CodeManager`.
  `setWorkbench` changes listeners, updates parameter handling, supplies defaults, installs a tester,
  forwards polyphony and triggers compilation. Removing that call to hide the editor breaks execution.
- `scriptnode/api/DspNetwork.cpp` caches by type and class; `SnexSourceCompileHandler` can compile
  synchronously or on its own thread. `SnexSource.cpp::recompiled` consumes results and binds callbacks.
  `SnexNode.h` even consults the source for `getPlotValue` requirements. Preserve non-UI consumers.
- `scriptnode/snex_nodes/SnexSource.cpp` also contains `SnexMenuBar`: file creation, parameter and data
  definition edits, debug toggle, workbench selection and `SnexEditorPanel` activation. Trace those routes
  separately from loading a stored class. `SnexOscillator.cpp` uses compile results for display errors.
- Separately, `ScriptProcessor.cpp` connects graph debug sessions to the shared JavascriptThreadPool and
  `components/ScriptingPanelTypes.cpp` opens a shared session editor. Their existence does not mean legacy
  nodes have migrated. Preserve shared infrastructure and current graph editing.

The original checkpoint records shared MIR/interpreter roots and a tolerant symbol scanner. Those are useful
implementation history, not evidence that retirement has begun. No removal or host compatibility pass is
claimed. W's historical instructions about intermediate builds and review order do not apply.

## Proposed retirement sequence

### Establish the compatibility baseline

Start with representative existing source-backed networks, not newly generated artifacts. Map each reachable
legacy UI entry to the registrations, listeners, previews, tests and runtime code it shares. Include restored
workspace panels and alternative routes into the editor. Distinguish source/class creation and schema editing
from ordinary value changes and data binding. Record baseline behavior for invalid or missing source too.

Exit with a consumer map and repeatable fixtures: node IDs and source selection, expected compile status,
parameter/default and external slot layout, audio or modulation output, save/reopen and supported export paths.
Record target, channel and voice settings. Do not assume every legacy type supports every export mode.

Use these concrete regression pairs in `hi_scripting/scripting/scriptnode/snex_nodes/`:

- `SnexNode.h` and `SnexSource.cpp`: exercise block and frame, event input and the optional modulation/plot
  outputs. Compile valid source, then an invalid variant, then repair externally and reopen. Check errors
  and successful recovery. `recompiled` resets handlers, checks active channel mismatch, initializes object
  storage and rebinds callbacks, parameters and complex data in order. Debug pointer setup is interleaved
  with this work. Do not delete the whole listener to remove the debug action.
- `SnexOscillator.cpp`: `process(OscProcessData&)` is not a generic `ProcessData<C>` callback. `tick(double)`
  renders one sample through `process`. Verify the display buffer and audio after disconnecting its menu bar.
- `SnexTimer.cpp`: check `getTimerValue()` in SNEX mode plus unaffected Ping, Toggle and Random modes.
  Preserve `HISE_INCLUDE_SNEX`-off compilation. For reachable shapers retain prepare/reset, external data,
  block and frame support without requiring unsupported event or modulation callbacks.

### Retire authoring without disconnecting the processor

Remove dedicated code creation, editing and debugging entry points for the identified legacy nodes. Keep
load-time resolution, useful error reporting, existing parameter operation and required preview behavior.
Opening an old project must not require a replacement editor or silently regenerate its source. Verify how
old layouts behave when an editor is no longer available. Keep IDE-only changes behind backend guards.

Exit when old nodes still compile and respond, no remaining legacy authoring route is exposed, and opening,
closing and restoring affected UI does not leave stale workbench callbacks or listeners. Compare against the
baseline before removing deeper infrastructure.

### Prune only proven dead dependencies and verify compatibility

Account for queued compilation, active execution and object lifetime before detaching handlers. Use the host
suspension path for changes visible to audio processing; no blocking, allocation or I/O on the audio thread.
Preserve the previous path wherever removal would discard a required runtime or export service. Document why
remaining support code survives, rather than counting deleted files as success.

- Reopen existing networks without a `.snob`. Compare mono/stereo block and frame callback selection where
  applicable, repeated instances sharing a file, oscillator/timer behavior, events, reset and modulation.
- Change a parameter and replace external data, save and reload. Check the same mappings and output. Verify
  invalid source remains diagnosable without the editor. Compare supported exports and frontend behavior.
- Exercise teardown with pending compilation, failed compilation and class changes. No posted callback may
  reach an old owner. Clear and reattach external data, including empty slots and display buffers. Verify
  one bad node cannot publish old callbacks into a different instance. Watch direct execution and failed
  suspension: the task kind alone does not guarantee that voices stopped. Do not add a new scheduler.
- Check that the standalone playground, shared editor/debugger, direct `core.expr` / `JitExpression`,
  `JitFileTestCase`, CI fixtures and `DspNetwork::createTest()` / `ScriptNetworkTest` remain independent.
  HISE builds, HISE tests, live UI and exported target checks belong to the maintainer. Record observed
  results separately from source review and automated fixture coverage.

### Do not confuse test surfaces

`tools/snex_playground/Source/MainComponent.cpp` uses its own session, `PlaygroundTestController` and
`PlaygroundTaskRunner`. It is not the older `hi_snex/snex_components/snex_JitPlayground.cpp` component.
Keep command-line expected-error tests; an unsupported `JitFileTestCase::prepareSessionCompilation` fixture
is not a passing UI test. Check compile supersession of queued tests and pause/wake before replacing state.
The worker's read/write lock is not a pattern for live audio. The standalone worker's step and pointer-move
paths exist; their live behavior and 'Pause next test' control are not established by the older handoff.

In `tools/snex_playground/test_files/regression/`, keep `channel_overload_deduction.h` and
`channel_template_deduction.h`. Generated wrapper tests under `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp`
cover oscillator exclusions, timer-specific dispatch and backend switches, not legacy source rebinding.
Retain `nested_inline.h` as an unresolved comparison: input 4, explicit Inlining, interpreter vs JIT. An
aggregate run with default optimizations cannot close this. None of these require a live session cutover.

## Boundaries and documents

Coordinate with `snex-network-to-snob` before touching `ValueTreeBuilder::Format::JitCompiledInstance`,
container/parameter/wrapper builders or inliners. `snex-interactive-graph` retains new graph sessions;
`snex-hisescript-interop` owns callable behavior. These are shared-consumer checks, not prerequisites for
retiring legacy UX. The historical nested-inline interpreter report is not a retirement gate.

Proposed project-level document relationships, to register after initialization:

- `maintains` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for the legacy source-loading
  boundary only. Distinguish the retained implementation from the retired UI.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for live graph scope.
- `references` [guidelines/development/threading-system.md](../../../../guidelines/development/threading-system.md)
  for host suspension and callback lifetime.
- `references` [tools/snex_playground/README.md](../../../../tools/snex_playground/README.md) for tool regressions.

Provenance: [superseded W](../../WORKBENCH_REFACTOR.md), especially 37-197 and 465-end;
[Q4 and Q9](../CLAIM_RESEARCH.md), [inventory](../INVENTORY.md) and [accepted scope](../ARCHITECTURE.md).
