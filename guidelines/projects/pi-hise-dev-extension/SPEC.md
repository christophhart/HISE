# HISE development extension - standing requirements

[PLAN.md](PLAN.md) tracks implementation and acceptance. [FUTURE.md](FUTURE.md)
contains outstanding decisions and checks. Historical designs are in HISTORY.md.

## Scope and storage

A standalone TypeScript extension in `tools/pi_hise_dev_extension/`, without a
Pi-Bolt fork or external database. Repository instructions always apply.
`/project-setup` initializes hise-dev.json and the dependency graph without
replacing existing files. Warn rather than create an empty graph in a populated
project directory.
Project knowledge lives under `<projectRoot>/<name>/`, with a configurable
repository-relative root suitable for version control. Keep local session state
separate from durable project knowledge. Projects have unique flat names and independent ownership. Coordination
projects are ordinary projects, with no parent or child semantics.
`/project` and `/pickup` bind the session to a project and set its initial display
name. `/name` changes only the display name. Never infer project identity or document
paths from a session title. Only one session may actively manage a
project at a time. A second session must not silently take over or write project
documents. Each project has one HANDOFF.md. Release ownership on session exit,
not on `/handoff`. The current session retains ownership across the context reset.
`/pickup` automatically reclaims a stale lock only if the previous owner is
confirmed dead. An uncertain owner status keeps the project locked.

- PLAN.md: stable milestone IDs, concise checkboxes, local dependencies and interview state.
  Include a one-sentence North Star describing the project's purpose and benefit.
  Use it to challenge scope expansion conversationally, never as a hard gate.
- FUTURE.md: outstanding steps, decisions, open questions and acceptance criteria.
- HISTORY.md: completed or superseded work, rationale and verification evidence.
- HANDOFF.md: replaceable continuation note, not a second plan or authority.
- SPEC.md: optional durable contracts. Never automatically archive or silently amend.
- Optional `reference/`: supporting documents and assets, consulted on demand.

Create history and handoff only when needed. A project must remain understandable
without its handoff. No command should require full historical context by default.

## Ownership and references

Locks apply to individual projects. Never rewrite another project's plan to
reflect a relationship or completion. Each milestone has one owner.

Keep local prerequisites in PLAN.md using exact IDs, for example
`Requires: #M1, #M2`. Local `See:` links provide context only. The extension
manages cross-project relationships in `<projectRoot>/dependencies.json`.
Store each relationship once and derive its reciprocal view. Resolve exact
project and milestone IDs across both sources. Ordinary Markdown links are not
dependencies.

- Requires / unlocks: report unmet prerequisites on the roadmap. These are
  advisory and never restrict execution or prevent recording actual progress.
- Delegates / implements: a local proxy declares a deliverable owned by another
  project's milestone or represented by a proposal requiring preparation.
  Resolve status and completion dynamically from the implementation owner once
  formalized. The proxy has no independent interview or implementation state.
- Proposals: keep informal Markdown in a dedicated folder. Require a North Star,
  which may be the first sentence, without imposing a fixed document structure.
  Support loose graph connections for discovery without creating hard gates.
  Promotion preserves the original as immutable project-local PROPOSAL.md with
  a historical notice. Current requirements live in PLAN.md and SPEC.md.
- Optional extension: an integration window after one milestone and before
  another, without blocking the host project.
- Related projects: informational context only.

Provide direct incoming and outgoing relations, resolved blockers and relevant
extension windows by default. Expand the graph on demand. Roadmap order guides
progression but does not create hard prerequisites.

Distinguish priority, deferred work, supersession, implementation and maintainer
acceptance. Flag ambiguous targets and contradictions instead of guessing.

## Optional interviews and tracking

Follow direct maintainer requests. The extension does not require interviews,
reviews, approval receipts, workflow modes or milestone tracking before work.
It does not impose per-call permissions on ordinary tools, shell or delegation.
Document validation, ownership and publication safeguards are independent of
how the work was done.

- `/interview [id]` uses the optional `ask_user_question` tool for simple choices.
  Use ordinary chat for complex questions, tool failures or missing tools. Add
  `informal` to force chat. Ask for research in the conversation;
  `/interview-pause` suspends the discussion. The agent edits PLAN.md interview
  state and FUTURE.md decisions, unresolved questions and summaries directly.
  Resume from Markdown, never treating unsubmitted local drafts as decisions.
