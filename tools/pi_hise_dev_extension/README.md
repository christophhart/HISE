# HISE development extension

Open Pi-Bolt from the trusted HISE repository root. `.pi/extensions/hise-dev.ts`
loads `index.ts` automatically. Use `/reload` in an existing session. No package
installation, HISE build or separate TypeScript compilation is required.

## /dashboard - optional local project viewer

The viewer is a separate Node.js application, not a dependency of the Pi extension.
Use Node 22.13+ and npm. From the HISE repository root:

```sh
cd tools/pi_hise_dev_extension/dashboard
npm ci
npm run build
npm run dashboard
```

Run `npm run dashboard -- --root "D:/Development/OtherProject"` to open a different
repository. Add `--no-open` to print the URL without launching a browser. Rebuild
when the client changes. After setup, `/reload` in Pi registers `/dashboard`.
It opens the HISE root without requiring an attached project. Both launchers
reuse a running dashboard on 127.0.0.1:41873. Stop the standalone server with
Ctrl+C. A server started by Pi exits after 30 minutes without dashboard requests.

Use only on a trusted local machine with trusted repositories. The server is
loopback-only, not a multi-user access boundary. Do not expose or proxy the port.
Enter an absolute local folder containing hise-dev.json and press Open. Recent
paths are stored in browser local storage. No HISE binary, Pi session or model
is needed. No project locks are acquired or project files written.

- Click a node to inspect it. Double-click a project for its milestone graph.
  Prerequisites and implementation owners appear to the left of consumers.
  Enable informational links for related projects, extensions and documents.
- The sidebar filters projects. Project counts include delegated outcomes;
  repository counts exclude proxies. Built means implemented, not accepted.
- Search scans accessible Markdown, including proposals, linked Markdown and
  local handoffs. Handoffs are continuation notes, not project authority.
  Expand the inspector for longer documents. Copy /pickup does not run it.
- The browser checks for changes every three seconds. On refresh failure the
  previous snapshot stays visible with a warning until the repository recovers.

### Manual dashboard checks

Compare the SNEX graph against the project documents, including a delegated milestone
and a blocked consumer. Check the inspector, full-text search, progress totals
and the return to project view. Open another configured root, then an invalid
one. Verify that only the selected repository's documents appear. Change a
plan externally and check refresh. Launch `/dashboard` while the standalone
server is running and confirm reuse. Check that viewing an unused project does
not initialize its private state or change any managed files.

## Implementation notifications

After `/reload`, run `/notify test` and switch terminal tabs within five seconds.
Pi writes a bell directly to the originating terminal. Zed marks the tab with a
blue dot until keyboard input. This also works over SSH when the terminal forwards
BEL. No automatic tab switching or desktop notification relay is required.

On Windows a banner should also appear under Windows PowerShell, whose registered identity the
extension uses. It requests the Windows mail chime. Click the banner or the
**Focus Zed** button to focus the existing Zed window. The helper
looks for the parent Zed process and matches the working folder against window
titles. It does not open a folder, launch Zed or select a terminal tab. Ambiguous
windows are skipped. A hidden PowerShell process listens for a click for up to
two minutes; older notifications cannot focus the window. Windows may flash the
taskbar instead of granting focus. If a banner is missing, check the Windows
notification and banner settings for PowerShell and Do not disturb.

At final settlement, a successful `project_action deliver` produces one toast
regardless of duration. It shows the project, milestone IDs, computer and the
explicit delivery note or first milestone title. Multiple deliveries in one run
use the last checkpoint. A delivery takes precedence over the fallback below.

Without a delivery, a normally completed terminal run lasting at least 60 seconds
also notifies if `edit` or `write` succeeded on a recognized source file. This
includes untracked work outside a project. It shows the project or working folder,
first source filename and count of additional files. Shell edits, documentation
alone, errors and cancelled runs do not trigger this fallback. Notifications are
advisory, not evidence of testing or acceptance. Content can appear on the lock
screen. Remote forwarding is opt-in. Nothing starts at login.

### Remote macOS to Windows notifications

Use the updated extension on each Mac. One manually started Windows receiver
handles all Macs. No npm install is needed. Use Node 22.18+ or 24.3+ on Windows.

1. From the repository root in a Windows PowerShell terminal, run:

   ```powershell
   just notify
   ```

   Leave this terminal running. Ctrl+C stops it. First start creates a private
   binary key in `$HOME\.pi\hise-notify.key`, not in the repository.
