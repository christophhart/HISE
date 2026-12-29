# Investigation and implementation history

## M0 - Pi-Bolt feasibility report

Scope: maintainer-approved read-only investigation. No extension implementation,
installation, prototype, HISE build or live provider test. Findings are based on
Pi-Bolt 1.6.0 (Pi 1.10.0, Darwin arm64), its installed documentation, examples
and embedded runtime code. Source references below are relative to the installed
Pi-Bolt directory. Internal function names explain behavior, not supported APIs.
The maintainer accepted M0. Use extension-level enforcement without OS isolation.
For manual compression, the maintainer chose one hidden maintenance prompt to
reach turn_end instead of the deferred alternative discussed below. Automatic
pruning remains local. Runtime verification belongs to later milestones.

### Project management and interview

- A trusted project can load a TypeScript entry point from `tools/` via a local
  `.pi/extensions/` loader or an explicit resource path. `tools/` alone is not
  discovered. Start from the HISE root; `ctx.cwd` is not a repository locator.
  Resolve and validate the root and canonical project paths before writes.
- Register slash commands and inspect `pi.getCommands()` for collisions. No
  proposed names conflict with the documented built-ins. Duplicate extension
  names can gain numeric suffixes; do not install the sample handoff alongside.
- `pi.setSessionName()` changes the label. Use a separate custom `pi.appendEntry`
  for association and interview position, restored from the active branch, not
  the title or all session entries. Preserve decisions in Markdown. Keep approval
  independent from editable display state. Never restore an active bypass.
- `session_start` and `session_shutdown` distinguish reload, switch, fork and
  exit. Recheck ownership on each binding and on tree navigation. Forked metadata
  is not ownership. Use per-project local locks with instance identity, not a
  Markdown marker. Crash cleanup needs positive owner-death evidence. Pi cannot
  serialize unrelated editors or sessions without the extension.
- Node filesystem APIs suffice for local Markdown, link validation and atomic
  replacement of one file. Multi-file sync needs staged changes, conflict checks
  and recovery. No database or extra model calls needed for roadmap resolution.
- Future isolated loading check, not run: from the root use
  `pi-bolt --offline --no-session --no-extensions -e ./tools/pi_hise_dev_extension/index.ts`.
  Do not send a prompt: offline suppresses automatic network activity, not all
  provider calls. Use disposable persisted sessions for restart and branch tests.
  No standalone node, bun, deno or tsc was found on the inspected shell PATH.

Evidence: docs/configuration.md; docs/extensions.md:128-184,394-400,602-613,
1192-1226,1696-1744,1767-1825; docs/cli.md:198-201,245; docs/slash-commands.md;
examples/extensions/session-name.ts.

### Implementation gate

A workflow gate is feasible for tools dispatched through the managed Pi session.
Use a default-deny `tool_call` policy, including every parallel sibling and nested
call, plus `user_bash` for shell escapes. Permit only scoped planning operations
and explicitly requested read-only research. Deny delegated execution while
locked rather than assuming child sessions inherit the policy. Prefer dedicated
validated document mutations to authorizing arbitrary writes or shell commands.

This is not OS isolation. Other extensions can perform direct I/O or alter tool
arguments after a check, and Pi can run without this extension. Arbitrary approved
shell activity cannot be constrained to a milestone by inspecting command text.
Require a trusted local confirmation for approval and bypass, not model text or
an editable status. Bind bypass to one request: agent_end can precede retries and
agent_settled can include queued prompts. Reject ambiguous overlapping work and
clear on cancellation, failure, shutdown or changed request. Test before relying
on it. Do not promise authentication against independent clients.

Evidence: docs/extensions.md:7,666-696,986-1001,2906-2910; docs/rpc-extension-ui.md;
installed handleBashCommand and emitUserBash.

### Compression

Automatic pruning has a supported commit path. At `turn_end`, preserve earlier
proposals and append validated `context_edit` drafts followed by a custom frozen
boundary. Do not request continuation. Pi refreshes projected messages and
reestimates after edits before the normal next-turn threshold check. Estimates
are not provider counts. Check the latest compaction and active branch before
reusing boundaries. Native compaction remains independent and may still run.

Preserve complete call/result groups and assistant non-call content. Check replay
of rawArguments as well as arguments. Recall by original ID on the active path.
Draft validation does not enforce all tool pairing or make disk writes atomic.

Blocker: an idle slash command has no documented immediate equivalent of a
boundary draft commit. The manager is read-only in the public API; appendEntry
only writes custom metadata. Proposed `/compress`: stage a branch-bound request
locally, show estimated savings as pending, then commit at the next eligible
boundary. The first request may still carry the old context and a native check
may run first. A request-only context hook cannot fix canonical accounting.
`ctx.compact()` with a custom deterministic summary can replace a prefix but
changes message roles and cache behavior; it is not equivalent to pruning.
Do not cast private manager APIs or edit session JSONL. Exact immediate semantics
would warrant a supported host API for idle boundary commits.

Evidence: docs/extensions.md:757,840,1218,1301,1696; docs/session-format.md:140-147;
installed appendContextEdit, _commitBoundaryDrafts, _refreshFinalizedContext,
estimateSessionContextUsage, _compactBeforeNextAssistantResponse, AgentSession.compact.

### Handoff and pickup

Start an owned ordinary turn from idle with `pi.sendUserMessage` and return from
the command. Track completion asynchronously. Keep system and tool declarations
stable when possible. The bundled examples/extensions/handoff.ts instead serializes
history for a separate no-cache request and opens a new session. Do not copy it.

Validate the sync and final assistant response, project, branch and queued input.
After safely writing the handoff, propose a compaction draft with its Markdown as
summary at `agent_before_settle`. In this version, omitting firstKeptEntryId on the
draft makes appendCompaction use its own new ID, retaining no old conversational
tail while preserving the system checkpoint, session tree and ownership. Verify
actual persistence at agent_settled before announcing success. Pickup can load
bounded documents into a fresh session with a custom message, without a model
request or an old session file. Independently validate gate state.

A native threshold check can precede dispatch or settlement. Preflight headroom;
do not assume the cache survives. Distinguish handoff from unrelated compaction
and stop on unexpected recovery. Abort is best-effort: a valid boundary proposal
can still commit during cancellation. Keep a recoverable prior handoff and detect
partial completion; disk replacement and session append are not one transaction.
Cache hits, deadlines, cancellation races and retain-none replay need a later
approved runtime test. No latency guarantee follows from static inspection.

Evidence: docs/extensions.md:666-696,757,1642-1683; docs/session-format.md:131;
installed _prepareRun, _runBeforeSettleBoundary, _applyBoundaryDrafts,
SessionManager.appendCompaction and _commitBoundaryDrafts.


## M3 - Interview, review and on-demand research

### Implementation reflection

#### Dogfooding friction

- The maintainer reported that the built-in interview tool never worked reliably and installed ask_user_question as a replacement. No specific failure cause was established.

<!-- end implementation reflection -->

- archive: Questionnaire supports Tab/Shift+Tab navigation, arrow keys, Space selection, Enter submission and automatic draft saving.

- archive: Recommendations use an asterisk beside the checkbox. Reviews now return to normal chat instead of treating subsequent messages as answers; /review <feedback> requests revisions.

- archive: Added bold questions, a dimmed one-sentence context explaining each decision and blank rows between sections. Existing cached questionnaires remain compatible.


- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

Reviewed and approved for implementation. Implemented for trial, not yet accepted.

- `/interview [milestone]` resumes unfinished work or offers an interactive
  picker. Explicit IDs target a milestone. Blocked work can be interviewed.
- Persist decisions, pending questions and deferred items in this milestone's
  FUTURE.md section. Mirror the interview state in PLAN.md.
- Approved revision: open a tabbed TUI automatically. Batch independent questions,
  support single/multi-select, optional comments, custom answers and deferral.
  Escape saves the draft; `/interview` restores it locally. Submit together for
  follow-up questions or review. Keep conversational fallback outside the TUI.
- `/research [instructions]` is read-only and returns to the selected question.
- `/defer` postpones the question until review without changing scope.
- Review automatically when clear or early with `/review`. Review is not approval.
- `/interview-pause` returns to normal chat. See README checks 13-14.

Acceptance: simulate an immediate maintainer answer, requested investigation,
contradictory answers, interruption and resumption. Research returns to the same
question. Deferred items prevent approval unless explicitly removed from scope.


- Sync progress: Live questionnaires exercised for M4, M7 and M9. Remaining acceptance checks are outstanding.

## M4 - Approval persistence and implementation gate

- implemented: Batch and natural-language authorization, /approve, /bypass, persistent approval records and the managed-session gate are implemented. Runtime verification remains incomplete.


- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

