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


## M0 - Verify the extracted validation baseline

### Implementation reflection

#### Friction

- The bundled Projucer lacked its executable and Info.plist. Resetting the locally modified JUCE checkout to the existing HISE pin restored the executable without changing the dependency revision.
- The active session retained the original prohibition on running builds and tests after CLAUDE.md was updated, limiting automation verification to static checks until a fresh session.

<!-- end implementation reflection -->

- archive: Created tools/mcp_playground/mcp_playground.jucer as a standalone validator host with automatic Debug suite execution and registration counts. Shared validator files were unchanged.


- archive: Updated CLAUDE.md and added documented buildandtest.py automation for Xcode and VS2026 with filtered output, full logs and test count checks. Python syntax and Xcode target settings were checked; runtime verification awaits a fresh session with updated rules.

### Destination verification - macOS arm64

- Host: `tools/mcp_playground` on macOS 14.6.1 (23G93), Xcode project, JUCE v6.1.3.
  Revisions from the handoff: validator extraction `52edd3e0332b7033b1fe8d565f41b453ee385578`,
  JUCE pin `2959db90aa16ae6bc42567b3de42a6a5513b5cc0`.
- `python3 tools/mcp_playground/buildandtest.py --config both` built and passed both configurations.
  Debug (`HI_RUN_UNIT_TESTS=1`) registered each suite once. JSON Validator: 10 sections, 140 passes,
  0 failures. JSON Schema: 5 sections, 81 passes, 0 failures.
- Release (`HI_RUN_UNIT_TESTS=0`) registered neither suite and passed the public schema import check.
- Routine output stayed in `tools/mcp_playground/Builds/logs/` (build and test logs per configuration).
  Isolated simulations of a failed child process and duplicate registration both returned wrapper status 1.
- Maintainer accepted M0 on the macOS evidence above. M1 is unblocked.
- Windows VS2026 x64 remains an outstanding follow-up. No generated solution was present on this host.

## M1 - Prove a standalone hi_tools server with a real MCP client

### Implementation reflection

#### Deviations

- The requested snex_compiler reference was absent from this checkout, so existing HISE and multipagecreator exporters supplied the VS2026 build flag references instead.

#### Discoveries

- The backend RestServer serialization lock provides mutual exclusion, not FIFO ordering. cpp-httplib stop() closes the listener but does not by itself bound active request shutdown; callbacks need cooperative cancellation and network waits need bounds.
- JUCE's JSON parser accepts single-quoted strings, so successful parsing alone cannot establish strict JSON wire syntax.
- Modern SDK discovery and tool listings need resultType, cacheScope and ttlMs. The legacy SDK worked without a session ID, so both clients used the same stateless endpoint.

#### Friction

- The existing generated Xcode project predates the new flags. The wrapper supplies them without regenerating the project; the .jucer now specifies them for both exporters.

#### Follow-ups

- Verify VS2026 x64 and the backend REST include path on a maintainer build. Cancellation is cooperative; no cross-client cancellation by bare request ID.

<!-- end implementation reflection -->

- archive: Added VS2026 x64 Debug and Release configurations with module paths and test flags matching macOS. Windows build verification remains pending.


- accepted: Maintainer signed off on the standalone server and dual-era playground verification.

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


- Sync progress: Client documentation and source review found mixed protocol adoption across Pi-Bolt, Claude Code, Codex, VS Code and the Python SDK. Live interoperability remains unverified.

## M5 - Bind HiseScript tools and verify completion on the target

### Implementation reflection

#### Discoveries

- The existing macro is HISE_GET_PREPROCESSOR, not HISE_CHECK_PREPROCESSOR. Its backend fallback uses the compiled value, which would incorrectly treat always-on backend MCP support as an exported project's opt-in.

<!-- end implementation reflection -->


## M1a - Prove a bounded single-prompt embedded agent in the playground

### Implementation reflection

#### Discoveries

- Local MCP preflight uses the normal schema validator and captures a registry revision. Approval rechecks it inside the execution gate; even a failed intervening write invalidates the proposal because callbacks may partially mutate.
- With low reasoning, glimmer15-vision treated an unspecified increase as ambiguous and made no edit. An explicit target succeeded. A completed prompt alone does not establish that a write occurred.

#### Follow-ups

- No ~/.hise/mcp_playground.json was present. A mock Chat Completions endpoint verified the JUCE path, not real model selection. Capture a live local or OpenRouter prompt transcript once configured. Windows is unverified.
- Defer prompt tuning until real plugin controls, authored descriptions and custom tools are available.

<!-- end implementation reflection -->

- accepted: Maintainer signed off after live NInfer verification. The explicit 45% reverb prompt changed only ReverbMix in two inference rounds and three tool calls. Transcript in tools/mcp_playground/README.md.

- Guard agent code with `HISE_INCLUDE_EMBEDDED_AGENT`. Verify the agent works with the MCP core and
  no HTTP listener, and the standalone MCP server remains usable without the agent.
- Add `--prompt` to the playground. Accept one prompt, allow bounded internal inference and tool rounds,
  return one result and discard the history. Report ambiguity without asking follow-up questions.
