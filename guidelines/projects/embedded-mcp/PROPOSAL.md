# Embedded MCP support for HISE plugins

Let an AI agent explain a plugin, point out controls, edit sounds and manage presets. Developers opt in via
HiseScript. One embedded server can control multiple mounted instances of different plugins from the same
company. Exported plugins require neither a separate executable nor the HISE IDE's REST server.

## Architecture and lifecycle

- Mounting makes an instance discoverable. Each mount has a runtime UUID, human-readable name and local IPC
  endpoint. Mounting does not start an MCP server. The mount belongs to the processor, not the editor.
- Explicitly starting the server makes one instance the owner. Clients connect to a fixed company endpoint
  such as `http://127.0.0.1:8989/mcp` using MCP JSON-RPC over Streamable HTTP.
- Only the owner needs a discovery listener. It discovers all mounted instances, including itself.
  `select_instance` sets the target per MCP session. Resolve the UUID when accepting a call. Never redirect
  queued work to a new selection. If the target disappears, require explicit reselection.
- Destroying the owner takes the server offline. No ownership transfer. Other mounts keep advertising.
  On explicit restart the server rebuilds its registry from announcements.

## Module boundary (decided)

- `hi_tools` owns the reusable MCP server: HTTP and SSE, JSON-RPC, initialization, sessions, tool and
  resource catalogs, validation, discovery, routing and IPC. No dependency on `hi_backend`, `hi_core`,
  `MainController`, `JavascriptProcessor` or the HISE threading model.
- To `hi_tools`, a tool is a synchronous callback taking validated `juce::var` arguments and returning
  JSON-compatible data or an explicit failure. Provide a deadline and cancellation signal so a callback
  can interrupt its waits. A playground tool can just return a value. No scheduler is required by the API.
- `hi_scripting` implements `MCPConnection`, registers the plugin tools and supplies the blocking adapter
  for live HISE work. It owns scripting dispatch and both waits described below. Editor-specific actions
  use the frontend integration. Neither the generic server nor the script author manages suspension.

## JSON and tool contracts (decided)

Use `juce::JSON` and `juce::var` throughout, not a second JSON library. Check parse results and strict wire
syntax at the transport boundary; the current JUCE parser accepts some non-JSON input. Reject non-JSON
values such as `undefined`, functions, buffers and non-finite numbers before serialization.

Use one `ValidatedJSON` definition per input and declared output for both discovery and runtime checks.
Native tools define metadata in C++. For custom tools, import the developer's `inputSchema` and optional
`outputSchema` once at registration. Reject unsupported constraints with a path and explanation rather
than advertising checks the server cannot enforce.

```text
Native metadata <--> shared JSON Schema adapter <--> HiseScript schema objects
                              |
                 +------------+------------+
                 |                         |
          MCP tools/list            OpenAPI 3.0.3 exporter
       inputSchema/outputSchema     requestBody/responses
```

Share recursive field conversion with `ValidatedOpenAPI.h`, not its HTTP envelope. Keep dialect-specific
rules in the respective exporters. Round-trip supported validation semantics, including nested objects,
arrays of records, string enums, required fields, descriptions and defaults. A schema default is not an
instruction to mutate a request.

Extend `ValidatedJSON` additively: expose its structured `Error` (category, path and detail), support
booleans, `minimum`/`maximum`, `minItems`/`maxItems` and `additionalProperties`. Make strict JSON semantics
opt-in. Distinguish booleans from integers, accept integral numbers where appropriate and distinguish an
absent key from explicit null. In JSON Schema mode a required array can be empty unless constrained, and
extra properties are allowed unless restricted. Preserve existing behavior for legacy metadata consumers.

Serialize tool calls per mounted instance, not globally across the company. Use the same execution worker
for synchronous input and output validation. `ValidatedJSON` stores evaluated values on its metadata tree;
wrapper copies alias that tree. Give each endpoint exclusive validator roots, use `ScopedEvaluator` for
cleanup and publish detached discovery descriptors. Do not share live evaluation state between workers.
No stateless validator rewrite or new validation locks are needed.

- Malformed JSON, invalid JSON-RPC envelopes and unknown tools use protocol errors.
- Invalid tool arguments return `isError: true` with actionable text before any HISE dispatch. Preserve
  paths such as `play_notes.notes[2].velocity`. Check live permissions and musical constraints in the tool.
