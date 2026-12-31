# snex-scriptnode-metadata

North Star: Fill the catalogue of metadata for the entire scriptnode library to allow production use of downstream consumers like the DSL parser or SNEX library nodes.

Provide one reliable, qualified metadata catalogue for the entire scriptnode library, with explicit coverage gaps, for production use by the DSL, SNEX and other consumers.

## Milestones

- [x] A - Structural catalogue, configuration and network projection
  Status: accepted
  Interview: pending
- [x] C1 - End-to-end fx.reverb metadata and SNEX pilot
  Status: accepted
  Interview: pending
- [x] C2 - control.xfader choices and switch-slot pilot
  Status: accepted
  Interview: pending
- [x] C3 - envelope.ahdsr endpoint and placement pilot
  Status: accepted
  Interview: pending
- [x] C4 - wrap.oversample reversible network pilot
  Status: accepted
  Interview: pending
- [ ] C4.1 - Supply qualified headless metadata to ValueTreeBuilder after R
  Requires: #A, #C2
  Interview: pending
- [x] C5.1 - Review the schema and inventory native factories
  Status: accepted
  Requires: #C1
  Interview: pending
- [x] C5.2 - Extract structural traits and verify legacy property parity
  Status: accepted
  Requires: #C5.1
  Interview: pending
- [x] C5.3 - Register native families for DSL and handwritten SNEX
  Status: accepted
  Requires: #C5.2
  Interview: pending
- [x] C5.4 - Migrate native help and verify API projection
  Status: accepted
  Requires: #C5.3
  Interview: pending
- [x] C5 - Library-wide extraction, one-time migration and consumer coverage
  Status: accepted
  Requires: #C1, #C5.4
  Interview: pending
- [ ] C6 - Project node catalogue and shared language metadata
  Requires: #A
  Interview: pending
- [x] C7.1 - Shared wrapper descriptors and native cleanup
  Status: accepted
  Requires: #C4
  Interview: pending
- [x] C7.2 - Ordinary container composition and reversible mappings
  Status: accepted
  Requires: #C7.1
  Interview: pending
- [x] C7.3 - Simplify SNEX wrapper and container registration
  Status: accepted
  Requires: #C7.1
  Interview: pending
- [x] C7.4 - Resolve DSL wrappers through the shared catalogue
  Status: accepted
  Requires: #C7.2, #C7.3
  Interview: pending
