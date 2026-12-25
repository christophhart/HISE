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

## /project

In an idle, unbound session run `/project-setup` to preview and initialize both
`hise-dev.json` and the dependency graph. Supply two relative paths to override
the defaults, or create this config manually and run `/project-setup` without
arguments (use JSON for paths with spaces):

```json
{
  "projectRoot": "guidelines/projects",
  "proposalRoot": "guidelines/proposals"
}
```

Track this file, the project documents, reference material and
`<projectRoot>/dependencies.json`. Keep `.pi/` ignored. Setup itself performs no
Git operations. The two directories must be separate, inside the repository and
without symlinks. No local override or implicit legacy fallback is used.
Setup reuses existing files and creates an empty graph only in a new or empty
project directory. If the directory contains data but no graph, setup warns you
to restore the missing graph instead. Rerunning setup never overwrites either file.

After brainstorming, run `/project snex-deployment`. Names are flat and use
lowercase ASCII letters or numbers with internal hyphens or underscores. Use one
project per session. The command displays a roadmap, then stops.

- A new project gets `<projectRoot>/<name>/PLAN.md` and `FUTURE.md`. `SPEC.md` is
  created for durable requirements, separating established and proposed rules.
  `HISTORY.md` is optional and records source-reported evidence.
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
  zero. IDs must be unique. Historical completion requires an explicit quote in
  untruncated user text or a `/readanddump` snapshot. Supported forms include
  `D1 complete.`, `- [x] D1 - Title` and `All seven phases complete.` with
  matching numbered phase entries. Unconfirmed claims remain unchecked.
  Completed, abandoned and superseded details go to HISTORY; only completion gets
  a check. Implemented work awaiting verification remains open.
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

### Moving existing projects

Finish recovery and close attached sessions. Manually copy only the projects
needed from `.pi/projects/` to the configured project root. Include PLAN, FUTURE,
SPEC, HISTORY and `reference/` where present. Leave handoffs, locks and drafts
behind. Remove embedded questionnaire drafts from the copies, retaining open
questions. Copy the relevant `dependencies.json` relationships. Resolve missing
endpoints and check relative links before removing any obsolete originals.

## Project purpose and proposals

New projects preview a one-sentence North Star separately before saving. For an
existing project use `/north-star` to draft one or `/north-star <sentence>` to
supply wording. Revisions require an explicit request and confirmation. Scope
advice should flag drift and significantly simpler alternatives, not block work.

- `/propose [focus]` drafts from a project or ordinary conversation. Check the
  filename and full text before confirming. Existing files are never overwritten.
  Handwritten Markdown files in the configured proposals folder work too.
- `/cleanup` checks proposals, unlinked ideas, graph errors and possible connections
  from names and Markdown links. Mentions and `related` links are informational.
- Use `/project snob-plugin --from SNOB plugin.md` in a fresh session to preview
  the proposal and draft from it alone. Choose the actual destination milestone
  for each proxy. Confirm the plan, links and move together. Promotion preserves
  the original text under a read-only notice in `<project>/PROPOSAL.md` and removes
  the backlog file. `/cleanup` reports missing proposal links in project documents
  and proposals without rewriting them.
- `PROPOSAL.md` is historical evidence, not a living specification. Its notice
  records the old path for interpreting original relative links. Keep it out of
  sync and refinement edits. At completion, compare it with HISTORY.md to see
  how the implementation and rationale changed. No retrospective is automatic.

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
- Select a milestone to load its owner's `## ID - Title` section from FUTURE.md
  or, when complete, HISTORY.md. The next level-one or level-two heading ends it.
- Use `/roadmap --graph` to expand peer projects and see incoming and outgoing
  arrows. Right expands a proxy inline. Enter opens details; Tab reaches Relationships.

Example `PLAN.md` entries (one indented line per field):

```markdown
- [ ] D0 - Execution proof
  Proxy: true
- [ ] R - Review
  Requires: #D0
  See: #D0
```

`Proxy: true` follows a single non-proxy implementation milestone. Leave the proxy
unchecked without Interview or Status. `Requires` identifies a prerequisite for
planning; `See` is a reference. Dependencies are advisory. Use them to identify
outstanding work and decide what to do next. Store cross-project edges once in
`dependencies.json`, e.g.:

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

