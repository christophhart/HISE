# Standing requirements - snex-workbench-retirement

## Established requirements

- Legacy `snex_node`, `snex_osc`, `snex_timer` and related consumers become read-only for code authoring, not for operating existing controls, automation or data connections. Preserve project identities and stored source associations. Existing nodes predate SNOB and must load and compile their source without a compiled fallback. Preserve playback and supported exports.
- Retire only dedicated legacy authoring and debugging. Do not implement W's 11-step live session replacement, require a `SnexSession` per legacy node, migrate user projects to SNOB or introduce a new editing model. Delete only pieces proven to have no remaining consumers, regardless of workbench naming.
- Preserve non-UI consumers of `setWorkbench` and `SnexSource.cpp::recompiled`, including compilation, parameter handling, defaults, polyphony, testing, callback and complex data binding, and `getPlotValue` requirements. Do not remove the whole listener to eliminate a debug action.
- Preserve shared infrastructure and current graph editing. `snex-interactive-graph` retains new graph sessions; `snex-hisescript-interop` owns callable behavior. Coordinate with `snex-network-to-snob` before touching `ValueTreeBuilder::Format::JitCompiledInstance`, container/parameter/wrapper builders or inliners. These shared-consumer checks are not retirement prerequisites.
- Use host suspension for changes visible to audio processing. No blocking, allocation or I/O on the audio thread. The standalone worker's read/write lock is not a pattern for live audio. Do not add a new scheduler.
- HISE builds, HISE tests, live UI and exported target checks belong to the maintainer.

## Proposed requirements (not approved)

- Compare against existing source-backed networks before deeper pruning. Do not silently regenerate source, require a replacement editor or assume every legacy type supports every export mode. Keep IDE-only changes behind backend guards.
- Preserve oscillator-specific `process(OscProcessData&)` rather than treating it as generic `ProcessData<C>`, timer non-SNEX modes and `HISE_INCLUDE_SNEX`-off compilation. Do not require unsupported shaper callbacks.
- Keep test surfaces distinct and report observed host results separately from source review and automated fixtures. Retained support code should be justified by consumers rather than measuring success by files deleted.
- Proposed document relationships to register after initialization: `maintains` [guidelines/snex/runtime.md](../../snex/runtime.md) for the legacy source-loading boundary only, distinguishing retained implementation from retired UI; `references` [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for live graph scope, [guidelines/development/threading-system.md](../../development/threading-system.md) for host suspension and callback lifetime, and [tools/snex_playground/README.md](../../../tools/snex_playground/README.md) for tool regressions.
