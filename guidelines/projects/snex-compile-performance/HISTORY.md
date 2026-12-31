# History - snex-compile-performance

## baseline-ownership - Baseline and ownership

### Implementation reflection

#### Dogfooding friction

- The XML importer rejected empty chains in the wide control. Using sibling gains instead preserved Gain16's node count but not its node-type mix, limiting isolation of depth effects.
- The build script hardcoded Debug and CLAUDE.md reserved Release builds for the maintainer, interrupting the benchmark loop. A dedicated Release benchmark mode was added, but the session retained the previous permissions, limiting verification to dry runs.

<!-- end implementation reflection -->

The playground's `Network generated NestedRanges` test prompted separate investigations into library availability and nested template use. It compiles both backends four times to isolate constructor defaults across automation sweeps and processes 9,620 frames. Its elapsed time is not a single compile measurement.

### Reported Release baseline

Windows x64, maintainer-built Release `snex_compiler`, O3, five fresh CLI processes per input, 14 inputs. Values are median milliseconds from `--time-report`, not process wall time. Phase durations are inclusive and overlap. Calls count profiler entries, not distinct specializations.

| Empty handwritten processor includes | Total | Type registration | Template calls |
|---|---:|---:|---:|
| None | 34.5 | 8.2 | 6 |
| core | 78.4 | 41.3 | 202 |
| math | 115.4 | 72.9 | 450 |
| core, math | 155.8 | 104.7 | 646 |
| core, math, parameter, container, wrap | 179.8 | 125.9 | 718 |

| XML input | Total | Registration | Frontend | MIR | Template calls |
|---|---:|---:|---:|---:|---:|
| DriveVolume | 698.8 | 504.0 | 51.0 | 44.2 | 3233 |
| NestedRanges | 751.0 | 489.8 | 83.9 | 51.4 | 3331 |
| Gain0 | 650.3 | 494.4 | 35.3 | 39.6 | 3068 |
| Gain1 | 683.3 | 505.0 | 48.4 | 41.1 | 3149 |
| Gain2 | 713.2 | 494.5 | 68.6 | 47.9 | 3234 |
| Gain4 | 804.4 | 491.2 | 118.1 | 58.7 | 3434 |
| Gain8 | 1176.5 | 496.5 | 324.7 | 113.2 | 3954 |
| Gain12 | 1893.5 | 498.1 | 743.5 | 232.1 | 4634 |
| Gain16 | 3109.3 | 496.6 | 1504.6 | 423.5 | 5474 |

- archive: Added tools/snex_compiler/benchmark_compile.py for the 14 baseline inputs plus Wide16 and documented measurements and ownership in tools/snex_compiler/compile_baseline.md. All 150 Release O3 CLI compilations passed on Apple M2 Pro.

- archive: Added a playground compilation benchmark. All 48 Release compilations passed. First compile/recompile times excluding GUI overhead were 94.8/94.7 ms for DriveVolume and 101.6/100.9 ms for NestedRanges, or 163.6/162.3 ms and 201.7/202.4 ms respectively when wrapped.

- archive: Updated CLAUDE.md and added incremental Release benchmark mode to buildandtest.py for networks, depth and baseline suites without replacing Debug or Zed installations. Dry runs passed; actual autonomous Release execution remains unverified.

- accepted: Maintainer signed off the measured baseline and phase attribution recorded in tools/snex_compiler/compile_baseline.md.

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


- Sync progress: CLI XML compilation performs eight registrations versus two for handwritten source. Separate compiler contexts handle wrapper inspection, compilation and SNOB loading. Template profiler entries count attempts; cache hits and actual constructions remain to be distinguished.

- Sync progress: Autonomous Release benchmarking is now available through buildandtest.py. Instruments Time Profiler was used successfully for compiler profiling.

## repeated-work - Remove repeated work

`NestedRanges` spent about 65% of its time in eight type-registration calls: two under compiler creation, four under SNOB source preparation, one registering libraries and one loading the SNOB. These accounted for 2,848 template calls. The measurements do not establish that any particular pass is redundant.

## depth-scaling - Address depth scaling

### Implementation reflection

#### Dogfooding friction

- The SNEX compiler reported missing inliners for math::tanh under wrap::frame, wrap::event and wrap::fix_block. The matched wrapper benchmark used wrap::fix instead, excluding the other three wrappers from comparison.

#### Discoveries

- Native Release sampling traced much of parseCall's cost to NamespacedIdentifier::add() rebuilding the entire debug representation for every namespace component. Routing increased parsed calls only from 1158 to 1254 but raised time per call from 0.88 to 3.58 ms.
- Gain32 sampling attributed 41.7% of compilation to complex type registration and 32.4% to recursive template comparisons, with stacks up to 53 levels deep. The registry's linear search alone did not explain the cost; shared types could be recursively compared against themselves.
- The consumer audit found no need for a private mutable StructType FunctionClass snapshot. Consumers modify copied FunctionData, while authoritative mutations target StructType. A persistent collection would still need to preserve inheritance, retained lifetimes and function ID qualification.
- After deferring MIR label construction, getFunctionClass() fell from 11.8% to 0.53% of Gain32 CPU samples and from 17.0% to 0.51% on Routed8x8, excluding subsequent destruction. String conversion rather than method copying explained most of the apparent reconstruction hotspot.

