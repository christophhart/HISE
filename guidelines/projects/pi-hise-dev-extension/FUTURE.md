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

## Follow-ups - Unapproved

- M14: The snex-migration project was initialized from a curated informal Markdown package. Review found all stated decisions preserved across eight descriptive milestones. Additional local prerequisites remain suggestions, not agreed changes.
- M16: Staging report verbosity is deferred. No change to the reporting UI is planned for this trial.
