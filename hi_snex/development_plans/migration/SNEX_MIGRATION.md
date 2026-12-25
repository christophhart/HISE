# SNEX development plan migration

This is the working brief for a temporary project called `snex-migration`. It is not the SNEX product roadmap. The migration is new work. Earlier initialization experiments tested the project tooling, not the migration itself. They do not establish canonical projects or accepted SNEX work.

Migrate knowledge, not files. We want independently usable development projects and discoverable developer-internal documentation. We can dismantle old plans, combine related material, split independent workstreams and change the order and granularity of future work. Preserve the reasons for decisions, the implementation knowledge already paid for, and an honest account of what is and is not verified.

The work below belongs to the migration project. References to compiler, documentation, graph, editor or other product deliverables describe material to organize, not work to implement here. No SNEX feature development, new public documentation or extension development is implied. Follow repository rules including ASCII only, no Git without explicit instruction and no HISE builds or unit tests by the agent.

## Inventory first

Start in `hi_snex/development_plans/`. Include directly referenced development documents elsewhere in the repository. Do not expand into a repository-wide hunt for anything mentioning SNEX. Separately inventory incoming links to material that might move or be retired, including references in `tools/snex_compiler/README.md`. Distinguish the migration's own staging files from legacy inputs.

Keep a working inventory in `hi_snex/development_plans/migration/INVENTORY.md`. Record path, subject, approximate token size, authority and currency, reported status, overlaps, dependencies, conflicting claims and likely disposition. Start with an overview, then inspect individual sources in manageable groups rather than loading the entire corpus into every session. Track sections where a single document mixes several kinds of knowledge. The inventory should eventually let us trace significant material to its destination or an explicit reason for leaving it alone.

Distinguish active work, durable technical contracts, verification evidence, obsolete sequences, historical rationale, inventories, scratch source and speculative ideas. A handoff is mixed evidence, not automatically a current plan. A completed plan is not automatically a project: consider continued evolution or active dependents, otherwise extract useful contracts and retain relevant history. Possible dispositions include import, merge, split, extract, retain as reference, archive or propose for removal. Do not move or delete originals during preprocessing.

Identify speculative ideas and then skip them. Record enough location information to find them later, without developing them, turning them into a backlog, or assigning them to managed projects. Protect their source material through retirement. If mixed with otherwise disposable material, keep the relevant original or preserve the idea intact in an accessible archive. The maintainer may later develop these into projects independently.

## Claim research - a separate migration milestone

Use the inventory to select ambiguous, contradictory or potentially stale claims. Check those selectively against current source code and relevant evidence. This is not a comprehensive code audit. Record the original claim, what was inspected, supporting locations, conclusion and any remaining uncertainty. Preserve the difference between documented intent, implementation found in source, reported test results, actual maintainer verification and acceptance. A source inspection cannot establish a test pass.

For example, distinguish historical MIR retirement from current work, handwritten execution from generated execution, and a passing protocol test from a live editor check. Do not promote historical instructions to new work merely because they use imperative language. Leave unresolved decisions visible for review. Finish with a traceable disposition for each flagged claim, including any that could not be resolved.

## Design the landscape together

Use the inventory and research to propose a coherent landscape in `hi_snex/development_plans/migration/ARCHITECTURE.md`. Review the whole landscape with the maintainer before preparing individual project packages. Do not assume one project per document or lock in names and boundaries before this review.

Design around the sessions we expect to have: what knowledge needs to be loaded together, what can be delivered and reviewed independently, and when would we naturally want to switch context? Use `hi_snex/development_plans/migration_payload/JAVADOC_PLAN.md` as the calibration for a well-sized workstream. Cohesion matters more than a token quota. A tightly scoped change such as `MIR_INSTANCE_POINTER_PLAN.md` should not be artificially subdivided. Keep a consistent level of detail within each roadmap. Preserve meaningful IDs and record mappings when restructuring; avoid collisions with established terminology.

All projects are flat peers with unique names. The eventual `snex` project is the orchestrator, not a parent. It owns direction, prioritization, cross-cutting decisions, coordination, integration and release gates, and delegated deliverables. Extract all subsystem implementation tasks from `SNEX_META_PLAN.md` into their proper owners. The orchestrator should answer what is blocked and where to work next without loading low-level implementation plans. The temporary migration project is separate from this orchestrator.

