# Retrospectives - snex-javadoc-internal

## 2026-12-31 - Completed

### Closure assessment

`snex-javadoc-internal` achieved its North Star: public discovery excludes implementation details while explicit inspection remains available. M1 established visibility metadata and annotation handling; M2 applied the policy to completion, reference documentation and OpenAPI. Both milestones have recorded maintainer acceptance. The project is ready for closure, with verification limits noted below. Both interview fields remain pending. [PLAN.md; HISTORY.md, M1 and M2]

### Minimal usage

Prerequisite: a SNEX editor with `HISE_INCLUDE_SNEX_API_DOCS` enabled. Place the annotation immediately before the declaration.

Example from `guidelines/style/snex-api-documentation.md:57-65`:

```cpp
struct Filter
{
    /** @internal */
    float scratch = 0.0f;

    float process(float x) { return x; }
};
```

Refresh diagnostics and inspect member completion on a `Filter` instance. `process` remains discoverable; `scratch` is absent. Explicit references to `scratch` remain legal and inspectable. Remove the annotation and refresh diagnostics to restore discovery. The equivalent filtering and inspection behavior is covered by `tools/snex_compiler/test_lsp.py:test_javadoc_internal_discovery`.

### Architecture and proposal outcomes

The implementation preserved the proposal's central distinction between language availability, authoring support and public visibility. The pilot annotation lives separately from `wrap::init` callable registration. Visibility is binary and public by default. Built-in and live declarations share semantics, including individual overloads, constructors, fields and constants. Internal owners make their members internal without an override. Programmatic registration accepts explicit visibility. Language access remains independent, preserving eligible local completion for non-public members. [SPEC.md, Contract updates; `hi_tools/hi_tools/ValidatedJSON.h:196-198`; `hi_snex/snex_docs/JavadocBinder.cpp`; `hi_snex/snex_docs/Helpers.h`; `hi_snex/snex_library/snex_jit_WrapperTypeLibrary.cpp:637-675`; `hi_snex/snex_docs/snex_docs_Wrappers.cpp:91-103`]

M2 kept full metadata for inspection and recursively filtered a fresh tree for public reference and export. Editor and LSP consumers distinguish inspection-only tokens from ordinary suggestions. This avoided removing information needed for hover and direct lookup. [`hi_snex/snex_docs/Helpers.cpp:410-427`; `tools/snex_compiler/Source/snex_ApiExport.cpp:17`; `hi_tools/mcl_editor/code_editor/Autocomplete.cpp:131-142,733`; `tools/snex_compiler/Source/snex_LspCompletion.cpp`, `LspDocument::matchesAt`]

### Deviations and discarded approaches

The proposal wanted visibility retained without documentation. M1 explicitly reversed that requirement: disabling documentation removes the built-in catalogue and makes `SET_SNEX_DOCS` a no-op. Discovery consumers were not expected in that configuration, so a separate visibility resource was dropped. SNEX registration and visibility caches are conditional; the generic metadata field still exists. [HISTORY.md, M1; SPEC.md, Contract updates; `hi_snex/hi_snex.h:330-334`; `hi_snex/snex_core/snex_jit_ComplexTypeLibrary.h:592-600`]

The existing OpenAPI adapter already represented symbolic types inline. Preserving exact spelling without linking hidden entries avoided a second schema path and dangling references. The catalogue contract also rejects a developer inclusion switch in favor of explicit inspection. These decisions dispose of the remaining consumer-policy questions recorded in M2 history. [HISTORY.md, M2; `snex-api-catalogue/SPEC.md`, Public discovery and inspection; `tools/snex_compiler/Source/JavadocChecks.cpp:58-91`]

### Implementation obstacles and HISE tooling

Live diagnostics expected a return type before a function name, so constructors needed distinct recognition. The regression fixture distinguishes hidden constructors, overloads, nested members and constants from ordinary private access. The lesson is to test declaration recognition separately from visibility policy: a correct filter cannot recover a declaration the parser missed. [`hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp:533-543,1020-1049`; `tools/snex_compiler/Source/JavadocChecks.cpp:290-312`]

No separate HISE tooling friction was documented. The embedded editor provided integration verification, including visibility changes after recompilation. The documentation-disabled behavior was an architectural constraint, not a reported editor failure. [HISTORY.md, M1 and M2]

### Verification and limits

Maintainer approval is recorded for M1, and M2 records successful embedded HISE editor smoke checks. Repository assertions cover hidden `wrap::init`, visible `wrap::mod`, explicit hover and definition lookup, receiver and overload filtering, inherited visibility, reference filtering and opaque signatures without dangling references. Acceptance comes from the owner's records, not the presence of these tests. [PLAN.md; HISTORY.md; `tools/snex_compiler/Source/JavadocChecks.cpp:58-91,290-312`; `tools/snex_compiler/test_lsp.py:976-1005,1270-1272`]

The original inventory missed existing handwritten fixtures. `tools/snex_playground/all/wrap/wrap_init1.h` exercises explicit initialization and expects 180 from input 12. Its presence does not establish execution during M1. No independent execution was performed for this review, and the evidence does not establish a paired annotated/unannotated compilation comparison in both documentation configurations, exhaustive overload equivalence or identical generated code. The language-preservation contract is not an ABI guarantee.

### Ownership, handovers and remaining disposition

The proposal suggested `snex-api-catalogue` ownership, but `snex-javadoc-internal` explicitly took implementation and validation responsibility for M1 and M2. `snex-javadoc` supplied the binding foundations and stayed closed. `snex-external-editor` consumes the policy through its completion and inspection infrastructure; it did not own general visibility filtering. [FUTURE.md; `snex-javadoc/HISTORY.md`; `snex-external-editor/PLAN.md`]

Knowledge transfer from `snex-javadoc-internal` was completed in `snex-api-catalogue/SPEC.md`, Public discovery and inspection, and `guidelines/style/snex-api-documentation.md:50-75`. The former records the consumer contract; the latter records annotation authoring and documentation-disabled behavior. Catalogue publication remains separate from this project's export integration.

Additional wrapper classification is unresolved. Only `wrap::init` carries the pilot annotation in `snex_docs_Wrappers.cpp`. The proposal's other candidates were not collectively approved. `snex-scriptnode-metadata` C7 remains pending and owns logical wrapper classification, not general filtering. Its inventory alone does not establish visibility decisions or require new registrations. [`hi_snex/snex_docs/snex_docs_Wrappers.cpp`; `snex-scriptnode-metadata/PLAN.md` and `FUTURE.md`]

### Possible follow-ups

- During `snex-scriptnode-metadata` C7, review `wrap::node`, `wrap::illegal_poly`, `wrap::no_data` and `wrap::fix_blockx` individually against actual registration and handwritten-use evidence. Keep visibility decisions separate from DSL and factory support.
