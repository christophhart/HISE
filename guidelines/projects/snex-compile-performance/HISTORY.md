# History - snex-compile-performance

## baseline-ownership - Baseline and ownership

### Implementation reflection

#### Dogfooding friction

- The XML importer rejected empty chains in the wide control. Using sibling gains instead preserved Gain16's node count but not its node-type mix, limiting isolation of depth effects.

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