- Validate successful results against the declared output schema before sending `structuredContent`.
  Include a serialized text fallback for older clients. On mismatch, report a tool failure and a developer
  diagnostic, not invalid structured output. An output error does not roll back an edit.

## Execution and completion (decided)

An MCP tool enters HISE like a UI control callback. The MCP request worker waits for the result. HISE keeps
its existing scheduling, voice suspension and loading behavior. The same rule applies to native tools,
HiseScript overrides and custom tools, whether the target is local or reached over IPC.

1. Parse JSON-RPC, resolve the target and validate tool input on its MCP worker. Return directly for requests
   that need no live HISE state, such as a ping or `resources/read` on an immutable document already available
   to the worker. Do not access live script objects from a network thread.
2. For HISE work, enqueue `handleMcpRequest` on the target processor's `JavascriptThreadPool` using
   `Task::HiPriorityCallbackExecution`. The worker waits for the callback to finish, for example on a
   `WaitableEvent`. Keep the listener and IPC receive path able to process traffic while the worker waits.
3. Run the tool on the scripting thread. Use normal HISE APIs. If an operation needs suspended audio, the
   underlying API uses `killVoicesAndCall()` as usual. The MCP dispatcher does not choose a loading thread,
   suspend audio itself or require the tool to return a promise.
4. After the callback returns, wait for **global suspension clearance on the target MainController**. If
   there are no outstanding tickets this step returns immediately. Otherwise wait until all tickets clear,
   including those held by unrelated work on that instance. Do not wait on other mounted instances.
5. The adapter returns detached response data, not live script objects. Validate the output on the MCP
   worker, then serialize and reply. A remote endpoint completes these steps before replying over IPC.
   The owner's own loading state is irrelevant.

```text
UI:   ScriptButton click -> high-priority control callback -> Engine.loadUserPreset()
MCP:  parsed tool call   -> high-priority handleMcpRequest -> Engine.loadUserPreset()
                                                               |
                                               killAndCallOnLoadingThread()
                                                               |
                                               suspended preset restoration

MCP worker: validate input -> [wait for callback -> wait for clearance] -> validate output -> reply
                              [        HISE adapter only             ]
```

### Reuse the existing suspension lifecycle

`SampleManager::addDeferredFunction()` queues a `SampleFunction` that owns a `SuspendHelpers::ScopedTicket`.
The ticket is acquired when the work is queued, not when loading starts. This matters when the scripting
callback returns before the loading thread runs. Waiting for callback return first prevents an early
clearance check before the callback has even submitted its work. Synchronous work is already covered by
callback completion.

This follows HISE's instance-wide preloading convention: a panel showing progress does not need to know
which control started the load. Likewise MCP does not need to attribute suspension tickets to a request.
**No per-request task counter, execution context propagation or per-tool asynchronous completion API.**
Do not acquire another suspension ticket for the waiting worker; it would prevent clearance itself.

Use the existing `KillStateHandler` ticket state behind a generic bounded wait (proposed `waitForClearance`,
not an existing public API). `checkForClearance()` currently checks the pending tickets. Preload listeners
can provide progress feedback, but a UI notification is not the completion condition. Only the request
worker waits on behalf of MCP. Never block the audio, scripting, loading or message thread waiting for MCP.

Bound both waits and wake pending workers on shutdown or target destruction. Timeout is not proof that a
started edit was cancelled. Clearance means outstanding suspension work has drained, not that every operation
succeeded, audio has processed another block, the editor has repainted or arbitrary future timers have fired.
Preserve tool errors separately from completion. Verify that preset and sample map preparation hold tickets
through the point where a subsequent read can observe the loaded state.

## Local discovery and routing

Add `localOnly = false` to JUCE's `NetworkServiceDiscovery::Advertiser` and `AvailableServiceList`. In local
mode bind to `127.0.0.1` and send announcements directly there without enumerating LAN interfaces. Preserve
existing LAN behavior otherwise. Expose the advertiser UUID and report listener bind failures.

