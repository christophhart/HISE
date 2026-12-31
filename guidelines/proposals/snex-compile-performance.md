# SNEX Compile Performance

Reduce first-compilation latency for handwritten SNEX and generated scriptnode networks as the native catalogue and graph nesting depth grow.

## North Star

Let HISE developers iterate on a small DSP change without waiting for unrelated node registrations or repeatedly compiling the same graph structure.

## Why now

The playground's `Network generated NestedRanges` test prompted two separate questions: what does it cost to make a library available, and what does it cost to use nested templates? The test compiles both backends four times to isolate constructor defaults across automation sweeps and also processes 9,620 frames. Its elapsed time is not a single compile measurement. Profile the CLI first, then confirm which costs actually reach the interactive and playground paths.

## Release baseline

Windows x64, maintainer-built Release `snex_compiler`, O3, five fresh CLI processes per input, 14 inputs. Values are medians in milliseconds from `--time-report`, not process wall time. Phase durations are inclusive; do not sum overlapping scopes. Calls count profiler entries, not distinct specializations.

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

- **Fixed cost:** NestedRanges spends about 65% of its time in eight type-registration calls: two under compiler creation, four under SNOB source preparation, one registering libraries and one loading the SNOB. These account for 2,848 template calls. Trace ownership before calling any pass redundant: separate compiler contexts and independent reload validation may require distinct state.
- **Depth cost:** Holding the DSP and automation constant, frontend time grows from 35 to 1,505 ms. Registration stays near 500 ms. This is superlinear over the sampled depths, not proof of exponential growth. Template instantiation, call parsing, symbol resolution and inline expansion are candidates. Do not attribute the regression to C5.3 without a matched earlier build.

## Reproduction

Use the explicit Release executable, not a Debug executable on PATH. Work in a temporary directory outside a HISE project. Copy `DriveVolume.xml` and `NestedRanges.xml` from [network_fixtures](../../tools/snex_playground/network_fixtures/). Use XML directly: compiling the inspection dumps as standalone handwritten processors does not reproduce the network callback transformations.

Generate the other inputs in that directory with Python:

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

Run once per input per round, varying order and keeping each report separately:

```text
snex_compiler compile --input:NestedRanges.xml --optimizations:O3 --time-report --agent
```

Reject failed compiles and missing profiles. For each run, group `profiles` by `errorMessage` and parent `callstack`. Sum `duration` for non-overlapping scopes named `type registration`, `frontend compilation` and `MIR compilation` separately. Use `total runtime` for the total, `selfTime` for hotspot attribution and `calls` for `instantiate template class`. See [compiler timing](../../tools/snex_compiler/README.md#compiler-timing). Record revision, binary, hardware, flags, min/median/max and unprofiled wall time on the same host before and after each change.

## Suggested work order

1. **Baseline and ownership.** Automate the matrix above. Trace each registration to its caller, context, includes and lifetime. Compare CLI XML, handwritten source, paired playground compilation and interactive recompilation. Distinguish attempted instantiation, cache hit and actual construction. Include a wide, shallow control before generalizing depth results.
2. **Remove repeated work.** Start with the four source-preparation calls. Eliminate unnecessary setup or reuse immutable descriptions within a compilation where safe. Preserve independent SNOB loading and validation. Remeasure before changing registration policy.
3. **Reduce unused library costs.** If still material, separate cheap discovery from expensive native type materialization. Check aliases, overloads, diagnostics, autocomplete, API enumeration and native function-map parity. Do not narrow the visible API to improve timings.
4. **Address depth scaling.** Measure unique specializations, type lookup, expanded syntax size, inline calls and MIR instruction counts by depth. Fix the dominant repeated work first. Verify identical parameter routing, node identity and source locations. Do not assume a global cache or flatten graphs by default.

## Proposed acceptance targets

Ratify after reproducing the baseline. Compare same-host Release medians, not absolute CI timeouts.

- Reduce NestedRanges registration time by at least 50% and end-to-end compile time by at least 25%. Confirm the improvement also on DriveVolume and Gain0.
- Halve the unused five-library overhead relative to the empty processor. Check that the empty control itself does not regress by more than 10%.
- Halve the Gain16 minus Gain0 frontend cost and report intermediate depths and MIR costs. Verify gains without profiler instrumentation and report paired playground timing separately.
- Preserve XML eligibility diagnostics, DLL goldens, constructor defaults, automation sweeps, independent instances, native pointer parity and reloaded SNOB behavior. Run the playground suite and compare interpreter and JIT results at O0 and O3. Keep performance measurements separate from correctness gates.

## Coordination and limits

- Coordinate with `snex-scriptnode-metadata` on native factories and `snex-dsl-libraries` on future import costs. Neither full catalogue completion nor library implementation is a prerequisite.
- `snex-mir-instance-pointers` owns live program reuse and instance isolation. This work measures cold compilation; do not share mutable compiler state, introduce thread-local caches or skip backend work to hit a target.
- The CLI and playground are distinct consumers. Report CLI-only gains as such. Compiler changes must not alter DSP behavior or require a new artifact format.