Identify one owner per deliverable and distinguish actual prerequisites, delegation, optional integration windows and informational context. Preserve the scope of external handovers without manufacturing local milestones. Superseded sequences can still contain essential requirements. For example, reconcile the metadata plan's current ownership and C sequence with older extraction and verification details; do not recreate the graph DSL roadmap there. Treat the LSP acceptance gate before debugger work as an explicit constraint, not just suggested ordering. These are examples, not predetermined project boundaries.

## Consolidate shared knowledge

Extract existing product knowledge during migration. Keep the durable, reusable facts about how SNEX works outside the managed projects. Start with a flat `guidelines/snex/` collection and a central `guidelines/snex/README.md` organized by domain. Add subdirectories only where the inventory warrants them. Explicitly label the material developer-internal. Keep it technical and concise; it can inform future public HISE developer documentation but is not public-facing copy.

Preserve existing authoritative homes such as `tools/snex_compiler/README.md` and link to them from the index. Consider a dedicated SNOB format specification where justified. Avoid parallel sources of truth. A developer without Pi should be able to find the authoritative document for a topic from the index. Individual projects should link to the relevant contracts and retain only necessary local constraints. Verify the links and check that shared facts have one discoverable owner. Identify gaps requiring substantial new research or authoring for separate work rather than expanding this migration into a documentation rewrite.

## Prepare and review one knowledge package per intended project

After landscape review, stage loosely structured Markdown files in `hi_snex/development_plans/migration/drafts/`, one per intended project. Work in focused batches. Each file should stand on its own as the sole initialization input. Capture the purpose and boundaries, current execution sequence, explicit gates, decisions, exclusions, concrete paths and symbols, work remaining, acceptance examples, verification evidence and gaps, relevant history, external relationships and source references. Distinguish proposed changes from established constraints, and reported implementation from verified completion. Keep large reference material discoverable without copying it into every package.

These are editable knowledge packages, not pre-rendered PLAN, SPEC, FUTURE or HISTORY files. Use natural headings and prose where useful. Keep Markdown links valid relative to the staged file, since initialization relocates them from there. Check each package against the inventory and original evidence. Review each package with the maintainer before initializing that project. Resolve uncertain ownership or scope explicitly rather than hiding it in an invented task.

## Initialize and compare

Use a fresh session per reviewed package, preferably with Astra. Use `/readanddump` on the package, confirm the estimated context cost, then `/project` with the agreed unused project name. Do not overwrite or adopt regression fixtures by accident. The drafting model sees the supplied package, not the contents of files merely linked from it.

Compare the result with the package and inventory. Verify ownership, IDs, outstanding work, contracts, implementation references, local prerequisites, historical evidence, verification gaps and links. Review any warnings and initialization review notes. Check that completed history has evidence, implementation alone does not grant acceptance, and no new approval is inferred. Record discrepancies and reconcile them before relying on the project. Project initialization is not authorization to implement the underlying work.

## Connect and validate the graph

Only formalize cross-project links once the actual owning projects and milestone IDs exist. Keep explicit local prerequisites in PLAN.md. Use the existing graph workflow to store cross-project relationships once in `dependencies.json` under the project root configured in `hise-dev.json` (currently `guidelines/projects/dependencies.json`). A proxy delegates directly to a non-proxy owner and has no independent implementation or approval. Do not turn roadmap order, Markdown links or optional extensions into hard blockers.

Compare the graph with the reviewed architecture and real source relationships. Check both directions, unresolved targets, duplicate ownership, blockers, proxy completion and extension windows. Check the network-to-SNOB sequence in particular for circular gates between D0 and D/E. Use the roadmap to verify that the orchestrator points to the right owner and that independent work remains available. Record problems with the tooling separately rather than redesigning it during migration.

## Trial, coverage review and retirement

Exercise the resulting landscape through several actual development sessions before retiring legacy plans. Check pickup, finding the right owner, following dependencies, locating shared documentation, and resuming work without routinely reopening the legacy corpus. Record friction, missing knowledge and corrections. Real feature work remains subject to each owning project's normal approval process.

Retirement requires those trials and a maintainer coverage review. Reconcile the inventory against projects, internal documentation and retained references. Check where each significant requirement, historical decision and verification gap landed. Confirm skipped ideas remain recoverable. Review incoming links before any move, update affected references and verify destinations afterwards. Archive historically valuable material. Remove fully superseded duplicates only after explicit maintainer review of the proposed removals. Never treat silence or successful initialization as deletion permission.

The migration is complete when the reviewed projects and graph can guide real development, shared knowledge is discoverable outside Pi, unresolved issues are accounted for, and the final disposition of legacy material and staging files is recorded. Do not require completion of the underlying SNEX product roadmap to close the migration.
