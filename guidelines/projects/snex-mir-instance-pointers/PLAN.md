# snex-mir-instance-pointers

North Star: Currently multiple instances of the same SNOB need to be recompiled because the data pointers are embedded in the JIT code. This project changes that to allow reusing JIT functions with different instance pointers to speed up compilation times for multiple SNOB objects.

Start M0 on the Mac Mini from `snex_fft` at `5dcd88148` or a descendant. This includes native
metadata C5 and the verified cold-compile optimizations. Use [M0](FUTURE.md#m0---establish-the-baseline-and-find-every-caller)
to capture fresh JIT and SNOB v10 evidence before changing the internal calling convention.

M0-M5 deliver the code/data split: a consumer can explicitly create independent instances of an
eligible compiled program. No automatic lookup or retention policy is needed for that proof.
Check Windows x64 after M1 as well as Apple Silicon; compare both again at M5. Review the results
before starting M6, the separate live lookup and reuse milestone. Plugin startup is not a CLI timing.

## Milestones

- [x] M0 - Establish the baseline and find every caller
  Status: accepted
  Interview: pending
- [x] M1 - Forward a hidden root pointer without sharing
  Status: accepted
  Interview: pending
- [x] M2 - Move globals into aligned instance storage
  Status: accepted
  Interview: pending
- [x] M3 - Separate immutable programs from live collections and prove isolation
  Status: accepted
  Interview: pending
- [x] M4 - Exclude active host receivers
  Status: accepted
  Interview: pending
- [x] M5 - Measure before reuse
  Status: accepted
  Interview: pending
- [x] M6 - Reuse only eligible live programs
  Status: accepted
  Requires: #M3, #M4, #M5
  Interview: pending