Describe a dependency directly, for example: "Record that alpha#emit needs
beta#types because the lowering pass needs resolved types." The assistant can
inspect projects and proposals with `project_dependencies`, then preview additions,
removals or replacements in one confirmation. Only relationships touching the
attached project can change. Optional `description` holds Markdown shared by both
endpoints in the roadmap and pickup. Existing `reason` remains valid. No other
plan is edited. Only the declaring project can add a proxy marker. Reverse views
are derived. Optional `after` and `before` fields describe a suggested window.
Graph publication validates relationships, uses a short shared lock and checks
for concurrent edits. Resolve missing targets, duplicate IDs and cycles before
publishing changes.

If no owner exists, ask for a minimal proposal (name and one North Star sentence).
A `requires` edge can target `proposal:Name.md` directly without a local proxy.
On promotion choose the actual provider milestone for each dependency. Ask what
is next or what to preserve before leaving; these are suggestions, not automatic
session switches or maintenance commands.

## Optional interviews

Use an interview to clarify a milestone and summarize decisions, acceptance
checks and unresolved questions. You can also discuss the work directly in chat.

- `/interview` resumes the active unfinished interview or a single unfinished
  milestone. Otherwise it opens a picker. `/interview M3` targets an ID directly.
  Use the owning project for delegated work.
- In the TUI a new questionnaire opens automatically. Tab/Shift+Tab change
  questions, Up/Down move, Space toggles a choice or opens Custom / comment.
  Enter finishes editing text. Space on Defer postpones a question instead of
  submitting its selections. Tab markers: `-` unanswered, `x` answered, `D` deferred.
  PgUp/PgDn scroll long questions. Decision briefs explain the problem,
  show an example and describe the practical consequences of each option.
  Press R to reveal or hide advice and its reasoning without selecting anything.
- In a milestone questionnaire, D saves the draft and opens discussion of the
  current tab. Ask follow-ups in chat, then use `/interview` to return to the
  same tab. Chat does not submit unconfirmed questionnaire selections.
- Enter outside the text field submits all answers together, or takes you to the
  first unanswered question. Expect another round or a summary. Escape saves and
  minimizes to normal chat. `/interview` reopens the cached draft locally.
- Drafts autosave after 400ms idle under `.pi/hise-state/`, alongside local
  ownership locks and HANDOFF.md. FUTURE.md retains open prompts, decisions,
  deferred issues and the summary. A changed snapshot invalidates local draft
  resumption.
- After Escape, `/research [instructions]` investigates the selected tab and
  reopens the questionnaire with a research excerpt.
- `/interview-pause` returns to ordinary chat without losing saved progress.
  After reload or tree navigation resume the tabs with `/interview`. Project
  documents are shared across branches, not rewound by session navigation.

For a single numbered chat post instead of tabs, use `/interview M12 informal`
with an open milestone ID. Options use letters; recommendations appear inline.
Reply with e.g. `1A, 2B, 3 - explain again, 4 - defer`. The assistant interprets
free text and saves clear answers. The tracker shows `[x]` answered, `[ ]` open,
`[-]` deferred. Ask "what questions remain?" for the unresolved list with original
numbers. `/interview-pause` leaves the chat interview; `/interview M12` resumes
the local draft if the plans still match.

New questions, research and summaries use normal model turns. Inspect the saved
decisions, especially after short or contradictory answers. An interrupted turn
may have already saved its step.

## Milestone tracking and refinement

The assistant uses `project_action` to inspect and record progress:

- `start` optionally tracks the milestone or batch you are working on. You can
  work without starting a tracker or completing an interview.
- `deliver` records a checkpoint for a milestone. Delivery leaves the milestone
  open for verification and further feedback.
- `accept` marks work complete and archives its scope in HISTORY.md only when
  you instruct the assistant to accept it. Questions and corrections do not count
  as sign-off. Ask explicitly to accept a batch, for example "Accept M1-M9".
- `reopen` restores archived work at your request. Suggestions about the next
  milestone do not switch projects.

`/refine [feedback]` opens a scope for project document updates. For example,
`/refine Make the recommendations bold` starts with inline feedback. Continue in
chat. Repeating `/refine` does not reset the beginning of the discussion.

Use `/sync` to finish the refinement and reconcile earlier unsynced work.
The refinement pass uses only discussion, answers and successful edit paths
since `/refine`. The broader sync skips that discussion to avoid duplicates.
Check the inferred targets, outstanding implications in FUTURE.md and proposed
contract additions to SPEC.md. Routine fixes get a concise HISTORY.md entry.
Confirm proposed contract changes before publication. Retry `/sync` after
cancellation or failure.

## Implementation staging

