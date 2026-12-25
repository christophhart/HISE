# Outstanding work - snex-migration

### Initialization review

- Reconcile generated project names, boundaries and ownership against the reviewed 12-project architecture in `hi_snex/development_plans/migration/ARCHITECTURE.md` and the individually reviewed packages.

### Outstanding notes

- Substantial documentation research or new authoring identified during extraction belongs to separate work.
- Record graph tooling problems separately from migration work.
- The maintainer may independently develop preserved speculative ideas into projects later.

## Intake - Unapproved

- Retired: The DSL maintenance proposal is superseded by `SPEC.md`. During graph initialization, register the reviewed `maintains` and `references` relationships once the owning projects exist. The checks in `sync.ts` are advisory; they do not mandate file updates or create execution gates.


## Follow-ups - Unapproved

- graph: The dev extension now supports maintains and references relationships at project and milestone level, including multiple maintainers. Loading and diff checks reportedly passed; interactive verification remains pending.
