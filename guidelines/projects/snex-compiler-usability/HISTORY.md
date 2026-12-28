# History - snex-compiler-usability

### Source-reported history

The project combines `guidelines/proposals/snex-cli-leniency.md` and `guidelines/proposals/snex-compiler-hise-project-context.md`. The discussion proposed M1-M5 as a unified roadmap for improving `snex_compiler` as a standalone DSP development environment while maintaining the distinction between offline experimentation and HISE deployment. No implementation or completion of these milestones was reported.

## M1 - Callback discovery

Source: `guidelines/proposals/snex-cli-leniency.md`.

Channel discovery currently requires both callbacks for a valid stereo configuration:

```cpp
auto stereoDefined =
    functions[(int)CallbackSlot::process2].second != nullptr &&
    functions[(int)CallbackSlot::processFrame2].second != nullptr;
```

A block-only smoke test failed because it lacked the unused stereo frame callback. The test used a peak detector to control a multiplier through a SNEX parameter connection:

```cpp
wrap::mod<parameter::plain<math::mul<1>, 0>, core::peak> meter;
math::mul<1> mul;
```

With the complete callback contract supplied, both consecutive 64-sample blocks produced their expected outputs on Interpreter, MIR JIT and reloaded SNOB. The source attributes the original failure to callback discovery and validation rather than modulation, parameter dispatch or backend execution.

## M2 - Callback diagnostics and deployment validation

Source: `guidelines/proposals/snex-cli-leniency.md`. The original smoke-test diagnostic did not identify the missing callback, making a configuration failure appear to be a compilation or execution problem.

## M3 - Optional project context and resource resolution

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The standalone compiler currently operates independently of HISE project structure. HISE already records its current working project in `projects.xml`.

## M4 - Project node discovery and factory integration

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The proposal builds on existing SNOB project integration conventions and the opaque project-node registration abstraction.

## M5 - Project-aware language services

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. Multiple projects may be open simultaneously in external editors, making implicit use of an unrelated last-opened HISE project a source of misleading diagnostics.