- Preserve confirmed decisions and retire superseded questions. A summary is
  not a prerequisite for implementation. Ask only about material uncertainty.
- Starting a milestone or batch records focus. Delivery checkpoints stage
  attributable edits but never imply acceptance. Accept and archive on clear
  maintainer sign-off. Confirm ambiguous selections, batch acceptance and
  reopening. Never reopen work merely because feedback was requested.

## Project initialization

Explicitly confirmed `/readanddump` imports may exceed the normal 64K-character
initialization budget. Show the filename and estimated token count, warn of
context overflow and leave history unchanged on cancellation. Respect the
model's output allowance and remaining context. Report truncation, preserve
explicit project state and flag detectable information loss for review.

## Context management

Pruning is deterministic and independent of project naming. Never ask the model
to summarize or choose edits, modify project documents or remove raw history.
Manual `/compress` may start one hidden maintenance prompt requesting only OK to
obtain a turn boundary immediately. Keep the existing prefix until that boundary.
Skip the call when nothing is reclaimable or the request cannot safely fit.
Suppress only a conflicting threshold check for that operation, never overflow
recovery. Automatic pruning and `/compress-status` add no model requests.

Preserve user text, assistant explanations, errors, call/result associations and
recent complete exchanges. Prefer pruning older successful reads, shell output,
search results and large edit/write payloads. Treat shell argument pruning as
optional. Retain identifiers for exact recall, distinct from reading current files.

Freeze everything through each successful compression boundary, including entries
that were not pruned. Only process newly eligible history. Restore checkpoints
on the active branch after resume or fork. Start a new compression epoch after
native compaction or handoff. Do not rewrite context on every turn.

Initial tuning targets: protect 30K recent tokens, compress near 80%, warn if still
above 85%, and avoid repeated ineffective attempts. Respect actual native thresholds.
Keep native auto-compaction and overflow recovery enabled. Neither writes handoffs.
Cache preservation is a goal, not a guarantee of provider cache hits.

## Sync, handoff and pickup

`/sync` reconciles recent discussion with the owning documents. Record progress
and implementation separately from acceptance. Archive retired scope in HISTORY
and retain outstanding work in FUTURE. Avoid duplicates. Do not reset context
or write HANDOFF. Confirmed maintainer decisions can update SPEC.md, including
project-wide rules and changes affecting archived milestones. Preview contract
changes with their supporting user messages before publication.

Handle implementation feedback in ordinary chat and reconcile it with `/sync`.
Finish existing scoped refinement bookmarks on upgrade. Stage all attributable
document and graph deltas from a
confirmed sync regardless of category. Preserve unrelated edits, flag ambiguous
hunks and never automatically commit, push or unstage.

`/handoff` requires a valid attached project. Sync first unless `--no-sync` is requested. Use the current
model and cached conversation where possible; avoid immediate pre-compression
unless needed for fit. Target 500-1500 tokens: current position, next action,
working knowledge, unresolved issues and links, not copied specifications.
Validate and atomically replace HANDOFF.md before resetting conversation context.
Use the saved content, not just its path, in the new context. Preserve system
instructions and tools. Failure must not silently discard working context.

`/pickup` restores a named workstream using the handoff, local plan, active future
work, relevant contracts, graph context and referenced milestone status. Aim for
5-10K project tokens where feasible. Load history and unrelated documents only
on demand. Restore relevant decisions and unfinished work. Flag possible drift
without requiring an interview or cleanup.

## Project transitions

Suggest next steps conversationally using the roadmap and dependency graph.
`/roadmap` prints a compact Markdown overview without a model request. Use
`/dashboard` for interactive exploration and graph views.
The maintainer switches projects manually with `/pickup` in a fresh session.
Never switch automatically or force ownership transfer. Suggest `/sync` or
`/handoff` only when specific decisions or continuation context are at risk.

## Cleanup