Delivery checkpoints stage attributable changes. Confirming a sync stages the
whole published document delta, including SPEC.md, follow-ups and graph edits.
Refinement and acceptance checkpoints also stage attributable changes. There
is no commit, push or automatic unstaging.

The extension records the pre-edit text and index blob ID in local session entries
for successful managed edit/write calls. Unfinished implementation evidence is
also mirrored under the private project runtime directory until checkpointed.
Treat that directory as sensitive. It checks the requested result, intervening
edits, index state and working file before applying a cached-only patch. It skips
ambiguous contexts, pre-existing untracked files, binary/large files, unsupported
paths and content conversions. Shell and delegated changes need manual staging.
Inspect any skipped or ambiguous hunks before committing. The report
shows this checkpoint, the previous staged summary, the resulting total and a
copyable subject for the full staged set. A staging failure does not undo work.

## Cleanup

`/cleanup` runs a structural scan and starts a read-only audit in chat, without
an upfront menu. With a project open the assistant compares PLAN, FUTURE,
HISTORY and SPEC with recent decisions and implementation evidence. Without
an attached project it checks only graph and proposal links.

Expect material inconsistencies first, then bookkeeping and useful optional
links. Incidental mentions need no action. Delivery is not acceptance.
Reply in chat with the corrections you want, for example "Apply 2 and 3,
leave the dependency alone." The assistant batches agreed structural repairs
with `apply_cleanup` and uses normal project tools for other agreed changes.
The report is session-local; if the documents or graph change, regenerate it
before applying structural repairs. Cleanup does not advance the `/sync` cursor.
`/pickup` flags likely drift without requiring a cleanup.

## Sync and pickup

`/sync` reconciles recent visible discussion and pending refinements with the
owning documents using a separate tool-free request. It uses up to 64K characters
of recent user/assistant text or the latest summary, not raw tool logs. It includes
PLAN, FUTURE, SPEC and up to 16K characters of recent history. Check the preview:
model judgments are not independent verification. Routine notes apply directly.
Status changes, archives, intake and external follow-ups require confirmation.
Ordinary `/sync` can also create or update SPEC.md without a `/refine` bookmark.
Standing requirements need a supporting user message and appear in the preview
with their source. Confirmed changes append superseding rules under Contract
updates, including project-wide decisions and changes to archived milestones.
They do not reopen or accept milestones. Acceptance also requires a user source. Publication validates the proposed
changes against the current documents. `/sync --cancel` aborts pending drafting;
timeout 90s. A same-branch cursor skips repeat requests without new discussion.
A new branch or summary can require reconciliation again.

Interrupted publication leaves a recovery file in `~/.pi/hise-sync/`. Run `/sync`
again to finish. If a document differs from both recorded versions, inspect the
reported journal and reconcile manually. Do not delete the journal blindly.
Project files are replaced individually, not in a filesystem-wide transaction.

`/pickup name` restores local context without a model request. In a nonempty
session, confirm the switch to a fresh session. The old project must be released
before another session can own it. Missing, older unstamped and mismatched
handoffs are skipped. The document stamp checks freshness, not authenticity.
Review the local focus, dependencies and omitted sections before continuing.
The 5-10K target is estimated from characters, not a token guarantee.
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

## Context maintenance smoke checks

Use disposable sessions. Maintenance turns can use model requests.

1. Preview an idle disposable long session. Compare `/compress` with the preview,
   then check a second preview skips the frozen prefix, including after reload.
   Verify the latest exchange and errors remain and subsequent tool calls work.
2. Try `/handoff --no-sync` first unbound, then in a disposable named project.
   Verify only HANDOFF.md changes, the retained summary matches, and the next
   request sees the new context. Check cancellation and disk failure preserve
   the old conversation.
3. Cross 80% with old successful tool output and a large recent tool result.
   Check for one automatic checkpoint, no OK prompt or extra provider turn,
   and a frozen prefix in `/compress-status`. Compare the next provider usage.
4. Repeat with mostly protected or ineligible history. Check for no edits,
   no repeated warning on short turns above 85%, and normal native recovery.
   Switch models and branch before the attempt to check independent thresholds
   and cooldowns. Unknown usage should leave history unchanged.
5. After `/reload`, ask for a compressed read by entry ID after changing the
   file. Verify historical text, not the current file, and page a long result
   using `nextOffset`. Check a parallel edit/write archive excludes unrelated
   calls. Try an uncompressed ID and a branch before the checkpoint; both
   should fail. Return to the original branch and confirm recall works again.
