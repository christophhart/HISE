# snex-migration

Project status: Completed

Migrate SNEX development knowledge into independently usable projects, a validated coordination graph and discoverable developer-internal documentation while preserving decisions, implementation knowledge, verification gaps and the disposition of legacy material.

## Milestones

- [x] inventory - Inventory legacy material and incoming references
  Status: accepted
  Interview: review
- [x] claim-research - Research ambiguous, contradictory and potentially stale claims
  Status: accepted
  Requires: #inventory
  Interview: pending
- [x] landscape - Design and review the project landscape with the maintainer
  Status: accepted
  Requires: #inventory, #claim-research
  Interview: in-progress
- [x] shared-knowledge - Consolidate reusable SNEX knowledge outside managed projects
  Status: accepted
  Interview: pending
- [x] packages - Prepare and review one knowledge package per intended project
  Status: accepted
  Requires: #landscape
  Interview: pending
- [x] initialize - Initialize reviewed projects and reconcile generated results
  Status: accepted
  Requires: #landscape, #packages
  Interview: pending
- [x] graph - Connect and validate the cross-project dependency graph
  Status: accepted
  Requires: #initialize
  Interview: pending
- [x] trial-retirement - Trial the landscape, review coverage and retire legacy material
  Status: accepted
  Interview: pending