### Interview progress
- Decision: After review, what should /approve M4 do once you confirm the displayed scope in the terminal? -> Authorize M4 and immediately start implementing it.
- Decision: What should the gate enforce for direct file edits during implementation? -> Allow repository edits while the approved milestone is active. Treat staying within the reviewed task as a model instruction.
- Decision: Which operations should milestone approval alone enable when Pi cannot enforce file boundaries inside them? Unselected operations stay blocked unless you explicitly bypass the gate. Repository rules always apply. -> Shell commands I type directly in Pi
- Decision: Before approval, how should changes to the owning project's planning documents be made? -> Also allow direct model edits to PLAN.md and FUTURE.md outside interviews, with approval revalidation.
- Decision: How far should an approval carry once ownership, scope and prerequisites have been revalidated? -> Across reloads, handoffs and future sessions on this machine, using a local record outside the repository.
- Decision: How should the gate distinguish a material change from routine progress? -> Freeze the reviewed requirements, decisions, acceptance criteria, dependencies and applicable contracts. Keep progress notes separate and invalidate only affected approvals when those inputs change.
- Decision: Superseding the single-milestone rule, direct maintainer implementation instructions may authorize batches of reviewed milestones. Keep /approve as an alternative. Pause for specification conflicts or substantial architectural changes.
- Review: M4 covers persistent maintainer approval and the managed-session implementation gate. Acceptance requires checking allowed and denied operations, stale or forged approvals, session changes and one-request bypass expiry.
<!-- end interview progress -->


Implement `/approve [milestone]` and the agreed enforcement boundary. Define who
can approve, what constitutes approved scope, where protected state lives, what
invalidates it, and how it follows session changes. Separate planning edits from
implementation permissions. Do not rely on a prompt or editable checkbox alone.

Acceptance: exercise allowed and denied operations identified in M0, including
indirect writes, shell and delegation. Reject forged, missing or stale approvals.
Test material requirement changes separately from routine progress and archival.


- Sync progress: Interviews completed before the gate was introduced require a fresh /review to establish trusted local records.

- Sync progress: The gate blocked creation of syncReview.ts without active implementation authorization; the bootstrap approval predated local records.

- Sync progress: The one-request bypass appeared to permit the sync dialog implementation. Expiry and failure handling remain unverified.

- Sync progress: Verify that Meta mode blocks implementation throughout discussion and optional interviews.

- Sync progress: Verify that only an affirmative dialog response grants authorization and starts implementation, and that unresolved questions or unmet prerequisites suppress the prompt.

- Sync progress: Verify that conversational authorization starts reviewed implementation in Plan mode while preserving prerequisite and approval checks.

## M6 - Automatic compression, statistics and recall

- archive: Automatic compression uses existing turn boundaries at 80% utilization, requires 1% minimum savings, applies a 3% growth cooldown and warns at 85% remaining usage. Runtime verification pending.

- archive: The recall tool retrieves committed archived tool results and original edit/write arguments by entry ID on the active branch in 8K-character pages without summarization requests.

- implemented: Automatic compression and historical recall are implemented for trial. Runtime verification of both remains outstanding.


- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

`/compress-status` is implemented for trial. Still pending: pressure handling, cooldown and an
on-demand recall tool. Define safe recall scope and bounded results. Coordinate
with model-specific thresholds and native overflow recovery. Automatic pruning
and status inspection must never initiate maintenance turns.

Acceptance: test effective and ineffective pruning, oversized results, model
changes, unavailable estimates and branch isolation. No recurring rewrite loop.
Report estimated savings separately from provider-reported cache hits.



- Sync progress: Maintainer confirmed /compress-status still worked after handoff.

## M7 - Synchronization and archival

- implemented: /sync, archival, confirmation and interrupted-write recovery are implemented. Integrated runtime and recovery checks remain outstanding.

- archive: Corrected concurrent-edit detection so sync's own model usage entry is not mistaken for another writer's change.

- archive: Replaced the sync confirmation wall of text with a milestone-grouped list, scrollable evidence and details, explicit final confirmation, no preview timeout and a compact success notification. Revised dialog verification pending.


- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

### Interview progress
- Decision: When should /sync ask you to review proposed document changes before writing them? -> Apply routine progress updates automatically. Ask before changing milestone status, archiving work or recording new requirements.
- Decision: What evidence lets /sync check off a milestone in PLAN.md? -> An explicit maintainer statement accepting the milestone as complete.
- Decision: If implementation is finished but verification is still pending, where should the implementation details go? -> Move finished details to HISTORY.md now. Leave a linked summary, requirements and pending checks in FUTURE.md.
- Decision: What should /sync do with newly discovered work that is outside the approved scope but belongs to this project? -> Collect it under an unapproved intake section in FUTURE.md for later planning.
- Decision: How should /sync flag findings that belong to another project without editing that project's documents? -> Also keep a follow-up note in the current project's FUTURE.md with a link to the owner when known.
- Decision: When you explicitly abandon a milestone or replace it with another, how should it appear in the roadmap? -> Keep its ID visible with an abandoned or superseded status, exclude it from active work, and link to the history and replacement if any.
- Decision: If a sync is interrupted after some files were written, what should the next /sync do? In either case, stop for manual reconciliation if another writer changed an affected file. -> Finish the interrupted sync automatically if all affected files still match the recorded before or after versions.
- Review: M7: /sync applies validated routine progress edits automatically and asks before status changes, archival or new requirements. Check off milestones only on explicit maintainer acceptance. Archive finished details in HISTORY.md while retaining linked requirements and pending checks in FUTURE.md. Keep new work in unapproved intake and cross-project findings in local follow-up notes. Retain retired IDs and links without treating them as active or completed. Acceptance: repeating /sync without new facts changes nothing. Resume interrupted writes only if every affected file matches its recorded before or after version; otherwise stop for reconciliation. Preserve unrelated edits, open gates, contracts, links and approval scope. Never invent verification, revive historical tasks, edit another project, rewrite HANDOFF.md or reset context. No outstanding questions.
<!-- end interview progress -->


Trial `/sync` as focused semantic edits plus deterministic validation. Check
how to handle interrupted multi-file changes, conflicting writers, out-of-scope
findings, supersession and newly discovered requirements.

Acceptance: a second sync with no new facts makes no changes. Preserve open gates,
current contracts, milestone links and approval scope. Historical unchecked tasks
must not be resurrected. Never fabricate verification or rewrite the handoff.



- Sync progress: Live /sync and its revised confirmation dialog were successfully exercised. Idempotence and interrupted-write recovery checks remain outstanding.

- Sync progress: Verify /plan applies and syncs confirmed Meta changes, discards rejected changes, continues discussion on Escape, skips empty previews and retains failed syncs for retry.

- Sync progress: Verify the native Working spinner, retry indication and Escape cancellation during Meta sync, refinement sync and regular /sync.

- Sync progress: Verify batch validation, single confirmation and joint acceptance and archival at runtime.

## M9 - Pickup and session restoration

### Implementation reflection

#### Dogfooding friction

- Resuming snex-graph-dsl failed because a running Pi-Bolt process retained the project lock despite no apparent active user. A stale attachment after a session switch was suspected but not confirmed. Terminating the process cleared the lock.

<!-- end implementation reflection -->

- implemented: /pickup with bounded context restoration and approval revalidation is implemented. Runtime verification remains outstanding.


- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

### Interview progress
- Decision: What should /pickup do if the current session already contains a conversation? -> Offer to start a fresh session and continue pickup there after confirmation.
- Decision: If HANDOFF.md is missing but the project documents are valid, how should pickup proceed? -> Restore from the project documents and tell me there was no handoff.
- Decision: If the handoff names a next step that conflicts with the current plan, what should pickup do? -> Use the current plan, flag the discrepancy and omit the conflicting instruction.
- Decision: If the relevant material exceeds roughly 10K tokens, how should pickup decide what to load? -> Prioritize the active milestone, applicable contracts and blockers; list omitted sections for on-demand reading.
- Decision: If pickup finds one unfinished questionnaire, what should appear first? -> Show a pickup summary with a reminder that /interview reopens the saved tab.
- Decision: Once the project is restored, how should /pickup finish? -> Show a local summary of the active milestone, next step, blockers and approval status, then wait for me.
- Review: M9: /pickup <name> restores a named project from repository documents without the old transcript. If a conversation exists, ask before starting a fresh session. Report a missing handoff and continue from valid documents. Flag conflicting instructions and follow the current plan. Target 5-10K tokens, prioritizing the active milestone, applicable contracts and blockers. Resolve parent and milestone references and list omitted sections. Show a local summary of the milestone, next step, blockers and approval status, then wait without a model request. Mention /interview when a saved questionnaire is available. Acceptance: cancellation preserves the current session; pickup respects ownership, excludes unrelated sibling history, restores the saved tab and answers, and keeps implementation locked without revalidated approval. No open questions.
<!-- end interview progress -->