2. Once per trusted Mac, copy that file to `~/.pi/hise-notify.key` on the Mac.
   For example, from a second Windows PowerShell terminal (replace MINI with
   the SSH destination for your account):

   ```powershell
   ssh MINI 'umask 077; mkdir -p ~/.pi; touch ~/.pi/hise-notify.key; chmod 600 ~/.pi/hise-notify.key'
   scp "$HOME\.pi\hise-notify.key" MINI:.pi/hise-notify.key
   ```

   Never paste the key into chat or commit it. The Mac requires private file
   permissions. Remove its key to disable forwarding. To revoke all copies,
   stop the receiver, remove the Windows key, restart and redistribute it.
3. On Windows create `$HOME\.pi\hise-notify.json` mapping Zed nicknames to
   SSH destinations. Replace these examples with your own hosts:

   ```json
   {
     "MINI": "username@mac-mini",
     "AIR": { "target": "username@macbook-air", "machine": "macbook-air-2" }
   }
   ```

   Use `machine` when the Mac's hostname (before `.local`) differs from the
   SSH destination. The `target` still determines where SSH connects.
   First verify that Windows OpenSSH recognizes each host key and can log in
   without prompting. Restart `just notify` after changing this file. Without
   a host map it runs the receiver only. No Zed configuration is required.
   Remove any previous forwarding of port 41874 from Zed or other tunnels.
   Each Mac gets a separate loopback reverse forward, shared by its terminals.
   Failed connections retry independently after 5 to 60 seconds. Ctrl+C stops
   the receiver and its SSH processes. Do not expose the port to the LAN.
4. In remote Pi, `/reload` then `/notify test`. Check the Windows terminal for
   receipt and the desktop for the toast. The blue dot works independently.
   To focus `MINI - HISE modules`, the receiver maps the Mac's short hostname
   to `MINI` using the host map. If the SSH destination is an unrelated alias,
   launch remote Pi with `HISE_NOTIFY_HOST=MINI pi-bolt`. The working folder
   must also match. No unique match means no focus button.

The extension sends only the notification fields, working folder basename,
host and timestamp. Messages are encrypted and authenticated; the receiver
accepts up to 12 notices per two minutes. Keep clocks within one minute.
If the tunnel or receiver is offline, normal runs silently keep the bell and
skip the toast. `/notify test` reports relay errors. No backlog is replayed.

## Listening to WAV files

`listen` is a model tool, available without a project. It sends the selected
recording to GPT-6.3 Astra on OpenAI or Codex as part of the tool response,
without a separate prompt or confirmation. Other models receive metadata only.

Example: `listen({path: "render.wav", start: "200ms", duration: "1.5s", channels: "MS"})`.
Use `ms`, `s` or `samples` for regions. Omit duration for the rest of the file
(up to 120 seconds). The input must be RIFF WAV, PCM16/24/32 or float32/64.
Mono passes through as one clip. Stereo defaults to separate L and R clips;
select L, R, LR, M, S, MS or comma-separated 1-based indices like `1,3`.
Select channels explicitly above stereo. Mid and side are (L+R)/2 and (L-R)/2.
The tool sends mono PCM16 at source rate with shared attenuation for float
peaks above full scale. Use shorter regions if transfer limits are reached.

Session entries reference gzip-compressed WAV snapshots by content hash under
`.pi/hise-state/audio/` in the workspace. Treat this local cache as sensitive.
Moving a session without the cache or deleting cached files leaves metadata,
not playable history. Removing the source file does not erase the snapshot.
Only active tool results are attached. Newer results take priority if the
combined clips would exceed the 60 MiB request budget. Omitted audio is labeled.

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
  return an empty object for insufficient context. If a generated draft has no
  milestones, `/project` asks before creating the project. Cancel to clarify
  ownership or scope and retry in the same session. Provider or validation errors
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

- `/propose [focus]` streams a Markdown draft from a project or ordinary conversation.
  Use PgUp/PgDn to review it during generation or at the filename and write prompts.
  The `.md` suffix is optional. Existing files are never overwritten.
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

