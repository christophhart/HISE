# hise-shadow-parser-cleanup

North Star: Cleanup pass over the current HiseScript shadow parser to restore plugin export - No features, just removal / refactoring to be able to compile plugins again.

Restore plugin export on the snex_fft branch while eliminating shadow parser overhead from frontend builds and removing obsolete diagnostic and callscope infrastructure.

## Milestones

- [x] M1 - Remove legacy callscope analysis
  Status: accepted
  Interview: pending
- [x] M2 - Decouple runtime API classes from diagnostics
  Status: accepted
  Interview: pending
- [x] M3 - Exclude shadow parser infrastructure
  Status: accepted
  Interview: pending
- [x] M4 - Restore exported plugin compilation
  Status: accepted
  Interview: pending
- [ ] M5 - Consolidate scripting debug guards and clean up callstacks
  Interview: pending
- [ ] M6 - Replace the frontend JavascriptProcessor error provider with a dummy
  Interview: pending
