# snex-mir-instance-pointers

North Star: Currently multiple instances of the same SNOB need to be recompiled because the data pointers are embedded in the JIT code. This project changes that to allow reusing JIT functions with different instance pointers to speed up compilation times for multiple SNOB objects.

Speed up plugin loading by sharing compiled MIR JIT programs across ordinary SNEX JIT and v9 SNOB instances without sharing DSP state.

## Milestones

- [ ] M0 - Establish the baseline and find every caller
  Interview: pending
- [ ] M1 - Forward a hidden root pointer without sharing
  Interview: pending
- [ ] M2 - Move globals into aligned instance storage
  Interview: pending
- [ ] M3 - Separate immutable programs from live collections and prove isolation
  Interview: pending
- [ ] M4 - Exclude active host receivers
  Interview: pending
- [ ] M5 - Measure before reuse
  Interview: pending
- [ ] M6 - Reuse only eligible live programs
  Requires: #M3, #M4, #M5
  Interview: pending
