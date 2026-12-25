# Standing requirements - snex-migration

## Established requirements

- `snex-migration` is a temporary knowledge migration project, separate from the eventual `snex` orchestrator. Compiler, documentation, graph, editor and other product deliverables are material to organize, not local implementation work. No SNEX feature development, new public documentation or extension development is authorized.
- Follow repository rules: ASCII only and no HISE builds or unit tests by the agent. Repository policy permits read-only Git inspection and allows only the HISE project extension to automatically stage attributable local changes at implementation, refinement and related document checkpoints. All other Git writes require explicit maintainer instructions. Commits and pushes each require separate explicit approval. For this migration, retain the stricter restriction: no Git operations without explicit instruction. Limit discovery to the designated corpus, directly referenced development documents and incoming-link inventory; do not conduct a repository-wide hunt for SNEX mentions.
- Migrate knowledge rather than files. Preserve decision rationale, implementation knowledge and honest verification boundaries. Do not move or delete originals during preprocessing. Silence or successful initialization never grants deletion permission.
- A handoff is mixed evidence, not automatically a current plan. A completed plan warrants a project only after considering continued evolution or active dependents; otherwise extract useful contracts and retain relevant history. Imperative historical instructions do not establish current work. Source inspection cannot establish a test pass.
- Skip speculative ideas after recording their locations. Do not develop them, create a backlog from them or assign them to managed projects. Protect their source material through retirement.
- Projects are flat peers with unique names. The `snex` orchestrator owns direction, prioritization, cross-cutting decisions, coordination, integration and release gates, and delegated deliverables; it is not a parent project. Each deliverable has one owner. External handovers do not create local implementation milestones.
- Cohesion matters more than a token quota. Do not assume one project per document or lock in names and boundaries before landscape review. Preserve meaningful IDs, established terminology and applicable requirements from superseded sequences.
- Durable reusable facts belong outside managed projects, with one authoritative home per topic. Internal material may inform future public HISE developer documentation but is not public-facing copy.
- Keep explicit local prerequisites in `PLAN.md` and store cross-project relationships once in `guidelines/projects/dependencies.json`. A proxy delegates directly to a non-proxy owner and has no independent implementation or approval. Roadmap order, Markdown links and optional extensions are not hard blockers.
- Initialization does not authorize underlying work. Real feature work remains subject to each owning project's normal approval process.


## Refinements - Contract updates

- landscape: Replace the unfinished workbench session migration with workbench retirement. Legacy SNEX nodes remain read-only for authoring but continue loading and compiling existing source with runtime and export compatibility. Remove dedicated editing, debugging and workbench UX; no SNOB or SnexSession migration is required.

- landscape: Combine the proposed separate LSP and DAP projects into snex-external-editor, with explicit LSP acceptance before debugger development. Prefer descriptive project names over generic abbreviations.

- landscape: Use recognizable terminology from original Markdown filenames when naming projects, superseding purely purpose-oriented names where possible, for example snex-javadoc rather than snex-shared-documentation.

- shared-knowledge: Include a concise, example-driven language reference for all implemented graph DSL features in guidelines/snex/graph-dsl.md. Extract current language knowledge during migration and assign ongoing maintenance to snex-graph-dsl as the language evolves.

- Project: Capture documentation responsibilities in project packages and register them once the owning projects exist. Use maintains for keeping documents current and references for consultation, replacing the proposed generic SPEC maintenance requirements. These relationships create no execution gates.

- packages: Use an explicit single-sentence North Star field in each package while preserving the maintainer-authored introduction and rationale. This supersedes relying on the first prose sentence for the project objective.

- packages: Compress narrative, not engineering knowledge. Keep the orchestrator concise and implementation packages usable without legacy plans, preserving negative tests, implementation traps, fixtures, source locations, verification evidence, exclusions and unresolved decisions.

- initialize: Use the maintainer's original introductions verbatim as initialized project North Stars, including two-sentence introductions, superseding the single-sentence draft wording and generated alternatives.
