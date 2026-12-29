# Outstanding work - snex-compile-performance

### Initialization review

- The source presents the four work items as a suggested sequence, not a ratified execution plan. The unused-library materialization change is conditional on measured residual costs.
- Numerical acceptance targets remain provisional until the baseline is reproduced.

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

## repeated-work - Remove repeated work

- Start with the four SNOB source-preparation registration calls identified in the baseline. Use the ownership traces to determine which setup is unnecessary.
- Eliminate redundant setup or safely reuse immutable descriptions within a compilation while preserving independent SNOB loading and validation.
- Remeasure before changing registration policy.

### Acceptance

Proposed, pending baseline reproduction and ratification:

- Reduce `NestedRanges` registration time by at least 50% and end-to-end compile time by at least 25%.
- Confirm the improvement on `DriveVolume` and `Gain0` as well.

## unused-library-costs - Reduce unused library costs

- Determine whether unused library costs remain material after repeated-work reductions and remeasurement.
- If material, separate cheap discovery from expensive native type materialization.
- Check aliases, overloads, diagnostics, autocomplete, API enumeration and native function-map parity.

### Acceptance

Proposed, pending baseline reproduction and ratification:

- Halve the unused five-library overhead of `WithAll` relative to `Empty`.
- Verify that the empty control itself does not regress by more than 10%.

## depth-scaling - Address depth scaling

- Measure unique specializations, type lookup, expanded syntax size, inline calls and MIR instruction counts by depth.
- Investigate template instantiation, call parsing, symbol resolution and inline expansion. Fix the dominant repeated work first.
- Verify identical parameter routing, node identity and source locations.

### Acceptance

Proposed, pending baseline reproduction and ratification:

- Halve the `Gain16` minus `Gain0` frontend cost.
- Report intermediate depths (`Gain1`, `Gain2`, `Gain4`, `Gain8`, `Gain12`) and MIR costs.
- Verify gains without profiler instrumentation and report paired playground timing separately.
