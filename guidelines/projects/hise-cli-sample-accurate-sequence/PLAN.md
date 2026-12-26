# hise-cli-sample-accurate-sequence

North Star: This project gives HISE developers a deterministic, sample-accurate offline rendering workflow through the standard HISE audio engine, enabling automated integration testing by replaying test scenarios from the snex_compiler harness and comparing their audio output.

Replay resolved test metadata through HISE's standard offline renderer, independently of hise-cli sequence mode. Finish with a reproducible roundtrip comparing snex_compiler reference audio against HISE output.

## Milestones

- [x] M1 - Export resolved snex_compiler metadata and align events
  Status: accepted
  Interview: pending
- [ ] M2 - Extend AudioRendererBase with duration and parameter scheduling
  Status: implemented
  Interview: pending
- [ ] M3 - Expose processing specs and offline replay over REST
  Status: implemented
  Interview: pending
- [ ] M4 - Integrate offline replay in hise-cli
  Interview: pending
- [ ] M5 - Verify deterministic roundtrips and polyphonic automation
  Interview: pending