Print a brief Markdown snapshot in chat without a model request or ownership
lock. `/roadmap snex` shows the project's progress, up to six outstanding
milestones with status or blockers, and a few relationships. Counts are for
that plan, including delegated outcomes, not recursive totals. Without a name
it shows the attached project or, when unbound, one line per active project.
`/roadmap --all` lists all projects. Use `/dashboard` for graphs and details.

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
    {"type":"related","from":"deployment","to":"metadata"},
    {"type":"maintains","from":"snex-graph-dsl","to":"guidelines/snex/graph-dsl.md",
     "reason":"Update syntax, examples and corresponding fixtures when adding language features."},
    {"type":"references","from":"snex-interactive-graph#H","to":"guidelines/snex/graph-dsl.md"}
  ]
}
```

Describe a dependency directly, for example: "Record that alpha#emit needs
beta#types because the lowering pass needs resolved types." The assistant can
inspect projects and proposals with `project_dependencies`, then preview additions,
removals or replacements in one confirmation. Any attached project can coordinate
shared relationships between other projects. Inspection defaults to the attached
project's links; use `all: true` to see the entire graph. Same-project prerequisites
stay in the owning PLAN.md. Optional `description` holds Markdown shared by both
endpoints in the roadmap and pickup. Existing `reason` remains valid. Publishing
relationships does not edit plans. Proxy markers belong in the declaring project's
PLAN.md. Reverse views are derived. Optional `after` and `before` fields describe a suggested window.
Graph publication validates relationships, uses a short shared lock and checks
for concurrent edits. Resolve missing targets, duplicate IDs and cycles before
publishing changes.

On request, `edit` and `write` can update any project's managed Markdown, including
PLAN.md, without switching sessions. Read the current file first and prefer targeted
edits: direct writes do not acquire the target project's lock or participate in
`/sync` or automatic implementation staging. Use `/north-star` for North Star changes.

When splitting or renaming milestones, edit both PLAN.md and FUTURE.md. Give each
open local row a matching `## ID - Title` section and redistribute scope, acceptance
criteria and interview records. Ask before assigning ambiguous material. Successful
`edit` and `write` results flag missing and orphaned IDs while the two files are out
of step. These checks are advisory, not an atomic two-file save. `/cleanup` lists
mismatches directly for the attached project. Acceptance of a milestone with no
matching section reports the mismatches without archiving any part of the batch.

### Shared documentation

Use `maintains` for documents to update when behavior changes and `references`
for documents to consult. Declare links from an existing project or `project#id`
to a repository-relative file, using forward slashes and no symlinks, hidden
segments or traversal. Multiple projects can maintain the same file. Give a
short `reason` describing which changes matter. For example, in the owning
project ask: "Record that this project maintains guidelines/snex/graph-dsl.md
when syntax changes, and references guidelines/snex/graph-pipeline.md."

- `/pickup` and ordinary conversations receive paths and responsibilities,
  not document bodies. `/roadmap` shows project and milestone links.
- `/sync` uses the existing reconciliation request and observed edit paths to
  suggest relevant maintained documents that may still need updating. It does
  not rewrite them. A `references` edge does not imply a maintenance duty.
- `/cleanup` checks missing or unsafe paths and asks the audit worker to compare
  linked documents with implementation evidence. Fix external content in the
  responsible project, not through automatic project document repairs.
- Check with two projects sharing one file: a missing target should appear in
  diagnostics without changing either milestone's completion or prerequisites.
  Restore the file or replace the edge. Verify that a milestone-specific link
  appears only on that milestone and in the project overview.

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
- For simple choices the assistant uses the optional `ask_user_question` tool
  when active. Complex or open-ended decisions, unavailable tools and tool errors
  fall back to ordinary chat. `/interview M12 informal` forces chat. Dismissing
  the picker leaves the question open; it does not confirm an answer.
- Ask for research directly in chat. `/interview-pause` stops adding interview
  context to chat.
- The assistant edits PLAN.md and FUTURE.md directly. Review these changes:
  edits are not an atomic save. FUTURE.md records pending and deferred questions,
  decisions and the review; PLAN.md tracks `Interview: in-progress` or `review`.
  A review is not acceptance. Resume from saved Markdown after a reload or tree
  change. Unsubmitted selections in old local questionnaire drafts are not imported.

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

Give implementation feedback in chat and use `/sync` to reconcile it with
other recent work. Check the milestone targets and proposed SPEC.md changes
before confirming. `/sync` also finishes any scoped refinement left pending
by a previous version.

### Milestone reflections

At delivery the assistant briefly summarizes material lessons. `project_action`
can include `reflections` with `deliver` or `accept`, each with a selected local
milestone `id`, `category` and concise `text`. `/sync` also picks up informal
observations from discussion and refinement, including late feedback on accepted
milestones. Mention the milestone when attribution could be ambiguous. No tracker,
extra command or separate approval is needed. Observations go directly into the
milestone's HISTORY.md section, not into outstanding work or standing requirements.

