# History - snex-node-capabilities

### Source-reported history

Source: `guidelines\proposals\snex-node-capabilities.md`. Neither inspected `project_database.dat` contained ThirdParty catalogue entries, so replacing that cache is unrelated to the proposed JSON migration.

## M1 - Header-based metadata and documentation

`NetworkCompiler::updateNodeProperties()` in `dialog_library.cpp` writes only `IsPolyphonic` and `AllowPolyphonic`, although the reader accepts additional manually authored properties such as `IsFixRuntimeTarget`. The configuration UI reconstructs the JSON file and can discard those flags.

All 27 inspected Triaz and SBB headers have corresponding JSON entries and generated registrations. All use `template <int NV>` and `IsPolyphonic`; two Triaz and all 13 SBB nodes use `AllowPolyphonic`. Neither project uses other JSON properties. Triaz's `jatin_saturation` contains an internally hardcoded mono processor.

## M2 - Recursive DSP capability propagation

`OpaqueNode` discovers event support from the implementation, but `ValueTreeBuilder` consults the legacy `IsProcessingHiseEvent` property when generating enclosing networks. `hasChildNodeWithProperty()` appears to search the subtree without respecting propagation boundaries; this is a potential correctness issue, not a confirmed runtime defect.

`OPTIONAL_BOOL_CLASS_FUNCTION` has fourteen invocations across seven wrappers and no observed direct uses in leaf DSP nodes. Its instance-based forwarding can query the innermost object rather than the immediate child. `CableNodeBaseClasses.h` already contains both a C++ normalisation declaration and a manually registered inverted property.
