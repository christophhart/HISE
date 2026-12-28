# History - snex-migration

### Source-reported history

The working brief is `hi_snex/development_plans/migration/SNEX_MIGRATION.md`. The migration is new work. Earlier initialization experiments tested project tooling, not the migration, and established neither canonical projects nor accepted SNEX work.


## inventory - Inventory legacy material and incoming references

- accepted: Inventory legacy material and incoming references
- `hi_snex/development_plans/migration/INVENTORY.md` covers 16 originals (11 payload and five root files), both tool READMEs and related references. It records incoming links and protected ideas separately, identifies nine research leads and recommends a flat internal index with a dedicated SNOB format specification.

### Interview progress
- Decision: The triaged migration_payload/ is the primary corpus, not an exhaustive boundary. The maintainer requested a quick sweep for additional project knowledge, especially in the compiler and playground READMEs. This supersedes the payload-only suggestion.
- Review: Scope: Build hi_snex/development_plans/migration/INVENTORY.md from hi_snex/development_plans/migration_payload/ and directly referenced development documents. Add a quick sweep of SNEX-related areas, explicitly reviewing tools/snex_compiler/README.md and tools/snex_playground/README.md for decisions, unfinished work, handoffs and verification gaps. Separate project material from stable usage and technical references that belong in place. No repository-wide mention search, source audit or changes to originals. Acceptance: Start with an overview and inspect sources in groups, splitting mixed sections. Record path, subject, approximate token size, authority, currency, reported status, overlaps, dependencies, conflicts and likely disposition. Record both README findings even if neither adds project material. Trace significant knowledge to a candidate destination or reason to leave it alone. Track incoming links, staging files and recoverable locations of skipped ideas separately; flag mixed originals for protection. Remaining issues: Flag ambiguous claims for claim-research, assess whether a SNOB specification or guidelines/snex/ subdirectories are warranted, and leave ownership to landscape review. No outstanding scope questions.
<!-- end interview progress -->


- Start in `hi_snex/development_plans/` and include directly referenced development documents elsewhere in the repository. Distinguish legacy inputs from migration staging files.
- Build `hi_snex/development_plans/migration/INVENTORY.md`, beginning with an overview and inspecting individual sources in manageable groups. Track sections of mixed documents separately.
- Record path, subject, approximate token size, authority and currency, reported status, overlaps, dependencies, conflicting claims and likely disposition.
- Separately inventory incoming links to material that might move or be retired, including references in `tools/snex_compiler/README.md`.
- Classify active work, durable technical contracts, verification evidence, obsolete sequences, historical rationale, inventories, scratch source and speculative ideas. Consider import, merge, split, extraction, retention as reference, archival or proposed removal.
- Record locations of speculative ideas without developing or assigning them. Identify mixed originals that need protection through retirement.

### Acceptance

- The inventory supports tracing significant material to a destination or an explicit reason for leaving it alone as migration proceeds.
- Incoming references and recoverable locations of skipped ideas are accounted for separately from migration staging material.


## claim-research - Research ambiguous, contradictory and potentially stale claims

- accepted: Accepted Q1-Q9 in hi_snex/development_plans/migration/CLAIM_RESEARCH.md. Preserve open verification gaps and distinguish source evidence from test results and product acceptance.

- Select flagged claims from the inventory and selectively inspect current source code and relevant evidence. Do not conduct a comprehensive code audit.
- Record each original claim, what was inspected, supporting locations, conclusion and remaining uncertainty.
- Distinguish historical MIR retirement from current work, handwritten execution from generated execution, and a passing protocol test from a live editor check.
- Leave unresolved decisions visible for review.

### Acceptance

- Every flagged claim has a traceable disposition, including claims that could not be resolved.
- Findings distinguish documented intent, implementation found in source, reported test results, actual maintainer verification and acceptance.


## landscape - Design and review the project landscape with the maintainer

- accepted: Maintainer reviewed the architecture summary and agreed to move on with the 12-project landscape and workstreams in hi_snex/development_plans/migration/ARCHITECTURE.md.

### Interview progress
<!-- end interview progress -->


