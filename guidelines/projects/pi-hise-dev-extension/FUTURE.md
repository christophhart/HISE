# Outstanding work

See [PLAN.md](PLAN.md) for status and [SPEC.md](SPEC.md) for current requirements.

## M16 - Optional project tracking and conversational cleanup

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

- Sync progress: archive - [History](HISTORY.md#m16---optional-project-tracking-and-conversational-cleanup)

- Sync progress: The SNEX inventory trial initially rejected four agent calls because the session retained the old extension. The initial /cleanup was interpreted as ordinary text and did not exercise the extension command.

- Sync progress: All four research agents launched on retry and the SNEX inventory landed. The maintainer reported no further permission issues.

- Sync progress: The maintainer reported all project initializations went through after the snex-javadoc validator fix.

## M17 - Proactive shell output compression and extended recall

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

## Follow-ups - Unapproved

- M14: The snex-migration project was initialized from a curated informal Markdown package. Review found all stated decisions preserved across eight descriptive milestones. Additional local prerequisites remain suggestions, not agreed changes.
- M16: Staging report verbosity is deferred. No change to the reporting UI is planned for this trial.

- M16: snex-migration inventory was committed and archived, but all four project documents remained untracked after acceptance. Investigate staging attribution.


- M16: snex-migration recorded North Star reconciliation and delegated orchestrator roadmap checks. The graph milestone will address routing and documentation responsibilities after project initialization.

- M16: Restored all 12 SNEX project North Stars from NORTH_STAR_REVIEW.md under a one-time exception, including five two-sentence versions. Verified 12 exact matches with no other fields changed.

- M16: snex-migration owns live graph registration and the local trial-retirement prerequisite on graph. The extension update left the graph and migration plans untouched.

## Intake - Unapproved

- M16: Preserve explicitly authored North Stars verbatim during project initialization. The snex and snex-network-to-snob trials both regenerated supplied wording; an extension fix remains outstanding.
