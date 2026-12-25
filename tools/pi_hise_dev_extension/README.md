# HISE development extension

Open Pi-Bolt from the trusted HISE repository root. `.pi/extensions/hise-dev.ts`
loads `index.ts` automatically. Use `/reload` in an existing session. No package
installation, HISE build or separate TypeScript compilation is required.

## /readanddump @path

In a fresh session, run these as two separate commands:

```text
/readanddump @hi_snex/development_plans/CPP_EXPORTER_PLAN.md
/project exporter-sol-01
```

The first command reads one UTF-8 repository file directly. Confirm its path and
rough token estimate (four characters per token) to add the snapshot as a visible,
read-only reference message. Cancel to add nothing. No model turn, tool result or
reply. The second command drafts from that snapshot without reopening the file.
Only dump material suitable for conversation history and future model context.
Quote paths with spaces. All dumps still in the active conversation are included
in full outside the normal 64K-character discussion budget. They add up, and the
model's actual context window, output limit and native compaction still apply.

## Manual transfer and storage checks

1. Before setup verify `/project` and `/graph-init` cannot write. Cancel setup,
   check no config appeared, then confirm and verify it cannot overwrite.
2. Finish recovery and close managed sessions. Manually copy only the projects
   you need from `.pi/projects/` to the configured project root. Include PLAN,
   FUTURE, SPEC, HISTORY and `reference/` where present. Leave handoffs, locks
   and drafts behind. Remove embedded questionnaire drafts from the copies,
   retaining open questions, and change old `Interview: approved` to `review`.
3. Copy the relevant `dependencies.json` relationships. Resolve missing endpoints
   and check relative links before removing any obsolete originals.
4. From a separate checkout with only config, documents and graph, check
   `/roadmap --graph`, `/pickup alpha`, cross-project blockers and `/project gamma`.
   Verify no approval, lock, draft or handoff is needed for discovery or pickup.
   Pause an interview, inspect the shared files for private answers, then
   resume locally. Verify handoff, sync and ownership exclusion in two sessions.

## Project purpose and proposals

New projects preview a one-sentence North Star separately before saving. For an
existing project use `/north-star` to draft one or `/north-star <sentence>` to
supply wording. Revisions require an explicit request and confirmation. Scope
advice should flag drift and significantly simpler alternatives, not block work.

- `/propose [focus]` drafts from a managed or ordinary conversation. Check the
  filename and full text before confirming. Existing files are never overwritten.
  Handwritten Markdown files in the configured proposals folder work too.
- `/links` lists proposals, unlinked ideas, graph errors and possible connections
  from names and Markdown links. Select repairs individually, then preview and
  confirm together. Escape cancels. Meta is inspection only. Mentions and
  `related` links never impose prerequisites.
- In Meta, request a local proxy milestone delegating to `proposal:SNOB plugin.md`.
  Only milestones explicitly requiring that proxy must wait. Inspect the proposal
  in `/roadmap`. In a fresh session use `/project snob-plugin --from SNOB plugin.md`
  to preview the source and draft from it alone. Choose the actual destination
  milestone for each proxy. Confirm the plan, links and move together. Promotion
  preserves the original text under a read-only notice in `<project>/PROPOSAL.md`
  and removes the backlog file. No work is approved. `/links` reports missing
  proposal links in project documents and proposals without rewriting them.
- `PROPOSAL.md` is historical evidence, not a living specification. Its notice
  records the old path for interpreting original relative links. Keep it out of
  sync and refinement edits. At completion, compare it with HISTORY.md to see
  how the implementation and rationale changed. No retrospective is automatic.

Trial in a disposable copy: place `hi_snex/development_plans/SNOB plugin.md`
unchanged in the proposals directory. Check that the first sentence ends at
'quick prototyping.', not at '.snob'. Cancel capture, repair and promotion and
check for unchanged documents and graph. Retry with two proxies targeting
separate milestones. Verify the backlog file disappears only on success, its
original bytes follow the notice, and sync leaves the snapshot unchanged.
Verify loose links remain informational and only acceptance
of the corresponding milestone clears each blocker. Check that ordinary sync and
refinement preserve the confirmed North Star.

## /project

In an idle, unbound session run `/project-setup` to preview and create the repository's
`hise-dev.json`. Alternatively supply two relative paths to the command or create
this file manually (use JSON for paths with spaces):

