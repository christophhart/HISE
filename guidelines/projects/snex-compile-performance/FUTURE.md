# Outstanding work - snex-compile-performance

### Initialization review

- Choose work by measured cold-compile cost, not by the original registration-first sequence. Revisit priorities after each measured change. Numerical targets remain provisional until ratified.
- Baseline and depth results: [Release measurements](../../../tools/snex_compiler/compile_baseline.md).

### Outstanding notes

- Coordinate native factory work with `snex-scriptnode-metadata` and future import costs with `snex-dsl-libraries`.
- Keep live program reuse and instance isolation with `snex-mir-instance-pointers`; the local investigation measures cold compilation.

## baseline-ownership - Baseline and ownership

- Automate the 14-input Release benchmark matrix using the reproduction procedure below. Profile the CLI first, then establish which costs reach paired playground compilation and interactive recompilation.
- Trace each registration to its caller, compiler context, includes and lifetime. Compare CLI XML, handwritten source, paired playground compilation and interactive recompilation.
- Distinguish attempted template instantiation, cache hits and actual construction. Account for separate compiler contexts and independent reload validation before identifying redundant passes.
- Include a wide, shallow control before generalizing the depth results.
- Reproduce the baseline before ratifying the proposed performance targets.

### Input preparation

Use the explicit Release executable, not a Debug executable on PATH. Work in a temporary directory outside a HISE project. Copy `DriveVolume.xml` and `NestedRanges.xml` from [network_fixtures](../../../tools/snex_playground/network_fixtures). Use XML directly; standalone handwritten inspection dumps do not reproduce network callback transformations.

Generate the remaining inputs in that directory:

```python
from pathlib import Path

for name, libs in [('Empty', []), ('WithCore', ['core']), ('WithMath', ['math']),
                   ('WithBoth', ['core', 'math']),
                   ('WithAll', ['core', 'math', 'parameter', 'container', 'wrap'])]:
    source = ''.join(f'#include <{lib}>\n' for lib in libs)
    source += f'template <int NV> struct {name} {{ SNEX_NODE({name}); '
    source += ('void reset() {} void prepare(PrepareSpecs ps) {} void process(ProcessData<2>& data) {} '
               'void processFrame(span<float, 2>& data) {} void handleHiseEvent(HiseEvent& e) {} };')
    Path(name + '.snex').write_text(source, encoding='ascii')

for depth in (0, 1, 2, 4, 8, 12, 16):
    name = f'Gain{depth}'
    node = ('<Node ID="gainNode" FactoryPath="core.gain"><Parameters>'
            '<Parameter ID="Gain" MinValue="-24" MaxValue="24" Automated="1"/>'
            '<Parameter ID="Smoothing" Value="10"/><Parameter ID="ResetValue" Value="0"/>'
            '</Parameters></Node>')
    for i in range(depth):
        node = f'<Node ID="inner{i}" FactoryPath="container.chain"><Nodes>{node}</Nodes></Node>'
    xml = (f'<Network ID="{name}" CompileChannelAmount="2"><Node ID="{name}" FactoryPath="container.chain">'
           f'<Nodes>{node}</Nodes><Parameters><Parameter ID="Amount" MinValue="0" MaxValue="1" Value="0.5">'
           '<Connections><Connection NodeId="gainNode" ParameterId="Gain"/></Connections>'
           '</Parameter></Parameters></Node></Network>')
    Path(name + '.xml').write_text(xml, encoding='ascii')
```

### Measurement procedure

Run five fresh CLI processes per input, once per input per round, varying order and retaining separate reports. Example:

```text
snex_compiler compile --input:NestedRanges.xml --optimizations:O3 --time-report --agent
```

