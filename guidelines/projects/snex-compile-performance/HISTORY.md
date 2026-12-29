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


## hotspot-pass - Investigate the next measured hotspot

### Implementation reflection

#### Discoveries

- Recursive type formatting built intermediate juce::String values in TypeInfo, StructType and TemplateParameter::ListOps at each nesting level. Aliases can stop recursion, but otherwise the accumulated representation passes back through every level.
- Instruments found StructType::toStringInternal on 406 of 1163 Routed8x8 main-thread samples, with allocation and free routines prominent. This identified a cross-phase optimization opportunity beyond AST serialization alone.
- MemoryReference type formatting accounted for 77% of Routed8x8 and 81% of Rack8x8 AST samples during standalone SNOB loading. ObjectType and MemberType contributed almost equally. The MIR handler uses offsets and pointer flags, whereas the interpreter needs MemberType and the generic MIR adapter collects ObjectType for lookup. This consumer distinction motivated selective serialization instead of further string optimization.
- A registration hit does not necessarily mean a concrete type was constructed and discarded. Deferred types accounted for 599 of 1063 Routed8x8 requests, and factories can register their own results before returning. Separating deferred construction, same-pointer hits and replaced concrete results made the reuse opportunity measurable.
- Per-factory profiling redirected early reuse away from TemplateClassBuilder. ProcessData and FrameProcessor accounted for 230 concrete calls each out of 463 during Routed8x8 SNOB loading, and neither uses that builder. Targeting these built-ins avoided relying on unverified assumptions about general factory callback side effects.
- Routed8x8 frontend compilation visited 29983 candidates during template existence checks and another 29983 during subsequent factory lookup. Final registration performed 137139 distinct type comparisons, indicating separate sources of repeated lookup work.

<!-- end implementation reflection -->

- archive: Implemented shared std::string append buffers for recursive type formatting without caching. Release median CLI times fell from 1159 to 992 ms on Routed8x8, 761 to 680 ms on Rack8x8 and 2176 to 1893 ms on Gain32. All 1273 Debug playground tests and 620 benchmark compilations passed; all 31 corresponding SNOB outputs were byte-identical.

- archive: Added a scoped compiler-local flag to omit MemoryReference ObjectType and MemberType during MIR-only AST serialization. Interpreter, paired compilation, public AST inspection and diagnostic dumps retain both properties. All 1274 Debug playground tests and 390 benchmark compilations passed, including public AST metadata regression coverage. All 31 final SNOB outputs and eight short network audio renders were byte-identical to their references.

- archive: On identical SNOB artifacts, skipping MemberType alone and then both properties reduced Routed8x8 cold loading from 348 to 288 to 222 ms and Rack8x8 from 220 to 189 to 156 ms. AST serialization fell from 159 to 41 ms and 82 to 22 ms respectively.


- archive: Changed template lookup to iterate by reference, retaining a local copy of the matched callback for recursive registration safety. Extended --time-report with instantiation, construction and registration counters. Routed8x8 CLI compilation fell from 743 to 704 ms and cold SNOB loading from 222 to 216 ms. All 1274 Debug playground tests and 310 benchmark compilations passed; 31 SNOB outputs and eight audio probes were byte-identical. Instantiation request counts were unchanged.

- archive: Added early specialization reuse after argument validation for ProcessData and FrameProcessor using the existing namespace registry, without a new cache. Routed8x8 registration fell from 156 to 54 ms and discarded concrete factory results from 462 to 2. All 1275 Debug playground tests and 310 benchmark compilations passed; 31 SNOB outputs and eight audio probes were byte-identical. Regression coverage verifies direct factory reuse, channel specialization identity and invalid channel rejection.

- archive: Early factory reuse reduced Release CLI times in ms: Routed8x8 704/496, Routed64 671/457, Rack8x8 530/345, Flat64 496/306, Gain32 1672/1501, Gain16 481/345, DriveVolume 217/107, NestedRanges 231/119 and WithAll 66/40. Cold SNOB loading fell from 216 to 182 ms on Routed8x8 and 153 to 124 ms on Rack8x8.

## verification - Verify cumulative developer-facing gains

### Implementation reflection

#### Discoveries

- SNOB artifacts contain prepared source rather than a precompiled AST or MIR. Shared frontend optimizations therefore benefit loading as well as export: Routed8x8 frontend time inside SNOB loading fell from 3102 to 96 ms before the MIR-only serialization change.

<!-- end implementation reflection -->
