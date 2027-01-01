# snex

North Star: Enable HISE developers to build, debug and deploy high-performance DSP processors using either visual scriptnode networks or handwritten SNEX, with consistent behavior across both workflows.

Make visual scriptnode and handwritten SNEX equally reliable ways to build, debug and deploy high-performance DSP processors in HISE, with equivalent public interfaces and DSP behavior in a standalone SNOB.

## Post-R priority: documented native node coverage

This is the preferred work order across projects, not a new dependency chain. Implementation and acceptance
stay with the owning projects. The goal is to test real networks in HISE without stopping for missing metadata.

1. Start with `snex-javadoc`: establish the shared language and extraction (J-A), then verify builtin SNEX and
   scriptnode documentation attachment (J-C). Keep structural facts usable without documentation.
2. Settle the authoring scheme against the existing `snex-scriptnode-metadata` pilots. Use
   `snex-api-catalogue#3.8` to check that the same native records can supply API documentation before bulk work.
3. Inventory the native library, register and document nodes in batches, and adapt the scheme for real exceptions.
   C1 and J-B.4 are accepted. Start C5.1 now; C4.5 handles clone-specific extensions independently.
4. Check coverage against the inventory, not just registered entries. For each applicable node verify DSL use
   and handwritten SNEX compilation and execution, plus help in HISE, LSP and the exported API. Automate missing
   registration and documentation checks. Record exclusions by context and reason. API presence alone is not proof.
5. With coverage established, migrate remaining `ValueTreeBuilder` property lookups to the qualified catalogue
   without requiring live graph construction. Preserve native DLL output and verify SNEX generation. The smaller
   C4.1 integration follows `snex-network-to-snob#D.parity.1` and `#D.parity.2` so the catalogue describes
   reusable controls, not synthetic stages. It still precedes `snex-network-to-snob#M4.1`.
6. Audit remaining consumers of `cppgen::CustomNodeProperties` and `ScriptnodeDataBase.cpp`. Retire each only
   when its consumers have migrated and equivalent behavior is verified.
7. Return to intensive language testing and refinement in HISE using real visual and handwritten processors.

## Standing policy: post-merge system tests

Workstreams own feature correctness and direct integration tests. After each substantial workstream merge,
`snex_fft` independently checks how the new behavior interacts with previously integrated features.
This is an ongoing integration responsibility, not a new milestone or a transfer of feature acceptance.

1. Review the merged changes for new compiler paths, runtime behavior and assumptions. Identify interactions
   a consumer could encounter, including combinations the workstream did not need to exercise.
2. Aim for 3-5 meaningful fixtures covering distinct risks. Reuse existing coverage where it suffices.
   Documentation, tooling and trivial changes have no fixture quota.
3. Compare observable results with native references and independent expectations across applicable backends,
   including reloaded SNOB where relevant. Use the appropriate integration harness when scalar tests cannot
   express the behavior. Extend the runner only for demonstrated needs.
4. Reduce and fix failures. Keep both the interaction test and a minimal regression for each compiler defect.
5. Run the [exhaustive system tier](../../../tools/snex_playground/system_tests/README.md) on the merged branch
   before calling integration complete. Record the cases, results and any unverified paths in the merge review.
   This tier is distinct from the full playground suite.

## Milestones

- [ ] D0 - Prove handwritten standalone network execution
  Proxy: true
- [ ] E.generate - Generate wrapped SNEX for eligible networks
  Proxy: true
- [ ] E.proof - Verify generated networks against standalone output
  Proxy: true
- [x] R - Prototype review and experimental guard retirement
  Status: accepted
  Interview: pending
- [ ] J-A - Verify Javadoc foundation fixtures
  Proxy: true
- [ ] J-C - Verify builtin documentation compatibility
  Proxy: true
- [ ] J-B - Accept live documentation bindings
  Proxy: true
- [ ] C5 - Consolidate library metadata and consumer coverage
  Proxy: true
- [ ] MIR.baseline - Establish the MIR instance baseline
  Proxy: true
- [ ] MIR.reuse - Reuse eligible live programs
  Proxy: true
- [x] Correctness - Establish native-reference compiler system tests
  Status: accepted
  Interview: [Compiler correctness proposal](../../proposals/snex-compiler-correctness.md) - shared C++/SNEX fixtures, family-local registration and independent expectations.
- [ ] B.host - Verify backend host and target acceptance
  Proxy: true
- [ ] B.replace - Replace processors safely
  Proxy: true
- [ ] C.trust - Define distribution ownership and trust
  Proxy: true
- [ ] D.frontend - Deliver opt-in headless frontend consumption
  Proxy: true
- [ ] B6.5 - Verify typed cable conversions and scaling
  Proxy: true
- [ ] H4 - Verify recompilation and live host lifecycle
  Proxy: true
- [ ] C4.5 - Support clone authoring
  Proxy: true
- [ ] G1 - Accept standalone LSP in live Zed
  Proxy: true
- [ ] DAP - Launch the standalone debug adapter
  Proxy: true
- [ ] W.baseline - Establish the legacy workbench compatibility baseline
  Proxy: true
- [ ] FFI - Verify HiseScript callable lifetime
  Proxy: true
- [ ] API - Cover optional data policies
  Proxy: true
- [x] Libraries.verify - Verify integrated library correctness
  Status: accepted
- [ ] Libraries.examples - Publish library examples and verify live use
  Requires: #Libraries.verify
  Interview: pending
