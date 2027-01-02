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

## M2a - Decision model prototyping

Playground only. Keep M2 focused on multi-instance IPC. M2a builds on M1a and is not a prerequisite
for M3. No production provider dependency, HiseScript API or exported plugin changes.

### Interview and existing evidence

- Keep `--prompt` as the generative baseline. `--decide` opts into paid OpenRouter Jev judgments.
  The small synth demonstrated rejection, direct relative edits, read-only help and delegated execution.
  Adding instrument context improved the initial five-prompt sample from four to five correct routes.
  This is exploratory evidence, not a general accuracy claim.
- Reuse the shared Markdown manual, simulated `play_notes` validation and large synthetic instrument:
  104 native-unit controls, 500 Bank/Category/Preset paths, optional tags and paged discovery.
  Large mode currently uses Jev for scope and intent only. Context selection is not implemented.

### Next experiment and acceptance checks

- Compare on-demand discovery with Jev selecting relevant sections from compact metadata. Assemble
  bounded initial context locally from relevant descriptions, current values and documentation.
  Keep the same permitted discovery tools available when a relevant section is missed. Relevance
  must not change authorization, validation, confirmation or the one-write limit.
- Use matched prompts and the same generative model and tool permissions. Include ambiguous edits,
  documentation questions and preset searches. Record correctness, total input tokens, inference
  rounds and end-to-end latency including decision overhead. Distinguish measured and estimated data.
- Keep automated checks offline with fixtures and live inference explicitly opt-in. Record whether
  context selection earns its cost; retaining on-demand discovery alone is a valid outcome.

- Sync progress: archive - [History](HISTORY.md#m2a---decision-model-prototyping)

- Sync progress: Live NInfer retrieved the presets manual on its first call and returned the exact Dark Fantasy values without loading the preset.

- Sync progress: Maintainer judged the structured input and validation experiment a pass. This does not constitute M2a sign-off.

- Sync progress: Live four-route checks measured Jev round trips of 408 ms for delegated MIDI execution, 339 ms for direct editing, 333 ms for read-only help and 322 ms for rejection. Debug and Release checks passed.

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
