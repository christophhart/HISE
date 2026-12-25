# SNEX graph registration - published

All 74 relationships are published, including the 22 delegations below. The network, MIR and Javadoc
owner-local prerequisites are in place. No imported implementation or proxy is an acceptance.

## In snex: delegated roadmap

Each unchecked `Proxy: true` row delegates from `snex#<proxy>` directly to the named milestone,
not its entire workstream. R and F.decision remain local decisions. D0 leads the roadmap.

| Proxy | Target | What it represents |
| --- | --- | --- |
| D0 | `snex-network-to-snob#D0` | Handwritten standalone proof |
| E.generate | `snex-network-to-snob#M4` | Eligible network generation |
| E.proof | `snex-network-to-snob#M5` | Generated differential proof |
| F.evaluate | `snex-network-to-snob#F` | Compare generator choices |
| J-A | `snex-javadoc#J-A.3` | Foundation exit |
| J-C | `snex-javadoc#J-C.5` | Builtin compatibility exit |
| J-B | `snex-javadoc#J-B.4` | Live binding acceptance |
| C5 | `snex-scriptnode-metadata#C5` | Bulk consolidation |
| MIR.baseline | `snex-mir-instance-pointers#M0` | Independent production baseline |
| MIR.reuse | `snex-mir-instance-pointers#M6` | Eligible reuse |
| B.host | `snex-snob-project-integration#M8` | Backend acceptance |
| B.replace | `snex-snob-project-integration#B.replacement` | Safe replacement |
| C.trust | `snex-snob-project-integration#C` | Distribution and trust |
| D.frontend | `snex-snob-project-integration#D` | Frontend delivery |
| B6.5 | `snex-graph-dsl#B6.5` | Scaling evidence |
| H4 | `snex-interactive-graph#H4` | Live host lifecycle evidence |
| C4.5 | `snex-graph-dsl#C4.5` | Deferred clone authoring |
| G1 | `snex-external-editor#G1` | Live Zed acceptance |
| DAP | `snex-external-editor#D1` | Adapter entry after G1 |
| W.baseline | `snex-workbench-retirement#compatibility-baseline` | Legacy compatibility baseline |
| FFI | `snex-hisescript-interop#bridge-lifetime` | Callable lifetime |
| API | `snex-api-catalogue#3.4` | Optional data policies |

## Cross-project gates and context

Published `requires` edges run from consumer to actual provider. Do not duplicate gates on their proxies.

- `snex#R` <- `snex-network-to-snob#M5` (generated artifact reload, not merely compilation).
- `snex#F.decision` <- `snex-network-to-snob#F` (evaluation, never a gate for R).
- `snex-javadoc#J-A.1` <- `snex#R` (foundation projection).
- `snex-javadoc#J-A.2` <- `snex#R` (parser can start alongside projection after R).
- `snex-scriptnode-metadata#C5` <- `snex-javadoc#J-B.4` (structured help handover).
- `snex-scriptnode-metadata#C5` <- `snex-graph-dsl#C4.5` (includes B6.5 via the DSL local gate).

Registered `related` from `snex-network-to-snob` to `snex-graph-dsl`. XML compilation does not need new DSL
work. Do not infer more edges from prose. Wait for the specific interactive evidence for C4.5 and a distinct
production hardening target before encoding those gates; do not block existing H4 evidence on R.

All `maintains` and `references` links match the reviewed [packages](drafts/). Document links are advisory
and do not determine readiness.

## Live checks after publication

Open `/roadmap` from `snex`. Expand D0 to the handwritten owner. Confirm M4 waits on D0, M5 on generation,
R on M5 but not F, and both J entry points on R. Check reverse consumers, direct MIR routing and independent
availability of G1 and W.baseline. Confirm the graph reports no cycles or missing owners. Verify propagation
against a real owner status change without manufacturing acceptance. Check shared document links in both
directions and compare with the reviewed packages. Record results before closing graph.
