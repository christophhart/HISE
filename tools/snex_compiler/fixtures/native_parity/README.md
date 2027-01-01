# Native SNEX parity gate

Run `python3 -B tools/snex_compiler/test_project_context.py ProjectContext.test_native_parity`
after the documented Debug build. The test copies `replicas.snexlib` to a temporary project's
`DspNetworks/Libraries`, then compiles raw SNEX with `#include <replicas>` and C++ checks enabled.
It counts discrepancies after each operation in the same JIT program at O0 and O3. Comparisons are
exact, including floating point: the fixture uses the same precision and arithmetic order for the
selected inputs. This tests source reuse, not general numerical equivalence, ABI or speed.

## Inventory

Scope: the always-registered builtins and index types in `SnexObjectDatabase` (see
`hi_snex/snex_library/snex_ExternalObjects.cpp`, `snex_jit_ExternalComplexTypeLibrary.cpp`
and `snex_jit_IndexLibrary.h`). Optional node factories, project processors, library builders
selected by explicit includes and language primitives such as `span`, `dyn` and `block` are not
builtin utility types. The replicas use those language primitives directly.

| Builtin | Source equivalent and observations |
| --- | --- |
| `sfloat`, `sdouble` | `Ramp<float>` and `Ramp<double>`: set, prepare, advance, get, reset, active flag, retarget, completion, disabled smoothing and rounding. |
| `ModValue` | `Modulation`: float storage, unconditional and conditional writes, flag consumption, reference output on successful and unsuccessful reads. The SNEX conditional setter returns void, unlike the C++ method. |
| `FFTInfo` | `Spectrum`: all six frequency, phase and time queries with zero and populated fields. Native frame alignment is not part of this test. |
| `PrepareSpecs` | `Specs`: public sample rate, block size and channel count only. No private host voice pointer. |
| `OscProcessData` | `Oscillator`: uptime, delta and block length before and after binding sample storage. |

| Not reproducible as an ordinary source type | Required behaviour |
| --- | --- |
| `HiseEvent`, `HiseEventBuffer` | Engine event identity, packed host flags and borrowed event-buffer elements. A local MIDI record cannot supply the engine's event ID. |
| `MonoSample`, `StereoSample` | Host sample mapping and private analysis-data handle, not just channel blocks. |
| `runtime_target::connection`, `runtime_target::fixed` | Opaque host connection and compile-time target binding marker. |
| `ExternalData`, `DataReadLock`, `data::external::*`, `data::embedded::*` | Resource identity, native locks and host data handoff. |
| `ExternalFunctionMap`, `ExternalFunction` | Native callback table and invocation. |
| `FrameProcessor`, `ProcessData`, `ProcessDataDyn` | Host channel pointers, frame iteration/writeback and event access. |
| `PolyData` | Current voice and active voice iteration from the host poly handler. |
| `index::{wrapped,clamped,unsafe,previous,looped,normalised,unscaled,lerp,hermite}` | Compiler-defined subscript, conversion and interpolation semantics for builtin containers. A helper computing an index cannot replace that syntax. |

When registering another builtin, add a trace or document the specific native dependency here.