<!-- end implementation reflection -->

With DSP and automation held constant, frontend time grew from approximately 35 to 1,505 ms while registration stayed near 500 ms. Growth was superlinear over the sampled depths, not proven exponential. Attribution to C5.3 requires a matched earlier build.

- archive: Added eight matched network benchmarks and extended the gain sweep through depth 32. All 160 Release compilations passed. Flat/grouped 64-node networks took 1.93/2.54 s with eight connections and 6.68/8.04 s with 32. Direct, nested, wrapped and nested-wrapped buses took 615, 663, 681 and 733 ms respectively.

- archive: Removed unconditional debug type names. All 310 rebuilt Release benchmark compilations passed. Routed8x8 call parsing fell from 4485 to 159 ms and the Gain16 minus Gain0 frontend cost fell 58% against the original baseline.

- archive: Added pointer identity short-circuiting to ComplexType equality and registration, retaining structural comparison for distinct objects. The Debug playground compilation test passed.

- archive: Pointer identity reduced Gain32 Release wall time from 3754 to 3411 ms and template instantiation self time from 1355 to 1044 ms. All 160 benchmark compilations passed.

- archive: Implemented per-type structural fingerprints for TemplatedComplexType to reject mismatches only. Matching fingerprints retain full structural comparison and unsupported cases use the original behavior. All 1272 Debug playground tests passed, including collision regression coverage.

- archive: Fingerprints reduced Gain32 Release wall time from 3411 to 2607 ms and template instantiation self time from 1044 to 303 ms without changing attempt counts. All 160 benchmark compilations passed.

- archive: Deferred external type identifier construction until FunctionClass::getMap() encounters native functions, resolving it once per map call without changing ownership. All 1272 Debug playground tests passed, including native function-map parity.


- accepted: Maintainer signed off the current depth improvements. Gain32 fell from 8276 to 1278 ms. Further architectural changes deferred.

- Measure unique specializations, type lookup, expanded syntax size, inline calls and MIR instruction counts by depth.
- Investigate template instantiation, call parsing, symbol resolution and inline expansion. Fix the dominant repeated work first.
- Verify identical parameter routing, node identity and source locations.

### Acceptance

Proposed, pending ratification:

- Halve the `Gain16` minus `Gain0` frontend cost.
- Report intermediate depths (`Gain1`, `Gain2`, `Gain4`, `Gain8`, `Gain12`) and MIR costs.
- Verify gains without profiler instrumentation and report paired playground timing separately.


- Sync progress: After lazy MIR label construction all 160 Release benchmark compilations passed. Cumulative original/current CLI wall times in ms: Gain16 1323/584, Gain32 8276/2176, Rack8x8 2537/761 and Routed8x8 8038/1160. Post-change Release playground timing and separate DSP parity verification remain outstanding.

- Sync progress: Maintainer agreed not to pursue the FunctionClass ownership redesign for now.

- Sync progress: Gain16 minus Gain0 frontend cost fell 76% against the original baseline. Unprofiled improvements were verified. Structural scaling counters, post-optimization playground timings and DSP, routing and source-location parity remain outstanding.

## hotspot-pass - Investigate the next measured hotspot

### Implementation reflection

#### Discoveries

- Recursive type formatting built intermediate juce::String values in TypeInfo, StructType and TemplateParameter::ListOps at each nesting level. Aliases can stop recursion, but otherwise the accumulated representation passes back through every level.
- Instruments found StructType::toStringInternal on 406 of 1163 Routed8x8 main-thread samples, with allocation and free routines prominent. This identified a cross-phase optimization opportunity beyond AST serialization alone.
- MemoryReference type formatting accounted for 77% of Routed8x8 and 81% of Rack8x8 AST samples during standalone SNOB loading. ObjectType and MemberType contributed almost equally. The MIR handler uses offsets and pointer flags, whereas the interpreter needs MemberType and the generic MIR adapter collects ObjectType for lookup. This consumer distinction motivated selective serialization instead of further string optimization.
- A registration hit does not necessarily mean a concrete type was constructed and discarded. Deferred types accounted for 599 of 1063 Routed8x8 requests, and factories can register their own results before returning. Separating deferred construction, same-pointer hits and replaced concrete results made the reuse opportunity measurable.
- Per-factory profiling redirected early reuse away from TemplateClassBuilder. ProcessData and FrameProcessor accounted for 230 concrete calls each out of 463 during Routed8x8 SNOB loading, and neither uses that builder. Targeting these built-ins avoided relying on unverified assumptions about general factory callback side effects.
- Routed8x8 frontend compilation visited 29983 candidates during template existence checks and another 29983 during subsequent factory lookup. Final registration performed 137139 distinct type comparisons, indicating separate sources of repeated lookup work.
- Time Profiler found line decoding and display-name formatting in plain queries. Avoiding both reduced cold loading without changing lookup order or introducing an index.