Reject failed compiles and missing profiles. Group `profiles` by `errorMessage` and parent `callstack` for each run. Sum non-overlapping `duration` scopes separately for `type registration`, `frontend compilation` and `MIR compilation`. Use `total runtime` for the total, `selfTime` for hotspot attribution and `calls` for `instantiate template class`. See [compiler timing](../../../tools/snex_compiler/README.md#compiler-timing).

- Sync progress: archive - [History](HISTORY.md#baseline-ownership---baseline-and-ownership)

- Sync progress: CLI XML compilation performs eight registrations versus two for handwritten source. Separate compiler contexts handle wrapper inspection, compilation and SNOB loading. Template profiler entries count attempts; cache hits and actual constructions remain to be distinguished.

- Sync progress: Autonomous Release benchmarking is now available through buildandtest.py. Instruments Time Profiler was used successfully for compiler profiling.

## depth-scaling - Address depth scaling

- Measure unique specializations, type lookup, expanded syntax size, inline calls and MIR instruction counts by depth.
- Investigate template instantiation, call parsing, symbol resolution and inline expansion. Fix the dominant repeated work first.
- Verify identical parameter routing, node identity and source locations.

### Acceptance

Proposed, pending ratification:

- Halve the `Gain16` minus `Gain0` frontend cost.
- Report intermediate depths (`Gain1`, `Gain2`, `Gain4`, `Gain8`, `Gain12`) and MIR costs.
- Verify gains without profiler instrumentation and report paired playground timing separately.

- Sync progress: archive - [History](HISTORY.md#depth-scaling---address-depth-scaling)

- Sync progress: After lazy MIR label construction all 160 Release benchmark compilations passed. Cumulative original/current CLI wall times in ms: Gain16 1323/584, Gain32 8276/2176, Rack8x8 2537/761 and Routed8x8 8038/1160. Post-change Release playground timing and separate DSP parity verification remain outstanding.

- Sync progress: Maintainer agreed not to pursue the FunctionClass ownership redesign for now.

- Sync progress: Gain16 minus Gain0 frontend cost fell 76% against the original baseline. Unprofiled improvements were verified. Structural scaling counters, post-optimization playground timings and DSP, routing and source-location parity remain outstanding.

## hotspot-pass - Investigate the next measured hotspot

- Rank candidates by avoidable wall time across representative networks, handwritten controls and the playground. Use the gain sweep to isolate depth effects, not as the sole ranking criterion.
- First investigate AST serialization on Routed8x8 and Rack8x8. Trace which consumers need the work before choosing a change. Compare against residual template, layout and lookup costs.
- Sync progress: Latest exclusive profiler timings show AST serialization at 416 ms on Routed8x8 and 208 ms on Rack8x8. Gain32 spends 498 ms in template instantiation, 444 ms in MIR data layouts and 323 ms in complex type lookup. Causes remain unverified.

### Acceptance

- For one candidate, record the cause, affected paths, matched before/after Release timings, correctness checks and keep/defer decision. A measured no-go is a valid result.
- Reprofile and rerank. Add a scoped milestone for another pass only if a material opportunity remains; otherwise proceed to cumulative verification. Do not require every candidate below.

### Candidate: repeated-work - Remove repeated work

Former milestone, interview pending. See [registration history](HISTORY.md#repeated-work---remove-repeated-work).

- Start with the four SNOB source-preparation registration calls identified in the baseline. Use the ownership traces to determine which setup is unnecessary.
- Eliminate redundant setup or safely reuse immutable descriptions within a compilation while preserving independent SNOB loading and validation.
- Remeasure before changing registration policy.

#### Candidate acceptance

Proposed, pending baseline reproduction and ratification:

- Reduce `NestedRanges` registration time by at least 50% and end-to-end compile time by at least 25%.
- Confirm the improvement on `DriveVolume` and `Gain0` as well.

- Sync progress: NestedRanges CLI registration took 195.4 ms: two initial diagnostics calls took 50.6 ms, four SNOB preparation calls 96.5 ms, compilation setup 23.8 ms and independent loading 24.4 ms. Redundancy remains unconfirmed.

- Sync progress: Playground compilation and recompilation each register the main compiler, diagnostics and inherited parameter setter inspection, plus callback inspection when wrapped. Each costs about 25 ms. Registration accounts for 50-80% of compilation time; safely removable work remains unknown.

### Candidate: unused-library-costs - Reduce unused library costs

Former milestone, interview pending. Reassess after measuring any changes to repeated work.

- Determine whether unused library costs remain material after repeated-work reductions and remeasurement.
- If material, separate cheap discovery from expensive native type materialization.
- Check aliases, overloads, diagnostics, autocomplete, API enumeration and native function-map parity.

#### Candidate acceptance

Proposed, pending baseline reproduction and ratification:

- Halve the unused five-library overhead of `WithAll` relative to `Empty`.
- Verify that the empty control itself does not regress by more than 10%.

- Sync progress: Apple M2 Pro Release O3 baseline: Empty versus WithAll median wall time was 18.7 versus 78.8 ms, with registration at 3.5 versus 50.1 ms. Residual overhead after repeated-work reductions remains unmeasured.

- Sync progress: archive - [History](HISTORY.md#hotspot-pass---investigate-the-next-measured-hotspot)

- Sync progress: Routed8x8 cold SNOB loading now spends 97 ms in frontend compilation, 56 ms in MIR compilation, 41 ms in AST serialization and approximately 20 ms in registration. Template instantiation remains a candidate for investigation; its avoidable cost is unverified.

- Sync progress: Gain32 still performs 885078 distinct candidate comparisons during SNOB frontend compilation. Complex type lookup and registration remain candidates; avoidable cost is unverified.

## verification - Verify cumulative developer-facing gains

- Compare the final Release baseline, depth and network suites to the original same-host measurements. Report regressions and separate unprofiled wall time from phase attribution.
- Rerun paired playground first compile and repeat timings separately from CLI export and independent SNOB loading. Reuse verified results from earlier milestones where the build is unchanged.
- Check the correctness gates in SPEC.md, including routing, node identity, source locations, DSP parity and independent reload. Record outstanding coverage and deferred candidates explicitly.

- Sync progress: Cumulative Routed8x8 CLI compilation fell from 8038 to 743 ms and cold SNOB loading from 3705 to 222 ms. The latest CLI pass also reduced Routed64 from 915 to 702 ms, Rack8x8 from 680 to 553 ms, Flat64 from 610 to 514 ms and Gain32 from 1893 to 1809 ms.

- Sync progress: Cold SNOB loading measures prepared-source JIT compilation, not full XML export or actual exported plugin startup. Exported plugin startup remains unmeasured.

- Sync progress: Cumulative Release CLI speedups reached 16.2x on Routed8x8, 7.4x on Rack8x8 and 5.5x on Gain32. Routed8x8 cold SNOB loading improved 20.4x. Updated playground compilation and recompilation timings remain outstanding.
