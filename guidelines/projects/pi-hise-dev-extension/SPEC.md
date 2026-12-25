# HISE development extension - standing requirements

Draft for maintainer review. [PLAN.md](PLAN.md) tracks approval and delivery;
[FUTURE.md](FUTURE.md) contains outstanding decisions and acceptance checks.
These requirements do not grant implementation permission.

## Scope and storage

A standalone TypeScript extension in `tools/pi_hise_dev_extension/`, without a
Pi-Bolt fork or external database. Respect repository instructions in every mode.
Project knowledge lives under `<projectRoot>/<name>/`, with a configurable
repository-relative root suitable for version control. Keep local session state
separate from durable project knowledge. Projects have unique flat names and independent ownership. Coordination
projects are ordinary projects, with no parent or child semantics.
`/project` and `/pickup` bind the session to a project and set its initial display
name. `/name` changes only the display name. Never infer project identity, document
paths or gate state from a session title. Only one session may actively manage a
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

- Requires / unlocks: a hard prerequisite. Completion unblocks work but does not
  approve, implement or verify it.
- Delegates / implements: a local proxy declares a deliverable owned by another
  project's milestone or represented by a proposal requiring preparation.
  Resolve status and completion dynamically from the implementation owner once
  formalized. The proxy has no independent interview, approval or implementation state.
- Proposals: keep informal Markdown in a dedicated folder. Require a North Star,
  which may be the first sentence, without imposing a fixed document structure.
  Support loose graph connections for discovery without creating hard gates.
  Preparing a proposal for implementation is part of pursuing its proxy deliverable.
- Optional extension: an integration window after one milestone and before
  another, without blocking the host project.
- Related projects: informational context only.

Provide direct incoming and outgoing relations, resolved blockers and relevant
extension windows by default. Expand the graph on demand. Roadmap order guides
progression but does not create hard prerequisites.

Distinguish priority, deferred work, supersession, implementation and maintainer
acceptance. Flag ambiguous targets and contradictions instead of guessing.

## Interview and authorization

`/project` or `/pickup` opts a session into the implementation gate. Ordinary
sessions remain outside it. In managed sessions, implementation requires a
reviewed milestone with satisfied hard prerequisites. A direct maintainer instruction
can authorize one or multiple reviewed milestones, including explicit sub-milestones;
`/approve` is an alternative. Proceed without repeated confirmations within that
scope. Pause on specification conflicts, material scope changes or substantial
architectural changes. Unapproved implementation remains blocked unless
the maintainer invokes `/bypass` for the next user request and its associated
tool calls only. Restore normal enforcement on completion, failure or cancellation.
A bypass does not grant milestone approval or override repository rules.

- Batch independent questions in a tabbed terminal questionnaire. Cache drafts in
  FUTURE.md and resume locally. Use one question at a time in conversational mode.
  Do not proactively inspect source or research. Accept direct answers without
  redundant investigation.
- `/research` authorizes read-only investigation of the pending question only.
  Return concise evidence, a recommendation if useful, and the same question.
- Persist answers incrementally. Challenge contradictions. Deferred questions
  remain open. No implementation while interviewing, researching or reviewing.
- States: pending, in-progress, review, approved, stale. Missing is not approved.
  Review summarizes scope, decisions, acceptance criteria and remaining issues.
- Only the maintainer may authorize implementation. A document edit, generated
  message, successful sync, pickup or tool result is never proof of approval.
- Material changes or new conflicts pause affected work and reopen the relevant
  questions. Routine progress should not invalidate unrelated approvals.
- Enforce a workflow gate through Pi extension hooks, not an OS sandbox. Limit
  planning writes to authorized documents. Block unapproved execution through
  managed tools and shell hooks. Independent processes and direct I/O by other
  extensions are outside the enforcement boundary.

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

`/sync` reconciles current work with the owning documents. Move finished details
into HISTORY, retain remaining requirements in FUTURE and update PLAN only from
acceptance evidence. Distinguish abandoned work from completion. Keep durable
contracts available. Flag conflicts outside the workstream. Preserve existing
unrelated edits and avoid duplicate records. Do not reset context or write HANDOFF.

`/handoff` requires an explicitly named, valid project. Sync first. Use the current
model and cached conversation where possible; avoid immediate pre-compression
unless needed for fit. Target 500-1500 tokens: current position, next action,
working knowledge, unresolved issues and links, not copied specifications.
Validate and atomically replace HANDOFF.md before resetting conversation context.
Use the saved content, not just its path, in the new context. Preserve system
instructions and tools. Failure must not silently discard working context.

`/pickup` restores a named workstream using the handoff, local plan, active future
work, relevant contracts, graph context and referenced milestone status. Aim for
5-10K project tokens where feasible. Load history and unrelated documents only
on demand. Restore the interview position; revalidate authorization separately.

## Project transitions

Suggest next steps conversationally without a `/next` command. Enforce Plan-only
access to internal transition inspection and switching tools. General graph
inspection remains available in Meta mode. A confirmed switch syncs the departing
project, transfers relevant findings through a handoff and restores the destination
in a fresh session. Switching never grants implementation permission.

Do not persist a navigation route. Ask when several destinations are possible.
When acceptance is outstanding, offer distinct choices in one confirmation preview:
accept and switch, switch without accepting where allowed, or stay. Reject a
transfer if the destination is owned by another session or cannot be restored.
Never force ownership transfer.


## Refinements - Contract updates

- M3: In Meta mode, explicit /interview supersedes automatic milestone questionnaires. Summarize decisions, clarify only unresolved questions and return to discussion without granting approval.

- M3: Supersede automatic return to chat after a completed milestone interview with a Yes/No approval prompt when all questions are resolved and prerequisites are satisfied. Yes authorizes and starts implementation immediately; No retains the review and returns to chat. Meta and Refine questionnaires are unchanged.

- M7: Clear conversational sign-off on the current deliverable supersedes separate confirmation for acceptance and archival. Confirm ambiguous targets or reopening proposals. Do not retroactively accept existing milestones.

- M7: For batch acceptance, one confirmation covering all selected milestones supersedes confirmation-free conversational sign-off. Validate the entire batch before accepting and archiving it together.

- M10: Explicitly confirmed /readanddump imports supersede the 64K-character initialization cap. Show the filename and estimated token count before confirmation, warn of context overflow and leave history unchanged on cancellation. The provider context limit still applies.

- M10: The selected model's maximum output allowance, constrained by remaining context, supersedes the fixed 6000-token /project output cap. Truncation errors report actual usage and the requested limit.

- M10: Structural validity, preservation of explicit project state and reporting detectable information loss supersede semantic equivalence across models. Synthesis remains subject to maintainer review.

- M14: Supersede retaining promoted proposals in place with an immutable project-local PROPOSAL.md. Preserve the original content beneath a historical notice stating that implementation may change and PLAN.md and SPEC.md govern current requirements.

- M12: Conversational review supersedes mandatory /review. Record agreed decisions, retire superseded questions and refresh missing or stale reviews automatically. Keep unresolved decisions open and implementation authorization separate.

- M12: Optional /interview M12 informal supersedes the one-question-at-a-time rule for informal interviews. Present numbered questions together, accept mixed replies, track unresolved and deferred items locally, and start review when the round is complete. Tabbed interviews remain the default.
