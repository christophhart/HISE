# snex-library-parity

North Star: No more spot-solutions in the SNEX library. Every applicable native C++ scriptnode construct must be expressible in ordinary SNEX, compile successfully and exhibit independently verified equivalent behaviour. Identify and implement missing library types and compiler capabilities so that ValueTreeBuilder and the Graph DSL can rely on shared functionality without generating substitute implementations.

SNEX library parity must be a foundational prerequisite, not a downstream consequence of exporter development.

## Milestones

- [x] P0 - Reconcile the native inventory and define parity evidence
  Status: accepted
  Interview: [P0 decisions](FUTURE.md#p0---reconcile-the-native-inventory-and-define-parity-evidence) - scriptnode-supported configurations, independent catalogue checks, strict enforcement and full-matrix behavioural evidence.
- [x] P0.1 - Classify SNEX implementation strategies
  Status: accepted
  Requires: #P0
  Interview: [P0.1 decisions](FUTURE.md#p01---classify-snex-implementation-strategies) - catalogue strategy, not availability or verification.
- [x] P1.1 - Support compile-time selection and dependent member calls
  Status: accepted
  Requires: #P0.1
  Interview: [P1.1 decisions](FUTURE.md#p11---support-compile-time-selection-and-dependent-member-calls) - mandatory branch selection, shared syntax and bounds tests.
- [ ] P1.2 - Load builtin SNEX source libraries
  Requires: #P1.1
  Interview: pending
- [ ] P1.3 - Verify dual-compiled faders::linear
  Requires: #P1.2
  Interview: pending
- [ ] P1.4 - Verify generic xfader with linear dispatch
  Requires: #P1.3
  Interview: pending
- [ ] P1 - Prove reusable bindings with all nine xfader modes
  Requires: #P1.4
  Interview: pending
- [ ] P2 - Verify library replacements for the nine synthetic controls
  Requires: #P1
  Interview: pending
- [ ] P3 - Complete the remaining controls and routing nodes
  Requires: #P2
  Interview: pending
- [ ] P4 - Verify and repair existing DSP bindings
  Requires: #P1
  Interview: pending
- [ ] P5 - Supply missing DSP types and specialized configurations
  Requires: #P1
  Interview: pending
- [ ] P6 - Verify native wrapper specializations
  Requires: #P1
  Interview: pending
- [ ] P7 - Verify containers and reusable compositions
  Requires: #P6
  Interview: pending
- [ ] independent-parity - Enforce and sign off library-wide parity
  Requires: #P3, #P4, #P5, #P7
  Interview: pending
