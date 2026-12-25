# Standing requirements - snex-mir-instance-pointers

## Established requirements

- Scope is ordinary SNEX JIT and v9 SNOB consumption. Keep SNEX syntax, public signatures, v9 bytes, O3, interpreter and its context convention, native import conventions, `OpaqueNode` layout, project DLL ABI and bundled MIR unchanged.
- Keep ABI/language/library at 1, units and `validate --agent` output `parameterEnums` intact. Source-free means no authoring files; v9 embeds prepared source. Restore parameter enum scopes before parsing and compare interfaces after local compilation on a miss.
- A miss returns a ready, independently owned `JitObject` or `snob::Runtime`. Copying a handle must not construct another processor. Never serialize the instance pointer.
- No caching through M5. M6 requires isolation (M3), exclusion of active host receivers (M4) and measurements before reuse (M5). Limit reuse to eligible live programs.
- Do not switch global storage, select instances through thread-local state or generate trampolines. No background compilation, persistent cache, serialized machine code or new format.
- Keep compilation, lookup, allocation, construction and teardown off the audio thread. Processing calls prebound pointers without locks, lookup or per-call reference counting.
- Host replacement and trust belong to B/C. Interface checks are not replay of authoring context; Q7 policy remains with C/D.

## Proposed requirements (not approved)

- Prefix generated free and static functions with `_instance_` (root storage), and generated members with `_instance_`, `_this_` (current receiver with base adjustment), before source arguments. Include stateless generated helpers. Forward the same `_instance_` through every generated call, including free helpers called from members. Keep return operands and complex results separate from argument numbering.
- Native free functions, intrinsics, heap and vector helpers receive no new prefix. Native members and bound host functions retain only their existing receiver. Native placement and destruction hooks take storage only. Do not infer hidden arguments or sharing for arbitrary untyped MIR.
- Never copy a live native object or retain compiler-owned pointers. Share constants only with established immutability and lifetime. Keep mutable state and resolved bindings instance-local.
- Permit no module or binding changes after program publication. The last program owner releases the MIR context. Keep storage, code and bindings alive through teardown, then release storage before code.
- Preserve lifecycle order: bases, owned members, enclosing body. Run native placement in C++, not through MIR unwinding. Arm destructors only after success and reverse completed steps, including SNEX bodies, on failure. A borrowing interpreter does not replay the schedule.
- Keep direct host receivers session-exclusive. Matching signatures, addresses or script IDs do not establish lifetime. Never prolong a script API object's lifetime for reuse or introduce receiver rebinding. Unknown or instance-bound dependencies prevent publication; stable native imports can qualify. Stripped debug calls qualify only without receiver dependencies.
- Make new instantiation explicit. Use one generated convention even for exclusive programs.
