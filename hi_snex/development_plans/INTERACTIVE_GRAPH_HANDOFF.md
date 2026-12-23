# Session handoff - after X1

Read `CLAUDE.md` and `INTERACTIVE_GRAPH_PLAN.md` first. This supersedes the older B6.3 handoff in
`tmp_graph_check/`. Resume at **X2**, not clone authoring or a redesign of the XML emitter. The user
agreed to the placement rules; no X2 code yet. Keep changes small, experimental and independently
verified. Ask one semantic question at a time if a new decision matters.

## Moving machines

- Transfer the working changes, not just this note. Check especially `hi_dsp_library/dsl/dsl_SourceMap.cpp`,
  `hi_snex/snex_parser/snex_jit_SourceAnalysis.cpp`, new graph fixtures and the plan files. No main-repo
  commit was requested. Do not lose the maintainer's own edits or touch `graph_tests/clone.snex`.
- The external editor repo is separate (`../Projekte/hise-external-editor-extensions` on this machine).
  B6.6 was published at `2ea2767acc3b5376891f70a85aadb0f41dbb3c43`. H1 grammar, generated parser and Zed
  captures are local only. Transfer those separately if needed. No permission to commit or repin again.
- Rebuild Debug SNEX tools on the new machine. Regenerate pre-format-9 SNOBs. The maintainer builds
  HISE and tests live; no agent HISE builds, HISE tests, Git or delegation without explicit permission.

## Fast reproduction

Use `Engine.createDspNetwork("DriveTest")` in Script FX and `DspNetworks/Networks/DriveTest.snex`:

```cpp
#graph
using Drive = core.gain[Gain:6];
export
{
    AllowCompilation:true;
    Graph:Drive -> { Math.tanh(input) } -> math.mul -> core.gain[@output, Gain:-6];
};
#endgraph
```

Open the external `.snex` editor beside scriptnode, press F5, then move Drive's Gain and Smoothing.
Gain edits the alias. Smoothing currently adds `Drive[Smoothing:...]` in Graph. X2 should put it beside
Gain in the declaration for this case. Try the acceptance matrix in the plan plus nesting and undo.
The user confirmed live F5, diagnostics, Locked, class/alias/template literal edits, diff highlights and
X1 interaction. The editor follows replacements naturally; don't add forced caret navigation.

## Implementation shortcuts

- Search `HISE_DSL_EXPERIMENTAL` (default 1). The maintainer deliberately marked quick hacks this way.
  `DspNetwork::Holder::getOrCreate()` checks cached networks before file lookup. Clearing only in the
  editor callback caused a cold-start reconnection bug. Keep clearing in processor compilation.
  `BackendSnexObjectFactory` already reuses sessions and restores watchers. Don't register twice.
- In `hi_dsp_library/dsl`, `dsl_Parser.cpp` captures literals and `GraphAST::Invocation` spans.
  `dsl_Normalizer.cpp::instantiate()` overwrites `node.invocation` with the outer call. This is correct
  for moves but loses insertion candidates. Retain the candidate path separately before merging; don't
  replace the move span. Count shared sites across expansions, not just remaining candidate fields.
  `dsl_NetworkWriter.cpp::bindAnnotation()` currently skips fields already present in `e.properties`;
  watch this for shared literal overrides. `isPresentation()` is a serialization helper, not necessarily
  the exact grouping policy (e.g. Bypassed). Avoid treating generated Name/Folded as authored.
- `dsl_SourceMap.cpp` uses ValueTree identity, immutable character offsets and the previous generated
  snapshot as the three-way merge base. Never reset that base to the manually edited document. The
  line merge can conflict on unrelated edits to one line. The editor diff baseline is the last save,
  not the merge base. Wait for 300 ms debounce before F5; pending updates can be discarded.
- Known prototype failure: a spare `#endgraph` throws from raw `pp.process()` in DspNetwork.cpp.
  This was not the `math.expr` warning. Eventually reuse `Diagnostics::prepare()` rather than adding
  another parser. `UriError::sourceType` must stay None until `logUriError()`. CLI `expand` still ends
  in the expected generation placeholder; `networkOnly` bypasses it. H3 runtime imports are not wired.

## Verification

Last X1 run: 964 playground (12 graph foundation), 48 LSP and 34 XML/canonical round trips. Earlier
format-9 CLI run: 41 tests. Stripped build (3) and Tree-sitter (37) were earlier checkpoints, not X1.
From the repository root on Windows:

```text
python tools/snex_playground/buildandtest.py --test:graph_foundation
python tools/snex_playground/buildandtest.py --no-cdb
python tools/snex_compiler/buildandtest.py --build-only
py -3.14 -B tools/snex_compiler/test_lsp.py
```

Extend `hi_snex/unit_test/snex_GraphFoundationTests.cpp`. For round trips copy the entire
`tools/snex_compiler/graph_tests` directory to a fresh temporary folder, omit `clone.snex` in the copy
only, and run the copied `check_templates.py` with Debug `snex_compiler` and `cdb` on PATH. Use the
playground file runner for isolated SNEX probes, not improvised CLI process metadata.