```json
{
  "projectRoot": "guidelines/projects",
  "proposalRoot": "guidelines/proposals"
}
```

Track this file, the project documents, reference material and
`<projectRoot>/dependencies.json`. Keep `.pi/` ignored. Setup itself performs no Git operations. The two directories must be separate, inside the repository and
without symlinks. No local override or implicit legacy fallback is used.
For a new repository only, run `/graph-init` after setup.
Restore a lost graph rather than initializing a replacement. A missing or unreadable
file stops managed implementation. Setup never overwrites an existing file.

After brainstorming, run `/project snex-deployment`. Names are flat and use
lowercase ASCII letters or numbers with internal hyphens or underscores. Use one
project per session. The command displays a roadmap, then stops. Managed sessions
use the implementation gate described below.

- A new project gets `<projectRoot>/<name>/PLAN.md` and `FUTURE.md`. `SPEC.md` is
  created for durable requirements, separating established and proposed rules.
  `HISTORY.md` is optional and records source-reported evidence, not approval.
  Nested project names are rejected.
- Drafting sends a separate tool-free request to the selected model using up to
  roughly 64K characters of recent user/assistant text and available summaries.
  It excludes tool payloads and reasoning blocks. Paste a source plan directly
  for a faithful comparison. A warning indicates older text was cut off. The
  literal reference check covers only included text and shows counts and up to
  12 examples per category (paths, symbols, links). These hints neither block
  creation nor establish semantic completeness. Bare filenames use known extensions
  to avoid flagging property access. For relative Markdown links use `/readanddump`
  or include `Source: path/to/plan.md` on its own line in the same paste. Matching
  destinations are rebased from that file to the new project; conflicting source
  directories are flagged rather than guessed. This costs model usage. Review
  documents before sharing them; conversation text can contain sensitive data.
- An empty conversation uses templates without a request. The model can also
  return an empty object for insufficient context. Provider or validation errors
  are reported, not silently turned into a successful empty project. Drafting
  allows up to 10 minutes; Escape cancels the terminal spinner. After a timeout,
  retry with the same name in the same session without repeating `/readanddump`.
  The command does not overwrite existing project documents.
- Define milestones as `- [ ] D0.1 - Title` (or `[x]` when complete) at column
  zero. New work starts unchecked with `Interview: pending`. Historical completion
  requires an explicit quote in untruncated user text or a `/readanddump` snapshot. Supported forms include
  `D1 complete.`, `- [x] D1 - Title` and `All seven phases complete.` with
  matching numbered phase entries. Unconfirmed claims remain unchecked for review.
  Completed, abandoned and superseded details go to HISTORY; only completion gets
  a check. Implemented work awaiting verification remains open. No approval
  receipts are imported. IDs must be unique. Reopen reads the local plan only.
- `/project` without arguments redisplays the bound roadmap. `/name` only changes
  the label. Use `/new` to work on another project. Pi saves custom metadata with
  the session; a brand new session with no user or assistant messages may not
  reach disk until the first conversation turn. Reopen by name if needed.
- Local ownership uses `.pi/hise-state/<root-key>/<name>/.hise-owner/`,
  released on session teardown. No lock is written to the shared project folder.
  Resume and tree navigation recheck the branch binding. An existing owner blocks
  attachment. Only a confirmed missing PID on the same host allows stale recovery.
  Unknown ownership needs manual inspection. This is coordination between local
  extension instances, not protection against external filesystem changes.

### Initialization comparison checklist (M10)

For the next Astra trials, use `/readanddump` on each source in a fresh session:

- `SCRIPTNODE_METADATA_PLAN.md` -> `/project scriptnode-metadata-03`: check A/C ownership,
  external DSL handovers and retained legacy phase details without a duplicate roadmap.
  Check that agreed rules remain established even if related implementation is pending.
- `editor-protocols-handoff.md` -> `/project snex-editor-protocols-03`: retain L1-L5, G1,
  D1-D3 and G2 without repurposing M1/M2. Check D1-D3 are blocked by `Requires: #G1`
  in the roadmap. Compare open milestone history against remaining FUTURE checks.
- Verify `/pickup` surfaces unresolved Initialization review notes without creating tasks.
  Unknown, cyclic, duplicate or malformed local prerequisites must fail before publication.
  Ordering and external references alone must not create hard dependencies.