- Use the inventory and research to propose a coherent landscape in `hi_snex/development_plans/migration/ARCHITECTURE.md`. Review the whole landscape with the maintainer before preparing individual packages.
- Design around what must be loaded together, what can be delivered and reviewed independently, and natural context switches. Calibrate workstream size against `hi_snex/development_plans/migration_payload/JAVADOC_PLAN.md`; avoid artificially subdividing a tightly scoped change such as `MIR_INSTANCE_POINTER_PLAN.md`.
- Map deliverables to owners, extract subsystem implementation tasks from `SNEX_META_PLAN.md` into their proper owners, and identify actual prerequisites, delegation, optional integration windows and informational context.
- Reconcile the metadata plan's current ownership and C sequence with older extraction and verification details without recreating the graph DSL roadmap there. Preserve the explicit LSP acceptance gate before debugger work.
- Record mappings for restructured IDs and resolve naming or terminology collisions.

### Acceptance

- The maintainer has reviewed the landscape as a whole before individual packages are prepared.
- The proposed orchestrator can identify blockers and where to work next without loading low-level implementation plans.
- Each deliverable has one owner, meaningful external handovers retain their scope, and each roadmap uses a consistent level of detail.

- Earlier proposal: The revised 12-project proposal comprised snex, snex-network-to-snob, snex-snob-project-integration, snex-mir-instance-pointers, snex-graph-dsl, snex-interactive-graph, snex-scriptnode-metadata, snex-javadoc, snex-api-catalogue, snex-external-editor, snex-workbench-retirement and snex-hisescript-interop. The subsequent architecture documentation and maintainer landscape review superseded the outstanding review note.

- Earlier proposal: Five parallel workstreams were proposed: network compilation as the primary roadmap, SNOB production, graph authoring, editor tooling, and runtime and interoperability. API catalogue work was cross-cutting. The workbench retirement decision and subsequent landscape review superseded the pending runtime reconciliation note.


## shared-knowledge - Consolidate reusable SNEX knowledge outside managed projects

- implemented: Created guidelines/snex/README.md, graph-dsl.md, graph-pipeline.md, snob-format.md, runtime.md and callables.md. Existing authoritative documentation is linked rather than duplicated. Link verification and maintainer review remain unconfirmed.


- archive: Expanded runtime.md and graph-dsl.md during the preservation audit. All 132 documentation links were reported checked; maintainer review of shared knowledge remains unconfirmed.

- accepted: Maintainer requested sign-off of all snex-migration milestones.

- Extract existing durable product knowledge into a developer-internal `guidelines/snex/` collection with a domain-organized `guidelines/snex/README.md`. Keep the collection flat as recommended by the inventory.
- Index authoritative existing homes, including `tools/snex_compiler/README.md`, instead of duplicating their contents. The inventory recommends a dedicated internal SNOB format specification. Extract the verified v9 contract without duplicating CLI usage or treating unresolved details as established.
- Link individual projects to relevant contracts and retain only necessary local constraints.
- Identify gaps requiring substantial new research or authoring for separate work rather than expanding the migration into a documentation rewrite.

### Acceptance

- A developer without Pi can find the authoritative document for a topic from the index.
- Links are verified and shared facts have one discoverable owner.
- Extracted material is explicitly developer-internal, technical and concise.

## packages - Prepare and review one knowledge package per intended project