Use a company-specific XML-safe `serviceTypeUID` and fixed UDP discovery port. Reuse JUCE's periodic
announcements, timeout removal, thread-safe list and `onChange`. Encode compact plugin metadata and the
instance name as JSON in `serviceDescription`. Keep the escaped XML packet within JUCE's 1023-byte receive
limit. Advertise the OS-assigned port from `InterprocessConnectionServer::beginWaitingForSocket(0, "127.0.0.1")`
and `getBoundPort()`. Route calls using `InterprocessConnection`, including across DAW processes where allowed.

Company filtering is not authentication. Restrict HTTP and IPC to loopback, validate HTTP Origin and enforce
permissions in the target plugin. Client authorization, IPC trust and end-user consent remain open decisions.

## Proposed HiseScript API

Illustrative only. All mounted instances run the registration code. Only the chosen owner starts the server.

```javascript
const var mcp = Engine.createMCPConnection();

mcp.setInstanceName("Lead Synth");
mcp.setDescription("A vintage analogue synthesizer");
mcp.registerComponents(Content.getAllComponents(".*"));
mcp.setPresetAccess(true, true); // Read, write
mcp.addDocumentation("overview", "Plugin Overview", "Start here.", overviewMarkdown);
mcp.mount();

// Explicit owner action, separate from mounting:
mcp.startServer(8989);
```

## Standard tools

- `list_instances`, `select_instance(id)`, `get_current_instance`: discover, switch and confirm the session target.
- `get_plugin_info`: name, version, developer, description and usage instructions.
- `list_controls`, `describe_controls`: lightweight discovery by name or group, then metadata for selected IDs.
- `get_values`, `set_values`, `reset_values`: read, change or restore defaults for one or more controls.
  Trigger normal control callbacks on edits. Registration alone should not grant arbitrary action buttons
  write access.
- `show_control`, `show_message`: navigate and highlight, or display an in-plugin message. Report when the
  editor is closed. Do not tie non-UI tools to editor lifetime.
- `list_presets`, `get_current_preset`, `load_preset`, `save_preset`: manage user presets subject to configured
  access. Use plugin-relative preset identifiers and enforce overwrite policy.
- `undo`, `redo`: navigate supported plugin edit history, not a separate agent history.
- `list_docs`, `get_doc(id)`: discover authored help and retrieve individual Markdown documents.

Derive metadata from registered `ScriptComponent` objects: ID, type, range, step, current and default values,
tooltip, options, visibility and enabled state. Keep discovery summaries small and provide details on demand.

## Custom tools and overrides

```javascript
inline function randomizeSynth(args)
{
    randomizeParameters(args.amount, args.preservePitch);
    return {"success": true};
}

mcp.addTool({
    "name": "randomize_synth",
    "description": "Randomize the synthesizer sound",
    "inputSchema": {
        "type": "object",
        "properties": {
            "amount": {"type": "number", "minimum": 0, "maximum": 1},
            "preservePitch": {"type": "boolean"}
        },
        "required": ["amount", "preservePitch"]
    }
}, randomizeSynth);

inline function showControl(args)
{
    switchToPage(getPageForComponent(args.id));
    highlightComponent(args.id);
    return true;
}

mcp.setToolCallback("show_control", showControl);
```

Callbacks receive validated arguments and return JSON-compatible results. HISE handles protocol details.
Custom registrations may include `outputSchema` and `annotations`. Overrides support plugin-specific tabs
and custom-painted UI. On selection changes, update the session's tool list and send
`notifications/tools/list_changed`. The owner need not know other plugins' custom tools in advance.

### Example: play a phrase from note records

For "Please play a C-major scale in 16th notes", let the agent specify one record per note. The developer
creates both events, so the agent cannot forget a note-off. This example deliberately accepts a single
melodic line. Use a dedicated, initially empty `MidiPlayer1` with looping disabled. Run this setup once
before `mcp.mount()` using the connection above. The MCP methods are proposed; the MIDI methods exist.

