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

## Embedded agent (M1a)

The default Debug check runs a deterministic replay suite and `check_agent.py` against an ephemeral
loopback Chat Completions fixture. It uses a temporary provider file, not your personal configuration.
See `Builds/logs/Debug-agent.log`. To check the compile guards independently, build with `--features agent`
(no MCP HTTP transport) or `--features server` (no inference or replay). Default: `--features both`.
The wrapper checks the feature banner, including with `--no-build`.

For live inference create `~/.hise/mcp_playground.json` in your home directory, restrict access to your
user and keep it outside source control. Replace the model IDs with tool-capable models you have available.
The key is optional for local inference; an empty key omits the Authorization header. Hosted inference
sends the prompt, catalog and tool results to the selected provider and can incur charges.
HTTP works by default on loopback. For a trusted remote HTTP server set `"allowInsecureHttp": true`
on that provider and leave the key empty. Use HTTPS for remote bearer keys. Optional
`"reasoning_effort": "low"` is forwarded to the provider; omit it for models without reasoning controls.

```json
{
  "default": "local",
  "providers": {
    "local": { "baseUrl": "http://127.0.0.1:1234/v1", "model": "local-model-id" },
    "openrouter": {
      "baseUrl": "https://openrouter.ai/api/v1",
      "model": "provider/model-id",
      "apiKey": "REPLACE_LOCALLY"
    }
  }
}
```

From `tools/mcp_playground` after a Debug build:

```sh
Builds/MacOSX/build/Debug/mcp_playground --prompt "Make the reverb louder"
Builds/MacOSX/build/Debug/mcp_playground --provider openrouter --prompt "Load a dark preset" --summarize
```

Each command creates a fresh disposable synth. No MCP listener or running plugin is needed. The model
can inspect the controls and presets, submit one batch via `set_values` or propose `load_preset`.
Only `y` or `yes` approves the displayed preset operation. Enter or EOF rejects it. Approval expires
in 60 seconds; another write on the registry invalidates it. The wait holds no execution lock.
The model cannot edit again after a write callback starts, even if it fails. By default the verified
result ends the prompt. `--summarize` permits one final tool-free inference within the remaining budget;
if unavailable or invalid the original result stands. Limits: five inference requests, ten proposed tool
calls and 30 seconds of active time. The CLI reports counts and a tool transcript. No history is saved.

### Live M1a smoke check

From the repository root, opt in with `python3 tools/mcp_playground/buildandtest.py --live-prompt
"Set the reverb mix to 45% and leave all other controls unchanged."` (one line). The wrapper writes
`Builds/logs/Debug-live.log` and uses the default provider. No live calls run without this flag.

Observed with `glimmer15-vision`, low reasoning (abridged):

```text
Inference: 1
Call: list_controls {"search": "Reverb"}
Call: get_values {}
Inference: 2
Call: set_values {"values": {"ReverbMix": 0.45}}
Completed: inferences=2 calls=3
set_values: {"values": {"ReverbMix": 0.45, "FilterCutoff": 0.75, "Volume": 0.5}}
```

The less specific "Make the reverb louder" produced two reads and no write: the model considered
an unspecified amount ambiguous. A completed prompt is not by itself evidence of a successful edit.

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
