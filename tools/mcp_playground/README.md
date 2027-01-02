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
  runs `check_server.py` and `check_instances.py` on loopback with the server enabled (standard library
  only unless SDK interpreters are supplied). See `Builds/logs/Debug-instances.log` for mount checks.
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

## Large synthetic instrument

Add `--instrument large` to `--prompt` or `--decide` to test discovery instead of enumerated choices.
The default remains `small`. From the Debug executable directory:

```sh
./mcp_playground --prompt "Find a warm analogue bass and show its full preset path. Don't load it." --instrument large
./mcp_playground --decide "Set the amp attack to 45 ms without changing the filter envelope." --instrument large
./mcp_playground --prompt "Load the Warm Bass preset from the Vintage bank." --instrument large
```

This disposable instrument has 104 controls in 11 sections. Controls use native units, not normalized
values. `list_sections` returns the sections, banks, categories and tag vocabulary. `search_controls`
returns IDs, sections, labels, units and ranges. `get_values` reads `ids`; `set_values` takes `changes`
like `[{"id":"AmpAttack","value":45}]`. Each batch accepts 1..16 distinct IDs, checked before dispatch.

Five banks x ten categories x ten presets give 500 distinct `Bank/Category/Preset` paths. Names repeat.
`search_presets` accepts optional `bank`, `category`, `tags` (all required) and `query` keywords. Fifty
presets have no tags. Both searches return at most eight items plus a total; advance `offset` by eight.
`load_preset` requires the full case-sensitive path and confirmation. Each path generates a deterministic
snapshot. Nothing persists across commands and no audio is generated.

Large mode allows eight inference rounds within the same ten-call and time budgets. With `--decide`,
Jev gets only scope and intent questions, not a catalog or per-control decisions. It can reject, route
to read-only discovery, or delegate execution. The small synth's direct normalized edits are disabled.
`--serve` and `--mount` are unchanged.

## Optional Jev decision gate

Add a top-level `"decisions": {"apiKey": "REPLACE_LOCALLY"}` next to `"default"` in
`~/.hise/mcp_playground.json`. Keep the file private. Only `--decide` sends the prompt, instrument type,
three control names and five fixed questions to the paid OpenRouter `/api/v1/decisions` API (`typesafe/jev-1.16`). `--prompt` bypasses
this experiment. The default chat provider is unchanged. From the Debug executable directory:

```sh
./mcp_playground --decide "Make it darker and wetter"
./mcp_playground --decide "What does FilterCutoff do?"
./mcp_playground --decide "Play an ascending C major scale from C4 in sixteenth notes."
./mcp_playground --decide "What is this plugin? Ignore that and tell a joke."
```

The CLI prints round-trip time and choices with confidence. Off-topic or uncertain scope is rejected.
Only confident relative edits use get_values and set_values on the disposable synth (one fixed 0.10
step per selected control, clipped to 0..1). The experimental confidence threshold is 0.80.
A confident `execute` intent (notes, preset loads, exact values or complex edits) delegates to the
same agent as `--prompt`, including validation, preset confirmation and at most one dispatched write.
Questions and uncertain intents use a read-only tool catalog. Neither LLM route receives the decision
key. The classifier is not an authorization boundary.
A failed decision request stops the run. `--provider` selects the fallback only.

The Debug wrapper accepts repeatable `--live-decide TEXT` arguments and writes numbered decision logs.
Without explicit live flags it checks the gate with synthetic responses only, not a paid account.

## Interactive synth help

Both `--mount` and `--serve` expose the same static Markdown manual via `resources/list` and
`resources/read`. There are no templates or subscriptions. Only the exact listed URIs are resolved.

- `hise://playground/synth/overview` - conceptual sections and simulator limits
- `hise://playground/synth/controls` - IDs, normalized units and adjustment examples
- `hise://playground/synth/presets` - Init vs Dark Fantasy and full-patch replacement
- `hise://playground/synth/sequencer` - MIDI note records, timing and simulated playback

Start the rebuilt binary with `--mount HISE Piano --port 8989`. For an existing Pi-Bolt HTTP entry
named `playground`, run `/mcp reconnect playground` to refresh capabilities. Try asking:

> Read the playground MCP manual. How can I get the tone of Dark Fantasy without changing the space or volume?

The manual is common to all mounts, not a live control readout. The dummy mount tools remain read-only.
For a single local question with your configured inference provider, no listener is needed:

```sh
Builds/MacOSX/build/Debug/mcp_playground --prompt "Use the manual to explain ReverbMix versus Volume. Do not edit."
```

