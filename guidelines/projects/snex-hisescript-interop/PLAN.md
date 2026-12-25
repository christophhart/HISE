# snex-hisescript-interop

North Star: The new ability of deploying SNEX code in plugins opens a new integration stream for SNEX where you can use a fast DSP language within the (slower) HiseScript interpreter for dedicated and scoped tasks. This project tries to define the interface layer on how these two languages interact with each other.

Give HiseScript a safe bidirectional callable interface to run performance-critical tasks in SNEX in HISE and exported plugins.

## Milestones

- [ ] bridge-lifetime - Reproduce the existing callable contract and verify lifetime
  Interview: pending
- [ ] consumer-audit - Audit HiseScript callback consumers before advertising support
  Interview: pending
- [ ] dsp-coverage - Expand DSP-facing callable coverage in verified batches
  Interview: pending
