# snex-javadoc

Project status: Completed

North Star: The work on the different metadata models surfaced the requirement of a Javadoc style comment parser and this project implements this in a reusable model that can also be used by HISE developers to provide the same inbuilt autocomplete facilities for client-written code.

Turn Javadoc-style comments into shared inline help for user code and built-in SNEX and scriptnode APIs.

## Milestones

- [x] J-A.1 - Generic ValidatedJSON projection
  Status: accepted
  Interview: review
- [x] J-A.2 - Shared Javadoc language and diagnostics
  Status: accepted
  Interview: review
- [x] J-A.3 - Foundation exit fixtures
  Status: accepted
  Requires: #J-A.1, #J-A.2
  Interview: pending
- [x] J-C.1 - Hizywizard discovery, generated resources and lifecycle
  Status: accepted
  Requires: #J-A.3
  Interview: pending
- [x] J-C.2 - Automatic builtin identity resolution and attachment
  Status: accepted
  Requires: #J-C.1
  Interview: pending
- [x] J-C.3 - SNEX builtin comparison pilot
  Status: accepted
  Requires: #J-C.2
  Interview: pending
- [x] J-C.4 - Scriptnode rich-help comparison pilot
  Status: accepted
  Requires: #J-C.2
  Interview: pending
- [x] J-C.5 - Reviewed SNEX prose rollout and compatibility gate
  Status: accepted
  Requires: #J-C.3, #J-C.4
  Interview: pending
- [x] J-B.1 - Live graph declaration capture
  Status: accepted
  Requires: #J-C.5
  Interview: pending
- [x] J-B.2 - Live public-parameter help inheritance
  Status: accepted
  Requires: #J-B.1
  Interview: pending
- [x] J-B.3 - Live SNEX symbol binding and provider integration
  Status: accepted
  Requires: #J-C.5
  Interview: pending
- [x] J-B.4 - Debounced diagnostics and live UI acceptance
  Status: accepted
  Requires: #J-B.2, #J-B.3
  Interview: pending
