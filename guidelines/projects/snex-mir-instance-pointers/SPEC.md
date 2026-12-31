# Standing requirements - snex-mir-instance-pointers

## Established requirements

- Scope is ordinary SNEX JIT and [SNOB v10](../../snex/snob-format.md). Keep SNEX syntax, public signatures, v10 wire format, O3, interpreter and its context convention, native import conventions, `OpaqueNode` layout, project DLL ABI and bundled MIR unchanged. The hidden root is local to generated code, never a public argument or serialized pointer.
- Keep ABI/language/library at 1. Preserve `wrappedTemplateNode`, `projectDependencies`, `parameterUnits`, `parameterEnums` and the public `validate --agent` interface. Source-free means no authoring files: v10 embeds prepared source, not a compiled program. Restore enum scopes before parsing, resolve project dependencies in the supplied context and check the locally compiled interface before exposing addresses.
- Normal compilation or loading still returns a ready `JitObject` or `snob::Runtime`. Copying a handle must not construct another processor. Explicit instantiation creates a new lifetime, not a snapshot of a running instance. In a dual-backend session the interpreter borrows that instance's roots and retains their owner; it must not borrow a sibling's roots or run construction twice.
- No caching through M5. M6 requires isolation (M3), exclusion of active host receivers (M4) and measurements before reuse (M5). Limit reuse to eligible live programs.
- Do not switch global storage, select instances through thread-local state or generate trampolines. No background compilation, persistent cache, serialized machine code or new format.
- Keep compilation, lookup, allocation, construction and teardown off the audio thread. Processing calls prebound pointers without locks, lookup or per-call reference counting.
- Preserve the [runtime target contract](../../snex/runtime.md) verified by `snex-runtime-targets#M8`. Bind each placement to its instance before registration can deliver synchronously. A resource hash is not a receiver identity. Keep bindings valid through disconnect, including on failure and teardown. Suspend and disconnect before switching, rebind before preparation, and leave both instances disconnected and processing stopped on failed replacement. Detach before providers disappear.
- Host replacement and trust belong to B/C. Interface checks are not replay of authoring context; Q7 policy remains with C/D.

## Proposed requirements (not approved)

- Prefix generated free and static functions with `_instance_` (root storage), and generated members with `_instance_`, `_this_` (current receiver with base adjustment), before source arguments. Include stateless generated helpers. Forward the same `_instance_` through every generated call, including free helpers called from members. Keep return operands and complex results separate from argument numbering.
- Native free functions, intrinsics, heap and vector helpers receive no new prefix. Native members and bound host functions retain only their existing receiver. Native placement and destruction hooks take storage only. Do not infer hidden arguments or sharing for arbitrary untyped MIR.
- Never copy a live native object or retain compiler-owned pointers. Share constants only with established immutability and lifetime. Keep mutable state and resolved bindings instance-local.
- Permit no module or binding changes after program publication. The last program owner releases the MIR context. Keep storage, code and bindings alive through teardown, then release storage before code.
- Preserve lifecycle order: bases, owned members, enclosing body. Run native placement in C++, not through MIR unwinding. Arm destructors only after success and reverse completed steps, including SNEX bodies, on failure. A borrowing interpreter does not replay the schedule.
- Keep direct host receivers session-exclusive. Matching signatures, addresses or script IDs do not establish lifetime. Never prolong a script API object's lifetime for reuse or introduce receiver rebinding. Unknown or instance-bound dependencies prevent publication; stable native imports can qualify. Stripped debug calls qualify only without receiver dependencies.
- Make new instantiation explicit. Use one generated convention even for exclusive programs.