Keep `snex-mir-instance-pointer` and `snex-mir-instance-pointer-2` unchanged.
Use a fresh session per run, starting with Sol. Paste the following introduction
followed by the entire unchanged `hi_snex/development_plans/MIR_INSTANCE_POINTER_PLAN.md`:

```text
This is the source plan for a new managed project. Preserve the technical
requirements, architectural decisions, outstanding work and acceptance checks.
Reply only with OK. Do not investigate, implement or modify anything.
```

Run `/project mir-sol-01` with an unused suffix. Repeat after adjustments. Run
both the exporter and another sample with Sol before cross-checking MIR with
Astra using the same input and `/project mir-astra-01`. Record
model, project name, warnings and omissions per run. Compare against the source,
not just the other draft. Differences in wording are fine. Check each item:

- Seven unchecked, pending M0-M6 milestones with matching FUTURE sections;
  retain baseline, hidden arguments, layout, lifetime, eligibility, measurements
  and cache boundaries. No new gates, decisions, suggestions or approval.
- Proposed SPEC covers ABI, format 9, O3, interpreter, native imports, MIR,
  thread restrictions, ownership, calling convention and all excluded approaches.
- Keep exact paths, symbols and the SNOB roadmap target and relationship.
  Review each reported difference, including intentional omissions.
- Check counter and parameter values, teardown orders, rollback, inlining,
  host isolation, performance measurements and cache hit/miss/reclamation cases.
- Separately exercise input over the character limit and confirm the warning.
  In disposable projects use current handoffs targeting non-first open IDs
  such as `0`, `Phase-2`, `D0.1` and `test_case`. Check `/pickup` focus,
  including sentence punctuation and foreign `other#D0.1` references.
- In a separate fresh trial paste `hi_snex/development_plans/CPP_EXPORTER_PLAN.md`
  and run `/project exporter-sol-02` (use a fresh suffix for each trial). Expect
  M1-M7 checked with evidence in HISTORY, delivered contracts under established
  requirements in SPEC and no active phases. Check that `Preprocessors.QUICK`,
  `gains.length` and `Preprocessors.GAIN` cause no path warnings. Keep the separate
  `testHardcodedCallableReset` check and SNOB specialization decision in FUTURE.
  Confirm pickup exposes these notes and roadmap details show the archived work.
  As negative controls, remove the completion sentence or change its phase count:
  implementation reports and passing tests alone must not check the phases.
- Mixed-history trial before Astra: `/readanddump @hi_snex/development_plans/SCRIPTNODE_METADATA_PLAN.md`
  then `/project metadata-sol-01` in a fresh Sol session. Compare the explicit
  A, B and C1-C4 completion statement with the implemented B6.1-B6.6 range.
  Do not extend C4 completion to C4.5 or B completion to all B sub-milestones.
  Preserve C5 work, the revised sequence, verification gaps and links to the
  roadmap, interactive graph, DSL and Javadoc plans. Check relocated links from
  the generated documents. Do not revive the superseded sequence as new tasks.
- Check `/readanddump` cancellation leaves history unchanged. Confirm one snapshot
  over 64K characters within the provider window and check both ends reach drafting.
  Observe stage updates and Escape cancellation without published files. Confirm
  `/reload` retains a valid targeted grant after a confirmed Refine contract edit
  but never restores a previously stale grant.

## /roadmap [name]

Open the interactive terminal browser for a workstream, e.g. `/roadmap snex`.
Without a name it starts at the bound project, or all projects when unbound.
It takes no ownership lock, writes no files and makes no model requests. Reopen
for a fresh plan snapshot. The `reference/` folder is reserved for supporting material.

- Up/Down and Page Up/Down move. Enter toggles a project or opens a milestone.
  Right expands or descends. Left collapses or goes to the parent. Esc returns
  from details or closes the tree. Scroll longer details with the same keys.
- Counts are completed/total milestones declared in that plan, not recursive
  totals. `!` flags a diagnostic. Open the row for the full explanation.
- Example `PLAN.md` entries (one indented line per field):

```markdown
- [ ] D0 - Execution proof
  Proxy: true
- [ ] R - Review
  Requires: #D0
  See: #D0
  Interview: pending
  Status: deferred
```

`Proxy: true` follows a single non-proxy implementation milestone. Leave the proxy
unchecked without Interview or Status. Local `Requires` gates completion and `See`
is informational. Store cross-project edges once in `dependencies.json`, e.g.:

