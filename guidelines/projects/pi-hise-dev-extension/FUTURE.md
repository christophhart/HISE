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

- Sync progress: Automatic staging captured only part of the M17 and M18 implementation. Several files remained unstaged at delivery; final implementation staging remains unverified.

## Follow-ups - Unapproved

- M14: The snex-migration project was initialized from a curated informal Markdown package. Review found all stated decisions preserved across eight descriptive milestones. Additional local prerequisites remain suggestions, not agreed changes.
- M16: Staging report verbosity is deferred. No change to the reporting UI is planned for this trial.

- M16: snex-migration inventory was committed and archived, but all four project documents remained untracked after acceptance. Investigate staging attribution.


- M16: snex-migration recorded North Star reconciliation and delegated orchestrator roadmap checks. The graph milestone will address routing and documentation responsibilities after project initialization.

- M16: Restored all 12 SNEX project North Stars from NORTH_STAR_REVIEW.md under a one-time exception, including five two-sentence versions. Verified 12 exact matches with no other fields changed.

- M16: snex-migration owns live graph registration and the local trial-retirement prerequisite on graph. The extension update left the graph and migration plans untouched.

## Intake - Unapproved

- M16: Preserve explicitly authored North Stars verbatim during project initialization. The snex and snex-network-to-snob trials both regenerated supplied wording; an extension fix remains outstanding.
