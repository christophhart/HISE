# Standing requirements - snex

## Established requirements

- `snex` is a peer of implementation projects, not their parent. It owns priority, cross-cutting decisions, integration reviews and release gates. Implementation backlogs and cleanup changes remain with their owners. Delegate directly; a proxy has no separate approval. Priority is not a global queue. Do not defer existing correctness or safety defects until R.
- Supported visual and handwritten processors must run as one standalone SNOB with the same public interface and DSP behavior. Ordinary SNEX and native C++ DLL export remain independent paths. The graph DSL is optional authoring syntax, not the deployment format.
- Graph DSL passes through the authored model and `NetworkWriter`; network XML joins the pipeline at `ValueTree`. Retain direct template generation from the network tree. Wrapped SNEX joins handwritten SNEX at the compiler for SNOB production. The maintainer retired F without a comparative implementation: emitting DSL only to rebuild the tree adds a round trip that source-preserving interactive editing does not need.
- A v9 SNOB contains prepared source for local compilation. Standalone loading requires no original source files, XML, project DLL or live `DspNetwork`. The host still supplies declared assets. Loading individual nodes for debugging is not whole-network execution. Portable MIR transport is retired; native MIR is not.
- For every supported equivalence claim record fixture, build, channels, voices, block schedule, input, automation, events and assets. Compare interface, defaults, samples, timing, modulation, state and reset with stated tolerances. Unsupported networks must fail explicitly.
- Distinguish handwritten from generated, implementation from observed results, and maintainer verification from acceptance. A v8 exchange or Windows native runner smoke test is not a v9 cross-platform result.
- Preserve clone capacity versus active count and broadcast checks. Clone scratch is not an acceptance fixture. Use `dsl::Emitter` for on-demand network inspection and optional one-time migration, not live write-back or deployment. Preserve supported behavior, not original authoring structure. Do not persist DSL reconstruction metadata in network XML.
- Preserve legacy source loading, compilation, execution and export without mandatory conversion to SNOB or `SnexSession`. Keep shared tools and the standalone playground. Existing callable bindings do not imply general reference transfer or named schemas.


## Refinements - Contract updates

- Project: On macOS, the SNEX compiler and playground build scripts must pass an explicit xcodebuild -jobs limit from HISE_BUILD_JOBS or, secondarily, the user's Xcode concurrency preference. Fall back to automatic scheduling if neither is valid. This replaces unconditional automatic scheduling on macOS; Windows remains unchanged.
