# Outstanding work

See [PLAN.md](PLAN.md) for status and [SPEC.md](SPEC.md) for current requirements.

## M20 - Project completion and retrospective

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

## Follow-ups - Unapproved

- M14: The snex-migration project was initialized from a curated informal Markdown package. Review found all stated decisions preserved across eight descriptive milestones. Additional local prerequisites remain suggestions, not agreed changes.
- M16: Staging report verbosity is deferred. No change to the reporting UI is planned for this trial.

- M16: snex-migration inventory was committed and archived, but all four project documents remained untracked after acceptance. Investigate staging attribution.


- M16: snex-migration recorded North Star reconciliation and delegated orchestrator roadmap checks. The graph milestone will address routing and documentation responsibilities after project initialization.

- M16: Restored all 12 SNEX project North Stars from NORTH_STAR_REVIEW.md under a one-time exception, including five two-sentence versions. Verified 12 exact matches with no other fields changed.

- M16: snex-migration owns live graph registration and the local trial-retirement prerequisite on graph. The extension update left the graph and migration plans untouched.

## Intake - Unapproved

- M16: Preserve explicitly authored North Stars verbatim during project initialization. The snex and snex-network-to-snob trials both regenerated supplied wording; an extension fix remains outstanding.