```json
{
  "version": 1,
  "relations": [
    {"type":"delegates","from":"snex#D0","to":"deployment#D0"},
    {"type":"requires","from":"snex#R","to":"metadata#C4"},
    {"type":"extends","from":"optimizer","to":"snex","after":"D0","before":"R"},
    {"type":"related","from":"deployment","to":"metadata"}
  ]
}
```

In Plan or Meta, describe the blocker directly, for example: "Block alpha#emit
until beta#types is accepted. Record why the lowering pass needs resolved types."
The assistant can inspect projects and proposals with `project_dependencies`, then
preview additions, removals or replacements in one confirmation. Only relationships
touching the attached project can change. Optional `description` holds Markdown
shared by both endpoints in the roadmap and pickup. Existing `reason` remains valid.
No other plan is edited. `/sync` and Meta publication remain available.

If no owner exists, ask for a minimal proposal (name and one North Star sentence).
A `requires` edge can target `proposal:Name.md` directly without a local proxy.
On promotion choose the actual provider milestone for each blocker. A `related`
link is informational. Ask what is next or what to preserve before leaving;
these are suggestions, not automatic session switches or maintenance commands.

M12 maintainer checks in disposable projects:

1. In Plan and Meta inspect both endpoints, preview a blocker with multiline
   context, cancel, then confirm. Check cancellation writes nothing and a later
   sync does not replay the request. Check both plans remain unchanged.
2. Verify context in both roadmap views and fresh pickups. Try changing and
   removing the relationship, a cycle, and a concurrent graph edit during preview.
3. Create a minimal blocking proposal, edit its text and promote it. Check the
   selected provider blocks until accepted, a loose link never blocks, and next-step
   advice identifies the newly available consumer without granting permission.
4. Compare wrap-up advice before and after saving a finding. Expect no reminder
   for saved work and no separate sync suggestion if handoff is needed.
Only the declaring project can add a proxy marker. Graph publication uses a short
shared lock and checks for concurrent edits. Reverse views are derived. Optional
windows run from acceptance to acceptance and warn on recorded implementation
start or local authorization of the later milestone. They never gate the host.
Use `/roadmap --graph` to expand peer projects and see incoming and outgoing arrows.
Right expands a proxy inline. Enter opens details; Tab reaches Relationships.
Missing hard targets and cycles prevent resolution. Duplicate IDs invalidate that
plan. Select a milestone to load its owner's `## ID - Title` section from FUTURE.md
or, when complete, HISTORY.md. The next level-one or level-two heading ends it.

## Interviews (early trial)

- `/interview` resumes the active unfinished interview or a single unfinished
  milestone. Otherwise it opens a picker. `/interview M3` targets an ID directly.
  Use the owning project for delegated work. Blocked milestones allow planning.
- In the TUI a new questionnaire opens automatically. Tab/Shift+Tab change
  questions, Up/Down move, Space toggles a choice or opens Custom / comment.
  Enter finishes editing text. Space on Defer postpones a question instead of
  submitting its selections. Tab markers: `-` unanswered, `x` answered, `D` deferred.
  PgUp/PgDn scroll long questions. New decision briefs explain the problem,
  show an example and describe the practical consequences of each option.
  Press R to reveal or hide advice and its reasoning without selecting anything.
- In a milestone questionnaire, D saves the draft and opens discussion of the
  current tab. Ask follow-ups in chat, then use `/interview` to return to the
  same tab. Chat does not submit answers. Use `/interview-pause` to exit.
  Check that other tabs retain their selections and unsubmitted comments.
- Enter outside the text field submits all answers together, or takes you to the
  first unanswered question. Expect another round or review. Escape saves and
  minimizes to normal chat. `/interview` reopens the cached draft locally.
- Drafts autosave after 400ms idle under `.pi/hise-state/`, alongside local
  ownership locks and HANDOFF.md. FUTURE.md retains open prompts, decisions,
  deferred issues and review. PLAN.md records review, not authorization.
  A changed snapshot invalidates local draft resumption.
  Ordinary chat remains the fallback for older single questions and non-TUI UI.
- After Escape, `/research [instructions]` permits read and search tools for
  the selected tab, not shell commands, delegation or edits. The questionnaire
  reopens with a research excerpt. `/defer` marks that tab and moves to the next.