```javascript
const var player = Synth.getMidiPlayer("MidiPlayer1");
player.setUseTimestampInTicks(true);
player.create(4, 4, 1);

inline function makeNoteEvent(note, isOn)
{
    local m = Engine.createMessageHolder();
    m.setType(isOn ? m.NoteOn : m.NoteOff);
    m.setChannel(1);
    m.setNoteNumber(note.note);
    m.setVelocity(isOn ? note.velocity : 0);
    m.setTimestamp(isOn ? note.start : note.start + note.length);
    return m;
}

inline function playNotes(args)
{
    local messages = [];
    local endTick = 0;

    for (n in args.notes)
    {
        // Check relationships between fields before changing the player.
        if (n.start < endTick || n.start + n.length > 3840)
            return {"success": false, "numNotes": 0, "numEvents": 0,
                    "message": "Use ordered, non-overlapping notes ending by tick 3840."};

        messages.push(makeNoteEvent(n, true));
        messages.push(makeNoteEvent(n, false));
        endTick = n.start + n.length;
    }

    player.stop(0);
    player.flushMessageList(messages);
    player.setPlaybackPosition(0);
    local ok = player.play(0);

    return {"success": ok, "numNotes": args.notes.length, "numEvents": messages.length,
            "message": ok ? "Playback started." : "Sequence replaced but playback failed."};
}

mcp.addTool({
    "name": "play_notes",
    "description": "Replace and play one 4/4 bar. Ordered, non-overlapping notes. "
                 + "960 ticks per quarter, 240 per sixteenth. End by tick 3840.",
    "inputSchema": {
        "type": "object",
        "properties": {
            "notes": {
                "type": "array", "minItems": 1, "maxItems": 256,
                "items": {
                    "type": "object",
                    "properties": {
                        "note": {"type": "integer", "minimum": 0, "maximum": 127,
                                 "description": "MIDI note number; middle C is 60."},
                        "start": {"type": "integer", "minimum": 0, "maximum": 3839,
                                  "description": "Absolute start in ticks from the bar start."},
                        "length": {"type": "integer", "minimum": 1, "maximum": 3840,
                                   "description": "Duration in ticks."},
                        "velocity": {"type": "integer", "minimum": 1, "maximum": 127}
                    },
                    "required": ["note", "start", "length", "velocity"],
                    "additionalProperties": false
                }
            }
        },
        "required": ["notes"],
        "additionalProperties": false
    },
    "outputSchema": {
        "type": "object",
        "properties": {
            "success": {"type": "boolean"},
            "numNotes": {"type": "integer", "minimum": 0},
            "numEvents": {"type": "integer", "minimum": 0},
            "message": {"type": "string"}
        },
        "required": ["success", "numNotes", "numEvents", "message"],
        "additionalProperties": false
    },
    "annotations": {"readOnlyHint": false, "destructiveHint": true}
}, playNotes);
```

Example `tools/call` arguments for `play_notes`:

```json
{
    "notes": [
        {"note": 60, "start": 0,    "length": 240, "velocity": 100},
        {"note": 62, "start": 240,  "length": 240, "velocity": 100},
        {"note": 64, "start": 480,  "length": 240, "velocity": 100},
        {"note": 65, "start": 720,  "length": 240, "velocity": 100},
        {"note": 67, "start": 960,  "length": 240, "velocity": 100},
        {"note": 69, "start": 1200, "length": 240, "velocity": 100},
        {"note": 71, "start": 1440, "length": 240, "velocity": 100},
        {"note": 72, "start": 1680, "length": 240, "velocity": 100}
    ]
}
```

Expected `structuredContent` when playback starts:

```json
{"success": true, "numNotes": 8, "numEvents": 16, "message": "Playback started."}
```

The phrase ends at tick 1920, halfway through the bar. Completion acknowledges starting playback, not
hearing the final note. A velocity of 150 fails schema validation before the callback runs. Overlap is a
musical rule checked by the callback before replacing the sequence. Its `success` field is application data,
not the MCP `isError` flag.

## Documentation and query conventions

Expose one authored registry as both MCP Resources (`resources/list`, `resources/read`, `text/markdown`)
and tools for clients that do not surface resources. `list_docs` returns IDs, titles and short descriptions;
`get_doc` returns full Markdown. Example URI: `hise://plugin/overview`. Send
`notifications/resources/list_changed` when the catalog changes.

Use JSON Schema `inputSchema` for arguments and `outputSchema` with `structuredContent` for standard
structured results. Keep authored text as Markdown. Support optional `search`, `fields`, `limit` and `offset`
on collection tools, plus relevant filters such as `group`, `type`, `visible` and `enabled`. These are HISE
tool arguments, distinct from MCP cursor pagination for protocol lists. Example `list_controls` call:

