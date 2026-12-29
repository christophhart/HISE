> Original proposal - read-only historical reference.
> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.
> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.
> Original location for resolving relative links: guidelines/proposals/snex-cli-leniency.md

# SNEX CLI Channel Leniency

Allow `snex_compiler` to run offline DSP experiments with only the processing callbacks they actually require, reducing boilerplate and making callback configuration errors easier to diagnose.

## Motivation

A simple `wrap::mod` smoke test exposed an unnecessarily strict channel discovery requirement in the CLI. A network implementing stereo block processing could not run because it lacked a stereo frame-processing callback, even though the test exclusively processed blocks.

The resulting diagnostic did not identify the missing callback, making a configuration issue appear to be a more fundamental compilation or execution problem.

## Current behaviour

Channel discovery in `snex_Callable.cpp` requires both processing callbacks for a channel configuration to be considered valid:

```cpp
auto stereoDefined =
    functions[(int)CallbackSlot::process2].second != nullptr &&
    functions[(int)CallbackSlot::processFrame2].second != nullptr;
```

Consequently, a stereo block-processing experiment must implement both:

```cpp
void process(ProcessData<2>& data);
void processFrame(span<float, 2>& data);
```

This requirement applies even when the second callback will never be invoked.

## Design direction

Separate **processing capability discovery** from **deployment contract validation**.

| Context | Required callbacks |
|---|---|
| CLI block processing | `process` |
| CLI frame processing | `processFrame` |
| Deployable scriptnode node | Both callbacks |

The CLI should accept a channel configuration when the callback required by the requested execution mode is available.

The existing native node contract should remain unchanged. Relaxing standalone experimentation requirements must not silently weaken HISE deployment validation.

## Diagnostic improvements

When a required callback is missing, the diagnostic should identify the exact expected signature rather than reporting a generic channel configuration failure.

For example:

```text
Missing required stereo frame-processing callback:
    void processFrame(span<float, 2>& data)

Available processing callbacks:
    void process(ProcessData<2>& data)
```

Where possible, diagnostics should distinguish between:

- Missing processing callbacks.
- Incompatible channel counts.
- Incorrect callback signatures.
- Unsupported execution modes.
- Incomplete deployment contracts.

## Possible implementation

Represent block and frame processing capabilities independently during callback discovery.

```text
Channel configuration
    |
    +-- Block processing available
    +-- Frame processing available
```

The execution context can then determine which capabilities are mandatory instead of rejecting incomplete callback pairs during discovery.

Possible approaches include:

- Independent capability flags per channel count.
- An execution-mode-aware channel validation function.
- A separate strict validation policy for deployable nodes.

Automatic generation of missing callbacks is another possibility, but it introduces additional semantics and may be unnecessary if validation alone can solve the problem.

## Observed example

The original smoke test used a peak detector to control a multiplier through a SNEX parameter connection:

```cpp
wrap::mod<parameter::plain<math::mul<1>, 0>, core::peak> meter;
math::mul<1> mul;
```

Once the complete callback contract was supplied, two consecutive 64-sample blocks produced the expected results:

| Input | Expected output | Actual output |
|---|---|---|
| `0.5` | `0.25` | `0.25` |
| `0.25` | `0.0625` | `0.0625` |

The test passed on Interpreter, MIR JIT and reloaded SNOB.

The failure was therefore unrelated to modulation, parameter dispatch or backend execution. It was entirely a consequence of callback discovery and validation.

## Open questions

- Should lenient validation be the CLI default or an explicit option?
- Can `FunctionCollection` expose independent processing capabilities without changing existing consumers?
- Where should strict deployment validation live?
- How should channel discovery behave when block and frame callbacks declare different channel counts?
- Should SNOB artifacts containing incomplete callback pairs remain executable offline but fail deployment validation?
- Can callback diagnostics distinguish missing declarations from incompatible signatures across all backends?

## Scope

This is a standalone CLI usability improvement, independent of SNEX runtime target integration. It should preserve existing DSP semantics, backend equivalence and deployment requirements.