- `/review` submits the current draft early, deferring unanswered questions.
  It is optional. Give answers, change scope or request review directly in Plan chat.
  The assistant can inspect an open milestone, save the review and retire multiple
  questions together when your answers or scope change settle them. Other questions
  stay open. Unsubmitted questionnaire choices are not treated as chat decisions.
  Review is not approval. A completed review saves a local scope record.
- `/interview-pause` returns to ordinary chat without losing saved progress.
  After reload or tree navigation name the milestone in chat or resume its tabs with `/interview`. Project
  documents are shared across branches, not rewound by session navigation.

For a single numbered chat post instead of tabs, use `/interview M12 informal`
with an open milestone ID. Options use letters; recommendations appear inline.
Reply with e.g. `1A, 2B, 3 - explain again, 4 - defer`. The assistant interprets
free text and saves clear answers. The tracker shows `[x]` answered, `[ ]` open,
`[-]` deferred. Ask "what questions remain?" for the unresolved list with original
numbers. Deferred items still prevent approval. `/interview-pause` leaves the chat
interview; `/interview M12` resumes the local draft if the plans still match.
Check partial replies, a clarification, a recap, pause/resume and completion without
opening the tabbed form. A completed round returns to the normal review gate.

New questions, research and reviews use normal model turns. Reshowing a saved
question or review is local. Inspect the saved decisions, especially after short
or contradictory answers. An interrupted turn may have already saved its step.

## Implementation gate (early trial)

In Plan mode, speak normally. The model interprets the current interactive
request and calls `project_action` instead of matching an implementation phrase.
A clear request for one reviewed milestone can start work directly. Ambiguous
scope and batches get a confirmation. `/approve [IDs]` remains available; ranges
follow PLAN order and a wildcard selects explicit dotted IDs.

Sign-off on the current delivered milestone can check it off, archive its scope
and show remaining work without another prompt. This is a targeted sync, not a
full `/sync`. Questions, pauses and qualified feedback are not sign-off. The
model judges intent; the extension checks session, scope and eligibility. It asks
before reopening or accepting outside the single active delivery. Batch acceptance
uses one confirmation listing all selected milestones in plan order. For example,
"Accept M1-M9" archives the nine scopes together; an ineligible target stops
publication of the whole batch. Each scope can be reopened individually. Reopening
restores archived work without granting implementation. Transition suggestions
are read-only and do not switch projects.

- Selection skips completed, implemented and retired work. Each remaining item
  needs a completed interview, matching local review and satisfied Requires.
  A prerequisite awaiting acceptance blocks the batch; split it at that point.
- Fresh checkouts, migrated projects and pre-gate reviews may have no receipt.
  The assistant can refresh the review from confirmed scope in Plan chat without
  restoring an old implementation grant.
  A Markdown checkbox or handoff cannot import a grant. Local records live under
  `~/.pi/hise-authorization/`. A changed milestone scope, dependency or SPEC
  invalidates the match. Exception: confirming a Refine contract preview with
  `/plan` carries forward existing valid grants for the named active targets
  after publication if their milestone scopes and prerequisites still match.
  All contract targets must qualify. Other grants, stale records, Meta edits,
  external edits and interrupted sync recovery receive no automatic refresh.
  New reviews record diagnostic hashes to identify which input changed.
- The active batch is restored on the same session branch after revalidation.
  `/pickup` reports valid records but does not activate a batch or start work.
  Use a direct implementation request to resume. Keep changes in the reviewed
  scope; conflicts and major architectural changes require maintainer input.
- Attached projects start in `[Plan mode]`. Modes are command-only. Session
  changes, tree navigation and reload reset implementation permissions to Plan
  mode. Task lists are available in all modes.
- `/free` allows implementation, terminal and model shell, and synchronous Agent
  calls without milestone approval. `/plan` returns immediately without syncing.
- `/meta [topic]` opens a read-only discussion of the project plan. Use ordinary
  chat, or explicitly run `/interview` to summarize agreements and clarify open
  questions without a milestone interview, saved draft or authorization. The
  discussion boundary survives reload on the same branch.
- `/plan` previews agreed Meta edits to the owned project's PLAN.md, FUTURE.md,
  SPEC.md and append-only HISTORY.md. Up/Down selects an edit; PgUp/PgDn scrolls
  its diff. Y applies and syncs the whole proposal, N discards it, and Escape
  continues the discussion. No proposal means no prompt. A failed sync retains
  the discussion for retry with `/plan`. Earlier unsynced work stays separate.