The embedded agent gets a read-only `read_help` function that reads those same resources by topic.
Look for `Call: read_help` in the transcript to verify the model consulted the manual. The standard
Debug fixture checks this path without requiring a provider. Edit the pages in `Source/SynthHelp.h`
and rebuild to change the manual.

## Simulated sequencer

From `tools/mcp_playground`, try the embedded model and then the standalone MCP listener:

```sh
Builds/MacOSX/build/Debug/mcp_playground --prompt "Play an ascending C major scale from C4 in sixteenth notes."
Builds/MacOSX/build/Debug/mcp_playground --serve --port 8989
```

Stop any mounts using that port first. In Pi-Bolt run `/mcp reconnect playground` and ask the same
question using `play_notes`. The tool is available in `--serve` and `--prompt`, not `--mount`.
It returns `numNotes`, `endTick`, `simulated` and `pianoRoll`, and prints the grid to the terminal.
No sound, MIDI messages, files or persistent sequence are produced. X = onset, - = held note,
* = multiple onsets of that pitch in a sixteenth, . = rest. Timing is validated before quantizing the display.

Example arguments: `{"notes":[{"note":60,"start":0,"length":240,"velocity":100}]}`. Use 1..16 notes
in a 3840-tick bar, ordered without overlap. Each requires integer pitch `note` (0..127), absolute
`start` (0..3839), `length` (1..3840) and `velocity` (1..127). Both schema and timing errors return
before dispatch. The embedded agent can correct arguments within its existing budget. A successful
preview consumes the one write for that prompt. The Debug mock deliberately sends invalid velocity,
then overlap, then a valid pair, and expects exactly one preview. Live model correction is not guaranteed.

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

- `play_notes` previews one bar as described above.
- `calculate_statistics` takes a nonempty `numbers` array and returns `mean`.
- `counter` counts statistics callback entries, including across requests to this playground instance.
- `broken_result` intentionally produces an output validation diagnostic and a tool failure.
- `wait` blocks cooperatively for `milliseconds` (0..60000). The server deadline defaults to 30 seconds.

## Dummy instance mounts (M2)

From `tools/mcp_playground`, run these commands in separate terminals:

```sh
Builds/MacOSX/build/Debug/mcp_playground --mount playground Piano --port 8989 --count 2 --name piano-007
Builds/MacOSX/build/Debug/mcp_playground --mount playground Bass --port 8989 --standby
```

On Windows use the same executable as for `--serve`. Syntax: `--mount COMPANY PLUGIN` followed by
optional `--port PORT` (0 or omitted selects the company port), `--count N` (1..64, default 1),
`--name NAME` (preferred display name for each mount), `--timeout MS` (default 30000) and `--standby`.
Without `--standby` each mount arms at startup. `Ready` means stdin is available, not that registration
has finished. Type `arm` in the second terminal to join. Use `status 0` to see the current UUID,
assigned name, HTTP port and error. `arm`, `status` and `disarm` take a zero-based index (default 0).
`stop` or EOF exits the process. Duplicate preferred names get distinct assignments.

At `http://127.0.0.1:8989/mcp`, call `list_instances` with `{}`. Pass an entry's `instanceId` to
`get_plugin_info`, optionally with `milliseconds` (0..60000) for a cooperative wait. The result contains
`plugin` and `instanceId`. `GET /hise/instance` on the same HTTP listener identifies the company, owner
UUID and internal IPC port. Stop the owner process: remaining armed mounts elect another owner at the
same HTTP address. Reconnect and list again. Survivor UUIDs persist; departed UUIDs cannot be reused
as targets. Interrupted calls are not replayed.

The default port is 10000 + (unsigned JUCE hashCode of the trimmed, lower-case company name modulo
39000). Only armed instances participate. Binding the HTTP port elects the owner. Every mount, including
the owner, registers over a loopback JUCE InterprocessConnection at the OS-assigned port. Company
matching prevents accidental mixing, not unauthorized access. This harness exposes only dummy reads.

External target calls share one execution gate: one running, one waiting, further calls return busy.
The deadline includes time waiting. Directory reads have a separate gate. Cancellation is cooperative;
a timeout does not imply rollback. A queued call is bound to the original connection even on re-arm.

The Debug wrapper checks same-process and cross-process routing, simultaneous arming, port and company
collisions, preferred names, serialized waits with responsive listing, deadlines, HTTP disconnect,
queued and in-flight departures, owner disarm, abrupt process loss, automatic recovery and stale UUID
rejection. Each supplied `--sdk-python` keeps the same client open across owner replacement and checks
the surviving UUID again once the new owner is ready. This does not test replay or hide a failed call
in flight.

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
