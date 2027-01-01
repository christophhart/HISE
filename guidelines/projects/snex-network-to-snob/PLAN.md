# snex-network-to-snob

North Star: Implement the full pipeline that allows a scriptnode network to be compiled as a JIT compiled SNOB.

Compile visual or DSL-authored scriptnode networks into standalone JIT-compiled SNOBs that preserve the original DSP behavior and public interface.

## Milestones

- [x] D0 - Prove handwritten network execution and standalone deployment
  Status: accepted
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
- [x] M4 - E: Validate network eligibility and generate wrapped SNEX
  Status: accepted
  Requires: #D0
  Interview: review
- [x] M4.alias - Support templated using declarations and adopt generated aliases
  Status: accepted
  Requires: #M4
  Interview: review
- [x] M5 - E: Deliver network CLI commands and generated differential proof
  Status: accepted
  Requires: #D0, #M4.alias
  Interview: pending
- [ ] D.parity.1 - Prove handwritten xfader parity with native C++
  Interview: pending
- [ ] D.parity.2 - Replace nine synthetic controls with reusable SNEX nodes
  Requires: #D.parity.1
  Interview: pending
- [ ] M4.1 - Generate modulation connections and external table forwarding after R
  Requires: #M4.alias
  Interview: pending
- [ ] D.probes - D: Optional offline handwritten probe scenarios and CLI reports
  Interview: pending
- [ ] D.library-parity - Independently verify and extend DSP library parity
  Requires: #M4.1
  Interview: pending