- accepted: Maintainer concluded package review after the preservation pass and North Star edits.
- All 12 reviewed drafts contain exactly one correctly formatted North Star field, preserve the original introductions and rationale, and record documentation maintenance and consultation relationships. The network compiler draft also records a non-blocking relationship with the graph DSL project. At package acceptance, project initialization and graph registration were outstanding. The [later initialization audit](#initialize---initialize-reviewed-projects-and-reconcile-generated-results) records completion of project creation. Graph registration remains outstanding.

- Stage loosely structured Markdown files in `hi_snex/development_plans/migration/drafts/`, one per intended project, in focused batches.
- Capture purpose and boundaries, current execution sequence, explicit gates, decisions, exclusions, concrete paths and symbols, remaining work, acceptance examples, verification evidence and gaps, relevant history, external relationships and source references.
- Distinguish proposed changes from established constraints and reported implementation from verified completion. Keep large reference material discoverable without copying it into every package.
- Use editable prose and natural headings rather than pre-rendered PLAN, SPEC, FUTURE or HISTORY files. Make Markdown links valid relative to the staged file for relocation during initialization.
- Check each package against the inventory and original evidence. Resolve uncertain ownership or scope explicitly and review each package with the maintainer before initializing its project.

### Acceptance

- Each package stands alone as the sole initialization input, without assuming the drafting model sees the contents of linked files.
- Each package has been checked against the inventory and evidence, and reviewed by the maintainer before its own initialization.


## initialize - Initialize reviewed projects and reconcile generated results

### Implementation reflection

#### Dogfooding friction

- The project extension allowed cross-project dependency registration but initially prohibited editing other projects' plans, requiring four separate project sessions for prerequisite and proxy reconciliation. Re-enabling cross-project document editing allowed the work to be completed from the migration session.

<!-- end implementation reflection -->

- archive: Resolved 10 cleanup findings: six project documentation repairs, two obsolete paths in SNEX_MIGRATION.md, updated architecture boundaries and packages, and compiler README catalogue schema v3. Corrected paths and schema version were checked against the repository.

- archive: All 12 projects were initialized and audited against their reviewed drafts. All 48 project documents were present, 133 links resolved, and the audit found no missing descriptions or incorrect acceptances among 103 milestones.

- archive: The maintainer manually restored the original introductions under a one-time exception, superseding generated pilot wording and distilled draft fields. All 12 saved `PLAN.md` North Stars matched `hi_snex/development_plans/migration/NORTH_STAR_REVIEW.md` verbatim, including five two-sentence introductions. No other fields changed. This reconciliation did not resolve the extension's single-sentence validation or its handling of explicit North Stars during discussion-based initialization.


- accepted: Maintainer sign-off on 12 initialized projects and reconciled prerequisites. Preserve current D0.1, frontend gates and H5 split; no downstream approvals inferred.

- All 12 reviewed projects were initialized in separate project workspaces. The original creation procedure used `/readanddump` on each reviewed package followed by `/project` with an unused name. `/project` now reopens those existing projects. Limit remaining work to unresolved reconciliation and verification.

**Completed reconciliation evidence**

- Both pilots retained ownership, source evidence, document responsibilities and verification limits; 19 relocated links resolved. Probe ownership is settled: local scenarios/reports in the network project, shared debugger behavior in `snex-interactive-graph`.
- The maintainer restored the original introductions. All 12 saved `PLAN.md` North Stars matched `hi_snex/development_plans/migration/NORTH_STAR_REVIEW.md` verbatim. See [History](HISTORY.md#initialize---initialize-reviewed-projects-and-reconcile-generated-results).
- Restored network negative fixtures, DSL range exclusions, API coverage checks, legacy builder ownership, deployment scope exclusions, MIR reuse constraints and J phase exits in the owners' requirements and milestone notes. This does not grant product acceptance.

**Outstanding reconciliation and verification**

- Resolve remaining warnings, initialization review notes and discrepancies against the reviewed packages and inventory before relying on the projects. Check affected ownership, IDs, outstanding work, contracts, implementation references, local prerequisites, historical evidence, verification gaps and links.
- The network project's D0.1 is implemented, not accepted; decide whether it warrants separate review or belongs in history.
- Verified in the live roadmap: `snex#R` requires only `snex-network-to-snob#M5`; `snex#F.decision` requires `snex-network-to-snob#F`. Both routes are already published. F does not block R.
- Applied and verified owner-local `PLAN.md` prerequisites (consumer <- required IDs), not cross-project edges:
  - `snex-network-to-snob`: M5 <- D0, M4; F <- M5. Preserve parallel CLI preparation and the existing M4 <- D0 gate.
  - `snex-mir-instance-pointers`: M6 <- M3, M4, M5. Isolation, receiver exclusion and measurement are separate proofs.
  - `snex-javadoc`: J-A.3 <- J-A.1, J-A.2; J-C.1 <- J-A.3; J-C.2 <- J-C.1; J-C.3 and J-C.4 each <- J-C.2; J-C.5 <- J-C.3, J-C.4; J-B.1 and J-B.3 each <- J-C.5; J-B.2 <- J-B.1; J-B.4 <- J-B.2, J-B.3. Keep the external R gate separate.
- Do not relax frontend D prerequisites until the maintainer identifies which B checks are required. The C4.5 interactive handover and H5 milestone split remain open.
- Extension handover to `pi-hise-dev-extension`: preserve an explicit package North Star verbatim through discussion-based initialization and confirmation. Generate a suggestion only when none was supplied. This is separate from the migration.

### Acceptance

- Completed history has evidence, implementation alone does not grant acceptance, and no new approval is inferred.
- Discrepancies between each initialized project, its reviewed package and the inventory are reconciled before reliance.

- Sync progress: All 12 reviewed drafts have exactly one correctly formatted North Star field, with the original introductions and rationale preserved.

- Confirmed workflow limitation: `/project <name> --from file.md` accepts only open proposals under `guidelines/proposals/`, not the 12 migration drafts. Discussion-based initialization generates the North Star separately, and `tools/pi_hise_dev_extension/src/proposals.ts` requires one printable ASCII sentence before confirmation. This prevents normal confirmation of the five reviewed two-sentence introductions. The existing verbatim introductions were restored under a one-time exception; discussion-based initialization does not yet support preserving all reviewed wording.


- Sync progress: Whether production B safe replacement needs a separate acceptance milestone remains undecided.

- Verified the saved prerequisites in all three plans. The two Javadoc entry points still require R, and both comparison pilots can proceed in parallel after J-C.2.

## graph - Connect and validate the cross-project dependency graph

### Implementation reflection

#### Dogfooding friction

- The roadmap had no partial implementation state. Initialization appeared open and graph work appeared blocked despite substantial completed work, prompting the maintainer to question whether implementation had occurred.

<!-- end implementation reflection -->

- archive: Created hi_snex/development_plans/migration/graph.html, a standalone interactive viewer for 12 projects, 12 documents and 52 relationships. Supports filtering, search, connection inspection and reloading dependencies.json. All 52 relationships were reported verified against the current graph.

- accepted: Maintainer sign-off on 74 relationships, including 22 direct delegations. Live dependency inspection verified routing and current states. Interactive UI and an actual owner status transition were not independently observed.

- The 22 proxies in `snex/PLAN.md` now delegate directly to the owners in the [handoff](../../../hi_snex/development_plans/migration/GRAPH_HANDOFF.md). R and F.decision remain local decisions. Check the interactive roadmap and propagation on a real owner status change.
- Compare the graph with the reviewed architecture and real source relationships. Check both directions, unresolved targets, duplicate ownership, blockers, proxy completion and extension windows.
- Inspect the network-to-SNOB sequence specifically for circular gates between D0 and D/E.
- Use the roadmap to check orchestrator routing and availability of independent work. Record tooling problems separately rather than redesigning the tooling.

### Acceptance

- The graph reflects reviewed ownership and actual relationships in both directions, with unresolved targets, duplicate ownership and blocker problems accounted for.
- The network-to-SNOB sequence has been checked for circular gates between D0 and D/E.
- From `snex`, `/roadmap` shows the next delegated work, actual owner and blocker state across the five streams and API coverage. Verify D0 routes to `snex-network-to-snob`, generated E evidence gates R, F does not gate R, and MIR work routes directly to `snex-mir-instance-pointers`. Check that proxy completion follows the owner and independent work remains available.

- Published 74 relationships: 22 delegations, six prerequisites, one non-blocking DSL relationship and 45 document links (16 maintains, 29 references).

- Checked the saved graph and plans: all 22 mappings match the handoff, with distinct non-proxy targets and no missing prerequisites or cycles. D0, MIR M0, G1 and the workbench baseline remain independent. H4 and B6.5 have implemented owners. R waits only for M5, not F.


## trial-retirement - Trial the landscape, review coverage and retire legacy material

- accepted: Administrative sign-off at maintainer request, not verification of completed trials. Retain all legacy and staging materials in place. Multi-session trials, coverage review and any removal review remain outstanding before physical retirement. No removals authorized.

- Exercise the resulting landscape through several actual development sessions. Check pickup, finding the right owner, following dependencies, locating shared documentation and resuming work without routinely reopening the legacy corpus. Record friction, missing knowledge and corrections.
- Reconcile the inventory against projects, internal documentation and retained references. Trace significant requirements, historical decisions and verification gaps, and confirm skipped ideas remain recoverable.
- Complete the trials and maintainer coverage review before retirement. Review incoming links before any move, update affected references and verify destinations afterwards.
- Archive historically valuable material. Preserve mixed originals containing skipped ideas or keep those ideas intact in an accessible archive. Remove fully superseded duplicates only after explicit maintainer review of the proposed removals.
- Record final dispositions for legacy material and staging files.

### Acceptance

- Trials and maintainer coverage review precede retirement; proposed removals receive explicit maintainer review.
- Reviewed projects and the graph can guide real development, and shared knowledge is discoverable outside Pi.
- Unresolved issues are accounted for, skipped ideas remain recoverable, affected links have verified destinations, and final dispositions are recorded.
- Closure does not require completion of the underlying SNEX product roadmap.


## _lifecycle - Project transitions

- 2026-12-28: Active -> Completed