```json
{"search":"filter","fields":["id","value"],"limit":2,"offset":0}
```

```json
{"items":[{"id":"FilterFreq","value":1200},{"id":"FilterRes","value":0.4}],"total":42,"offset":0,"hasMore":true}
```

Set `readOnlyHint` for queries, `destructiveHint` for operations that can discard edits or overwrite presets,
and `idempotentHint` where accurate. Hints are advisory, not access control.

## Implementation order

### Prerequisite: shared validation baseline on `snex_fft`

Finish the general-purpose validation and schema work here first. Cover legacy SNEX behavior, strict JSON
edge cases, nested error paths, schema round trips and OpenAPI output with tests. Keep MCP code out of
this baseline. Record the source revision once ready.

On a separate machine, branch `feature/mcp` from a clean `develop`. Extract `ValidatedJSON.h`,
`ValidatedJSON.cpp`, `ValidatedOpenAPI.h`, the new shared schema adapter and any companion tests from that
revision under `hi_tools/hi_tools/`. Apply just the necessary module includes in `hi_tools/hi_tools.h` and
`hi_tools/hi_tools_01.cpp`. Do not cherry-pick unrelated SNEX changes or replace the entire unity files.
Keep the identical extraction as a separate baseline commit and verify it against develop's JUCE revision.
Avoid independent edits to the shared files until reconciliation. Identical contents are not shared Git
ancestry. The goal is to land MCP on `develop` before merging `snex_fft`.

### M1: standalone MCP playground

Create a minimal Projucer console app in `tools/mcp_playground/` with `hi_tools` and its required dependencies
only. This is a development harness, not a runtime dependency. Serve loopback Streamable HTTP with JSON-RPC,
`initialize`, capability and protocol negotiation, `notifications/initialized`, session IDs, `ping`,
`tools/list` and `tools/call`. Start with a fixed catalog of dummy native tools and JSON POST responses.
Until SSE is available, return 405 for GET and do not advertise change notifications.

Acceptance: a real MCP client initializes, discovers generated schemas and calls a tool. Invalid input must
identify the offending field without invoking the callback. A deliberately broken result must exercise
output diagnostics. Check independent sessions and a blocking dummy callback with bounded shutdown.
No plugin, audio engine, scripting processor, discovery or IPC is required for this milestone.

### After the playground

Add discovery and routing, then prove read-only selection across exported instances. Add dynamic catalogs
and SSE notifications, HiseScript registration, controls, documentation, edits, presets and UI support.
Resolve client authorization and IPC trust before exposing writable tools.

## Verification priorities

- Compare a UI edit and an MCP edit on the same control, including its normal callback and undo behavior.
- Follow `load_preset` immediately with `get_values`. Repeat with a custom tool loading multiple sample maps.
  Check that the response waits even when the loading thread starts after the scripting callback returns.
- Start overlapping UI and MCP loads on one instance. Both must drain before the MCP response. Loading on a
  different instance must not delay it. Verify the same behavior across processes.
- Exercise timeout, unmount and owner destruction while waiting. Verify session isolation, explicit reselection
  and registry rebuilding after restart. Check exported-plugin behavior with the editor open and closed.

## Implementation references

- `JUCE/modules/juce_events/interprocess/juce_NetworkServiceDiscovery.{h,cpp}` - loopback discovery.
- `hi_scripting/scripting/ScriptProcessor.{h,cpp}` - control dispatch and high-priority jobs.
- `hi_scripting/scripting/api/ScriptingApiContent.h` - component metadata.
- `hi_core/hi_core/LockHelpers.{h,cpp}`, `KillStateHandler.cpp`, `SampleManager.cpp` - tickets and loading.
- `hi_core/hi_core/PresetHandler.h`, `UserPresetHandler.cpp` - preset helpers and deferred restoration.
- `hi_frontend/frontend/FrontendProcessorEditor.cpp` - AAX highlight precedent.
- MCP 2025-11-25: [Transports](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports),
  [Tools](https://modelcontextprotocol.io/specification/2025-11-25/server/tools),
  [Resources](https://modelcontextprotocol.io/specification/2025-11-25/server/resources).