Trial `/pickup <name>` with explicit association, bounded document loading,
reference resolution and interview restoration. With M11, replace parent reference
resolution with direct graph relations, resolved blockers and relevant extension
windows. Decide fresh-session requirements and recovery when HANDOFF.md is absent,
stale or inconsistent with the plan.

Acceptance: resume from repository documents without the old transcript. Missing
trusted approval leaves implementation locked. Avoid unrelated project history.

## M11 - Flat projects and cross-project dependency graph

- accepted: Flat project names, shared dependency graph, proxy resolution, authorization checks and roadmap views delivered. Maintainer confirmed basic operation; multi-project testing and refinement remain outstanding.

### Interview progress
- Decision: Where should the extension propose relationship changes for confirmation? -> In the /meta to /plan preview alongside document edits; During /sync when the discussion establishes a new or changed relationship
- Decision: If a compiler session discovers that scriptnode#M5 needs compiler#M9, can it add that dependency? -> Either project can change it with explicit confirmation even while the other session is active
- Decision: How should a delegated deliverable appear in the coordination project's PLAN.md? -> Use a local Proxy marker without a target; keep the target only in JSON and flag missing bindings
- Decision: Can a proxy point to another proxy, or must it point directly to the implementing milestone? -> Require one direct link to the implementing milestone
- Decision: When should an optional extension be highlighted as timely? -> After the first milestone is accepted until the second is accepted, with a warning once the second starts
- Decision: What should happen to an approved milestone when its external prerequisites change? -> Require fresh review for changed hard links or resolved targets; recheck completion without invalidating approval for status changes alone
- Decision: How broadly should a broken relationship block managed implementation? -> Block affected milestones and their dependents for isolated errors; block all managed implementation if the graph cannot be read safely
- Decision: How should the roadmap expose other projects without switching the active session? -> Expand delegated rows inline to show their implementation milestones; Add a Relationships tab with prerequisites, consumers, related projects and extension windows; Add a separate repository-wide graph visualization
- Decision: If the implementation project proposes a delegation but the coordination plan has no Proxy marker yet, how should M11 handle it? -> Require the marker before binding; only the coordination project can create the marker and binding together
- Decision: When another session changes a hard dependency during implementation, when should the affected session stop? -> Revalidate before each managed write or execution, block affected work and explain what changed
- Decision: How should a new repository distinguish an empty graph from a missing dependencies.json that might hide hard prerequisites? -> Initialize a tracked empty graph during setup and require it for managed implementation thereafter
- Decision: What should the separate repository-wide graph view look like in the terminal? -> A project list with the selected project's incoming and outgoing arrows, expandable to milestone details
- Review: M11: Use flat, independently owned projects for setup, pickup and roadmap. Keep local prerequisites in PLAN.md. Initialize a tracked .pi/projects/dependencies.json at setup, store each cross-project link once and derive reverse views. Either endpoint may propose changes through /sync or /meta -> /plan with explicit confirmation, even while the other session is active. Only the coordination project may create a Proxy marker. Bind it directly to one non-proxy milestone and derive completion from that owner. Show direct relationships, blockers and extension windows by default. Support inline proxy expansion, a Relationships tab and a repository-wide project list with expandable incoming and outgoing arrows. Acceptance: verify exact targets, reciprocal views, missing bindings, cycles, delegated completion and hard blockers. Revalidate before each managed write or execution and explain blocks. Changed hard links or resolved targets require fresh review; status changes alone only recheck readiness. Isolate invalid links to affected milestones and dependents. Block all managed implementation if the graph is missing or unreadable after setup. Verify optional windows open when the first milestone is accepted, warn when the second starts and close when it is accepted. Windows, related links and roadmap order never block work. SNEX migration and project switching remain separate. No unresolved questions. Review only, not approval.
<!-- end interview progress -->


Use unique flat project names for initialization, ownership, roadmap and pickup.
Coordination projects are ordinary peers. No migration mechanism for existing
nested projects is needed; create flat projects directly during plan migration.

Keep local prerequisites in PLAN.md. Manage cross-project relations once in
`.pi/projects/dependencies.json` and derive reverse views. Support requires/unlocks,
delegates/implements, optional extensions with after/before windows and related
projects for context only. Resolve proxy milestones from their implementation
owners without duplicating interview, approval or implementation state.

Combine both sources for validation, roadmap views and authorization checks.
Provide direct incoming and outgoing relations, resolved blockers and relevant
extension windows by default; expand on demand.

Acceptance: check exact references, missing targets, cycles, reciprocal views,
delegated completion and hard blockers across flat projects. Verify optional
windows, informational links and roadmap order do not impose hard gates.


## M1 - Project identity, document format and initialization

### Implementation reflection

#### Discoveries

- A dumped proposal assigned its work to an existing project. Initialization respected that ownership, but historical-material validation allowed a generated roadmap with zero milestones. The same initialization route had worked with standalone migration packages.

<!-- end implementation reflection -->

- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.


`/project <name>` automatically drafts PLAN.md and FUTURE.md from the current
conversation, plus SPEC.md when durable contracts are present. Fall back to empty
templates when context is insufficient. Drafting never grants approval.

After drafting, present the roadmap for review. Wait for explicit `/interview`
before starting any milestone interview.

Review scope: initialize only the named project. Leave other projects' documents
untouched. Present a local roadmap preview without requiring M2 dependency resolution.
M11 replaces nested project names with flat identities.