- `do_inference` calls a configurable OpenAI-compatible endpoint using JUCE networking and a runtime
  API key. Keep credentials out of source, logs and recorded fixtures. Never require live inference in CI.
- `mcp_tool` uses the in-process MCP protocol handler for discovery and calls, not direct registry access.
  Restrict the agent to its own disposable dummy instrument. No external tools, IPC or real plugin edits.
- Replay model responses for "make the reverb louder": discover controls, inspect the current mix,
  apply a validated edit and verify the resulting value. Confirm unrelated controls remain unchanged.
  Record a live end-to-end transcript with inference and tool counts when an endpoint is available.
- Test malformed responses, disallowed tools, cancellation, timeout and exhausted inference, tool and
  write budgets. Verify failed edits are not reported as successes and a new prompt starts with no history.


## M2 - Discover mounts and route session calls over local IPC

### Implementation reflection

#### Discoveries

- Pinned JUCE supports loopback TCP and reports the OS-assigned port. Its discovery implementation broadcasts on LAN interfaces, generates its own UUID and ignores listener bind failures. Company filtering occurs after UDP delivery, so listeners sharing a loopback port cannot rely on receiving all announcements.
- GlobalRoutingManager provides a lazy, MainController-owned instance manager precedent. OSC domains and ports are manually configured namespaces, not automatic instance identities; OSC provides no UUID generation, collision resolution or central registry.
- Bundled httplib defaults can enable SO_REUSEPORT. Override socket options for exclusive listener election. The existing Registry gate bounds external calls to one executing plus one waiting; additional calls report busy.
- Pi-Bolt reached recreated instances without a session reload. After the last playground process stopped, the endpoint refused connections as expected.

#### Dead ends

- The existing ChocWebSocket server is coupled to WebViewData, broadcasts outgoing messages to every client and lacks a native C++ WebSocket client. Its persistent bidirectional connection model was useful, but JUCE IPC can provide that model without WebSocket framing.

#### Deviations

- Interview supersedes UDP announcements, explicit restart and independent external execution. Armed mounts use reverse TCP registration with automatic recovery, owner self-registration and serialized UUID-targeted calls. No JUCE edits.

#### Follow-ups

- M3 should persist only preferred display names in DAW state, not runtime UUIDs or arming. Company checks do not authorize callers. Keep real writes gated by M7.

<!-- end implementation reflection -->

- implemented: Implemented playground IPC routing and automatic recovery without JUCE changes. Same-process and cross-process routing, simultaneous election, owner loss, name collisions, UUID preservation, cancellation, deadlines and disconnection passed. Both SDK clients remained open across server replacement and queried the surviving mount. Debug, Release and isolated feature builds passed. Playground usage documented in tools/mcp_playground/README.md. Windows verification and maintainer review remain outstanding.

- accepted: Maintainer signed off after interactive Pi-Bolt verification of instance discovery, UUID targeting and process restarts.

- Implement the [discovery design](PROPOSAL.md#local-discovery-and-routing). Keep JUCE LAN behavior by
  default. Confirm the local-only option, exposed advertiser UUID, reported bind failures and actual IPC
  port on the pinned JUCE revision. Keep escaped advertisements within the 1023-byte receive limit.
- Use dummy mounts to verify owner self-discovery, company filtering, timeout removal, session selection,
  queued-call identity, reselection on disappearance and explicit restart. Test same-process and separate
  process routes where permitted. Demonstrate that blocking one target does not stall another.


## M2a - Decision model prototyping

### Implementation reflection

#### Discoveries

- The ungated local model followed an off-topic joke instruction despite the instrument-focused prompt. Restricting available tools did not restrict the subject of its answer.
- The local model generated a valid eight-note C major scale in one inference and one tool call without consulting the manual.
- The local model recognized an impossible timing request and explained the sequencer's monophonic limitation after an indexed overlap error. It did not claim successful playback or silently substitute another phrase.
- With an explicit fallback for excessive velocity, the local model chose 127 on its first submission. This demonstrated proactive constraint handling, not live correction after rejection.
- Jev initially rejected a darker and wetter edit despite correctly identifying both control directions. Adding instrument type and control IDs raised scope confidence from 28% to 100% and edit intent from 16% to 100% without lowering thresholds. Median round trip rose from 306 ms to 352 ms in the five-prompt sample.

#### Dead ends

- The original read-only generative fallback produced correct MIDI JSON but could not invoke play_notes. Distinguishing explanation from delegated execution allowed structured requests to reach the existing bounded agent.

<!-- end implementation reflection -->

- archive: Added native Markdown help resources and embedded read_help access. Both SDK generations discovered and read the resources across server replacement. Mock inference and Debug, Release and isolated feature builds passed.

- archive: Exposed simulated play_notes through --prompt and --serve with sequencer documentation and ASCII piano roll output. Mock checks rejected invalid velocity and overlapping notes before dispatch, then rendered a corrected sequence exactly once. SDK and build checks passed.

- archive: Large fixture includes 11 sections, five banks, ten categories, 14 tags, 50 untagged presets and duplicate names across banks. Discovery returns at most eight results per page. Automated pagination, hierarchical lookup, validation and confirmation checks passed. Live large-instrument inference remains unverified.
