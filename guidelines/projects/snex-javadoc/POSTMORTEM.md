# Retrospectives - snex-javadoc

## 2026-12-29 - Completed

### Closure assessment

**Completed.** The North Star was met: builtins and client-written SNEX and graph declarations now share a documentation language and inline-help infrastructure. The project delivered more than a parser, but did not replace structural metadata, API publishing or editor providers. All 12 local milestones have acceptance records. The unchecked delegation rows in `snex/PLAN.md:39-46` are inconsistent with those records, not outstanding implementation gates. (`snex-javadoc/PLAN.md`, `HISTORY.md#J-A.1` through `#J-B.4`.)

### Minimal usage

Prerequisite: built Hizywizard Debug executable on PATH. From the repository root, run the existing parser fixtures:

```sh
hizywizard --test:parser
```

Expect exit status 0 on success. The `tools/hizywizard/tests/parser/plain.json` case preserves `@unknown` as literal prose without warnings. The runner checks parsing, schema projection, binary serialization, readback and typed-view equality with LF and CRLF inputs. No SNEX catalogue is needed. Sources: `tools/hizywizard/README.md`, `tools/hizywizard/Source/Main.cpp::roundTrip()` and `checkView()`.

### Architecture and proposal disposition

The proposed separation of foundation, builtin migration and live binding held. Its main benefit was keeping prose independent of declaration identity and structural facts.

- **Foundation:** Transactional ValidatedJSON projection uses actual input presence and array rows rather than reused evaluator state. Named roots and element schema identities make malformed trees rejectable. The shared parser keeps ordered members keyed by kind and exact ID, preserves the first duplicate and reports the later occurrence. Rich annotations belong to declarations. (`hi_tools/hi_tools/ValidatedJSON.cpp:747-980`, `JavadocParser.cpp`, `tools/hizywizard/tests/parser/recovery.json`.)
- **Builtins:** Hizywizard discovers marked blocks and generates deterministic resources. Binding uses registered types rather than interpreting C++ signatures from prose. The original blanket fluent-precedence proposal was superseded: shared help supplies defaults, exact overloads override supplied fields, then explicit calls, including `withJavadoc()`, apply in invocation order. (`tools/hizywizard/Snex.hizy`, `hi_tools/hi_tools/JavadocResource.h::load()`, `hi_snex/snex_docs/JavadocBinder.cpp::Class::bindMetadata()`, `Declaration<D>::finish()`.)
- **Live help:** Parser-captured declarations feed existing symbol metadata and diagnostic reports. Explicit parameter documentation wins; inheritance follows only the first direct matched target with cycle protection, not transformed or ordinary links. The maintainer replaced automatic plain-comment attachment with a global structured-comment filter to prevent commented-out code becoming public help. Direct parser support for plain prose remains. (`hi_tools/hi_dev/TokenIterator.h:405-440`, `hi_dsp_library/dsl/dsl_Model.cpp::interfaces()`, `hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp::bindDocumentation()`.)

The compatibility-reader proposal was explicitly rejected after separate review. Scriptnode catalogue JSON is v4-only; external v2/v3 snapshots require regeneration. This deliberate break does not change compressed documentation resource version 1 or replace OpenAPI. No parser representation or merge-policy decision remains open. (`HISTORY.md#J-C.4`, `hi_dsp_library/node_docs/CatalogueJSON.cpp::kVersion`, `tools/snex_compiler/Source/JavadocChecks.cpp`.)

### Implementation obstacles and lessons

- Successful decompression and JUCE deserialization did not prove resource integrity: JUCE accepted a truncated tree inside a valid frame. Canonical reserialization now precedes index publication. (`hi_tools/hi_tools/JavadocResource.h::load()`, `tools/hizywizard/Source/IntegrationChecks.cpp`.)
- Per-node link validation rejected valid forward references. Deferring validation until all families register resolved the ordering dependency. (`hi_dsp_library/node_docs/Helpers.cpp::Catalogue::validateJavadocLinks()`.)
- Byte comparison exposed swapped example fields, punctuation changes, physical line wrapping and reordered annotations. Folding only discovered SNEX paragraphs and retaining ordered or computed exceptions in fluent code preserved presentation without weakening the shared language. (`HISTORY.md#J-C.2`, `#J-C.3`, `#J-C.5`, `JavadocBinder.cpp::foldBuiltinHelp()`.)
- Existing completion providers already rendered symbol documentation. Reusing them avoided a second editor implementation. Precise warnings still needed explicit spans because token-based highlighting shortened tags and multi-word names. (`HISTORY.md#J-B.3`, `#J-B.4`, `hi_snex/snex_components/snex_DebugTools.cpp:431`, `snex_GraphCompletion.cpp:145-148`.)

