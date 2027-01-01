# Standing requirements - embedded-mcp

## Scope and ownership

Exported plugins opt in. No separate executable, IDE REST service or backend-only dependency is required.
The playground is a development harness. Use the [proposal](PROPOSAL.md) for examples and design context;
its HiseScript spelling is illustrative, not an accepted public API.

- `hi_tools` owns Streamable HTTP, SSE, JSON-RPC, sessions, tool/resource catalogs, validation, discovery,
  IPC and routing. A synchronous callback takes validated `juce::var` data and returns JSON-compatible
  data or an explicit failure. Supply cancellation and a deadline. No HISE scheduler dependency.
- `hi_scripting` owns `MCPConnection`, script registration, permission checks, live tool callbacks and
  the waiting adapter. Frontend integration owns editor actions. Editor closure must not destroy a mount.
- Keep the extracted shared implementation aligned with the [source revision](HISTORY.md). Coordinate any
  changes before editing shared files. Equal blobs are not common Git ancestry. Reconcile when the branches
  meet; the intended landing order is this feature on `develop` before `snex_fft`.

## Instance and session lifecycle

Mounting advertises a processor-owned runtime UUID, name and loopback IPC endpoint. It does not start HTTP.
One explicitly started owner serves a fixed company endpoint, discovers itself and other mounts, and
maintains selections per session. Capture a target UUID when accepting a call. Never redirect queued work.
On target loss require explicit reselection. Owner destruction stops service without automatic failover;
other mounts keep advertising and explicit restart reconstructs the registry.

Use loopback for HTTP, local discovery and IPC. Validate HTTP Origin. Company identity and loopback do not
establish authorization. Enforce permissions on the target, not merely in discovery or on the owner.
No writable surface, including custom tools or overrides, before the M7 decisions are enforced.

## Contracts and errors

- Use JUCE JSON and `var`. Check parse results and strict wire syntax separately from parsed value checks.
  Reject non-JSON values and unsupported schema constraints rather than silently dropping them.
- One validated definition per input and declared output drives runtime checks and discovery. Import custom
  schemas once. Use separate roots per worker; wrapper copies alias state. Serialize calls per instance,
  not company-wide. Use `ScopedEvaluator` for cleanup. Publish detached descriptors and response data.
- Malformed JSON, invalid envelopes and unknown tools are protocol errors. Invalid arguments are tool
  failures before dispatch with concrete field/index paths. Check semantic constraints before mutation.
  Validate successful output before `structuredContent`, with serialized text fallback. On mismatch return
  a tool error and developer diagnostic. Do not promise rollback. Application `success` is not `isError`.
- Keep OpenAPI-specific formats and HTTP envelopes out of JSON Schema. Defaults are annotations. For the
  supported subset and legacy differences see [ValidatedSchema.md](../../../hi_tools/hi_tools/ValidatedSchema.md).

## Live completion