<!-- end implementation reflection -->

- archive: Implemented shared std::string append buffers for recursive type formatting without caching. Release median CLI times fell from 1159 to 992 ms on Routed8x8, 761 to 680 ms on Rack8x8 and 2176 to 1893 ms on Gain32. All 1273 Debug playground tests and 620 benchmark compilations passed; all 31 corresponding SNOB outputs were byte-identical.

- archive: Added a scoped compiler-local flag to omit MemoryReference ObjectType and MemberType during MIR-only AST serialization. Interpreter, paired compilation, public AST inspection and diagnostic dumps retain both properties. All 1274 Debug playground tests and 390 benchmark compilations passed, including public AST metadata regression coverage. All 31 final SNOB outputs and eight short network audio renders were byte-identical to their references.

- archive: On identical SNOB artifacts, skipping MemberType alone and then both properties reduced Routed8x8 cold loading from 348 to 288 to 222 ms and Rack8x8 from 220 to 189 to 156 ms. AST serialization fell from 159 to 41 ms and 82 to 22 ms respectively.


- archive: Changed template lookup to iterate by reference, retaining a local copy of the matched callback for recursive registration safety. Extended --time-report with instantiation, construction and registration counters. Routed8x8 CLI compilation fell from 743 to 704 ms and cold SNOB loading from 222 to 216 ms. All 1274 Debug playground tests and 310 benchmark compilations passed; 31 SNOB outputs and eight audio probes were byte-identical. Instantiation request counts were unchanged.

- archive: Added early specialization reuse after argument validation for ProcessData and FrameProcessor using the existing namespace registry, without a new cache. Routed8x8 registration fell from 156 to 54 ms and discarded concrete factory results from 462 to 2. All 1275 Debug playground tests and 310 benchmark compilations passed; 31 SNOB outputs and eight audio probes were byte-identical. Regression coverage verifies direct factory reuse, channel specialization identity and invalid channel rejection.

- archive: Early factory reuse reduced Release CLI times in ms: Routed8x8 704/496, Routed64 671/457, Rack8x8 530/345, Flat64 496/306, Gain32 1672/1501, Gain16 481/345, DriveVolume 217/107, NestedRanges 231/119 and WithAll 66/40. Cold SNOB loading fell from 216 to 182 ms on Routed8x8 and 153 to 124 ms on Rack8x8.

- accepted: Maintainer signed off the final local passes and stopping point: 390 ms Routed8x8 compilation and 135.6 ms standalone cold loading.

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


- Sync progress: Routed8x8 cold SNOB loading now spends 97 ms in frontend compilation, 56 ms in MIR compilation, 41 ms in AST serialization and approximately 20 ms in registration. Template instantiation remains a candidate for investigation; its avoidable cost is unverified.

- Sync progress: Gain32 still performs 885078 distinct candidate comparisons during SNOB frontend compilation. Complex type lookup and registration remain candidates; avoidable cost is unverified.

## verification - Verify cumulative developer-facing gains

### Implementation reflection

#### Discoveries

- SNOB artifacts contain prepared source rather than a precompiled AST or MIR. Shared frontend optimizations therefore benefit loading as well as export: Routed8x8 frontend time inside SNOB loading fell from 3102 to 96 ms before the MIR-only serialization change.

<!-- end implementation reflection -->

- accepted: Maintainer signed off on available evidence: 1275 Debug cases, 310 CLI compiles, 31 identical SNOBs and nine matching audio probes. No claim of Release playground, broader DSP/automation parity or exported plugin startup verification.

- Compare the final Release baseline, depth and network suites to the original same-host measurements. Report regressions and separate unprofiled wall time from phase attribution.
- Rerun paired playground first compile and repeat timings separately from CLI export and independent SNOB loading. Reuse verified results from earlier milestones where the build is unchanged.
- Check the correctness gates in SPEC.md, including routing, node identity, source locations, DSP parity and independent reload. Record outstanding coverage and deferred candidates explicitly.

- Sync progress: Cumulative Routed8x8 CLI compilation fell from 8038 to 743 ms and cold SNOB loading from 3705 to 222 ms. The latest CLI pass also reduced Routed64 from 915 to 702 ms, Rack8x8 from 680 to 553 ms, Flat64 from 610 to 514 ms and Gain32 from 1893 to 1809 ms.

- Sync progress: Cold SNOB loading measures prepared-source JIT compilation, not full XML export or actual exported plugin startup. Exported plugin startup remains unmeasured.

- Sync progress: Cumulative Release CLI speedups reached 16.2x on Routed8x8, 7.4x on Rack8x8 and 5.5x on Gain32. Routed8x8 cold SNOB loading improved 20.4x. Updated playground compilation and recompilation timings remain outstanding.


## _lifecycle - Project transitions

- 2026-12-31: Active -> Completed
