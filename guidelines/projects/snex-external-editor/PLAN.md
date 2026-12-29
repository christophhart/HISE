# snex-external-editor

North Star: Using an external code editor like Zed or VS-Code should provide feature parity with the internal HISE editor. Use the LSP and DAP protocols for standardised communication.

Bring HISE's SNEX language tools and debugging experience to external editors such as Zed and VS-Code through an independently shipped LSP server and a standalone DAP interpreter debugger, targeting parity with the internal HISE editor.

## Milestones

- [ ] L1 - Shared headless language queries
  Status: implemented
  Interview: pending
- [ ] L2 - Protocol framing and LSP lifecycle
  Status: implemented
  Interview: pending
- [ ] L3 - Versioned snapshots and recoverable and strict diagnostics
  Status: implemented
  Interview: pending
- [ ] L4 - Completion, insertion and shared documentation
  Status: implemented
  Interview: pending
- [ ] L5 - Hover, definitions, document symbols and graph queries
  Status: implemented
  Interview: pending
- [x] G1 - Maintainer acceptance of standalone LSP in live Zed
  Status: accepted
  Interview: pending
- [ ] L6 - Project-aware document context and language services
  Requires: #G1
  Interview: pending
- [ ] D1 - Standalone DAP adapter and interpreter launch
  Requires: #G1
  Interview: pending
- [ ] D2 - Debugger execution control and read-only inspection
  Requires: #G1
  Interview: pending
- [ ] D3 - Standalone debugger integration handover and launch example
  Requires: #G1
  Interview: pending
- [ ] G2 - Maintainer verification of standalone debugging
  Requires: #G1
  Interview: pending