### HISE and development-tool friction

The interview tool rejected the initial writable step, so confirmed decisions were recorded through milestone review. A session retained obsolete build permissions after the on-disk rules changed, prompting a handoff. These were workflow problems, not parser failures. Bringing the standalone Hizywizard runner forward replaced the temporary SNEX harness proposal and enabled runtime-loaded fixtures. Generated IDE artifacts and Windows line-ending conversion were addressed through ignore rules and narrowly scoped LF enforcement. (`HISTORY.md#J-A.1`, `#J-A.3`, `#J-C.1`, `#J-C.2`, `.gitattributes:2-3`.)

### Verification and limits

The recorded foundation run passed 5/5 checks. Builtin attachment passed 14/14 Hizywizard and 24/24 compiler integration checks. The SNEX pilot matched 15 completion and five hover comparisons, with byte-identical OpenAPI covering 75 schemas and 535 operation IDs. These are pilot results, not independently established full-rollout totals. The maintainer separately confirmed a successful rollout build and unchanged autocomplete help. (`HISTORY.md#J-A.3`, `#J-C.2`, `#J-C.3`, `#J-C.5`.)

LSP fixtures exercise warning spans, edit recovery, ambiguity and coexistence with errors. Embedded behavior was accepted by the maintainer at J-B.4, not inferred from those fixtures. (`tools/snex_compiler/test_lsp.py::test_javadoc_graph_edits`, `test_javadoc_snex_warnings`, `test_javadoc_overloaded_link`, `HISTORY.md#J-B.4`.)

Independent documentation-flag combinations and stripped frontend/DLL builds remain unconfirmed. Guard inspection and selected binary-string checks do not establish complete stripping or binary ABI equivalence. J-C.4 also lacks separately reported HISE build and unit-test results. These qualifications remain despite sign-off. (`HISTORY.md#J-C.4`, `#J-C.5`, `tools/snex_compiler/test_stripped.py:31-68`.)

### Ownership and handovers

`snex-javadoc` implemented and completed J-A, J-C and J-B. The parent `snex` review R was accepted. J-B.4 delivered the live-help prerequisite for `snex-scriptnode-metadata` C5; it did not complete that owner's bulk website migration or replace its end-to-end evidence requirements. The three scriptnode pilots were not a library-wide rollout. (`snex/HISTORY.md#R`, `snex-scriptnode-metadata/PLAN.md`, `FUTURE.md#C5`.)

`snex-interactive-graph` retains broader editor parity and the unresolved H5 boundary. The original interactive handoff remains unavailable; local embedded acceptance is not wholesale H5 acceptance. `snex-graph-dsl` retains C4.5 and its unresolved interactive evidence agreement. `snex-api-catalogue` retains registration coverage, OpenAPI and publishing. (`snex-interactive-graph/FUTURE.md:6-16`, `snex-graph-dsl/FUTURE.md`, `snex-api-catalogue/HISTORY.md#A.5`.)

Authoring knowledge from `snex-javadoc` belongs in `guidelines/style/snex-api-documentation.md`, coordinated with `snex-api-catalogue`. The adopted prose compatibility rules are already documented there. Live binding and inheritance knowledge belongs in `guidelines/snex/graph-pipeline.md`; graph placement semantics remain with `snex-graph-dsl`.

### Possible follow-ups

- Maintainer: exercise HISE_INCLUDE_SCRIPTNODE_METADATA, HISE_INCLUDE_SCRIPTNODE_DOCS and HISE_INCLUDE_SNEX_API_DOCS independently and verify prose exclusion in stripped frontend/DLL builds, preserving the J-C.5 verification distinction.
- DSP maintainer: review `hi_dsp_library/dsp_nodes/FXNodes.cpp::reverb::setWidth()` assigning `p.damping` before authoring Width help. Keep the existing structural-only coverage until resolved.
- `snex-graph-dsl`: retain the J-B.2 outer-prototype interface-loss case alongside its working chain-based counterpart in `guidelines/snex/graph-pipeline.md` as placement evidence, without broadening documentation inheritance.
- `snex`: reconcile its unchecked J-A, J-C and J-B delegation rows with the implementing project's recorded acceptance, without extending acceptance to C5 or H5.