- `/refine [feedback]` starts a feedback loop with the same implementation access.
  For example, `/refine Make the recommendations bold`. Clear feedback starts a
  turn directly. For ambiguous feedback the model can ask a short questionnaire;
  Escape cancels it without saving an interview draft. Keep testing and sending
  feedback in chat. Repeating `/refine` does not reset the boundary.
- `/plan` finishes a refinement with a scoped sync. It uses discussion, answers
  and successful edit paths since `/refine`, not earlier unsynced work. It infers
  local targets, records outstanding implications in FUTURE.md and previews
  contract additions to SPEC.md for confirmation. Routine fixes instead get a
  concise HISTORY.md entry. It never changes milestone status or approval.
  Retry `/plan` after cancellation or failure. After reload, use `/refine` to
  resume or `/plan` to finish. Finish before `/free` or a full `/sync`.
- In Plan mode, direct model edits before authorization are limited to the owning PLAN.md and
  FUTURE.md outside interviews. Active work also permits ordinary repository
  files outside protected storage and top-level dot directories, and terminal `!` commands.
  During interactive Plan turns, blocked model shell, foreground Agent and otherwise
  eligible edits without an active grant prompt with the tool and arguments.
  Deny (default) or Escape stops the call. Allow once runs that call immediately,
  without granting milestone approval. Repeat the same call to verify it asks again.
  Check that Meta, interviews, protected paths and detached agents stay blocked.
  `/bypass` requires local confirmation; it adds
  implementation, shell and synchronous Agent access for one interactive request.
  Steering, cancellation, retries and session changes can end it early. Detached
  work and unknown tools are denied. Repository rules always apply.
- This is a workflow guard for managed Pi hooks, not an OS sandbox. It trusts
  the local account and installed extensions. It cannot police independent
  clients, arbitrary shell effects or semantic scope inside permitted files.

## Implementation staging

After each completed milestone the implementing assistant calls `project_action`
with `action: deliver` and that milestone ID, before starting another slice. This
is not acceptance. It requires a live approved batch started with this version.
Refinement edits accumulate until `/plan`. Related sync and acceptance publications
stage their document deltas. Meta, ordinary chat, Free mode and bypass edits do
not provide implementation evidence. No commit, push or automatic unstaging.

The extension records the pre-edit text and index blob ID in local session entries
for successful managed edit/write calls. It checks the requested result, intervening
edits, index state and working file before applying a cached-only patch. It skips
ambiguous contexts, pre-existing untracked files, binary/large files, unsupported
paths and content conversions. Shell and delegated changes need manual staging.
Inspect warnings, including mixed planning syncs, before committing. The report
shows this checkpoint, the previous staged summary, the resulting total and a
copyable subject for the full staged set. A staging failure does not undo work.

Maintainer checks (disposable repository, not the live checkout):

1. Stage an unrelated change. Leave an unstaged edit near the top of a tracked
   file. Deliver a milestone editing a distinct section and creating a new file.
   Verify the initial staged work remains and the unrelated edit is still unstaged.
2. Deliver a second milestone touching the same file. Check both slices accumulate,
   including the new file, and the suggestion accounts for prior staged work.
3. Repeat with overlapping changes, a concurrent edit and an index change between
   edit and delivery. Verify warnings and no staging of ambiguous content.
4. Refine across turns and reload. Check no staging until `/plan`; check related
   sync and acceptance changes without including unrelated planning. Confirm no
   working files, HEAD or remotes were changed by the staging operation.

## Sync and pickup (early trial)

`/sync` reconciles recent visible discussion with the owning documents using a
separate tool-free request. It uses up to 64K characters of recent user/assistant
text or the latest summary, not raw tool logs. It includes PLAN, FUTURE, SPEC
and up to 16K characters of recent history. Check the preview: model judgments
are not independent verification. Routine notes apply directly. Status changes,
archives, intake and external follow-ups require confirmation. Acceptance also
requires a user source. `/sync --cancel` aborts pending drafting; timeout 90s.
A same-branch cursor skips repeat requests without new discussion. A new branch
or summary can require reconciliation again.

