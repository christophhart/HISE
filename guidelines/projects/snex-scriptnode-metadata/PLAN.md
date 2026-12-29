# snex-scriptnode-metadata

North Star: Fill the catalogue of metadata for the entire scriptnode library to allow production use of downstream consumers like the DSL parser or SNEX library nodes.

Provide one reliable, qualified metadata catalogue for the entire scriptnode library, with explicit coverage gaps, for production use by the DSL, SNEX and other consumers.

## Milestones

- [ ] A - Structural catalogue, configuration and network projection
  Status: implemented
  Interview: pending
- [ ] C1 - End-to-end fx.reverb metadata and SNEX pilot
  Status: implemented
  Interview: pending
- [ ] C2 - control.xfader choices and switch-slot pilot
  Status: implemented
  Interview: pending
- [ ] C3 - envelope.ahdsr endpoint and placement pilot
  Status: implemented
  Interview: pending
- [ ] C4 - wrap.oversample reversible network pilot
  Status: implemented
  Interview: pending
- [ ] C4.1 - Supply qualified headless metadata to ValueTreeBuilder after R
  Requires: #A, #C2
  Interview: pending
- [ ] C5 - Library-wide extraction, one-time migration and consumer coverage
  Requires: #C1
  Interview: pending
- [ ] C6 - Project node catalogue and shared language metadata
  Requires: #A
  Interview: pending