Optional headings: Friction, Dogfooding friction, Deviations, Dead ends, Discoveries,
and Follow-ups. Record unexpected obstacles under Friction and architectural
lessons under Discoveries. Do not assess complexity. Omit empty categories. The assistant
reviews HISE tools separately from the implementation. For example, struggling with
hise-cli syntax and switching to curl matters even if the request succeeded. Choosing
REST deliberately is not evidence of a problem. Describe intent, obstacle, fallback
and impact when known; keep uncertain causes explicit. `/sync` uses discussion, not
raw shell transcripts, so report these detours while the context is fresh.

## Recovering unfinished workflows

Rerun the same command with the same project and options. Choose Resume to reuse
completed steps, Start over to replace them or Discard draft to stop and remove
it. Escape suspends the workflow. Recovery is offered automatically on re-entry.

- `/complete` remembers evidence, the response, submitted answers (including
  skipped questions), reviewed text and individual correction choices. Final
  publication always asks again. A changed report can recover prior edits for
  manual review. Earlier drafts from before this feature cannot be recovered.
- `/project` and `/propose` can reuse saved discussion in another session. For
  proposal promotion, repeat the original `--from` argument. `/north-star` and
  initialization retain generated purpose text but still require confirmation.
- `/sync` reuses drafts only against matching discussion evidence,
  documents and graph. Return to the original branch for session-bound evidence.
  `/cleanup` can recover its audit and worker responses. Reconfirm repair IDs;
  start over if implementation files changed outside the scanned documents.
- `/handoff` can reuse the summary on the same discussion lineage but needs a
  fresh verified maintenance turn to reset context. `/interview` resumes from
  the milestone's saved Markdown.

Completed model responses are saved before parsing. On validation failure, edit
that response, retain it for a later retry, or regenerate just the invalid step.
Matching steps are reused on refresh; changed inputs can require fresh generation.
Streaming tokens and unsubmitted keystrokes are not checkpoints. Existing publication
journals remain separate: recover an interrupted publication with `/sync` first.

Drafts are private local JSON under `.pi/hise-state/<storage-key>/workflows/`,
not project documents. They can contain source discussion, code excerpts, model
responses and manual edits. Keep `.pi/` out of version control. One outstanding
draft per command and project (or unbound scope) is retained until publication
or explicit discard. If interrupted after publication, check the published files
before discarding a leftover draft.

## Project completion

The last milestone acceptance suggests `/complete`; it never closes a project.
Use these commands in the attached project's idle terminal:

- `/complete` reviews the saved project and asks before marking it Completed.
  Run `/sync` first to record decisions. Resolve delegated or invalid milestones
  with their owners. For remaining local milestones either cancel and handle them
  individually (including transfer or a proposal), or explicitly abandon the
  listed scope with a reason. Closing never accepts unfinished work.
- `/complete pause` hides an inactive project without retiring work.
- `/complete abandon` records why the project stopped, leaving milestones intact.
- `/complete reopen` makes an inactive project Active again. This does not reopen
  individual milestones. Prior retrospectives and transition history are retained.

`Project status:` in the PLAN.md header defaults to Active when missing. Paths,
project IDs, milestone acceptance and dependency resolution do not depend on
visibility. `/pickup --all ` and `/project --all ` include inactive projects in
completion. An explicit name still works. `/roadmap --all`, `/cleanup --all` and
`project_dependencies` with `all: true` include inactive projects too.

To steer the retrospective, accept the last milestone, run `/sync`, discuss what
was difficult or surprising, then run `/complete`. When drafting a retrospective,
you can include recent discussion, use saved evidence without it, or cancel.
Including it sends up to 16000 characters of the latest user and assistant text
since this project's last sync on the current branch to both the research worker
and report writer. Tool calls, tool results, compaction summaries and completed
refinements are excluded. Without a sync checkpoint, no chat is supplied.
Your questions guide research and emphasis, not project decisions. This does not
run `/sync` or advance its cursor. Changing the included discussion refreshes
research and the report when resuming a draft.

The default closure review uses a read-only Pi-Bolt worker to investigate source
and fixtures, check related projects for completed handovers and identify owners.
Fresh research includes a bounded excerpt from the last local HANDOFF.md, if
available. It supplies leads only: corroborate findings independently and ignore
its status and next actions. Resuming a previously reviewed draft does not add
new evidence from that file retroactively. Unrelated Git commits trigger a local
sample check, not a new interview or model request.
The selected model receives its findings, project documents, proposal material,
relationships and sampled Git subjects, paths and implementation excerpts. Skip
retrospective generation to avoid both requests. Missing Git or reflections are
fine. Document-path history supplements canonical commit subjects. Mixed commits
do not prove attribution. Research is checkpointed; start over to refresh changes
to uncommitted source outside the project records. Where applicable, the report
includes a minimal usage example from a repository fixture or documented recipe,
with prerequisites, source and expected result.