Interrupted publication leaves a recovery file in `~/.pi/hise-sync/`. Run `/sync`
again to finish. If a document differs from both recorded versions, inspect the
reported journal and reconcile manually. Do not delete the journal blindly.
Project files are replaced individually, not in a filesystem-wide transaction.

`/pickup name` restores local context without a model request. In a nonempty
session, confirm the switch to a fresh session. The old project must be released
before another session can own it. Missing, older unstamped and mismatched
handoffs are skipped. The document stamp checks freshness, not authenticity.
Review the local focus, blockers, omitted sections and approval status before
continuing. The 5-10K target is estimated from characters, not a token guarantee.
Use `/interview ID` to resume a draft. History is loaded only on demand.

## Automatic compression (early trial)

At ordinary turn boundaries, including after tool results, the extension checks
Pi's usage estimate for the active model. At 80% or higher it uses the same
planner as `/compress`, with no project requirement, prompt or extra request.
It skips unknown usage and conflicting context proposals. Native compaction and
overflow recovery remain active and can run first, especially with a low native
threshold or a large new prompt.

To limit cache churn, automatic edits must save at least 1% of the window.
After a check, wait for another 3% of window growth from the estimated post-edit
usage (or unchanged usage if skipped) before retrying. The cooldown is in memory;
reload may retry. The frozen boundary persists. A notification confirms the
checkpoint and reports estimates, not measured provider savings. At 85% or more
remaining usage, expect a warning. Manual commands bypass the cooldown.

## Historical recall

`recall` is a model tool, not a slash command. Ask for the historical output
or edit/write arguments referenced by an archive marker. It reads raw session
history on the active branch, including committed archives before a same-branch
handoff. It does not rerun tools, read current files or undo compression. IDs
without a matching committed archive, or with multiple context edits, fail closed.

Each call returns up to 8192 UTF-16 code units plus a header. Supply `entryId`
and use the returned `nextOffset` as `offset` for another page. Multiple text
blocks and archived calls are JSON arrays. Only archived calls from a parallel
batch are included. Recalled pages consume context like other tool output.

## Manual context maintenance (early trial)

Use `/reload` at idle after installing the changes. Do not queue more work during
maintenance. The operations use the current session, not a separate summarizer.

- `/compress-status` estimates savings locally. No model request or changes.
- `/compress` needs no project. If worthwhile and there is enough headroom it
  requests a single OK reply. The prompt is hidden; the reply may still appear.
  Pi and the provider may retry. The extension requests no continuation. At turn
  end it replaces eligible old successful tool output and edit/write payloads
  with references. It omits the maintenance exchange from future context, but
  keeps original session entries. The protected tail is approximately 30K tokens.
  The checkpoint freezes older entries up to the last eligible complete group.
  Branches inherit checkpoints on their path; native compaction starts a new epoch.
- `/handoff --no-sync` requires an owned project, not just a display name.
  It uses a normal generation turn, writes only HANDOFF.md, then requests a
  same-session reset to the saved summary. Review the note after the reset.
  Plain `/handoff` preflights the session, runs `/sync` first and only then
  starts the continuation turn. A later handoff failure does not undo sync.

These are alternatives. If you want a handoff, prefer it before pruning to give
Pi a chance to reuse the existing cache. Cache hits and response times are not
guaranteed. The commands require known usage and 2K / 8K tokens of headroom
respectively. Deadlines are best-effort (30s / 90s). Only threshold compaction
is suppressed during the maintenance operation; overflow recovery remains active.
Session persistence and file replacement are not a single transaction. If a
handoff is interrupted during publication, inspect HANDOFF.md and any hidden
`.handoff-*.previous` backup before retrying. Original messages remain in Pi.

## Maintainer smoke checks

Use disposable names. Drafting from discussion and maintenance turns use model requests.

1. In a fresh session run `/project m1-smoke`. Confirm two templates, no model
   request and no follow-up. Change the display name and redisplay `/project`.
2. In a second session try the same project (must refuse), then create
   `m1-smoke-peer` independently. Reject `m1-smoke/child`.
3. Close the owner and reopen the project. Verify unrelated Markdown, checkboxes
   and manually edited notes are unchanged, including across reload and resume.
4. Check traversal, absolute paths, symlink components, incomplete projects and
   duplicate milestone IDs are rejected without overwriting documents.
