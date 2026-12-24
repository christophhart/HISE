# Session handoff - D0 whole-network execution proof

Read `CLAUDE.md` and `INTERACTIVE_GRAPH_PLAN.md` first. This supersedes the older B6.3 handoff in
`tmp_graph_check/`. X2, H3 through H3.2, the root debug toggle and inactive graph highlighting were live-verified.
D2-D4 were live-verified. H5.3 graph completion received live review. Keep changes small and independently verified.

## Next: D0, then D/E

Read the [D/E sprint rules](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md#de-sprint-rules), D0 proof and known gaps,
plus the [roadmap](SNEX_META_PLAN.md). Keep new feature tests lean. Mark exceptional temporary hacks with
`HISE_DSL_EXPERIMENTAL` for R. Fix existing defects properly with focused regression tests immediately.
Start by checking the smallest handwritten network with real parameter bindings against a reference network.
Prove one standalone SNOB, then reuse the fixture for generated output. Per-instance recompilation is not the
final deployment path. Reassess H5 and the editor UX once whole-network execution works.

## After D/E: R - prototype review

Follow the [review gate](SNEX_META_PLAN.md#r---prototype-review-and-experimental-guard-retirement) before
production hardening. Review guarded and unguarded prototype changes against the working exporter. Target
retirement of `HISE_DSL_EXPERIMENTAL` then, not during D0. Keep genuine target and feature guards.

## Parked: J-A, then J-C, then J-B

The [Javadoc plan](JAVADOC_PLAN.md) preserves the completed interview. Resume only for production hardening
before C5. Do not start Hizywizard, HiseScript changes or bulk migration in the feature sprint.

Keep the existing plain graph descriptions and const examples working. `dsl_Parser.cpp` captures comments,
`dsl_Model.cpp` exposes them and `snex_GraphCompletion.cpp` supplies shared candidates. Structured public
parameter help, recursive direct-match inheritance and user SNEX docs are J-B, not current behaviour.
Remaining H5 parity, navigation and reference work does not block D0.

## Moving machines

- Transfer the working changes, not just this note. Check especially `hi_dsp_library/dsl/dsl_SourceMap.cpp`,
  `hi_snex/snex_parser/snex_jit_SourceAnalysis.cpp`, new graph fixtures and the plan files. No main-repo
  commit was requested. Do not lose the maintainer's own edits or touch `graph_tests/clone.snex`.
- The external editor repo is separate (`../Projekte/hise-external-editor-extensions` on this machine).
  B6.6 was published at `2ea2767acc3b5376891f70a85aadb0f41dbb3c43`. H1 grammar, generated parser and Zed
  captures are local only. Transfer those separately if needed. No permission to commit or repin again.
- Rebuild Debug SNEX tools on the new machine. Regenerate pre-format-9 SNOBs. The maintainer builds
  HISE and tests live; no agent HISE builds, HISE tests, Git or delegation without explicit permission.

## H5.3 reproduction

- Try `core.`, `core.gain[`, `control.xfader[Mode:` and `$hz ->` in a graph. Check the ordered
  choices contain no document words or unrelated SNEX tokens. Try an unknown factory for an empty list.
- In Imports, complete `import Tri`, `Trimmer[Le` and `@right.`. Continue typing while the popup is
  open. Test replacing a word in the middle, undo and an ordinary SNEX receiver outside the block.
- Graph matching moved from tools/snex_compiler/Source/snex_LspGraph.cpp to
  hi_snex/snex_components/snex_GraphCompletion.cpp. Both frontends reuse the graph cursor and matches.
  The GUI obtains its report from SnexSessionEditor, not a second compilation or timer.
- Also try `@fu` for `define @funky`, `.myCl` for a property class, a scoped template argument and `const `.
  Bare placements are rejected. Verify leading `//` help on a `using` alias and no `.true` after a lone dot.
- Pre-J macOS Debug: 973 playground cases and 50 LSP tests passed. Zed Release unchanged. To avoid
  auto-deployment, from tools/snex_compiler use the build script's Debug command directly:
  `python3 -B -c 'import buildandtest as b; raise SystemExit(b.run(b.debug_build()[0], False))'`.

## H3.2 reproduction

Use Imports below. Open a Trimmer workspace button before enabling debug and check the struct location.
Enable parent debugging, open the right node's virtual editor from its header and break in setParameter.
Change Volume, which drives both Level parameters. Expect the scripting thread to pause, only the right node to highlight,
and the overlay to disappear on resume. Check undo, source edits, F5 and disabling debug again.
The 14 graph foundation and 88 integration cases passed; they do not compile the HISE UI changes.

## D2-D4 reproduction

With audio running, add a breakpoint in the right instance's generic process body. Inspect level and
incoming data, remove the breakpoint while paused and resume without F5. Check mono and stereo. For
independent values remove Volume routing and set a different Level on each Trimmer. In setParameter
inspect level before and after stepping over the assignment. Check Console.dump() where available.

Focused macOS Debug tests passed: graph foundation (14), SNEX integration (88, includes graph),
SnexSession breakpoint resolution, stepping and instruction moves. The later float suffix and template arity fixes restored a green full suite.

## H3.1 reproduction

With the Imports example below, enable the graph editor debug button. Check both read-only Trimmer
entries in the Code Editor dropdown. Set a breakpoint on just one instance, step and resume. Toggle
its backend repeatedly while checking parameter changes and modulation. F5 on the parent recreates
sessions; turning off graph debugging should remove both entries and restore normal SNOB execution.
The prototype is gated by HISE_DSL_EXPERIMENTAL. No OpaqueNode interface changes or extra parameter
indirection: GraphDebugNode rebuilds bindings in the synchronous backend selection listener.

## H3 reproduction

Use `tools/snex_compiler/graph_tests/Imports.snex` as `DspNetworks/Networks/Imports.snex` and call
`Engine.createDspNetwork("Imports")`. Check both Trimmer instances, parameter routing, F5 and audio.
For independent tuning, remove the Parameters row and set different Level values on the instances.
The network owns local SNOBs, not the global DLL manager. Recompile with F5 after routing changes.
Local SNOBs shadow disk SNOBs; DLL name collisions are errors. Run the backend Project SNOB factory
unit tests in HISE. Agent verification: 88 playground integration cases passed, including SNOB reload.

## X2 reproduction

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
Gain edits the alias. X2 should insert Smoothing beside Gain in the declaration for this case.
Try the acceptance matrix in the plan plus nesting and undo.
The user confirmed live F5, diagnostics, Locked, class/alias/template literal edits, diff highlights and
X1 interaction. The editor follows replacements naturally; don't add forced caret navigation.

## Implementation shortcuts

- Search `HISE_DSL_EXPERIMENTAL` (default 1). The maintainer deliberately marked quick hacks this way.
  `DspNetwork::Holder::getOrCreate()` checks cached networks before file lookup. Clearing only in the
  editor callback caused a cold-start reconnection bug. Keep clearing in processor compilation.
  `BackendSnexObjectFactory` already reuses sessions and restores watchers. Don't register twice.
- In `hi_dsp_library/dsl`, `dsl_Parser.cpp` captures literals and `GraphAST::Invocation` spans.
  `dsl_Normalizer.cpp::instantiate()` keeps the outer move span and a separate `node.sites` path.
  Classify original fields including class imports, not generated Name/Folded. Bypassed belongs to DSP.
  `dsl_NetworkWriter.cpp::indexBindings()` counts expansions independently of effective literal uses.
  `bindAnnotation()` selects unique sites by group and only shadows shared literals at the outer call.
- `dsl_SourceMap.cpp` uses ValueTree identity, immutable character offsets and the previous generated
  snapshot as the three-way merge base. Never reset that base to the manually edited document. The
  line merge can conflict on unrelated edits to one line. The editor diff baseline is the last save,
  not the merge base. Wait for 300 ms debounce before F5; pending updates can be discarded.
- The loader now uses `Diagnostics::prepare()` instead of raw `pp.process()`. Check a spare `#endgraph`
  in the editor. `UriError::sourceType` must stay None until `logUriError()`. CLI `expand` still ends
  in the expected generation placeholder; `networkOnly` bypasses it.

## Verification

X2 macOS Debug: 13 graph foundation and 87 SNEX integration cases passed (graph included).
The full playground reported 2524 failed assertions outside graph tests. The sorted SNEX FAIL lines
were identical with HISE_DSL_EXPERIMENTAL=0. Restored the normal Debug build afterward.
Zed uses an independent Release copy. The compiler Debug build script auto-deploys over it by default.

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