After optional questions the final menu summarizes status, milestone counts and
validated corrections by file. Confirm once to publish, read or edit the report,
review individual corrections, close without corrections, or cancel. Manual edits
and individual choices survive suspension. No external documents are updated.
Confirmation publishes status, history and the POSTMORTEM.md entry together using
the recovery journal. Follow-up proposal
creation is a separate optional action after publication.

After closure, `/complete` separately offers to archive an open same-name proposal
or one identified by a `Source:` line. For an already closed project, use
`/adopt --origin <filename>` to move it to PROPOSAL.md after confirmation. This
never overwrites an existing snapshot. Review and stage this move separately.

Use `/adopt [milestone [proposal filename]]` for an existing local milestone.
Review the new PLAN.md link and graph changes before moving the backlog proposal
into a numbered read-only `reference/` snapshot. As with new-project promotion,
check other Markdown links with `/cleanup` afterwards.

## Implementation staging

`/sync` stages pending attributable edits from the current implementation slice
alongside any documents it publishes. It can checkpoint edits even with no new
discussion or document changes. This does not deliver or accept a milestone.
Delivery also stages pending edits. Confirming a sync stages the whole published
document delta, including SPEC.md, follow-ups and graph edits.
Acceptance checkpoints also stage attributable changes. There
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
suggested subject such as `project#M1,M2: Summary` for the checkpoint. Review
other staged changes separately. A staging failure does not undo work.

## Cleanup

`/cleanup` is manual. `/sync` never launches an audit. With a project attached,
cleanup first checks local activity since the sync cursor, including pending
refinements. Even casual discussion can count. A warning exits without a model
call. Use `/sync` first or `/cleanup --force` to audit saved state anyway.
The flag bypasses only the discussion check, not publication recovery or locks.

A local structural scan and a separate read-only Pi-Bolt worker check saved
PLAN, FUTURE, HISTORY and SPEC against implementation evidence. Without an
attached project only graph and proposal links are audited. Workers use the
current model via `pi-bolt` on PATH, without saved sessions, MCP or extensions.
No main-session transcript is copied. Only the concise report returns to chat.

Reply with the repair numbers to apply. Delivery is not acceptance. Unnumbered
findings need discussion. `apply_cleanup` delegates agreed prose corrections to
a separate worker and combines them with deterministic structural repairs. The
owner validates exact replacements and publishes the batch. Stale reports must
be regenerated. Cleanup never advances the `/sync` cursor. `/pickup` can flag
likely drift but does not run cleanup.

## Sync and pickup

`/sync` reconciles recent visible discussion and pending refinements with the
owning documents using a separate tool-free request. It uses up to 64K characters
of recent user/assistant text or the latest summary, not raw tool logs. It includes
PLAN, FUTURE, SPEC and up to 16K characters of recent history. Check the preview:
model judgments are not independent verification. Routine notes apply directly.
Status changes, archives, intake and external follow-ups require confirmation.
`/sync` can also create or update SPEC.md.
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
Use `/interview ID` to resume from saved project documents. History is loaded only on demand.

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

## Proactive shell compression

Before the first model request following a successful top-level `bash` call,
archive output of at least 1,200 estimated tokens in local session history.
The model gets a success marker, recall ID, approximate size and last five lines
(up to 800 characters). Small results, errors and other tools pass through.
No attached project, command classifier or model request is needed. The 80%
retrospective policy does not compress these markers again.

For truncated results the extension attempts to snapshot Pi's temporary output
up to 2 MiB. This may retain sensitive text beyond Pi's visible excerpt. If the
file is too large or unavailable, the marker identifies a partial archive and
includes the temporary path when available. Recall never reopens that path.

## Historical recall

`recall` is a model tool, not a slash command. Ask for the historical output
or edit/write arguments referenced by an archive marker. It reads raw session
history on the active branch, including committed archives before a same-branch
handoff. It does not rerun tools, read current files or undo compression. IDs
without a matching committed archive, or with multiple context edits, fail closed.

Each call returns 8192 UTF-16 code units by default, plus a header. Set `limit`
up to 50000. Supply `entryId` and use `nextOffset` as `offset` for another page.
Optional `grep` filters lines by case-sensitive substring. Set `regex: true` for
JavaScript Unicode patterns (256 characters, one-second search timeout). Offsets
refer to filtered text; repeat the same search on subsequent pages. Multiple text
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