5. After a planning conversation, create a new project. Review the roadmap,
   acceptance criteria and optional contracts. Check that the command stops,
   shows no approved milestones and does not create source files.
6. Run `/roadmap pi-hise-dev-extension`. Check M0 opens HISTORY, M1 opens FUTURE
   without M10, and Esc returns to the selected row. Resize and scroll both views.
7. Try the four graph relations above in disposable projects. Check exact X vs X2,
   reverse arrows, direct proxy completion, optional window boundaries, missing
   bindings, proxy chains, mixed cycles and isolated errors. Change a hard link
   from the other active session; check stale approval before the next write.
   Verify status-only changes recheck readiness, not scope. Try simultaneous
   previews and confirm stale proposals cannot overwrite newer graph changes.
8. Preview an idle disposable long session. Compare `/compress` with the preview,
   then check a second preview skips the frozen prefix, including after reload.
   Verify the latest exchange and errors remain and subsequent tool calls work.
9. Try `/handoff --no-sync` first unbound, then in a disposable named project.
   Verify only HANDOFF.md changes, the retained summary matches, and the next
   request sees the new context. Check cancellation and disk failure preserve
   the old conversation. These two maintenance checks can use model requests.
10. Cross 80% with old successful tool output and a large recent tool result.
    Check for one automatic checkpoint, no OK prompt or extra provider turn,
    and a frozen prefix in `/compress-status`. Compare the next provider usage.
11. Repeat with mostly protected or ineligible history. Check for no edits,
    no repeated warning on short turns above 85%, and normal native recovery.
    Switch models and branch before the attempt to check independent thresholds
    and cooldowns. Unknown usage should leave history unchanged.
12. After `/reload`, ask for a compressed read by entry ID after changing the
    file. Verify historical text, not the current file, and page a long result
    using `nextOffset`. Check a parallel edit/write archive excludes unrelated
    calls. Try an uncompressed ID and a branch before the checkpoint; both
    should fail. Return to the original branch and confirm recall works again.
13. In a disposable project select a blocked milestone. Try single and multiple
    selections, a custom-only answer, a comment and Defer. Resize, then Escape,
    `/reload` and `/interview`. Verify the tab and answers return with no request.
    Escape and `/research` one tab. Verify findings and unchanged draft answers.
14. Submit a round. Check one batch, follow-up on contradictions, and automatic
    opening. Try early `/review`. Check unresolved items remain visible.
    After review ask "what now?" and verify a normal chat reply without a new
    interview tool call or document write. Resolve an item in ordinary Plan chat. Drop several questions by explicitly removing their feature from scope; check unrelated issues still block approval.
    Verify no approval, implementation or unrelated changes.
    Edit the plan externally during an interview and verify stale saves fail.
15. In a disposable project try an unreviewed batch, forged Markdown approval,
    blocked dependency, then two reviewed IDs. Exercise direct implementation
    and `/approve`. Try natural assent to one reviewed milestone and verify
    ambiguous starts prompt. After delivery, ask a technical question, then
    sign off and ask what's next. Check only that milestone moves to history,
    unrelated work remains available to /sync and reopening requires confirmation.
    Test `/free`, `/plan`, task lists and Free mode across turns.
    Verify Tab never switches modes and `/free` to `/plan` makes no model call.
    Check bare and inline `/refine`, clarification, Escape and repeated feedback.
    Try `/plan` with a routine fix, then a contract change. Cancel and retry.
    Check history deduplication and that full sync still sees pre-refinement work.
    Try `/meta` with a proposed reorder, `/interview`, then `/plan`. Check all
    three preview choices, read-only enforcement with active approvals, empty
    discussions, dependency cycles, reload and retry after concurrent edits.
    Check shell, delegation, indirect writes, bypass expiry,
    cancellation, reload, fork and loss of ownership. Change a requirement and
    verify writes stop; test routine progress separately. Check an unbound session.
16. Run `/sync` twice. Verify no second document change, correct evidence and
    no checkbox from implementation alone. Try cancellation, concurrent edits,
    interrupted publication, retired milestones and unrelated sibling references.
17. Try `/handoff` after sync cancellation and after successful publication.
    Verify previous summary recovery on failure and unchanged approval scope.
18. Run `/pickup name` in empty and nonempty sessions. Cancel the switch first.
    Check missing/stale handoffs, saved tabs, proxy and dependency status,
    no sibling history, no provider request and locked unapproved work.
