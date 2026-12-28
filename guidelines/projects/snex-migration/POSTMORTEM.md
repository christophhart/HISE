# Retrospectives - snex-migration

## 2026-12-28 - Completed

### Closure assessment

The migration met the organizational core of its North Star: 12 independently initialized projects, a coordination graph with explicit ownership, and discoverable developer-internal references. It preserved implementation knowledge and verification boundaries rather than treating historical plans as approved work. All eight milestones are accepted. However, closure was administrative for retirement: the prescribed development trials, inventory coverage review and removal review remain outstanding. Legacy and staging material was retained, with no removal authorized. [PLAN.md; HISTORY.md#initialize, #graph, #trial-retirement]

### Architecture and proposal decisions

The reviewed landscape replaced document-by-document migration with flat peer projects organized around independently reviewable deliverables. `snex` coordinates five workstreams and cross-cutting API coverage; it does not own every subsystem. Local prerequisites stay in owner plans, while cross-project delegation, prerequisites and documentation relationships live in `guidelines/projects/dependencies.json`. This distinction lets the orchestrator expose blockers without reproducing implementation plans. [SPEC.md; HISTORY.md#landscape, #graph]

The original proposals changed in several consequential ways:

- Workbench retirement replaced session migration. Existing source loading, playback and export must survive, but the dedicated authoring workflow is to be retired. This was a scope decision, not completed removal: `snex-workbench-retirement` still owns the work and `SnexSource.h` retains its workbench listener dependency. [SPEC.md; `snex-workbench-retirement/PLAN.md`; `hi_scripting/scripting/scriptnode/snex_nodes/SnexSource.h`]
- LSP and DAP became one external-editor project with an explicit LSP acceptance gate. The owner subsequently obtained live Zed sign-off at G1; that does not establish debugger completion. [SPEC.md; `snex-external-editor/HISTORY.md#G1`]
- Generic documentation maintenance requirements gave way to advisory `maintains` and `references` relationships. The extension implemented the relationship support; migration registered the responsibilities. Documentation consultation is not an execution prerequisite. [`pi-hise-dev-extension/HISTORY.md#M11, #M16`; `tools/pi_hise_dev_extension/src/roadmap.ts`; `guidelines/projects/dependencies.json`]
- The proposed single-sentence package objective did not survive initialization. The maintainer restored the original introductions verbatim, preserving rationale even where two sentences were needed. [SPEC.md; HISTORY.md#initialize]

### Implementation obstacles and lessons

The main preservation problem was mixed authority within the legacy material. Historical instructions, current contracts, speculative ideas and reported verification could coexist in one file. Section-level inventory and nine targeted claim investigations were more useful than wholesale import. The preservation pass restored details that concise summaries had lost, including negative fixtures, range exclusions, MIR reuse constraints and phase exits. The lesson is to compress narrative while retaining the evidence needed to reject an incorrect implementation. [HISTORY.md#inventory, #claim-research, #packages, #initialize]

The graph also needed to distinguish real gates from roadmap order. At acceptance, 74 relationships included 22 direct delegations, six prerequisites, one non-blocking DSL relationship and 45 documentation links. R originally waited only for M5, not F. Subsequent owner decisions extended R to runtime-target M8 and retired F because reconstructing the network tree through DSL was unnecessary. The current 21 delegations are therefore not evidence of a lost handover. The standalone viewer remains a historical snapshot: its fixed project filter excludes later owners even after reloading dependencies. [HISTORY.md#graph; `snex/SPEC.md:7`; `snex/HISTORY.md#R`; `guidelines/projects/dependencies.json`; `hi_snex/development_plans/migration/graph.html:65-96`]

### HISE tooling friction

Cross-project editing restrictions initially required separate sessions for prerequisite and proxy reconciliation. Re-enabling editing resolved that obstacle. The roadmap's lack of a partial implementation state also made substantial completed work appear blocked. Neither issue was a defect in the SNEX ownership design. [HISTORY.md#initialize, #graph]

Discussion-based initialization generated North Stars separately, while file-based initialization accepted open proposals rather than the migration drafts. Single-sentence validation prevented normal confirmation of five reviewed introductions. The manual restoration was a one-time exception, not a tooling fix. The preservation issue was handed over to `pi-hise-dev-extension` and is already recorded there. [HISTORY.md#initialize; `tools/pi_hise_dev_extension/src/proposals.ts:116-133`; `pi-hise-dev-extension/FUTURE.md`]

### Verification and adoption

The initialization audit records 48 project documents, 133 resolved links and 103 milestones checked for missing descriptions or incorrect acceptances. All 12 saved North Stars matched the reviewed originals. Six shared documents were created under `guidelines/snex/`, with 132 links reportedly checked. Separate maintainer review of the extracted shared knowledge was not established before blanket sign-off. [HISTORY.md#initialize, #shared-knowledge]

Graph inspection established direct routing, distinct owner targets and no missing prerequisites or cycles at reconciliation. The migration did not independently observe interactive roadmap behavior or propagation through an actual owner status transition. The extension derives proxy completion from owner state, so unchecked proxy rows alone are not evidence of unfinished work. [HISTORY.md#graph; `tools/pi_hise_dev_extension/src/roadmap.ts:131-178`]

Later work demonstrates adoption without proving that the migration's trial protocol occurred. `snex-network-to-snob` supplied supported deployment evidence at M5; `snex-runtime-targets` supplied live delivery and replacement evidence at M8; `snex` accepted the R integration decision. Separately, `snex-graph-dsl` owned B6.5 scaling comparisons, while `hise-cli-sample-accurate-sequence` supplied replay infrastructure. These are owner results, not migration implementation or blanket product approval. [`snex-network-to-snob/reference/m5-review.md`; `snex-runtime-targets/HISTORY.md#M8`; `snex/HISTORY.md#R`; `snex-graph-dsl/HISTORY.md#B6.5`; `hise-cli-sample-accurate-sequence/HISTORY.md#M5`]

This review relies on repository records and supplied read-only research. It did not independently execute tests, inspect the interactive roadmap or perform a physical retirement audit.

### Remaining disposition and knowledge transfer

`snex-snob-project-integration#B.replacement` tracks safe replacement, but the owner has not yet decided whether to accept it separately or as part of Phase 8. The creation-context and `#pragma snexclusive` policy question also remains open. Network D0.1 remains implemented rather than accepted, and the specific C4.5 interactive evidence remains with `snex-interactive-graph`. These are downstream boundaries, not reasons to reopen migration. Speculative ideas remain protected in their original locations, without assignment to managed projects. [`snex-snob-project-integration/PLAN.md`, `HISTORY.md`, `FUTURE.md`; `snex-network-to-snob/PLAN.md`; `snex-interactive-graph/FUTURE.md`; SPEC.md]

The durable transfer is from project owners to the indexed internal references, not back into migration drafts. `snex-graph-dsl` maintains `guidelines/snex/graph-dsl.md`; the network compiler owner's verified deployment recipe belongs in `tools/snex_compiler/README.md`, linked from `guidelines/snex/README.md`. Preserve the distinction between prepared-source reload and portable native execution in `guidelines/snex/snob-format.md`: format v9 stores prepared source and the runtime recompiles locally. [`guidelines/projects/dependencies.json`; `hi_snex/snex_snob/SnobArtifact.h:51-52`; `SnobArtifact.cpp:463`; `SnobRuntime.cpp:54-97,192-220`]

Physical retirement remains conditional on actual pickup trials, inventory reconciliation, incoming-link review and explicit maintainer approval of any proposed removals. Administrative closure does not waive those safeguards. [HISTORY.md#trial-retirement]

### Possible follow-ups

- Before any physical retirement, run the prescribed multi-session pickup trials and record whether developers can locate owners, dependencies and shared contracts without reopening legacy plans.
- Reconcile the inventory with retained references, project documents and internal documentation before proposing any removals. Preserve mixed originals and obtain explicit maintainer review of each removal proposal.
- Label the standalone migration graph viewer as a historical snapshot or remove its fixed project filter if it is retained for current coordination. Its reload mechanism cannot currently display later owners.
- For the HISE project extension, distinguish partial implementation from blocked or untouched work in roadmap presentation without changing approval semantics.
- Exercise documentation relationships and proxy propagation interactively through an actual owner status transition, keeping that tooling verification separate from SNEX product acceptance.
