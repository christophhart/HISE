# embedded-mcp

Project status: Active

Let an AI agent explain a plugin, point out controls, edit sounds and manage presets. Developers opt in via
HiseScript. One embedded server can control multiple mounted instances of different plugins from the same
company. Exported plugins require neither a separate executable nor the HISE IDE's REST server.

## Start here

Work on `feature/mcp` from `develop`. The standalone playground verifies the extracted validator on
macOS. Windows verification is pending. M2 is accepted and archived. M2a isolates the
playground decision model experiments from M3 exported plugin integration.
See [handoff](HISTORY.md),
[standing contracts](SPEC.md), [acceptance checks](FUTURE.md) and the [original proposal](PROPOSAL.md).
The original instruction to create the branch on a second machine is superseded by this handoff.

## Milestones

- [x] M0 - Verify the extracted validation baseline
  Interview: [Extraction contract](PROPOSAL.md#implementation-order) - keep the source files identical.
- [x] M1 - Prove a standalone hi_tools server with a real MCP client
  Status: accepted
  Requires: #M0
  Interview: [Standalone playground](PROPOSAL.md#m1-standalone-mcp-playground) - fixed tools and JSON POST first.
- [x] M1a - Prove a bounded single-prompt embedded agent in the playground
  Status: accepted
  Requires: #M1
  Interview: [Embedded agent scope](FUTURE.md#m1a---prove-a-bounded-single-prompt-embedded-agent-in-the-playground) - one prompt, bounded internal tool rounds, one result.
- [x] M2 - Discover mounts and route session calls over local IPC
  Status: accepted
  Requires: #M1
  Interview: pending
- [ ] M2a - Decision model prototyping
  Requires: #M1a
  Interview: [Playground scope](FUTURE.md#m2a---decision-model-prototyping) - evaluate context selection before adopting it.
- [ ] M3 - Verify read-only selection across exported instances
  Requires: #M2
  Interview: pending
- [ ] M4 - Publish per-session catalogs and change notifications
  Requires: #M3
  Interview: pending
- [ ] M5 - Bind HiseScript tools and verify completion on the target
  Requires: #M4
  Interview: [Execution and completion](PROPOSAL.md#execution-and-completion-decided) - confirm the scripting API before implementation.
- [ ] M6 - Expose registered controls and authored documentation
  Requires: #M5
  Interview: pending
- [ ] M7 - Decide authorization, IPC trust and end-user consent
  Requires: #M3
  Interview: pending
- [ ] M8 - Enable authorized control edits and preset management
  Requires: #M6, #M7
  Interview: pending
- [ ] M9 - Verify editor actions and exported plugin lifecycle
  Requires: #M8
  Interview: pending