`/cleanup` runs structural checks and starts a read-only conversational audit
without a menu. Check the attached project's documents against recent decisions,
implementation evidence and delivery checkpoints. Without an attached project,
limit the audit to proposals and graph links. Report material inconsistencies
first, then bookkeeping and useful optional links. Omit incidental mentions.

Propose corrections with evidence. Apply only agreed repairs after a maintainer
reply. Validate structural repair IDs and graph targets against the current scan;
reject stale repairs. Cleanup does not advance the general sync cursor.


## Refinements - Contract updates

- M16: Keep /cleanup manually triggered only, never automatic after /sync. Supersede the in-session audit with separate workers for investigation and agreed corrections and verification. Report concise results in chat. Check unsynced activity locally without a model call and exit with a warning if dirty; /cleanup --force audits saved documents anyway.

- Project: Extend the dependency graph beyond project and proposal targets with informational maintains and references relationships to repository-relative files. Support project or milestone scope and multiple maintainers. Surface responsibilities on pickup and roadmap, flag potentially missing updates during sync and audit missing or stale references during cleanup. Do not gate execution or automatically rewrite technical documentation.

- Project: Allow any active project to propose shared graph changes between any registered projects, superseding the active-project endpoint restriction. Retain maintainer confirmation, endpoint validation and cycle detection.

- Project: Allow direct edit and write operations globally on other projects' managed Markdown, including PLAN.md. This supersedes the prohibition on cross-project plan edits and the ownership-based restriction on direct document writes.

- M16: Ordinary /sync must stage all attributable current implementation slice changes alongside project documents, superseding document-only staging when no delivery checkpoint occurred.

- M14: Normalize proposal names missing the .md suffix instead of rejecting extensionless proposal references.

- M14: Stream the /propose draft during generation for review before saving. Replace the full-document confirmation dialog with a short filename-only write confirmation.

- Project: General-purpose extension capabilities must work without an attached project, including compression, compression status, recall and native listening.

- M17: Supplement retrospective compression with proactive archival of successful bash results at 1,200 estimated tokens or more before model exposure. Retain the last five lines capped at 200 tokens, counts and a recall ID. Preserve failures, smaller results, other tools and the existing 80% retrospective threshold. Avoid command classifiers and double compression.

- M17: Preserve complete truncated shell output up to 2 MB; otherwise retain Pi's returned text and file reference and mark the archive partial. Keep recall at 8,192 characters by default with a 50,000-character maximum. Supersede literal-only search with literal matching by default and optional regex matching.

- M18: Provide native TypeScript listen through the active provider without Python or separate inference. Deliver labeled mono channels with preserved relative levels, default stereo LR or selectable MS, and region metadata in samples and time. Source sample rate is metadata only, superseding playback override proposals.

- M18: Follow image attachment lifecycle conventions for audio: preserve original recordings across source changes and session replay, exclude them from retrospective compression and recall, and respect context removal. Supersede transient or compressible audio handling.

- M18: Limit each selected region to 120 seconds of WAV audio, support arbitrary numbered channels alongside LR/MS and require no extra transmission confirmation. Unsupported providers receive metadata only with an explicit no-audio notice recommending Astra.

- M18: Supersede inline session audio storage with external content-addressed gzip-compressed WAV snapshots. Keep only metadata and attachment references in session logs, without a FLAC dependency.

- M1: Supersede silent publication of empty generated roadmaps from substantial source material. Warn the maintainer, show the draft's explanation when available and require confirmation before publication. Preserve normal initialization and intentional blank projects.

- M19: Capture informal and incremental reflections directly in milestone HISTORY.md during /sync, delivery, refinement and acceptance without separate confirmation. Use optional categories, review HISE tool friction independently of implementation success and include a concise delivery reflection. Use qualitative hindsight instead of initial complexity estimates. Observations do not establish decisions or tasks.

- M20: Track Active, Paused, Completed and Abandoned project states independently of milestone acceptance. Suggest /complete after final acceptance, explicitly resolve outstanding milestones and require maintainer-controlled closure and reopening. Hide completed projects from routine discovery with opt-in visibility while preserving direct access and dependency identities.

- M20: Generate a skippable retrospective by default using reflections, project documents, proposals, Git messages, document history and selective diffs and statistics. Suggest canonical commit messages after staging without enforcement. Preserve adopted proposals as immutable local references, extending new-project promotion to existing milestones. Limit completion corrections to confirmed project-local documents and preserve prior retrospectives across reopening.

