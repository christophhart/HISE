# MCP playground

Standalone console target. No HISE IDE, plugin, scripting processor or audio engine is required.
The server exposes only dummy native tools, not plugin controls. It is not an authenticated service.

## Build and check

From the repository root use `python3` on macOS or `py -3` on Windows:

```sh
python3 tools/mcp_playground/buildandtest.py
python3 tools/mcp_playground/buildandtest.py --config both
```

The wrapper requires an existing generated project. To generate or refresh it, the maintainer opens
`tools/mcp_playground/mcp_playground.jucer` in the HISE-compatible Projucer and saves both exporters.
Keep the relative module paths, including `../../JUCE/modules`. Use Xcode under `Builds/MacOSX` or
Visual Studio 2026 x64 under `Builds/VisualStudio2026` (Desktop development with C++, v145, Windows SDK).
Do not commit `Builds/` or `JuceLibraryCode/`. The wrapper also supplies the feature flags for older
Xcode exports. Regenerate before using such projects directly in the IDE.

- Debug: no arguments checks the in-process protocol, cancellation, deadline and both JUCE validator
  suites. Each suite must register once and report nonzero passes with zero failures. The wrapper also
  starts an ephemeral loopback listener for `check_server.py` (Python standard library only).
- Release: `--config Release` checks the linked in-process catalog and public schema import with tests
  disabled and both suite registration counts zero. It does not open a port.
- `--config both` stops on first failure. Use `--no-build` only with current binaries. `--verbose` prints
  full logs. `Builds/logs/<config>-{build,test}.log` and `Builds/logs/Debug-server.log` are overwritten
  on each corresponding step. Save logs with the checkout and JUCE revisions, OS, architecture and IDE.
  The no-argument checks have a 60-second timeout. Server checks have a separate outer timeout.

## Interactive listener

From `tools/mcp_playground`, after a Debug build:

```sh
Builds/MacOSX/build/Debug/mcp_playground --serve --port 8989
```

Windows: `Builds\VisualStudio2026\x64\Debug\ConsoleApp\mcp_playground.exe --serve --port 8989`.
Use `--port 0` for an ephemeral port. Use the printed numeric address `http://127.0.0.1:<port>/mcp`
including the exact Host. Press Enter or close stdin to stop. If supplied, Origin must match that origin.

POST JSON only. GET returns 405. No SSE, sessions, cross-call selection or change notifications.
The modern revision uses per-request metadata and matching HTTP headers. Legacy clients initialize
with 2025-11-25 or 2025-06-18. No HTTP session ID is issued. Client request IDs are not globally unique:
there is no cancellation by bare ID across connections. Cancellation is cooperative via local caller
predicate, observed HTTP disconnect, deadline or server shutdown. A callback ignoring cancellation can
hold up shutdown. A registry admits one executing callback and one waiter; additional calls return busy.

- `calculate_statistics` takes a nonempty `numbers` array and returns `mean`.
- `counter` counts statistics callback entries, including across requests to this playground instance.
- `broken_result` intentionally produces an output validation diagnostic and a tool failure.
- `wait` blocks cooperatively for `milliseconds` (0..60000). The server deadline defaults to 30 seconds.

## Optional official client checks

Use separate Python environments for the two incompatible SDK versions. Example from the repository root:

```sh
python3 -m venv /tmp/hise-mcp1
python3 -m venv /tmp/hise-mcp2
/tmp/hise-mcp1/bin/python -m pip install mcp==1.26.0
/tmp/hise-mcp2/bin/python -m pip install mcp==2.4.1
python3 tools/mcp_playground/buildandtest.py --config both \
    --sdk-python /tmp/hise-mcp1/bin/python --sdk-python /tmp/hise-mcp2/bin/python
```

On Windows pass absolute paths to each environment's `Scripts\python.exe`. Both SDK probes use the
same running Debug listener. The v2 probe rejects fallback to the legacy handshake. The standard library
probe also checks both legacy versions, malformed JSON, protocol vs tool errors, indexed input diagnostics
without dispatch, invalid output, concurrent catalog reads and shutdown during a 60-second wait.

### M1 verification transcript (abridged)

macOS 14.6.1 arm64, JUCE 6.1.3, Python 3.13.1. Debug validator suites: 140 + 81 passes, zero failures.
Release: both registrations zero, smoke check passed. Windows not verified here.

```text
mcp==1.26.0 (legacy) http://127.0.0.1:55862/mcp
initialize -> 2025-11-25 (HISE); notifications/initialized
tools/list -> calculate_statistics, counter, broken_result, wait
tools/call calculate_statistics {"numbers": [2, 4, 6]}
tools/call -> structuredContent.mean=4.0
PASS
mcp==2.4.1 (modern) http://127.0.0.1:55862/mcp
server/discover -> 2026-07-28; supportedVersions=['2026-07-28']
tools/list -> calculate_statistics, counter, broken_result, wait
calculate_statistics inputSchema: {"additionalProperties": false, "properties": {"numbers": {"items": {"type": "number"}, "minItems": 1, "type": "array"}}, "required": ["numbers"], "type": "object"}
tools/call calculate_statistics {"numbers": [2, 4, 6]}
tools/call -> structuredContent.mean=4.0
PASS
MCP concurrent discovery and bounded shutdown: PASS
```
