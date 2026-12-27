# hise-cli feedback from live SNEX integration testing

Make live HISE tests reproducible through hise-cli by resolving project nodes and dynamic chains against the running host, identifying the active network and distinguishing stored parameter values from live modulation controls.

## Context and working workflow

Observed with hise-cli 0.9.5, HISE 4.9.7, macOS, Demo Project, 48000 Hz stereo, 512-sample blocks.
Source: `snex-runtime-targets#M8`. This is independent follow-up, not a prerequisite for M8 or `snex#R`.
The names below refer to temporary fixtures removed after testing. Substitute equivalent local IDs.
These are end-to-end observations, not diagnoses of whether the CLI, REST server or host is responsible.

- `hise-cli --status --json` and `builder tree --agent` established the project and baseline module tree.
- `builder add/set/remove` handled temporary processors, LFO settings, bypass comparisons and cleanup.
- `dsp tree/status/trace` and `--agent` made it practical to check the graph and measure a specific node.
  A unit impulse through a nested cable receiver driving `math.tanh` gave 0.3584 at a cable value of 0.375.
- Direct `POST /api/repl` controlled cables and provided a cross-check for node creation. Direct
  `POST /api/testing/render` rendered the full chain to float WAV for sample comparisons. Reuse existing
  replay support from `hise-cli-sample-accurate-sequence`; no new rendering API is needed.

## Highest priority: operations that failed or gave misleading results

### 1. Live project factory rejected by dsp add

Load a valid `DspNetworks/SnobFiles/M8Cable.snob` at project startup. Create ScriptFX `M8Check`
with network `M8Host`. The CLI rejected this command with `Unknown factory path` and suggested `core.table`:

```sh
hise-cli dsp add --module M8Check --type project.M8Cable --id ProbeA --agent
```

In the same session, the following expression via `/api/repl` on `Interface` worked:

```javascript
Engine.getDspNetworkReference("M8Check", "M8Host").createAndAdd("project.M8Cable", "ProbeA",
    Engine.getDspNetworkReference("M8Check", "M8Host").get("M8Host"))
```

`dsp tree` showed the placement and `dsp trace` verified audio. Check whether rejection happened before
REST dispatch. Accept factories the live network can instantiate; retain useful errors for unknown IDs.

### 2. A dynamic chain listed by builder tree was not usable as a parent

On ScriptFX `M8ModFX` with root `M8Extra`, run:

```sh
hise-cli dsp create_parameter --module M8ModFX --container M8Extra --id M8Depth --range 0,1 --default 0.75 --externalModulation Combined --agent
hise-cli builder tree --agent
hise-cli builder add --type LFO --id M8ExtraLfo --parent M8ModFX.M8DepthModulation --agent
```

The tree listed `Master Chain.M8Tone.FX Chain.M8ModFX.M8DepthModulation`. The short parent path
failed with `Illegal modulation chain index -1` and an empty list of available chains. The GUI accepted
an LFO there. Short paths worked for `M8Tone.Pitch Modulation` and `M8Global.Global Modulators`.
Test both full and short paths. Return a copyable parent ID for each writable chain, or an explicit
reason why a listed chain cannot be targeted.

### 3. Successful parameter write and graph readback disagreed with the rendered base

Use the Combined parameter above with no parameter connections. Read `core::extra_mod` slot 0 with
ProcessSignal enabled. Multiply a sine reference by the signal on the left and keep the dry right
channel. Measure left/right away from zero crossings; bypass the LFO to isolate the base.

```sh
hise-cli builder set --module M8ModFX --param M8Depth --value 0.375 --agent
hise-cli dsp get --module M8ModFX --node M8Extra --param M8Depth --agent
hise-cli dsp show --module M8ModFX --node M8Extra --agent
```

- The write reported 0.375 but the unmodulated render stayed at 0.75. With the LFO enabled, changing
  the parameter via builder also left the measured range unchanged. Restore 0.75 before the UI check.
- Moving the UI control to about 0.5 produced 0.504875 with the LFO bypassed and 0.3206 to 0.5048
  with it enabled. Both graph queries still reported 0.75.

Compare the raw REST request, processor attribute, stored graph parameter and live chain base before
and after each change. These may intentionally represent different values. Label which one each command
reads or writes and provide a way to set and verify the same base as the UI. Do not equate instantaneous
modulated output with the stored value.

## Secondary issues and discovery

- With `M8Mod` active, `hise-cli builder set --module M8ModFX --network M8Native --agent` returned OK.
  `dsp networks` listed both, but `dsp tree` still showed `M8Mod` and a subsequent `dsp add` edited it.
  Report created and active network IDs separately and document how to select the edit target.
- `hise-cli builder docs HardcodedMasterFX --agent` returned HTTP 404, `Unknown tool: query_module`.
  Check docs service compatibility and give a fallback or version hint when unavailable.
- `dsp modules` listed processors, not node factories. Point help to live factory discovery. Surface
  existing ways to inspect the active Interpreter/MIR backend, hardcoded network selection and runtime
  subscriber counts. We relied on GUI checks for these; absence of CLI support was not established.

## Suggested triage

Start with the three cases above. Capture CLI output and the corresponding raw REST requests and
responses on the same live project before assigning fixes. Keep CLI validation and help changes in
hise-cli; route reproducible server or processor discrepancies to HISE with the same fixtures. Verify
changes with tree readback and audio, then remove temporary modules and confirm the baseline tree.
