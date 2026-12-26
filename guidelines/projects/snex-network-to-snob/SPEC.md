# Standing requirements - snex-network-to-snob

## Established requirements

- The target, not an existing command capability, is `snex_compiler compile --input:MyNetwork.xml` producing `MyNetwork.snob` with the network's real public interface. It must run after deleting original XML and sources, without a project DLL, live DspNetwork or duplicate external data holders. Host assets arrive through declared slots.
- Use the existing source-based SNOB format and runtime, not a frozen network, second execution engine, new artifact format or live synchronization scheme. Keep native MIR and the interpreter. Under `hi_snex/snex_snob/`, `SnobExporter.cpp` writes prepared source, `SnobArtifact.cpp` enforces v9, and `SnobRuntime.cpp` restores parameter enums, recompiles locally and compares interfaces. This does not replay authoring context or pragma policy.
- Network XML and supported Graph DSL -> NetworkWriter output converge on a validated ValueTree -> ValueTreeBuilder. Preserve `CppDynamicLibrary` for the existing DLL path; `JitCompiledInstance` produces inherited wrapped SNEX plus metadata for transformers and the SNOB exporter. No DSL parser is required at deployment. Handwritten SNEX remains independently usable. Keep graph import debugging distinct from whole-network compilation. XML must not require an explicit wrapping request.
- Optimize for one correct path, not a general language rewrite. Reproduce remaining defects before editing and provide focused regressions and fixes in the owning subsystem. Reserve `HISE_DSL_EXPERIMENTAL` for exceptional temporary shortcuts only. Document each limitation and replacement in a code comment, preserve a safe disabled path and real feature guards, and report each shortcut and the unguarded baseline to R. Keep general fixes and tests outside the switch. No exceptions for incorrect sound, realtime allocation, lifetime or ABI safety.
- Limit inheritance to simple public non-virtual inheritance, not general C++ inheritance or vtables. Default construction schedules bases, owned members and then handwritten bodies; successful steps unwind in reverse. Native placements run in C++. Each body resolves against its concrete receiver. This does not provide arbitrary MIR exception unwinding or parameterized root constructors.
- Effective callback and static property discovery uses a declaration-only specialization, not a second executable instance, `code.contains()` or the IDE diagnostic tree.
- List and container access share checked compile-time indexing. Preserve named native setters alongside `setParameter<P>(double)` and resolve indexed setters by registered index. Bind instance-owned targets after child construction and before defaults. Resolve type and setter statically where possible; graph analysis is not required. Never serialize addresses or reconnect on each prepare/reset. Local send/receive is not a host runtime target.
- Preserve `TemplateClassBuilder`, high-level inliners, both builder formats and reusable DSP libraries. `hi_backend/snex_workbench/WorkbenchProcessor.cpp` is an export reference only, never a CLI dependency. Do not deploy through `JitCompiledNode` or `ValueTreeCodeProvider` or resurrect legacy freeze or UI paths.
- Containers own processing; transformers emit the root instance and free entry points. No second callback traversal. Use `1` or `NUM_POLYPHONIC_VOICES` for voice specialization, forwarding NV only where appropriate. Preserve fixed mono children, per-voice state and independent wrapper channel counts. No runtime macro for the public interface.
- Use legal SNEX methods rather than C++ helpers `getT`, `connectT`, `getParameterT` or `setParameterT`. No generated-text scraping, metadata struct round trip or additional XML sidecar. Preserve per-type slot indices and embedded versus external ownership. No hidden file dependencies or authoring data required at load time.
- Fail closed on unverified semantics. Initially reject split, clone, Faust, embedded SNEX, unbound third-party nodes, global cables, host runtime targets and unsupported containers, routes, wrappers or data modes. Assume no host connection callback. Embedded SNEX would require closed source dependencies and safe namespacing. Keep complex infrastructure such as convolution tail rendering in C++; clone and host-specific integrations can remain unsupported.
- Use only permitted Debug compiler and playground workflows. HISE builds/tests, Release builds and live host acceptance belong to the maintainer. Do not infer platform exchange, project integration or Release acceptance from CLI results.
- Optional offline probes must not introduce probe nodes, DSL syntax, a separate trace runtime, XML, MIR or SNOB changes. Opt in only at interpreter compilation. Avoid duplicate side effects, constructor probes and fan-out probes. Offline allocation is permitted for these probes only.


## Refinements - Contract updates

- M2: Unify handwritten node declarations around SNEX_NODE for wrapped roots and container children, retaining DECLARE_NODE compatibility as needed. Parameterless nodes must not require a setter. This supersedes separate marker requirements and unconditional setter checks. Provide HiseEvent parity with the HiseScripting API, including isNoteOff().

- D0: Fix compiler friction exposed by milestone tests rather than adapting fixtures to pass. In particular, channel-generic child callbacks must work without explicit mono/stereo overload workarounds. This supersedes using workaround-based passing fixtures as evidence.

- M4: Use hasIdentifier() and hasParentId() for ValueTreeBuilder component comparisons, checking operands and stored components. Retain toString() for qualified names and operator== for structural identity. This supersedes raw component comparisons and the FactoryIds::matches() approach.

- M4: Every container's first child must have a compile-time-derivable channel count. Use the shared parseFixChannel() path and wrap::fix where needed, superseding reliance on callback specialization alone.

- M4: Use the C++ exporter as the architectural reference, not just handwritten D0 parity. Restore expressible shared structure and narrow format branches to required boilerplate and final emission wherever possible. D0 behavioral parity remains required.

- M4: Generate authoritative, self-contained #parameters declarations through ordinary SNEX source analysis and verify lossless metadata round-tripping. This supersedes direct parameter POD handoff from the network generator.

- M4: Initialize public defaults in generated constructors without relying on host setters. Use explicitly qualified Parameters::Name indices for public connections and defaults on both targets, superseding numeric public indices and host-only initialization.

- M4: Generate a C++ Parameters struct with static constexpr int indices. This explicitly permits the corresponding DLL golden header changes, superseding byte-exact preservation of the prior headers for this change only.

- M4: Reuse the C++ range declaration emitter and DECLARE_PARAMETER_RANGE macro family in SNEX, including inverted linear, skew and step variants. Match C++ fan-out semantics by selecting child I and binding its local connect<0>(), superseding propagation of the parent connection index. Nonlinear and inverted XML generation remain unverified.

- M4.alias: Support fixed-arity int and typename template aliases with mixed, repeated and reordered forwarding. Resolve scoped dependent targets by structural substitution and ordinary instantiation, preserving canonical type identity. Support global and nested namespaces, qualified references and struct-local aliases capturing enclosing parameters when manageable. Restore shared UsingTemplate emission, formatting, deduplication and namespace hierarchy while retaining the public SNEX root, superseding JIT-specific inline type workarounds.

- M4: Construct qualified wrap::data and wrap::no_data identifiers with NamespacedIdentifier::fromString() in shared embedded, external and matrix data generation. This supersedes single-ID construction on both exporter paths; retain the constructor assertion.
