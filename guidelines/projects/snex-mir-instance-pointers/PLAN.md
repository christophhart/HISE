# snex-mir-instance-pointers

Project status: Completed

North Star: Currently multiple instances of the same SNOB need to be recompiled because the data pointers are embedded in the JIT code. This project changes that to allow reusing JIT functions with different instance pointers to speed up compilation times for multiple SNOB objects.

The M0 baseline reference was `snex_fft` at `5dcd88148` or a descendant. This includes native
metadata C5 and the verified cold-compile optimizations. See [M0](HISTORY.md#m0---establish-the-baseline-and-find-every-caller)
for the JIT and SNOB v10 baseline preceding the internal calling convention change.

M0-M5 deliver the code/data split: a consumer can explicitly create independent instances of an
eligible compiled program. No automatic lookup or retention policy is needed for that proof.
Windows x64 and Apple Silicon were checked at M1 and M5. The M5 measurements informed
M6, the separate live lookup and reuse milestone. Plugin startup is not a CLI timing.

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