Follow the [execution contract](PROPOSAL.md#execution-and-completion-decided) and the existing
[threading model](../../development/threading-system.md). Validate on the target's worker, dispatch
`handleMcpRequest` via `JavascriptThreadPool::Task::HiPriorityCallbackExecution`, wait for callback return,
then wait for all suspension tickets on the target `MainController` to clear. This includes unrelated work
on that instance, not work on other instances. The target performs both waits even for remote calls.

Only the request worker waits. Keep receive paths responsive. No network-thread script access, new waiting
ticket, per-request counters, promises or manual suspension by the dispatcher. Bound both waits and wake on
shutdown or destruction. `waitForClearance` is a proposed helper, not an existing API. Preserve operation
errors independently. Timeout does not imply cancellation of a started edit. Completion does not imply a
repaint, an audio block, timer execution or end of playback. Immutable worker-owned resources can bypass HISE.

## Decisions still open

Confirm the public registration and override API, supported client/protocol combinations, authorization,
IPC trust, consent, writable controls, preset overwrite and undo policies before shipping those surfaces.
See [implementation references](PROPOSAL.md#implementation-references) for source paths and protocol links.


## Refinements - Contract updates

- M0: Use the standalone MCP playground as the destination validator test host, bringing its creation forward from M1 instead of relying on an existing HISE host.

- M1: Support the playground on both macOS and Windows with Xcode and VS2026 exporters.

- M1: Permit autonomous playground builds and tests as an exception to the repository's maintainer-only rule. Keep the exception limited to the MCP playground.

- M1: Move the vendored cpp-httplib header into hi_tools, share it with the backend REST server and isolate MCP HTTP transport compilation in hi_tools_02.cpp.

- Project: Guard MCP server code with HISE_INCLUDE_MCP_SERVER. Force it on for USE_BACKEND and default it off for USE_FRONTEND, with opt-in through Extra Definitions. Scripting API creation must report an error when support is disabled.

- M1: Execute tool calls synchronously on HTTP workers rather than dedicated execution threads. Use deadline-aware per-instance serialization while keeping initialization, ping, catalog reads and cancellation independent of the execution lock.

- M1: Support MCP 2026-07-28 and thin legacy adapters for 2025-11-25 and 2025-06-18 on one endpoint, sharing a stateless core. Replace mandatory session IDs and initialization with revision-specific lifecycle handling. Verify interoperability with official Python SDK v2 and v1 clients.

- Project: Use explicit instance UUIDs on targeted requests in both protocol eras instead of session-based selection and implicit current-instance routing. This supersedes the session selection requirements in M2 and M3. Revisit M4 catalog discovery and notifications for stateless clients; the custom tool catalog design remains open.

- M1: Keep MCP protocol handling transport-independent. The embedded agent can call the local MCP handler in-process without HTTP, using the same protocol as external agents rather than bypassing MCP through direct registry access.

- Project: Develop the optional embedded agent alongside MCP in this project rather than as a separate downstream project. Guard agent-specific code with HISE_INCLUDE_EMBEDDED_AGENT, separate from HISE_INCLUDE_MCP_SERVER.

- Project: Limit the embedded agent to one user prompt and one final result. Allow bounded internal inference and tool-call rounds instead of requiring a single inference request. Multi-turn user interaction belongs to external agents.

- Project: Use two internal agent operations: do_inference calls the inference endpoint over HTTP, preferably with JUCE networking, and mcp_tool invokes the plugin's local MCP protocol handler.

- M1a: Use an abstract InferenceClient with a production OpenAI-compatible implementation and a replay implementation compiled only for unit tests. Prefer inheritance over injected callbacks. Run the agent synchronously on the caller's thread with cancellation and optional progress listeners. Exercise the real MCP handler in tests.

- M1a: Expose MCP descriptors as native model functions automatically, prefer structured results and route calls through MCP. Give embedded and external agents identical tool access and target-side permissions, including custom HiseScript tools and overrides. Exclude instance discovery and bind embedded calls internally to the local instance. No separate visibility registry.

- M1a: Allow bounded read-only reasoning with multiple reads per inference, then at most one mutating operation per prompt. Gather information before submitting one batch of changes. No iterative refinement or retries after dispatching a write. Allow configurable deterministic completion or a final summarization inference with tools disabled.

- M1a: Configure confirmation per tool rather than globally, with developer-defined UX and overridable defaults. Default to confirmation for preset loads, preset saves and custom mutations, but not reads, control highlighting or value changes. Mandatory authorization and consent still apply. Freeze the proposed operation without holding a worker or execution lock, revalidate on approval and execute only the approved operation. Rejection ends the request.

- M1a: Use a playground-only provider configuration in ~/.hise/mcp_playground.json outside the repository instead of environment-only configuration. Support named providers, a default provider and CLI selection. Pass configuration to the inference client, omit authorization for empty keys and require no credentials or configuration for replay tests. Defer exported plugin provider and credential management to scripting API design.

- M1a: Use local inference or OpenRouter with an inexpensive tool-calling model for live development through OpenAI-compatible Chat Completions. This replaces the initial plan to use a personal OpenAI account for hosted testing. Exclude subscription OAuth, Pi-Bolt credential reuse and Responses API integration from M1a.