M1 source and discovery loader are in place. No settings are required. The
[maintainer checklist](../../../tools/pi_hise_dev_extension/README.md#maintainer-smoke-checks)
remains to be run before marking M1 complete. No live model or Pi runtime tests
were performed during implementation.

Acceptance: create and reopen independent projects; reject path traversal,
symlink escapes and destructive collisions. Round-trip unrelated Markdown intact.

## M2 - Cross-project dependencies, validation and roadmap

- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.


Present `/roadmap [name]` as an interactive terminal tree with expandable projects,
selectable milestones and a detail view. With M11, derive the tree from graph
relationships rather than directory nesting. Resolve exact IDs, delegated completion,
blocked states and diagnostics locally without model calls or writes.

Selecting a milestone shows status, dependencies and interview state from PLAN.md,
plus the matching FUTURE.md section for open work or HISTORY.md section for
completed work. Resolve delegated details from the owning project. If details
are missing, keep the plan visible and report the gap.

The browser is implemented. Run [checks 6-7](../../../tools/pi_hise_dev_extension/README.md#maintainer-smoke-checks)
before closing M2. No runtime tests have been run.

Acceptance: exercise local and cross-project references, missing targets,
duplicates, hard dependency and delegation cycles, reciprocal See links, and
independent X vs X2 identifiers. Satisfied requirements never imply completion.

- Sync progress: Verify that milestone details open on Overview with status, blockers, short scope and acceptance checks, and that Tab and Shift+Tab switch views without losing scroll positions.

## M5 - Manual deterministic compression and immutable boundaries

- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.


Manual compression sprint approved and implemented for trial with the M6 preview
and M8 no-sync handoff. Runtime verification is outstanding; see README checks 8-9.

Implement `/compress` using branch-relative persisted changes. Estimate before
and after sizes, preserve complete tool exchanges and replace eligible content
with bounded references. Verify raw argument replay as well as parsed arguments.

When idle, preflight savings and available headroom. If useful and safe, dispatch
one custom message with display: false and triggerTurn: true, asking for OK only.
Block tool execution. Verify the owned turn and branch before committing edits
and the frozen checkpoint at turn_end. Omit only the maintenance exchange from
future model context. Verify persistence before reporting success.

Acceptance: test native threshold ordering, insufficient room, tool attempts,
cancellation, unexpected replies, queued input and cleanup. Do not retry a failed
maintenance turn via the extension. Compare offline fixtures across repeated
compression, resume, fork and native compaction. Preserve original entries,
protected recent messages and frozen prefixes. No project document changes.

- Sync progress: Live /compress reduced usage from 195029 to 110267 tokens (43.5%) versus an estimate of 108244. Compressed 109 entries, protected about 30K recent tokens and confirmed a persistent frozen boundary. First subsequent request had zero cache reads. Repeat, branch, cancellation and exceptional cases remain unverified.

## M8 - Cache-friendly handoff and context replacement

- accepted: Maintainer accepts the implemented M1-M9 baseline. Full regression coverage remains outstanding, including automatic compression under pressure, historical recall, authorization invalidation, sync recovery and handoff/pickup edge cases.

Approved early trial implemented: explicit `/handoff --no-sync` for a bound project.
Write only HANDOFF.md, then replace conversational context after validation.
Plain `/handoff` now calls M7 sync before generating the continuation. Trial pending.

Implement `/handoff` with preflight, sync, concise continuation generation,
validated persistence and context replacement. Decide timeout, retry, cancellation
and recovery behavior, including a failure after successful sync. Prefer the
existing conversation prefix over serializing the transcript into a new request.

Acceptance: unnamed sessions fail before side effects. Simulate cancellation,
invalid output, disk errors and reset failure. Preserve a recoverable session and
previous good handoff. Measure latency, usage and cache reads where available.

- Sync progress: Live /handoff --no-sync restored working context; only HANDOFF.md showed a new project document modification timestamp. Sync-first handoff and failure checks remain outstanding.

- Sync progress: Maintainer confirmed the active project remained recognized after handoff.


## Refinements - Implementation feedback

- Project initialization now shares the cancellable Working spinner with /sync while drafting documents. Runtime verification remains outstanding.


- M15 commit suggestions now identify the project, milestone and work performed, with previously staged areas listed separately in the commit body. Runtime verification remains pending.

## M10 - Pilot migration of SNEX development plans

- accepted: Maintainer signed off after reviewing scriptnode-metadata-03 and snex-editor-protocols-03. The four fixtures demonstrated prospective, historical, mixed-ownership and gated initialization. G1 prerequisites were verified in generated documents, not exercised at runtime. Outstanding verification: MIR Astra rerun, cancellation, pickup, live dependency enforcement and refinement authorization refresh after reload. Live SNEX migration and graph validation remain separate.

### Interview progress
- Decision: Where should M10 end? -> Supersede the current scope with reliable initialization: iterate on MIR with Sol, cross-check with Astra, then validate a mixed-history plan. Keep SNEX migration and graph validation for a separate milestone.
- Decision: How much restructuring should /project do without an explicit request? -> Preserve clear milestone boundaries, reorganize details by role, and flag potential splits or merges for review.
- Decision: Where should an explicit but still proposed project-wide requirement go? -> In SPEC.md under a clearly marked proposed section, separate from established contracts and without granting approval.
- Decision: How should initialization handle milestone identity? -> Preserve explicit stable IDs, normalize numbered phase headings to M0, M1, etc., and make pickup recognize all supported IDs.
- Decision: How should M10 check that initialization preserves the source material? -> Also run deterministic checks for missing source paths, symbols and links, reporting differences for review.
- Decision: How should repeated trials be isolated? -> Keep both baselines and use fresh, uniquely named projects for each run with the same pasted input.
- Review: Scope: Reliable /project initialization supersedes the original M10 SNEX migration pilot. Live migration and graph validation remain separate. Acceptance: Preserve explicit IDs, normalize numbered phases, retain technical requirements, tests, non-goals and working links, and distinguish established from proposed contracts. Report missing references and truncation. Explicit source evidence permits checked historical milestones without approval receipts; keep unverified work open, archive retired work separately and surface residual checks in /pickup. Confirmed /readanddump snapshots supersede the 64K-character cap, not provider limits. Verify one read, no model turn, token and overflow warnings, cancellation without history changes, and reuse by /project. Remaining checks: Compare exporter-sol-02, then another mixed-history Sol sample before the Astra MIR cross-check, superseding the earlier trial order. Use fresh projects, identical comparison inputs and the shared checklist; preserve both baselines. Verify pickup IDs, live progress, Escape cancellation and reload after confirmed refinements without restoring stale grants. No deferred questions. Review only.
<!-- end interview progress -->


After separate migration approval, create flat SNEX coordination and implementation
projects directly from the roadmap and network-to-SNOB documents in
`hi_snex/development_plans/`. Use M11 to model and validate real SNEX relationships,
including delegated deliverables and local coordination milestones. Inventory
incoming links before moving anything, including `tools/snex_compiler/README.md`.
Treat legacy handoffs as mixed-content inputs. Keep product ideas, inventories
and scratch source distinct from approved tasks.

Acceptance: compare the migrated project against original requirements, active
work, verification gaps and links. Preserve historical MIR retirement, distinguish
handwritten from generated execution, and avoid circular gates between D0 and D/E.
Review the pilot before migrating or retiring any remaining documents.

- Sync progress: Historical import is implemented. Use the exporter fixture to verify completion archival, unchecked unverified work, preserved superseded and abandoned states, disputed completion flags, projects with no open milestones and /pickup visibility of verification gaps. Confirm no approval receipts are created.

- Sync progress: Verify /readanddump reads the source once without a model request or tool call and /project reuses the stored content for initialization and historical validation.

- Sync progress: Retry /project exporter-sol-01 with the existing session input after the timeout change. The 6000-token output limit remains unchanged.

- Sync progress: Rerun the exporter in a fresh Sol session as exporter-sol-02, then check another test corpus sample with Sol before Astra validation.

- Sync progress: Run /reload before the next initialization trial and verify the live progress display and Escape cancellation.

- Sync progress: Verify that confirmed refinements preserve valid active approvals after reload without restoring stale grants. External specification edits, changed prerequisites and unapproved scope changes must still invalidate authorization.

- Sync progress: The exporter-sol-02 comparison found all seven phases archived, delivered contracts established, future HISE integration proposed and both open checks preserved. Initialization now recognizes grouped completion statements and explicit completion markers. After /reload, import SCRIPTNODE_METADATA_PLAN.md in a fresh Sol session as metadata-sol-01 and compare the result before Astra validation.

- Sync progress: After /reload, rerun scriptnode-metadata-03 and snex-editor-protocols-03 with Astra in separate fresh sessions using the original /readanddump inputs. Check roadmap coherence, historical evidence, explicit prerequisites and initialization review visibility during /pickup.


## M13 - Configurable project storage and version control

- accepted: Configured storage and project reattachment confirmed. Fresh-checkout and nonempty dependency graph verification remain outstanding.

### Interview progress
- Decision: How should the extension discover the storage roots? -> Read a tracked repository config only.
- Decision: Which repository-relative paths should HISE use for projects and proposals? -> guidelines/projects/ and guidelines/proposals/
- Decision: Which paths should be configurable? -> Two independent repository-relative roots for projects and proposals.
- Decision: What should happen when no storage configuration or marker exists? -> Require explicit setup before any project or proposal writes.
- Decision: Which interview material should travel with the project documents? -> Keep confirmed decisions, open and deferred issues, and review status in the documents; keep questionnaire drafts and cursor position local.
- Decision: Where should the project's replaceable HANDOFF.md live? -> Keep it under ignored .pi/ state; pick up from durable documents when absent.
- Decision: What migration deliverable should M13 include? -> Provide a preview and explicit migration action for selected projects; leave the actual HISE move for a separate instruction.
- Decision: How should a maintainer establish the repository config? -> Use a setup command that previews and writes root-level hise-dev.json, with manual creation also supported.
- Decision: How should the extension expose legacy projects outside the configured root? -> Show them only in migration previews, including before setup.
- Decision: How should PLAN.md represent a reviewed milestone with a local approval receipt? -> Keep review in PLAN.md and show approved only when a valid local receipt exists.
- Decision: What should happen to ownership, recovery state and approvals during a move? -> Disregard this and bruteforce the migration.
- Decision: How should migration handle relationships crossing the selection boundary? -> We should make that a pre-project step to ensure that no proposal ends up in the list of projects to be migrated
- Decision: How should the migration action handle Markdown links in selected documents? -> Preview and rewrite unambiguous relative links to preserve their targets; block unresolved move-related changes for manual correction.
- Decision: Does 'bruteforce' mean a one-time offline move without transferring runtime state, or an explicit exception to ownership protection? -> Run offline after the maintainer confirms all project sessions are closed and recovery is complete; ignore leftover local state and require fresh authorization.
- Decision: Where should the pre-project check that excludes proposals take place? -> why are we talking about this isn't this just part of the snex-migration project?
- Decision: What should the preview do if a relationship would be split between the two project roots? -> Block the move until both projects are selected or the relationship is reconciled manually.
- Review: Scope: Use tracked root-level hise-dev.json, created manually or through /project-setup, to configure guidelines/projects/ and guidelines/proposals/ independently. Share project documents, references, dependencies.json, decisions, open issues and review status. Superseding SPEC.md: keep questionnaire drafts and cursor position local, alongside handoffs, locks, recovery journals and receipts. PLAN.md records review; approval requires a valid local receipt. Superseding the migration preview and action: transfer selected documents and relationships manually, check links and graph endpoints, and provide no legacy discovery or migration command. Acceptance: verify setup preview and cancellation, blocked writes before setup, and fresh-checkout initialization, discovery, pickup and relationship resolution without inherited authorization or tracked runtime state. Verify local draft resumption and ownership exclusion. Remaining issues: both production projects and the matching empty graph are in place, and the session reattached. Fresh-checkout checks and resolution of nonempty relationships remain unverified. This review does not grant approval or acceptance.
<!-- end interview progress -->


Make the project documentation root configurable rather than hardcoding
`.pi/projects/`. Allow durable project documents and the dependency graph to
be version-controlled alongside source changes while keeping `.pi/` ignored.
Separate durable project knowledge from local session state.

Acceptance: verify project initialization, discovery, pickup and relationship
resolution against a configured documentation root without requiring tracked
session state.

- Sync progress: Storage recovery established hise-dev.json with the reviewed paths, both production projects under guidelines/projects/ and a matching empty dependency graph. Verification remains outstanding.

- Sync progress: The session reattached after migration, but the changed filesystem identity invalidated the local review receipt. Resume the existing interview and repeat review to regenerate it.


## M14 - North Star, scope management and proposals

- accepted: Delivered North Star, proposal capture, link checks and promotion. Read-only project PROPOSAL.md supersedes keeping promoted proposals in the backlog. Runtime verification remains pending.

### Interview progress
- Decision: How should a new or existing project get its first North Star? -> Show me the proposed sentence separately before saving it.
- Decision: When should the assistant revise an existing North Star? -> Only when I explicitly ask to change the project's purpose.
- Decision: When should the assistant interrupt the flow to challenge a request? -> Also when a much simpler approach could deliver the same benefit.
- Decision: What should happen when you type /propose with no arguments? -> Draft the current idea and show the filename and full text before saving.
- Decision: Where should an unlinked proposal first appear? -> Ideally we have a tool that quickly scans all projects & proposals and fixes the dependency - some kind of link checker. This is useful on its own but also solves that particular problem.
- Decision: What should you see first when you decide to pursue that deliverable? -> Show the proposal and offer to draft a project from it as written.
- Decision: What should the link checker look for in M14? -> Also suggest connections from explicit names or Markdown links in the documents.
- Decision: How should you apply fixes from the scan? -> Select the destination for each issue, then confirm one combined preview.
- Decision: What should happen to the original proposal after promotion? -> Keep the original file in place, mark it as promoted and link to the project.
- Review: Scope: Show the proposed one-sentence North Star separately before saving it in a new or existing project's PLAN.md. Revise it only on explicit request. Challenge scope drift or disproportionate complexity conversationally, suggesting simpler alternatives or separate workstreams without blocking work. In managed or ordinary sessions, /propose captures the current idea and technical context, previewing the filename and full text before saving. Acceptance: Discover hi_snex/development_plans/SNOB plugin.md as informal Markdown without reformatting it, using its first prose sentence as the North Star. Scan projects and proposals for unlinked ideas and broken graph references. Suggest connections from explicit names or Markdown links, never treating mentions as dependencies. Let the maintainer choose each repair target and confirm one combined preview. Verify loose links never block work, while an explicitly required proposal-backed proxy blocks until its owning milestone is accepted. When pursuing a proxy, show the proposal and offer to draft a project from it as written. On promotion, confirm the destination milestone for each proxy, preserve informational links, and keep the original proposal in place with a promotion notice and project link. Remaining issues: no unresolved design questions. This review grants no approval.
<!-- end interview progress -->


Give every project a one-sentence North Star describing its purpose and benefit.
Use it to assess feature requests and refinements conversationally. Challenge
scope dilution and disproportionate architectural expansion without imposing a
hard gate. Recommend separate workstreams and their intended dependencies when
appropriate.

Capture substantial ideas as lightweight knowledge packages in a dedicated
proposals folder rather than immediately initializing managed projects. Preserve
relevant discussion and technical context for later project initialization.
Support manually authored Markdown without a prescribed project structure.
Require a North Star, which may simply be the first sentence.

Make proposals discoverable through loose dependency graph connections and
usable as proxy milestones in any project. Treat preparation and formalization
as part of pursuing the deliverable rather than a separate administrative task.
Preserve relationship intent when promoting a proposal to a managed project.

Acceptance: use `hi_snex/development_plans/SNOB plugin.md` as a naturally
written proposal fixture. Verify informal North Star recognition, discovery,
proposal-backed proxies and preparation for project initialization. Verify scope
feedback remains advisory and loose connections do not block implementation.

- Sync progress: After /reload and /plan, use /interview M14 as the first live trial of the revised questionnaire.

- Sync progress: Verify that promotion removes the backlog copy only after successful publication, sync and refinement preserve the snapshot, and /links reports broken references.


## M15 - Implementation-aware Git staging

- accepted: Implemented staging checkpoints, attribution safeguards and staged summaries. Runtime verification of mixed-file staging and accumulation across milestones remains outstanding.

### Interview progress
- Decision: When should the extension offer to add work to the staging area? -> After each milestone delivery, grouping refinements when I return to /plan.
- Decision: Under the proposed exception, when should the extension need your confirmation? -> We can change the repo instructions to allow that. I just want no commits / no push without explicit approval. Read only git or local staging should be fine.
- Decision: How should the extension handle a file containing both your unstaged edits and the assistant's changes? -> Stage only clearly separable assistant changes; leave ambiguous edits for me.
- Decision: Which project document changes should be eligible to join the implementation commit? -> Include attributable project document changes for the same work, including later sync or acceptance updates.
- Decision: What should the review and copyable commit suggestion cover when unrelated work is already staged? -> Suggest one message for the entire staged set, distinguishing pre-existing work in the review.
- Decision: Who should the proposed permission for read-only Git and local staging cover without a separate Git prompt? -> Allow read-only Git in any session, but reserve automatic staging for the extension.
- Decision: At each staging checkpoint, should the extension wait for you before adding those changes? -> Stage attributable changes automatically and show the result afterward.
- Review: Scope: Proposed change superseding the blanket Git restriction: allow read-only Git in any session, but reserve automatic local staging for the extension. Existing mode and shell restrictions still apply. Stage attributable work without a separate prompt after each milestone delivery, group refinements on return to /plan, and include related document changes from later sync or acceptance. M15 never commits or pushes; either action requires separate explicit maintainer approval. Acceptance: Verify that successive slices accumulate without disturbing existing staged work or unrelated unstaged edits. In mixed files, stage only clearly separable assistant changes and report anything ambiguous left for manual handling. After each checkpoint, show what was added, distinguish pre-existing staged work, and provide one short, copyable commit suggestion covering the entire staged set. Remaining issues: No open design questions. The current Git restriction remains in force until the repository instructions change. This review grants no approval.
<!-- end interview progress -->


Plan a narrow exception to the repository's Git restrictions for staging relevant
changes after each implementation slice. Present the staged changes for review
with a short, copyable suggested commit message. Keep commits and pushes under
maintainer control.

Support accumulating multiple implementation slices before a commit. Preserve
existing staged work and avoid staging unrelated changes.

Acceptance: verify additive staging across slices, preservation of unrelated
changes and generation of concise commit suggestions without committing or
pushing.


## M12 - Conversational project transitions and cross-project handoffs

- accepted: added conversational dependency management, proposal blockers and wrap-up guidance. Extension load check passed; interactive graph, promotion and pickup verification remains pending.

### Interview progress
- Decision: Superseding the original M12 and SPEC.md transition workflow: keep existing M7 sign-off rules and manual session changes. No switch preview, automatic navigation, cross-project handoff or transition-specific proposal flow remains, so all four transition questions are retired. Preserve shared knowledge in dependencies.json instead.
- Review: M12 - Conversational dependency management. In Plan and Meta, inspect relationships and show one confirmation preview before adding, changing or removing them. Store optional free-form Markdown in dependencies.json, visible from both ends in the roadmap and on pickup. Never edit another project's plan. If no target exists, offer an editable proposal with just a name and one-sentence North Star that can block immediately. Acceptance: verify cancellation leaves the graph unchanged, a confirmed blocker survives pickup and promotion to the chosen milestone, acceptance clears it, and loose links never block. Suggest local work, external blockers, proposals and newly unlocked projects as appropriate. At wrap-up, flag only outstanding context at risk and suggest /sync or /handoff (which includes sync), never running either automatically. Keep ownership and authorization checks, existing sign-off rules and manual /new and /pickup. No automated switching or cross-project handoffs. No unresolved design questions. Review only, not approval.
<!-- end interview progress -->


Use Plan-only internal tools to inspect and suggest next steps conversationally,
without `/next`. Follow delegated work into its owning project, then suggest
returning for intermediate coordination work or proceeding directly to the next
project when appropriate. Roadmap order guides suggestions without preventing
direct starts. Do not persist a route; ask when several destinations are possible.

Require confirmation before switching. If acceptance is outstanding, offer one
preview with distinct choices: accept and switch, switch without accepting where
allowed, or stay. Sync the departing project and transfer relevant findings via a
handoff into a fresh destination session. Revalidate ownership and authorization.
Reject transfers to occupied or unrestorable destinations without forcing takeover.

Acceptance: exercise delegated work, intermediate reviews, direct onward switches,
ambiguous destinations and all confirmation choices. Verify rejected transfers
preserve the current work, switching never grants approval, and transition tools
are unavailable outside Plan mode without blocking general graph inspection in Meta.

- Sync progress: Verify that conversational acceptance followed by a request for the next step produces an appropriate suggestion.


## M16 - Optional project tracking and conversational cleanup

### Implementation reflection

#### Dogfooding friction

- SNEX /sync rejected an invented contract target because eligible contract IDs were not supplied and contract validation bypassed the progress retry. Explicit targets and a single retry resolved the reported failure.
- During SNEX cleanup, the structural guard rejected ordinary Markdown link bullets in HISTORY.md as milestone checkboxes, blocking the entire repair batch and prompting manual edits. Narrowing the guard to actual checkbox syntax allowed the original history changes while retaining milestone protection. All 10 structural protection checks passed.
- Acceptance rejected milestones listed as open in PLAN.md because FUTURE.md retained the original unsplit milestone ID. Matching the section IDs to PLAN.md was necessary before sign-off.

<!-- end implementation reflection -->

- implemented: The initial delivery addressed inconsistent approval context and tool permissions during the SNEX inventory. Maintainer feedback then replaced the approval model entirely with optional project tracking. Extension loading and diff checks passed. Delivery is not acceptance; the SNEX inventory trial and interactive verification remain outstanding.

- archive: Removed extension permission enforcement, shell whitelists, subagent restrictions, mandatory interviews, reviews, approvals and workflow modes. Dependencies are advisory. Retained optional interviews, project management, synchronization, staging and context management. Interactive verification remains pending.

- archive: Removed approval receipts and the /meta, /free, /bypass, /approve and /review commands.

- archive: Retired /plan. Use /sync to reconcile refinements and all outstanding discussion.

- archive: /refine bookmarks a feedback round for separate reconciliation, successful edit evidence and attributable staging. It grants no permissions or additional documentation capabilities.

- archive: Merged graph initialization into /project-setup and retired /graph-init. Setup preserves existing files and warns about missing graphs in populated project directories.

- archive: Removed /defer while retaining tabbed and conversational question deferral.

- archive: Replaced /links with /cleanup. The first version offered a repair menu and optional conversational audit. /pickup flags inconsistencies without blocking work.

- archive: /sync can propose SPEC.md changes without /refine, including project-wide decisions and changes affecting archived milestones. Publication requires conversation evidence and confirmation. Loading and diff checks passed.

- archive: Implemented staging of all attributable confirmed sync changes and removed the mixed-scope warning. Loading and diff checks passed. Previously unstaged changes remain untouched.

- archive: Replaced the cleanup menu with automatic structural checks and a read-only conversational audit. Report material inconsistencies before bookkeeping and useful links. Apply agreed structural repairs together with apply_cleanup after checking that the scan is current. The first conversational audit identified stale workflow requirements and outdated project priorities. The maintainer agreed to reconcile the documents while leaving M16 open and Git staging untouched.

- archive: Applied agreed cleanup corrections to PLAN.md, SPEC.md, FUTURE.md and HISTORY.md. Diff checks passed. The North Star, dependency graph and Git staging were unchanged.

- archive: Implemented the local cleanup dirty check, --force override and separate investigation and correction workers. Loading and diff checks passed; interactive verification remains pending.

- archive: Implemented maintains and references file relationships in pickup, roadmap, sync, cleanup and project conversations. Loading and diff checks passed; interactive verification remains pending.

- archive: Updated project initialization validation to allow balanced and nested code fences and descriptive subheadings, report the offending field and line, and protect milestone structure and interview records. Loading and diff checks passed.

- archive: Enabled graph edits between other projects with graph-wide endpoint and cycle validation and concurrent edit protection. Extension loading and diff checks passed; live graph registration remains unverified.

- archive: Removed cross-project Markdown editing prohibitions and retained advisory guidance to reread targets and preserve concurrent work. Direct edits bypass ownership locks; North Star protection and project-scoped /sync remain intact. Loading and diff checks passed.

- archive: Fixed /sync to stage the current implementation slice without a delivery checkpoint while preserving attribution safeguards. Loading and diff checks passed. Verify actual staging after /reload and /sync in D0; eight journal edits across seven files matched the working copies.

- archive: Added proposal filename normalization to /propose, /project --from and dependency references, preserving existing .md suffixes. Interactive retry remains outstanding.

- archive: Implemented streaming formatted Markdown for /propose, PgUp/PgDn review, a persistent preview during filename selection and a short write confirmation. Loading and diff checks passed; interactive verification remains outstanding.


- archive: Fixed /sync invalid milestone targeting by supplying eligible IDs, retrying once on invalid targets and reporting specific validation errors. Simulated responses passed against both SNEX projects; live retry after /reload remains outstanding.

- accepted: Optional project tracking and conversational cleanup

### Interview progress
- Decision: Remove workflow enforcement rather than improving approval gates. Keep structured project documents, optional interviews, synchronization, staging and context management.
- Decision: Keep /refine as a bookmark. Use /sync with or without it. Fold link checks into /cleanup and present the audit in chat without a menu.
- Review: Implementation is complete. Verify the simplified workflow in practice before maintainer acceptance. No outstanding scope questions.
<!-- end interview progress -->

### Verification remaining

- Trial `/pickup snex-migration` and a direct inventory request. Check that the
  saved scope is available without a repeat interview, approval or per-tool
  prompts from the extension. The trial is not a dependency or acceptance record.
- Verify `/sync` with and without a `/refine` bookmark. Confirm proposed SPEC.md
  changes and check that mixed document updates stage only attributable changes.
- Check that `/cleanup` presents material findings first and applies only agreed
  repairs. Verify stale findings cannot overwrite newer edits.

Loading and diff checks passed. See [M16 history](HISTORY.md#m16---optional-project-tracking-and-conversational-cleanup).

- Sync progress: Cleanup found authorization.ts still staged in its previous form while tracking.ts and cleanup.ts were untracked. The staged snapshot did not match the working extension.


- Sync progress: The SNEX inventory trial initially rejected four agent calls because the session retained the old extension. The initial /cleanup was interpreted as ordinary text and did not exercise the extension command.

- Sync progress: All four research agents launched on retry and the SNEX inventory landed. The maintainer reported no further permission issues.

- Sync progress: The maintainer reported all project initializations went through after the snex-javadoc validator fix.

- Sync progress: Automatic staging captured only part of the M17 and M18 implementation. Several files remained unstaged at delivery; final implementation staging remains unverified.

## M17 - Proactive shell output compression and extended recall

- accepted: Maintainer accepted proactive shell compression and extended recall (M17) and native WAV listening with gzip snapshots (M18). Live checks covered parallel shell previews, resumed regex recall, Codex tool audio, replay without the source and missing cache fallback.


### Interview progress
- Decision: When Pi has already truncated a successful shell result, how much should recall preserve in the session? -> Full output up to 2 MB; otherwise keep Pi's returned text and file reference
- Decision: How much should a plain recall call return by default? -> Keep 8,192 characters by default; allow up to 50,000 on request
- Decision: Should recall's grep match literal text only, or also support regular expressions? -> Literal by default with an explicit regex option; Supersedes the initial literal-only preference: grep matches literal text by default and regex: true enables common patterns such as FAILED|ERROR without a full grep interface.
- Review: M17: Archive successful bash results of at least 1,200 estimated tokens before first model exposure, with or without a project. Show success, counts, recall ID and up to five trailing lines capped at 200 estimated tokens. Preserve full output up to 2 MB when available; otherwise mark partial and retain Pi's text and file reference. Recall defaults to 8,192 characters, allows up to 50,000, and searches literally unless regex: true. Verify exact branch-scoped recall across reload and handoff, old archives, pagination, bounded regex execution, concurrent calls, threshold boundaries and safe archive failure. Small results, failures, other tools and the 80% retrospective threshold stay unchanged. No double compression or extra model calls. No open scope questions; implementation and verification remain.
<!-- end interview progress -->


### Agreed scope

- Work with or without a project. Before the model first sees a successful
  `bash` result of at least 1,200 estimated tokens, archive the original and
  return success status, the last five lines capped at 200 estimated tokens,
  approximate token and line counts, and a stable `recall` entry ID.
- Keep small outputs, failures and other tools unchanged. No model calls,
  command classifiers or new bash parameters. Do not compress archive stubs
  twice. Preserve the existing retrospective 80% pressure threshold.
- Extend branch-scoped `recall` with optional `limit` and `grep` alongside
  `entryId` and `offset`. Keep old archives readable. Allow a large diff to be
  retrieved in one call within a safe bound, or search without loading it all.

### Verification and open details

- Decide how much of Pi's already truncated output to preserve, how to bound
  retrieval and how to search. Never silently claim a partial archive is complete.
- Check threshold boundaries, long lines, diagnostics, simultaneous calls,
  archive failure, branch isolation, reload, handoff and retrospective compression.
  Verify the original output does not enter the initial model request.

## M18 - Native audio input with listen

- accepted: Maintainer accepted proactive shell compression and extended recall (M17) and native WAV listening with gzip snapshots (M18). Live checks covered parallel shell previews, resumed regex recall, Codex tool audio, replay without the source and missing cache fallback.

### Interview progress
- Decision: Use a 120-second maximum per selected region, WAV only, automatic stereo LR or selectable MS and arbitrary numbered channels. No extra confirmation. Unsupported providers receive metadata only with an explicit no-audio notice recommending Astra. Supersede inline session storage: keep content-addressed, gzip-compressed WAV snapshots externally and only metadata and references in the session. This avoids base64 session growth and a FLAC dependency.
- Review: Provide native listen via the active provider, not an extra model call, with sample rate as metadata only. Verify tool audio delivery, channel extraction, relative levels, region handling, replay from the external cache after source changes, and explicit fallback for missing attachments or unsupported models. No open scope questions.
<!-- end interview progress -->


### Agreed scope

- Provide `listen` without requiring an attached project. Accept a WAV `path`,
  optional `start` and `duration` in ms, s or samples, and optional `channels`
  (LR, MS, L, R, M or S). Default to one mono clip or separate L/R clips.
  Derive M = (L + R) / 2 and S = (L - R) / 2. Preserve relative levels.
- Label each mono attachment and report source sample rate, bit depth, channel
  count and region boundaries and duration in samples and ms. Sample rate is
  metadata only. No playback override, analysis prompt or prescribed workflow.
- Use TypeScript and the active provider request, without Python, a subprocess,
  separate credentials or another inference call. Match image tool results:
  preserve the original snapshot across file changes and session replay, skip
  retrospective text compression and recall, and respect context removal.

### Verification and open details

- The standalone experiments in `tools/audio_benchmark.py` and
  `tools/audio_repair.py` demonstrated inline user audio through Pi-Bolt's
  Codex login, not native tool results. First verify `input_audio` inside
  `function_call_output` on that endpoint via `before_provider_request`.
- Check attachment identity across multiple calls, retries, incremental requests,
  reload, compaction and handoff. Verify token accounting, unsupported provider
  behavior, WAV formats, region bounds and payload limits before rollout.


## M19 - Milestone reflections

### Implementation reflection

#### Complexity

- Existing synchronization infrastructure was sufficient. The difficult part was preserving observations through acceptance and reopening without converting historical reflections into outstanding tasks.

#### Dogfooding friction

- Automatic delivery staging captured only tracking.ts, leaving three implementation files unstaged. The recurring staging issue remains unexplained.
- The delivery checkpoint staged only tracking.ts; sync.ts, reflections.ts and README.md were left unstaged. Manual Git status inspection exposed the incomplete checkpoint. Cause not established.

#### Discoveries

- Reopening from archived history without a session snapshot needs to exclude the reflection block so observations do not become outstanding work.
- A pending /sync in a project predating reflection capture recovered two informal tooling observations against their historical milestones. Both subsequently appeared in the completion retrospective without requiring the original milestones to be reopened.

<!-- end implementation reflection -->

- implemented: Implemented and delivered reflection capture through /sync, delivery, acceptance and refinement, including separate dogfooding observations. Mocked lifecycle checks and fresh Pi-Bolt extension loading passed. Live verification after /reload and maintainer acceptance remain outstanding.


- accepted: Maintainer accepted milestone reflections. Mocked lifecycle checks and fresh Pi-Bolt extension loading passed.

### Interview progress
- Decision: 1C, 2A, 3B, 4A, 5D, 6 not applicable, 7B. Review HISE tool friction independently of implementation success.
- Review: Capture informal and incremental observations during sync, at delivery and through refinement and acceptance. Write directly to milestone HISTORY.md without separate confirmation and deduplicate. Use optional headings for Friction, Deviations, Dead ends, Discoveries, Complexity (qualitative only, no estimates), Follow-ups and Dogfooding friction. Distinguish tool usability from implementation difficulty, including successful workarounds. Surface concise observations at delivery, never as approved decisions or automatic proposals. Verify both reported tool examples and intentional alternatives.
<!-- end interview progress -->


- Assess complexity qualitatively in hindsight. No initial estimates or rating scale.
- Recognize informal discussions of implementation friction during `/sync`. Reflect at
  delivery and retain later discoveries during refinement and acceptance. Keep tracking
  optional and avoid a mandatory questionnaire or an extra command.
- Preserve concise milestone reflections in `HISTORY.md`: unexpected difficulty, deviations
  and reasons, discarded approaches, discoveries, complexity and possible follow-ups.
  Omit empty categories. Distinguish observations from maintainer decisions.
- Write observations directly to milestone history before acceptance, without separate
  confirmation. Include a short reflection in the conversational delivery summary.
- Review HISE tool usability separately under an optional Dogfooding friction heading.
  Notice unexpected retries, confusing diagnostics, unnecessary constraints and abandoned
  tool paths even when the workaround succeeded and the milestone was unaffected. Capture
  the intended task, tool, observed obstacle, workaround and impact. Distinguish evidence
  from suspected causes; do not infer a defect from an intentional alternative alone.

### Acceptance

- An informal friction discussion survives sync, delivery, refinement and acceptance
  without duplication or becoming an approved requirement, task or proposal.
- A straightforward milestone needs no invented reflection or estimate.
- Recognize hise-cli syntax friction followed by direct REST via curl, and snex_compiler
  rejecting otherwise valid code without processFrame(). Do not flag intentional REST use
  as tool failure. Neither case automatically creates a proposal.

## M20 - Project completion and retrospective

### Implementation reflection

#### Discoveries

- The legacy retrospective investigation recovered all nine relevant commits through project document history, including singular-name variants and an unnamed documentation commit. Selective diffs exposed integration breadth missing from milestone descriptions, while a verification-heavy milestone had no production changes. Churn alone did not represent difficulty.
- The legacy review found accepted milestones alongside unresolved implementation hypotheses, stale verification notes and an adopted proposal still in the backlog. Historical progress did not reliably describe the final delivered state.
- Document-path history recovered both snex-runtime-target and snex-runtime-targets subjects plus the mixed documentation commit. M8's documentation-only evidence illustrates why churn cannot stand in for verification effort.

#### Complexity

- Filtering project lists is separate from resolving project identities. A hidden completed owner still has to resolve an active project's proxy and remain valid during cleanup.

#### Dogfooding friction

- During live /complete the maintainer was asked to recover implementation details and decide another project's scope. The editor then rejected the entire retrospective for an unidentified non-printable or non-ASCII character. Retrying previously meant repeating the interview; review now normalizes text in place.
- The runtime targets trial treated a gap in its evidence sample as future research and attributed M3 work to a consumer. The new review checks sources and related records before suggesting follow-ups.
- An extension-only commit changed repository HEAD during the runtime retrospective, blocking publication despite unchanged evidence. The preserved M21 draft reproduced the failure and verified resume through final confirmation without model calls.
- Mandatory line-by-line confirmations encouraged blindly accepting routine documentation edits. A single summary shows affected files and retains optional detailed review, editing and a no-corrections path.
- The migration retrospective included a downstream compiler recipe and treated a named milestone as proof of a settled acceptance boundary. Both research and synthesis prompts now distinguish ownership from references and explicit decisions from roadmap entries.
- Completion staging omitted newly created documents across independent trials. The runtime-targets retrospective and follow-up proposal, sample-accurate retrospective and archived proposal, and migration retrospective remained untracked despite tracked project edits being staged. Reviewing only staged changes would omit these artifacts.
- On another branch, /complete offered saved documents only after a post-sync interview. An older extension version was suspected but not confirmed. Appending an interview summary to HANDOFF.md provided a workaround without cherry-picking the extension change.

<!-- end implementation reflection -->


- accepted: Maintainer accepted project completion and retrospectives after the runtime targets, sample-accurate replay and SNEX migration trials and final refinements.

### Interview progress
- Decision: 8C, 9B, 10B, 11B, 12B, 13C, 14B, 15B, 16B, 17B.
- Review: Use Active, Paused, Completed and Abandoned. Suggest /complete after final acceptance. Resolve remaining milestones explicitly, filter routine discovery with opt-in visibility and preserve graph identity. Offer a skippable retrospective by default, drawing on milestone reflections, proposal references, project documents, Git messages, document history and selective diffs. Review tool friction separately. Suggest commit messages after staging. Preserve adopted proposals locally, including adoption into existing milestones. Preview only project-local document corrections. Preserve previous retrospectives when reopening.
<!-- end interview progress -->


- Add `/complete` and explicit maintainer-controlled reopening. Distinguish milestone
  acceptance from project status. Preserve existing paths, history and dependency identities.
- Hide completed work from routine discovery including `/pickup` and `/project` suggestions.
  Keep explicit lookup and relevant graph context. Review roadmap and cleanup defaults.
- Review outstanding work, dependencies, stale requirements, proposal disposition and
  knowledge worth transferring to maintained documents. Preview changes before publication.
- Offer `POSTMORTEM.md` and a short evidence-driven interview. Compare original intent,
  delivered outcomes, scope changes, friction, verification and remaining gaps.
  Use reflections, project documents, original proposals and available Git evidence.
- Define project and milestone attribution and suggest commit messages. Include document
  history and handle aliases and mixed commits without assuming ownership or effort.
  Keep follow-up proposal extraction optional and subject to maintainer selection.
- Support Active (default), Paused, Completed and Abandoned. Suggest `/complete` after
  final acceptance; never close automatically. Explicitly resolve outstanding milestones
  during closure. Allow discovery of inactive projects on request.
- Generate the retrospective by default but allow skipping it. Preserve earlier records
  across reopening and subsequent completion. Synthesize tool friction separately.
- Use commit messages and project document history plus selective diffs. Research unresolved
  claims against implementation sources and check handovers against related project records.
  Attribute follow-ups to the implementation owner, not the consumer. Offer separate archival
  of an open originating proposal. Supersede M19's complexity category: no estimates, ratings,
  complexity assessments or churn statistics. Preserve earlier historical observations.
  Suggest canonical messages after staging; no hook, clipboard command or automatic commit.
- Preserve adopted proposals as immutable local references. Reuse new-project promotion;
  cover adoption into existing milestones without overwriting an earlier proposal.
- Limit reconciliation to proposed project document corrections for confirmation. Do not
  generate external documentation updates as part of completion.

### Acceptance

- Trial with `snex-runtime-targets` as a read-only legacy case: no reflections or original
  estimates, singular and plural commit names, and a documentation-only verification milestone.
- Verify cancellation, explicit completion, default filtering, direct access, dependency
  resolution and reopening without loss of earlier records. Support projects without Git.

## M21 - Persistent workflow recovery

### Implementation reflection

#### Discoveries

- A raw model response is a useful checkpoint even when parsing fails. In the proposal fixture, repairing it and resuming in a different session reused the filename and avoided a second generation.
- The maintainer reported that automatic workflow recovery had saved work several times despite having no intention of using the explicit drafts inventory.

#### Complexity

- A workflow's saved work and its permission to publish have different lifetimes. Sync needs matching branch evidence; handoff needs a fresh verified maintenance turn even when its generated summary survives.

#### Dogfooding friction

- Automatic delivery staging omitted the new workflow.ts implementation file, requiring manual inspection before committing.

<!-- end implementation reflection -->

- accepted: Maintainer accepted persistent workflow recovery following successful live recovery of the interrupted runtime-targets completion.

- Never require repeated successful work because a later step failed. Keep private,
  atomic local checkpoints under .pi/hise-state, independent of session identity.
- Offer resume, explicit restart or discard on command entry and a /drafts inventory.
  Escape, reload and failures preserve progress. Remove drafts on publication.
- Prioritize /complete, /project, /propose and /sync. Review existing /interview state,
  /cleanup, /handoff and /north-star for the same recovery guarantees.
- Preserve generated responses before validation, individual answers, reviewed content
  and corrections. Reuse matching steps, repair invalid outputs, and detect changed
  inputs before publication. Keep the existing journal and maintainer confirmations.

### Acceptance

- Interrupt after expensive generation and during review, resume after reload without
  repeating completed input, and verify explicit discard, stale-input protection,
  cancellation, successful cleanup and separation across projects and workflows.


## M22 - Read-only web dashboard for projects, milestones and dependencies

### Implementation reflection

#### Discoveries

- Roadmap loading indirectly pulled in Pi's terminal UI via proposal helpers. Splitting out the read-only catalogue lets the browser server reuse the extension's graph and status logic without Pi.

#### Friction

- The repository ignores nested .gitignore files, so dashboard dependency and build exclusions were added at the root.

#### Dogfooding friction

- The delivery checkpoint was recorded but left the dashboard implementation files unstaged, requiring manual inclusion in the commit. Cause not established.

<!-- end implementation reflection -->

- accepted: Maintainer considers V1 good enough and will provide feedback after use. Verified root .gitignore excludes dashboard node_modules and dist while keeping source and package-lock.json visible.

### Interview progress
- Decision: Use a left-to-right graph from prerequisites to consumers. Compact project nodes show name, progress bar, milestone counts and blocker count. Show requirements and delegation by default; informational links are opt-in. Provide a collapsible tabbed right inspector expandable to full screen. Search all accessible Markdown by full text, grouping results by project and document. Launch via standalone npm command or Pi /dashboard, reusing an existing server when possible.
- Review: Build a read-only localhost dashboard under tools/pi_hise_dev_extension/dashboard/ using shared storage and roadmap logic. Support standalone npm launch and Pi /dashboard. Select one repository by path via hise-dev.json, remember recent roots locally and refresh on file changes. Use HISE styling with Material dark mode for gaps. Pair a compact sidebar with a left-to-right project graph; double-click for focused milestones with external connections. Show progress and blockers, default to requirements and delegation, and count delegated outcomes locally without duplicating implementation owners in repository totals. Provide a full-screen-capable tabbed inspector, grouped full-text search across accessible Markdown and copyable pickup commands. No repository writes or live session actions.
<!-- end interview progress -->


Keep V1 within the extension workstream. Browse projects and Markdown, explore
milestone dependencies and blockers, search and filter, refresh on filesystem
changes and copy pickup commands. No repository writes or live Pi session actions.
Keep the app in tools/pi_hise_dev_extension/dashboard/ and reuse the extension's
storage and roadmap logic without requiring HISE or an active Pi session.

### Confirmed interview decisions

- Enter a repository folder path in the browser and remember recent roots locally.
  Serve on localhost. Validate one active root at a time via its hise-dev.json.
- Open with a compact project sidebar beside the graph. Double-click a project
  to focus its milestone graph, retaining external connections and a way back.
- Include delegated outcomes in project progress. Count each implementation owner
  once in repository totals, keeping implementation distinct from acceptance.
- Render managed project Markdown, proposals, clearly labeled local handoff notes
  and explicitly referenced Markdown within the selected repository only.
- Follow [HISE UI conventions](../../style/cpp-ui.md) first. Use Material dark
  mode principles only where the guide is silent. Translate the HISE palette,
  compact typography, spacing, icon controls and progress bars to web components.


## M23 - Local and remote implementation notifications

### Implementation reflection

#### Discoveries

- A terminal bell from Pi marks the originating Zed tab even over SSH. A workspace URL opened another window; the live Windows toast callback focuses an existing one instead.

#### Dogfooding friction

- Zed remote setup stalled on password prompts. Independent SSH tunnels avoid coupling notifications to workspace startup. AIR's reported hostname differed from its SSH destination, requiring an explicit nickname mapping for focus.
- AIR showed the terminal dot but no Windows toast despite working SSH authentication. Notification pairing was a separate prerequisite; copying the notification key restored toast delivery.

#### Dead ends

- Windows UI Automation exposed no child controls in the running Zed window, and Zed's CLI provided no terminal-tab selection. Project-specific tab names therefore could not support automatic tab switching.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed local and remote implementation notifications work on MINI and AIR and requested feature sign-off.

- Notify once at settlement for a successful delivery or, without delivery, a normally completed
  run of at least 60 seconds with a successful source edit or write. Keep the terminal bell
  independent of Windows toast availability. Provide `/notify test` with a five-second delay.
- Show a native Windows toast with project, machine and implementation details. Focus an existing
  matching Zed window on click without opening another workspace. Use the blue dot for tab identity.
- Start the Windows receiver and independent loopback SSH reverse tunnels with `just notify`.
  Retry offline Macs independently and stop the tunnels on Ctrl+C. Keep machine mappings and
  pairing keys outside the repository. Do not require changes to Zed's SSH settings.
- Verified: maintainer confirmed local notifications, remote terminal bells and Windows toast
  delivery and focus for both Macs after hostname mapping. Simulated retry and shutdown checks passed.
