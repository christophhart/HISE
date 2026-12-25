# snex-network-to-snob

North Star: Implement the full pipeline that allows a scriptnode network to be compiled as a JIT compiled SNOB.

Compile visual or DSL-authored scriptnode networks into standalone JIT-compiled SNOBs that preserve the original DSP behavior and public interface.

## Milestones

- [ ] D0 - Prove handwritten network execution and standalone deployment
  Status: implemented
  Interview: pending
- [ ] D0.1 - Establish inherited chains, constructor bindings and resolved callback discovery
  Status: implemented
  Interview: pending
- [ ] M1 - D: Harden simple public non-virtual inheritance
  Interview: pending
- [ ] M2 - D: Verify effective wrapped callbacks and properties
  Interview: pending
- [ ] M3 - D: Verify persistent parameter bindings and stereo automation
  Interview: pending
- [ ] M4 - E: Validate network eligibility and generate wrapped SNEX
  Requires: #D0
  Interview: pending
- [ ] M5 - E: Deliver network CLI commands and generated differential proof
  Requires: #D0, #M4
  Interview: pending
- [ ] D.probes - D: Optional offline handwritten probe scenarios and CLI reports
  Interview: pending
- [ ] D.library-parity - Independently verify and extend DSP library parity
  Interview: pending
- [ ] F - Compare direct template generation with a DSL target
  Requires: #M5
  Interview: pending
