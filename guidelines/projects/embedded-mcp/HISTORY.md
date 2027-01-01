# History - embedded-mcp

## Branch handoff

- Base: `origin/develop` at `7258ffd2d7fb3ccca6e15d579fea9e8ceeae2e94`.
- Source: `snex_fft` at `27d6300dbf1679b8ceeffb8764dea1575bd65d2e` (shared validation accepted there).
- Extraction: `52edd3e0332b7033b1fe8d565f41b453ee385578`. The seven `hi_tools/hi_tools/Validated*`
  files, including tests and usage notes, match the source blobs exactly. Only the two module include
  lists changed otherwise. No SNEX runner, project database, plugin code or submodule changes came across.
- `develop` pins JUCE `2959db90aa16ae6bc42567b3de42a6a5513b5cc0`. The two superproject pins differ,
  but both point to the same JUCE `modules` tree (`cbbbdda03053d7df2543ab8e58dde7958288dbc1`).
  This is a source comparison, not a build or a destination test run.
- Source branch Debug evidence: 15 validation cases, 1320 default playground cases and 138 CLI/LSP tests
  passed. One unrelated Python 3.14 zstd check was skipped. No destination milestone has been accepted.

## Resume on another machine

1. Fetch origin and check out the tracking branch `feature/mcp`. Initialize the pinned submodules using
   the normal repository setup. Do not recreate the branch, merge SNEX or repeat the extraction.
2. Open `embedded-mcp` and start [M0](FUTURE.md#m0---verify-the-extracted-validation-baseline).
   Use the [shared validation notes](../../../hi_tools/hi_tools/ValidatedSchema.md) and record destination
   evidence here after verification. The SNEX-only test selector is not included on `develop`.
3. Proceed to the standalone tool server. Keep the [proposal](PROPOSAL.md) as the original design and
   examples; track new decisions in [SPEC.md](SPEC.md). The [plan](PLAN.md) controls sequencing.