- M21: Supersede in-memory-only workflow progress with persistent private local checkpoints independent of session identity. Save completed steps, raw model responses before validation, individual answers and reviewed edits. Preserve drafts across interruption, errors and Escape. Offer resume, restart or discard on command entry without a separate inventory. Reuse matching work, refresh stale inputs before publication, retain confirmation safeguards and remove published drafts.

- M19: Supersede qualitative hindsight complexity assessments in milestone reflections and retrospectives. Omit complexity categories, estimates, ratings, expected-versus-actual comparisons and churn statistics. Record unexpected difficulty as friction and architectural insights as discoveries. Use Git history for implementation evidence only.

- M20: Supersede retrospective synthesis from a fixed evidence package alone with independent read-only implementation research. Verify unresolved claims against sources and Git history, check related records for completed handovers, attribute follow-ups to implementation owners and offer separate archival of open originating proposals.

- M20: Keep retrospectives scoped to project completion rather than introducing a mid-project review mode.

- M20: Include HANDOFF.md as supplementary retrospective research evidence instead of excluding it. Independently verify otherwise undocumented findings and never treat the handoff as authoritative project state.

- M20: Replace mandatory retrospective editing and individual correction confirmations with one final completion summary and confirmation. Retain optional detailed review, editing, completion without corrections and cancellation.

- M20: Include a minimal usage example in POSTMORTEM.md when applicable, demonstrating only the completed project's own deliverables rather than downstream functionality. Explicit outstanding questions take precedence over inferred resolution; a named milestone alone does not establish an agreed acceptance boundary.

- M22: Keep V1 within the extension workstream as a read-only dashboard in tools/pi_hise_dev_extension/dashboard/. Reuse extension storage and roadmap logic without requiring Pi or HISE. Support browsing, filtering, filesystem refresh and copyable pickup commands, with no repository writes or live session actions.

- M22: Serve on localhost and validate one repository at a time through hise-dev.json. Accept browser-entered paths and remember recent roots locally. Show a compact project sidebar and graph with double-click milestone drill-down retaining external connections. Include delegated outcomes in project progress but deduplicate implementation owners in repository totals. Browse managed Markdown, proposals, clearly distinguished local handoffs and explicitly referenced repository Markdown. Follow guidelines/style/cpp-ui.md first, using Material dark mode principles for gaps.

- M22: Lay out prerequisites left of consumers. Show project names, progress bars, milestone counts and blocker counts. Display requirements and delegation by default with informational links opt-in. Provide a collapsible tabbed right inspector expandable to full screen and full-text search across accessible Markdown grouped by project and document. Support standalone npm launch and Pi /dashboard, reusing an existing server when possible.

- M20: Supersede the saved-evidence-only prompt when /complete detects discussion since the last successful /sync. Offer inclusion in both retrospective research and writing (recommended), saved evidence only, or cancellation. Use discussion to steer investigation and emphasis, distinguish maintainer observations from agent interpretations and verify factual claims independently. Do not implicitly sync or treat discussion as formal decisions. Preserve existing behavior without recent discussion.

- Project: Keep PLAN.md milestone IDs and FUTURE.md sections consistent when splitting milestones. Have /cleanup identify missing and orphaned sections. Supersede generic acceptance rejection with diagnostics explicitly identifying missing FUTURE.md sections.

- M23: Keep notifications inside pi-hise-dev-extension rather than a separate extension. Support local Windows and remote macOS sessions in Zed terminals.

- M23: Notify once per completed run for either explicit implementation delivery regardless of duration or a sufficiently long run with successful source modifications. Supersede delivery-only notifications.

- M23: Clicking a Windows notification must focus the existing matching Zed window rather than open another workspace.

- M23: Use the terminal bell and Zed's blue dot to identify the originating terminal instead of automatically switching terminal tabs.

- M23: Use just notify to start the Windows receiver and independent reverse SSH tunnels, automatically reconnect unavailable Macs and stop tunnels on Ctrl+C. Supersede Zed-managed forwarding without requiring Zed settings changes or separate tunnel terminals.
