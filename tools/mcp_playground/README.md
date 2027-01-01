# MCP playground - validator baseline

This console host runs the M0 checks only. It does not start a server or require a running HISE IDE.

## Scripted checks

Use the existing generated project. If missing, the maintainer must first perform step 1 below.
From the repository root, use `python3` on macOS or `py -3` on Windows:

```sh
python3 tools/mcp_playground/buildandtest.py
python3 tools/mcp_playground/buildandtest.py --config both
```

The default builds Debug and runs both suites. `--config Release` checks the tests-disabled executable.
`--config both` runs Debug first and stops on failure. Use `--no-build` only with current binaries.
The script prints summaries or focused diagnostics. Full command output is overwritten per step in
`tools/mcp_playground/Builds/logs/<config>-{build,test}.log`. Use `--verbose` to print it too.
A build error, nonzero exit, 60-second test timeout, wrong configuration or missing evidence fails the run.
Save the logs with the revision and host details below before rerunning.

## Manual setup and checks

1. Open `tools/mcp_playground/mcp_playground.jucer` with the HISE-compatible Projucer. Keep the module paths
   relative to this project, including `../../JUCE/modules` from this checkout. Save to regenerate both exporters.
   On macOS open the project in `Builds/MacOSX` with Xcode. On Windows open the solution in
   `Builds/VisualStudio2026` with Visual Studio 2026 (Desktop development with C++, v145, Windows SDK). Select x64.
2. Select the console executable and run Debug with no arguments. Check the banner for `HI_RUN_UNIT_TESTS=1`.
   `JSON Validator tests` and `JSON Schema tests` must each report one registration, nonzero passes and zero
   failures. Missing, duplicate or empty suites fail the run. Only these two suites are selected.
3. Switch to Release in Xcode (Edit Scheme > Run > Info) or the Visual Studio configuration selector. Run again. Expect
   `HI_RUN_UNIT_TESTS=0`, zero registrations for both suites and `PASS` after a public schema import.
   This checks the production include and link path, not a second unit test run.
4. Save both console logs and exit statuses with the checkout and pinned JUCE revisions, OS version,
   architecture and IDE version. If a build fails, capture the first diagnostic and configuration.

The project uses the normal `hi_tools` unity sources. Its headers bring in streaming, HLAC and JUCE audio
and GUI dependencies even with GUI tools disabled. The DSP library export is disabled. No validator files
are compiled separately. Keep generated `Builds/` and `JuceLibraryCode/` out of the baseline change.
