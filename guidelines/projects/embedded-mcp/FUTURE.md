# Outstanding work - embedded-mcp

## M0 - Verify the extracted validation baseline

- Use the destination checkout, pinned JUCE and a maintainer-approved test host with `HI_RUN_UNIT_TESTS=1`.
  Run both registered JUCE suites: `JSON Validator tests` and `JSON Schema tests`. Check registration
  explicitly; a runner selecting zero tests is not evidence. Record host, revision, counts and failures.
- Confirm legacy behavior, strict types and bounds, nested paths, detached schema round trips and OpenAPI
  responses. Verify the production include path with unit tests disabled. Do not copy the SNEX runner.
- Keep the baseline commit isolated. If destination compatibility requires edits, document the difference
  and coordinate it with the original implementation instead of changing either copy silently.

- Sync progress: archive - [History](HISTORY.md#m0---verify-the-extracted-validation-baseline)

- Sync progress: JUCE was reset to the pinned 2959db9 revision, restoring the bundled Projucer executable.

- M0 accepted on [macOS arm64 evidence](HISTORY.md#destination-verification---macos-arm64).
  Follow-up: verify Windows VS2026 x64 with `py -3 tools/mcp_playground/buildandtest.py --config both`.

## M1 - Prove a standalone hi_tools server with a real MCP client

- Create `tools/mcp_playground/` as a minimal Projucer console target using only `hi_tools` and its required
  dependencies. Record reproducible build and launch instructions. No plugin, scripting, discovery or IPC.
- Serve loopback Streamable HTTP with strict JSON POST responses, initialization and version/capability
  negotiation, `notifications/initialized`, session IDs, `ping`, `tools/list` and `tools/call`. Return 405
  for GET until SSE exists. Do not advertise catalog notifications yet.
- Connect a real MCP client and record its version and transcript. List generated schemas and invoke a
  fixed native tool. Verify malformed wire input, invalid envelopes and unknown tools separately from
  indexed argument errors. Count callback entries to prove invalid input never dispatches.
- Test a deliberately invalid result, detached structured/text responses, independent sessions, a blocking
  dummy callback, deadline and bounded shutdown. Preserve the [protocol contract](SPEC.md#contracts-and-errors).

- Sync progress: archive - [History](HISTORY.md#m1---prove-a-standalone-hi_tools-server-with-a-real-mcp-client)

## M2 - Discover mounts and route session calls over local IPC

- Implement the [discovery design](PROPOSAL.md#local-discovery-and-routing). Keep JUCE LAN behavior by
  default. Confirm the local-only option, exposed advertiser UUID, reported bind failures and actual IPC
  port on the pinned JUCE revision. Keep escaped advertisements within the 1023-byte receive limit.
- Use dummy mounts to verify owner self-discovery, company filtering, timeout removal, session selection,
  queued-call identity, reselection on disappearance and explicit restart. Test same-process and separate
  process routes where permitted. Demonstrate that blocking one target does not stall another.

## M3 - Verify read-only selection across exported instances

- Mount processor-owned endpoints in two exported instances, including different plugins of one company.
  Verify `list_instances`, `select_instance`, `get_current_instance` and `get_plugin_info` with two clients.
- Verify editor closure, target destruction, owner destruction, restart and cross-process discovery in a
  supported host. Record platform restrictions. Use immutable instance metadata only; no writable tools.

## M4 - Publish per-session catalogs and change notifications

- Add SSE and session-scoped tool and resource catalogs. Advertise only supported capabilities. Change
  targets and verify `notifications/tools/list_changed` and `notifications/resources/list_changed` where
  applicable. Verify another session's selection and catalog remain unchanged.
- Test disconnects, session teardown, cancellation and pending responses. Confirm clients can rediscover
  an unfamiliar target's descriptors without sharing live metadata or scripting objects.

## M5 - Bind HiseScript tools and verify completion on the target

- Review the [proposed API](PROPOSAL.md#proposed-hisescript-api) and [custom registrations](PROPOSAL.md#custom-tools-and-overrides).
  Define callback ownership through recompilation and teardown. Validate custom schemas at registration.
  Keep custom execution in controlled tests until M7 is enforced; read-only hints do not grant permission.
- Implement the [two bounded waits](SPEC.md#live-completion) and prove order with deliberately delayed
  loading, overlapping tickets, another busy instance and target destruction. Exercise local and remote
  dispatch. Verify callback failure, output mismatch and timeout remain distinguishable.

## M6 - Expose registered controls and authored documentation

- Implement read-only `list_controls`, `describe_controls`, `get_values`, `list_docs` and `get_doc`.
  Compare metadata and current values with registered components. Exclude unregistered controls.
- Publish the same authored Markdown as resources and tools. Exercise filtering, field projections,
  offset/limit and total counts independently of protocol pagination. Verify editor-closed behavior.
  Follow [query conventions](PROPOSAL.md#documentation-and-query-conventions).

## M7 - Decide authorization, IPC trust and end-user consent

- Review consent, client authorization, local IPC peer trust, revocation and permissions on the target.
  Decide how custom callbacks and overrides are authorized. Do not infer safety from company names,
  annotations, loopback addresses or component registration.
- Record decisions in SPEC.md. Demonstrate denied operations never reach a callback, changes take effect
  on existing sessions and direct and relayed operations follow the same policy. Keep writes disabled
  until the agreed controls are implemented and verified.

## M8 - Enable authorized control edits and preset management

- Implement `set_values`, `reset_values`, supported undo/redo and preset list, current, load and save.
  Use plugin-relative identifiers. Verify overwrite policy and independent read/write permissions.
- Compare UI and tool edits including callbacks and undo. Follow preset loads immediately with reads.
  Repeat with a custom tool loading several sample maps. Verify tickets cover the observable state,
  including overlapping UI work. A different target's load must not delay completion.
- Verify custom tool and override behavior with the [note-record example](PROPOSAL.md#example-play-a-phrase-from-note-records).
  Distinguish invalid fields, semantic rejection before mutation, and playback acknowledgment.

## M9 - Verify editor actions and exported plugin lifecycle

- Add `show_control` and `show_message` with frontend navigation, highlighting and custom UI overrides.
  Report a closed editor explicitly. Verify non-UI calls remain available across editor recreation.
- Repeat the [verification matrix](PROPOSAL.md#verification-priorities) across exported plugins, including
  timeout, unmount and owner shutdown during active calls. Confirm opt-out and no IDE or helper process
  requirement. Publish tested host/client versions, permissions, examples and known limitations.
