# History - snex-workbench-retirement

### Source-reported history

The retirement decision supersedes the live session cutover in [superseded W](../../../hi_snex/development_plans/WORKBENCH_REFACTOR.md), especially 37-197 and 465-end. Its intermediate build instructions and review order no longer apply. The original checkpoint recorded shared MIR/interpreter roots and a tolerant symbol scanner, not retirement work. No removal or host compatibility pass was claimed. Additional provenance: [Q4 and Q9](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [accepted scope](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).

### Inspected consumer paths
Paths below are relative to `hi_scripting/scripting/`.

- `scriptnode/node_library/HiseNodeFactory.cpp` registers timer, oscillator and `core.snex_node` consumers. `scriptnode/snex_nodes/SnexShaper.h` contains legacy code, but reachability was not established.
- `scriptnode/snex_nodes/SnexSource.h` resolves a stored class ID through `DspNetwork::CodeManager`. `setWorkbench` changes listeners, updates parameter handling, supplies defaults, installs a tester, forwards polyphony and triggers compilation. Removing the call to hide the editor breaks execution.
- `scriptnode/api/DspNetwork.cpp` caches by type and class. `SnexSourceCompileHandler` can compile synchronously or on its own thread. `SnexSource.cpp::recompiled` consumes results and binds callbacks, with debug pointer setup interleaved. `SnexNode.h` consults the source for `getPlotValue` requirements.
- `scriptnode/snex_nodes/SnexSource.cpp` also contains the authoring surface `SnexMenuBar`. `SnexOscillator.cpp` uses compile results for display errors.
- `ScriptProcessor.cpp` connects graph debug sessions to the shared JavascriptThreadPool; `components/ScriptingPanelTypes.cpp` opens a shared session editor. Neither establishes legacy node migration.

### Separate playground surfaces
`tools/snex_playground/Source/MainComponent.cpp` uses its own session, `PlaygroundTestController` and `PlaygroundTaskRunner`. It is distinct from `hi_snex/snex_components/snex_JitPlayground.cpp`. The standalone worker has step and pointer-move paths, but the older handoff did not establish live behavior or the 'Pause next test' control.
