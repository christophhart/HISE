# SNEX workbench refactor roadmap

## Goal and scope

Replace `snex::ui::WorkbenchData` with a small compile/debug session. Prove the new
session and interpreter debugger in the standalone SNEX playground before migrating
live HISE nodes and editor integrations. Keep the replacement independent of the
thread scheduler and of audio test fixtures.

The execution use cases are:

1. SNEX nodes inside a scriptnode `DspNetwork`.
2. `core.expr` and other `JitExpression` users. They already compile directly and
   do not depend on `WorkbenchData`; do not migrate their execution path.
3. The standalone SNEX playground and its unit-test/test-file workflow.
4. Future, separate feature: callable SNEX classes created from HiseScript using a fixed source filename.
   This is deferred until after the DspNetwork workbench migration. During development,
   each callable instance needs its own stable debug session
   and runtime state, even when instances share the same source file. HiseScript
   calls a backend-independent `SnexCallable`; the session compiles and owns the
   development JIT/interpreter object, while exported plugins use generated C++
   class bindings and a filename factory without the SNEX compiler. In the IDE,
   obtain the shared `ExternalScriptFile` for that filename; its `CodeDocument`
   backs the editor, while each callable retains its own session and debugger
   state. Reuse the session's source provider, URI diagnostics, and breakpoint
   routing without changing the HiseScript execution engine. See
   `guidelines/development/HiseScriptSnex.md` for the callable and FFI contract.

Backend SNEX editors and the HiseScript `.h` include editor are UI consumers
for the DspNetwork migration. The ValueTree-backed `PropertyIds::Code` editor
in `scriptnode/ui/PropertyEditor.cpp` is deprecated cruft: remove it instead
of migrating it. `core.expr` and other `JitExpression` users remain direct
ValueTree expression consumers, not session-backed code providers.

## New session contract

- `SnexSession` has a stable identity across recompiles, owns a `JitObject` and
  the main-class metadata needed by `SnexSource`, and notifies consumers when a
  new compile result is ready. Do not recreate the old `CompileResult` hierarchy.
- Extract the file and ValueTree code providers from `WorkbenchData`. The provider
  is the single source of truth for source URI, content lookup, and saving.
  `SnexSession::getUriContent()` only forwards to the provider. Compilation reads
  a source snapshot from it.
- Inherit from `UriErrorLogger` for attributed compilation and runtime errors.
  Publish a `UriLocationTree` from the AST for navigation and scope inspection.
  Map preprocessed AST positions back to editor source when necessary.
- Give each session one `UriBreakpoint::Owner`. Prefer a member adapter over
  inheriting both URI interfaces directly: `UriErrorLogger` and
  `UriBreakpoint::Owner` both inherit `UriLocation::Owner`. The adapter forwards
  identity and content requests to the session, and debugger actions to the
  active engine. Implement attach, pause, step, resume, and validated
  instruction-pointer moves without depending on JavaScript's execution scopes.
- Inherit `ExternalDataHolder` and forward its methods to the actual non-owned
  holder. Define behavior when no holder is attached, and keep the real holder
  alive for the duration of its attachment.
- Keep the session independent of threading. It already owns both `JitObject`
  backends. Generated development-runtime code declares one root `instance`
  of the processor class; MIR owns its storage, and the interpreter borrows
  the same root symbol after the shared-root work. Free-function wrappers
  access `instance` directly, so `SnexSource` needs no separate main-object
  allocation or host-supplied class pointer. Do not recreate the old public
  compile-result hierarchy. Before any live callback or paused execution can
  use replaced state, wake the pause and suspend execution through the existing
  compilation route. Switching backends within one compilation only rebinds
  wrapper callbacks; it does not rerun the instance constructor.

## URI identity and editor integration

- A live SNEX node gets its own stable session and breakpoint owner, even if
  multiple nodes share one code file or class. Use a composite `processorId`
  identifying the JavascriptProcessor, network, and stable node, and the full
  `ExternalScriptFile` path as `uri`. The file's name or Scripts-relative path
  is only a display label. A child owner points to the non-relocatable parent
  JavascriptProcessor; the two owners do not have the same processor ID.
- Code sources may be shared, but breakpoint state, runtime state, and paused
  execution belong to individual nodes. Two nodes using one file produce one
  CodeEditorPanel file entry, not one debugger instance. Select a session for
  debug actions and explicitly fan out shared-source breakpoints if desired;
  URI owner parentage does not do that automatically. Update editor navigation
  and URI/REST/DAP routing for composite processor IDs rather than passing
  them to ProcessorHelpers as JavascriptProcessor IDs.
- The standalone playground gets its own owner and stable processor ID. Set its
  base `UriLocation` on the code editor. Wire the editor to the session's logger,
  breakpoint owner, and location tree rather than duplicating editor features.
- Callable objects created from HiseScript share source lookup by filename, not
  breakpoint or runtime state. Give each development instance a distinct owner
  identity; route a stop to the particular object called by HiseScript.

## Current checkpoint

- `hi_snex/snex_public/snex_Session.h/.cpp` already provides file/Value source
  providers, stable URI identity, JIT/interpreter selection, a `JitObject`, main
  class metadata, URI compilation errors, and forwarding to an external-data
  holder. It has backend-selection and successful-compilation listeners and
  now owns URI breakpoints. The interpreter engine retains a location tree with
  source ranges from parser closing-brace offsets. Compilation publishes that
  tree; breakpoint requests resolve to executable statement pointers. The
  interpreter supports frame-aware step-into/over/out, breakpoint callstacks,
  paused expression evaluation, and validated instruction-pointer moves within
  the paused invocation. `UriBreakpoint::Executor` handles execution,
  `ThreadRunner` schedules pauses and evaluation, and `Owner` retains breakpoint
  state and UI forwarding. The session still has no scheduler or complete
  compile-result notification. Publication for live HISE audio callbacks needs
  its own safe integration.
- The standalone `tools/snex_playground/Source/MainComponent.cpp` owns a
  `SnexSession`, `PlaygroundTestController`, and the attached `SnexSessionEditor`;
  it does not construct `WorkbenchData`. The session owns the playground-only
  code provider, which owns the `CodeDocument` and loads test files. The session
  remains stable across file selection. The editor submits source snapshots to
  the standalone `PlaygroundTaskRunner`, which compiles and executes tests on one
  worker. The controller prepares fixtures on the compilation-clear notification;
  test failures use runtime URI errors in the editor. Compilation supersedes
  queued tests and wakes a worker paused before test execution. A JUCE
  `ReadWriteLock` holds the write side during compilation and the read side
  during worker test execution. Shift+F5 saving
  and interactive expected-compile-failure checks are intentionally unavailable;
  the command-line runner retains the latter. A unit test checks recompilation
  and retention of an older `JitObject`.
- The standalone controller currently supports the subset of test files accepted
  by `JitFileTestCase::prepareSessionCompilation()`. Node tests, dynamic returns,
  assembly checks and old watch/optimization panels are not yet available in
  this UI; unsupported cases report an error rather than a successful test.
  Interpreter breakpoints pause at statement boundaries and accept paused
  hover-evaluation jobs on the worker. Ordinary statement checkpoints check
  the atomic pending-move pointer; breakpoint resolution and URI construction
  do not run in that hot path. Requested breakpoint changes refresh the engine's
  statement map at function entry or after a pause, not inside every statement
  block. The scoped playground sleeper transfers resume and stepping actions
  to the interpreter on the execution worker. Step-into/over/out follow invocation
  frames, while explicit breakpoints can interrupt a step. Paused instruction-
  pointer moves can cross blocks, deliberately select branches, and enter loops
  through setup; moves that skip certain destructor-bearing definitions are
  rejected. The existing pause-next-test control still stops before executing
  a fixture.
- `hi_snex/snex_components/snex_JitPlayground.cpp` still contains the older
  context-menu/F5 prototype for HISE's shared `SnexPlayground` component. That
  component and other HISE consumers still use `WorkbenchData`.
- No live `SnexSource` uses `SnexSession` yet. HiseScript-created callables
  remain outside this migration. The SNEX-only shared-root path now compiles
  MIR first, binds compatible interpreter root slots to MIR symbols, and
  retains the MIR collection for the lifetime of a borrowing engine. Standalone
  interpreter compilation still owns its root allocation. Scoped unit tests
  cover scalar and compound JIT/interpreter round trips, root `instance`,
  incompatible borrowing, and older engines after recompilation. Live node
  backend switching and callback publication still need integration.
  `jit::CodeTransformer`,
  `jit::FreeFunctionAnnotator`, and `Types::ScriptnodeCallbacks` factories now
  supply the building blocks for the node migration. `SnexSession::compile()`
  also accepts an immutable channel-capacity request and a per-session transform
  configuration; it swaps transformers under the compilation lock, restores
  the previous set on a failed compile, and publishes capacity only on success.
  Queued requests must capture transform inputs by value. Session tests verify
  backend/channel rebinding without compilation, a requested capacity increase,
  and restoration after failed growth. Node-specific registration and live wrapper rebinding are still
  pending.
- `SnexPlayground` is also constructed by HISE editors in
  `hi_scripting/scripting/scriptnode/ui/PropertyEditor.cpp` and
  `hi_scripting/scripting/components/ScriptingPanelTypes.cpp`. The former
  `PropertyIds::Code` path is removed, while the latter moves to sessions.
  Keep the legacy component until its other consumers are migrated.
  `SnexSessionEditor` currently lives under `tools/snex_playground/Source/`;
  before HISE can use it, move its reusable editor UI into an appropriate
  module and supply HISE-specific source providers and execution context.
- Interpreter crash-prevention checks report runtime errors for identifiable
  null accesses, invalid dyn views and subscripts, integer division/remainder
  traps, invalid vector/index/loop inputs, null receivers, and invalid function
  or inliner inputs. Interpreter-only fixtures in
  `tools/snex_playground/test_files/interpreter-safe-checks/` check expected
  failure messages and are excluded from the JIT fixture run. Non-null dangling
  pointers, including references returned from expired local storage, remain
  undetectable without lifetime tracking.
- The full-compiler snapshot autocomplete prototype was removed because
  incomplete source could not reliably expose local declarations and parameters.
  An initial editor-only definition scanner now returns a `UriLocationTree` for
  typed function parameters and locals, using `TypeParser` with its own type
  registry. The parser itself is private to the unity translation unit; only
  tree-building and symbol-resolution APIs are public. The scanner retains
  earlier declarations across incomplete code. Basic source-defined struct
  and namespace scopes, qualified static lookup, and built-in member lookup
  are implemented. The standalone editor uses a separate debounced diagnostic
  tree for contextual tokens without replacing the compiled debugger tree.
  Simple `auto` inference, aliases, public inheritance, and integer template
  fallback are implemented. Full template substitution, argument-type overload
  resolution, and advanced malformed-source recovery remain out of scope.

Shared root storage for MIR and the interpreter is implemented in SNEX for
`compileJitAndInterpreter()`. Next, integrate DspNetwork compilation with the
existing `JavascriptThreadPool` before live HISE migration. Autocomplete's editor-only
symbol parser is implemented; profile it on representative live nodes.
The standalone worker snapshots source, prioritizes compilation over queued
test work, and can wake a paused breakpoint; arbitrary native execution is not
preemptible. Preserve the retained command-line `JitFileTestCase` runner for
unsupported UI fixtures. URI error listeners and editor updates must cross back
to the message thread. Do not start live node or HiseScript callsite migration
until publishing a new result cannot invalidate an active or paused execution.

## Remaining interpreter checks for live nodes

The former implementation plan in `snex_interpreter/snex_Engine.h` mixed completed
interpreter work with live-integration requirements. Keep the remaining work
here rather than maintaining a second roadmap in the class declaration:

- Validate the exact node callback signatures and `FunctionData` bindings for
  each node type, including complex references, block views, and `PrepareSpecs`
  passed by reference. `callUnchecked()` and `callVoidUnchecked()` omit the
  bound `FunctionData.object`; audit host callsites before using those helpers
  with interpreter trampolines. Confirm that runtime `UriError`s from native
  callback boundaries reach the correct session and do not unwind through an
  unguarded audio callback. Do not add recursive interpreter calls as part of
  this migration; the existing reentrancy guard rejects them.
- Check compiler/lowering validation of unsupported AST forms, unresolved
  symbols, and unsupported native signatures before initialisation. Continue
  auditing native constructors and dynamic root initialisers: an interpreter
  borrowing MIR data must not construct it again, but MIR must have supplied
  the intended initial state. Native functions and arbitrary host pointers
  remain outside interpreter crash-prevention guarantees.
- Profile the interpreter's normal DSP hot path on live nodes. Resolve symbol
  IDs, slot offsets, and callback selection before audio execution; avoid
  parsing, heap allocations, locks, and per-sample UI/error notifications.
  Keep audio-thread pause/wake and callback replacement within the existing
  safe execution boundary.
- Validate read-only paused inspection of local and compound values, source
  locations, and debugger moves in the HISE editor. The engine already exposes
  a `UriLocationTree`, `getDataLayout()`, and limited paused expression reads;
  a general paused REPL or textual `dumpTable()` is not a prerequisite for this
  migration. Do not dereference untrusted host pointers just to populate a
  debugger view. Expected compile errors belong to the common frontend;
  assembly-specific checks remain MIR-only.

## Autocomplete parser implementation plan

This is independent of session compilation and debugging. Model the symbol scan
on HiseScript's `IncludeParser`, not on `Compiler::parseWithoutCompilation()`.
Use the existing `addTokensWithContext()` provider interface for editor queries.
Do not revive the full-compiler snapshot, source-prefix repair, or popup-time
compilation. Keep the implementation in `hi_snex` so the standalone playground
can use it before any live HISE editor migration.

1. **Analysis context and type ownership (initial slice implemented).** Keep an
   editor-only `DiagnosticsParser : private ParserHelpers::TokenIterator` with a
   separate `GlobalScope`, `Compiler`, and ref-counted `NamespaceHandler`.
   Register built-in SNEX types and template factories through the existing
   `SnexObjectDatabase` API; never use the session's execution scope. The
   compiler is registration scaffolding, not a path to code generation. Build
   each analysis as an independent source snapshot. Store resolved complex
   types as owning `var` values in the matching `UriLocationTree::data["typeInfo"]`;
   use `Types::Helpers` for primitive type IDs/names. Preserve const/reference
   qualifiers only where completion needs them. An unresolved type stays
   unknown, not a guessed type. The tree and any type-registration context it
   needs must remain valid while the snapshot is queried.

2. **DefinitionPass (typed parameters and locals implemented; extend next).**
   Walk SNEX tokens and build a tree with source URI,
   character positions, nested scopes, declarations, and function parameters.
   Use `TypeParser` with the analysis handler for explicit types, including
   templates, aliases, and references. Recognize a declaration, not an
   assignment to an existing variable. Skip initializer and logic expressions
   without evaluating them, but track their delimiters so nested blocks and
   declarations inside them remain visible. Record each `auto` declaration
   with its initializer span and an unknown type for the next pass. Recover
   from an incomplete declaration at a statement or scope boundary and close
   still-open scopes at EOF. Keep symbols found before an error. Basic struct
   registration and `auto` initializer spans are implemented. Template headers
   are skipped leniently so declarations inside templated bodies remain visible;
   substitution and dependent types remain pending. Acceptance: `HiseEvent& e` and an explicitly typed local
   expose members from the correct scope even when the source ends at `e.`;
   unrelated
   globals, shadowing, declaration order, and file switches behave correctly.

3. **Tree-backed resolver (initial scope and qualified lookup implemented).** Following
   `HiseJavascriptEngine::SimpleExpressionData::Parser`, find the innermost
   scope at the cursor, walk outward, and collect visible definitions with
   their `typeInfo`, respecting declaration order and nearest-definition
   shadowing. For `e.` or `other.`, resolve the receiver definition first and
   use built-in `ComplexType` metadata or a source-defined struct node to find
   its members. For `Other::va` or `Namespace::name`, resolve each qualifier
   as a type or namespace scope rather than an instance, and collect only
   eligible static members or namespace symbols. Collect unqualified members
   only from the nearest enclosing struct; do not expose outer struct members
   as implicit members. Continue to consider valid namespace/global definitions
   separately. Return resolved symbols and types independently of UI tokens.
   Scope-tree lookup, static qualification, built-in member enumeration,
   source-defined instance members, and editor token creation are implemented.
   Do not copy HiseScript's shadow-expression evaluation or invoke the
   SNEX compiler at popup time.
   Acceptance: unit tests resolve typed parameters, locals, and built-in
   members correctly across nested blocks and incomplete source.

4. **Typed-completion editor wiring (implemented in the standalone editor).**
   Make a separate
   diagnostic tree available to `SnexLanguageManager`; retain its compiled
   `scopeTree` for debugger navigation. Build the new tree via the existing
   `mcl::TextEditor::LiveDiagnosticsTimer` debounce, and feed the resolver's
   results to an autocomplete-token builder via `addTokensWithContext()`.
   Keep keyword, template, non-template external type, Math, and macro
   providers separate. Qualified index templates must match and insert after
   `index::` without repeating the namespace. Plain document-word fallbacks
   must not compete with typed completions after `.` or `::`. If a debounce is pending when a SNEX popup is about to open, finish that scan first; never
   reparse or replace its snapshot once the popup is open. Clear diagnostic
   state on source switches and reject obsolete results. Acceptance: type a
   new `HiseEvent& e` or explicitly typed local and obtain correct `e.` or
   local completions without F5; test actual token extraction and insertion.
   Ensure the editor can extract a `::` qualifier and partial member name;
   source-defined static completion is verified in step 5. Use distinct token
   colours for methods and fields/variables, and preserve function parameters
   in inserted signatures with tabbable selection ranges.

5. **Source-defined structs (basic scopes, aliases, and public bases implemented).**
   DefinitionPass now marks struct scopes as category `"struct"`, records
   explicitly typed fields and methods, and registers their type for `TypeParser`.
   Public, private, and protected members remain in the tree with visibility
   metadata; only public members are offered as completions. The raw
   `ProcessData::data` pointer is private in the type registry. Using aliases
   feed the editor's type registry. Public source-defined bases contribute
   members recursively, without leaking private or protected members. Integer
   template parameters are treated as 1 when resolving type uses inside a
   templated method or struct; this is editor inference, not template
   substitution or instantiation. Extend malformed-declaration recovery and
   full template support only where needed. The resolver can use the struct's tree nodes
   for source-defined member completion: an enclosing method sees its own
   struct's bare members, and `Foo other; other.` resolves through `other`'s
   definition. Preserve `static` on fields and methods so `Other::va` offers
   `Other::value`, but not instance members, from another struct's method.
   Nested structs must not inherit outer members by lexical accident. No
   `this.member` syntax is required in SNEX. Acceptance: typed source-defined
   receivers, qualified static members, and unqualified members work in class
   methods, with shadowing and nearest-struct boundaries covered by tests.

6. **AutoPass (simple expressions implemented).** Visit recorded `auto`
   definitions in source order and infer identifiers, typed fields, unambiguous
   member or source-function calls, and array subscripts from metadata. Calls
   count arguments but never execute them or infer argument types. For
   example, `ProcessData<2>::toFrameData()` yields `FrameProcessor<2>` for
   `auto fd = data.toFrameData();` via `FunctionData::returnType`. Infer an
   `auto` symbol from an earlier resolved `auto` when possible; leave cycles,
   ambiguous overloads, and unsupported expressions unknown without discarding
   other definitions. Editor-only type inference also handles a call followed
   by a field, nested subscripts, and subsequent auto definitions. Leave unsupported or ambiguous
   expressions unknown; completion directly on an unassigned temporary still
   requires separate editor-expression support. Acceptance: `fd.` offers
   `FrameProcessor<2>` members, including `next()`, without compiling.

7. **Performance and deployment.** Measure the debounced scan and resolver on
   representative live nodes before considering background scheduling. Keep
   the editor parser and compiler scaffolding out of exported plugins. Do not
   change session compilation or debugger publication to supply autocomplete.

Add scoped `.cpp` unit tests for each pass and editor integration without
putting test registration in headers. The authorized playground test workflow
is the build/test path for these stages; no full HISE build is required.

## Node source transforms and callback selection

`jit::GlobalScope::registerCodeTransformer()` owns each `jit::CodeTransformer`.
`Compiler::compileJitObject()` and `compileJitAndInterpreter()` apply these
transformers to a copy of the editable source before the existing
`jit::Preprocessor`; the file provider still returns the unmodified document.
`jit::FreeFunctionAnnotator` appends one root `instance` and free wrappers.
`Types::ScriptnodeCallbacks::createCodeTransformer(classId, voices,
maxChannels)` constructs the common callback prototypes and channel-specific
wrappers. `createParameterTransformer(classId, voices, numParameters)` adds
`setParameter0` through `setParameterN` for the captured parameter layout.
`createCodeTransformer()` accepts an optional callback-ID allowlist so nodes
such as the oscillator can suppress incompatible generic process wrappers.
Multiple annotators must agree on the exact root instance type and identifier
and run in a defined order; the common callback scanner must inspect only the
user source, not wrappers appended by earlier transforms. Its current
signature-substring detection is fragile for comments, whitespace, overloads,
and methods from other classes; improve or validate it before relying on
optional callback discovery in live nodes. Rebuild per-compiler `FunctionData`
prototypes on each compile rather than caching references to an old compiler.

- `snex_node`: common prepare/reset/event/external-data/process/processFrame
  callbacks, with optional modulation/plot callbacks. Generate wrappers only
  for the signatures this node supports.
- `snex_shaper`: common prepare/reset/external-data/process/processFrame;
  suppress unsupported callbacks.
- `snex_osc`: common prepare/external-data plus its own
  `process(OscProcessData&)` wrapper. The generic `ProcessData<N>` wrapper is
  incompatible. `tick(double)` is called by the processor itself, not by the
  host's normal audio callback, so do not add a host wrapper without a use.
- `snex_timer`: prepare/reset/external-data plus a specific
  `getTimerValue()` wrapper. Keep its `HISE_INCLUDE_SNEX` optional build path.

For ordinary process/frame methods, generate distinct free-function names
`process1` ... `processN` and `processFrame1` ... `processFrameN` with the
matching `ProcessData<C>&` or `span<float, C>&` argument for each C from 1
through maxChannels inclusive. In the wrapper body, call `instance.process(data)`
or `instance.processFrame(frame)` without an explicit template argument:
SNEX resolves both an overload-only class and a `template <int C>` method.
Two isolated playground regressions verify both styles on JIT and interpreter:
`regression/channel_overload_deduction.h` and
`regression/channel_template_deduction.h`. Embedded SNEX tests now compile and
call the actual generated channel and parameter wrappers on both backends,
check shared processor state, and verify that an oscillator callback allowlist
omits generic channel wrappers. Additional tests compose that allowlist with
an `OscProcessData` wrapper and exercise a timer-specific `getTimerValue`
wrapper on both backends. These do not yet exercise live `SnexSource` callback
rebinding. The annotator's
`TemplateExpandData::includeTemplateParameter` is false for these callbacks;
it stays true for `instance.setParameter<P>(value)` because `double value`
cannot determine P. Verify the generated wrappers, not just hand-written
regressions, with node-specific compile tests.

When a node changes from C to another count within the compiled capacity,
select the corresponding free wrappers with
`Types::ScriptnodeCallbacks::resolveChannelCallback()` and update
`PrepareSpecs`/prepare state without recompilation. The resolver rejects counts
outside the compiled capacity and returns the selected backend's `FunctionData`.
Cache it outside the audio callback; do not perform string lookups per block or
sample. Rebinding callbacks must respect the network's safe execution boundary
and must not interrupt a paused interpreter invocation. Only a source/class
change, a parameter-layout change requiring new wrappers, or a requested count
above the compiled capacity requires a new compilation. Backend selection
within the same compilation only rebinds callbacks once MIR and interpreter
share the canonical root memory; it never constructs a second processor
instance. A new compilation may create a new root instance and reset state;
shared-memory switching does not promise state retention across recompiles.
The exported C++ node path still uses the processor class directly in the
scriptnode templates, without these development-runtime free wrappers.

## First: shared root storage inside SNEX

This pure SNEX prerequisite is implemented for `compileJitAndInterpreter()`.
Both backends compile from the same AST and type registry; MIR links separate
data symbols into its module and compiled code addresses them directly. The
interpreter borrows each compatible MIR root symbol, not one contiguous pool.
Changing `MirFunctionCollection::dataItems` after MIR linking cannot redirect
generated code. The interpreter-only path still owns an aligned root buffer.

1. Implemented: compile and link MIR first in
   `Compiler::compileJitAndInterpreter()`. `MirFunctionCollection::getRootStorage()`
   exposes named root addresses, type strings, and section sizes (including
   unnamed contiguous data items). Validate each interpreter root entry's
   type, required size, and alignment before binding. MIR does not provide one
   contiguous root buffer.
2. Implemented: an external-storage mode in interpreter root `Scope` binds
   root references to the matching MIR symbol pointers without freeing them.
   Ordinary local and function scopes are unchanged; the existing owned,
   aligned root allocation remains the interpreter-only fallback.
   Do not conflate borrowed storage with the existing `isExternal` flag for
   reference variables.
3. Implemented: binding precedes root pointer resolution and interpreter
   initialisation. MIR's linked root data supplies initial values; the
   interpreter skips its root initialisers when borrowing, so a backend toggle
   does not reinitialise the shared instance. Unsupported or incompatible
   mappings fail compilation explicitly rather than silently diverging.
   Continue auditing dynamic root initialisers and constructors beyond the
   tested scalar and compound defaults.
4. Implemented: the borrowing interpreter engine retains the matching MIR
   reference-counted function collection. Session members alone cannot keep
   an older MIR object alive after recompilation. Source-local and breakpoint
   state stay with the interpreter.
5. Implemented scoped tests in `snex_jit_UnitTests.cpp`: JIT -> interpreter
   -> JIT mutation of integer and zero-initialised roots and a processor
   `instance`; the same sequence for a `double` and compound root;
   incompatible borrowing; and
   retaining an older interpreter after a new compilation. Existing standalone
   interpreter inspection covers the owned-root fallback. The live generated
   scriptnode wrappers and nontrivial dynamic initialisers still need their
   own integration tests. Do not allocate an additional host-owned main
   instance.

## Playground-first implementation

1. Implemented: create `SnexSession` and standalone code-provider implementations. Preserve
   typed function entry points, the `JitObject`, and the metadata needed for
   callers. Keep the scheduler and test fixtures out of the session.
2. Implemented for the standalone playground: remove `WorkbenchData` from its
   compile, test, and editor path. The shared `SnexPlayground` component is still used by HISE, so
   preserve its legacy path until live HISE migration; build a standalone
   session-backed editor without a workbench instance.
   Keep `JitFileTestCase` and explicitly handle unsupported session fixtures.
3. Implemented for the standalone playground: add a small scheduler modeled on
   `JavascriptThreadPool` with ordered compilation and test work, paused
   evaluation jobs, and
   wake/unwind before recompilation replaces an executable. Snapshot requests,
   reject or discard stale test generations, and publish only the current
   result. Do not restart a running thread as a form of cancellation. The shared
   `JavascriptThreadPool` integration remains pending.
4. In progress: exercise the new path with the interpreter and retained SNEX
   test files. Source locations, URI breakpoints, runtime errors, paused value
   evaluation, stepping, and validated instruction-pointer moves are implemented
   and covered by focused tests. Continue expanding AST/runtime parity and
   interpreter safety coverage.
5. Implemented autocomplete: maintain the editor-only, error-tolerant symbol parser
   for scopes, parameters, locals, and typed declarations. Resolve member and
   method completions from its symbols without depending on successful
   compilation. Keep keywords, templates, Math functions, and preprocessor
   macros as separate providers. Profile the parser on live nodes.
6. Pending shared-pool and live DspNetwork integration: migrate live
   `SnexSource` and HISE editors to sessions. Keep the JavascriptThreadPool
   task API JavascriptProcessor-based: use the node's owning JavascriptProcessor
   for `Task::Compilation` and the session as its child breakpoint owner.
   Follow HiseScript's compilation entry sequence, including
   `deactivateSleepUntilCompilation()`, so paused SNEX execution wakes before
   replacement. The queued compilation path requests a suspension ticket and
   calls `killVoicesAndWait()` before running the task; audit direct
   `executeNow()` paths and failed suspension instead of assuming the task type
   alone guarantees safety. HiseScript-created callables and their C++ frontend
   adapter are deferred to a separate feature.

## Ordered atomic DspNetwork migration

The following is one atomic operation; intermediate steps need not compile.
Do not include the HiseScript-created callable feature in this migration.

1. Finish the shared MIR/interpreter root-storage work first. Generate the
   processor as a root `instance`, with free wrappers as the only functions
   the node binds. Keep the same MIR allocation and processor state across
   backend toggles; rebind wrappers without rerunning the constructor. Finalise
   the success/failure and old-object lifetime policy; do not add separate
   session-owned main-class object storage.
2. Attach each live node session as a child `UriBreakpoint::Owner` of the
   owning, non-relocatable `JavascriptProcessor`. Keep `Task` and `addJob()`
   JavascriptProcessor-based; set the session's `ThreadRunner` to the existing
   pool. Give sessions unique composite processor IDs and canonical full-path
   source URIs.
3. Replace the DspNetwork compile handler's private thread with
   `Task::Compilation` jobs carrying immutable source, polyphony, parameter
   layout, and maximum-channel-capacity snapshots. Use the parent processor
   as the task owner. Wake the active breakpoint with
   `deactivateSleepUntilCompilation()` before queuing, then use the pool's
   suspension ticket and audio-kill boundary. Check direct execution paths
   and suspension failure before replacing callbacks.
4. Make `DspNetwork::CodeManager` entries share cached `ExternalScriptFile`
   content and parameter metadata while each `SnexSource` owns its runtime
   session. Replace file providers with `ExternalScriptFile` document providers.
   Leave direct `JitExpression` code/property handling untouched. Distinguish
   the maximum channel capacity compiled into `process1` through `processN`
   from the node's current channel count. `SnexSession::getNumChannels()` now
   reports compiled capacity per successful generation; the node must track
   the current count separately. A move within capacity selects new callbacks
   without compiling; a move above capacity requests a new compile with a
   higher maximum and a fresh channel-bound transformer. The compile overload
   rejects growth without reconfiguration and publishes capacity only on
   success. Snapshot capacity for queued requests and recheck it before
   publication so stale work cannot replace newer bindings. Treat network
   polyphony as stable.
5. Register `CodeTransformer`s in each node session's `GlobalScope`, not in
   the shared file provider: `Types::ScriptnodeCallbacks::createCodeTransformer`
   for the applicable common callbacks, `createParameterTransformer` for the
   current parameter count, and a small `FreeFunctionAnnotator` for node-specific
   callbacks. The generic factory can now filter callbacks per node; create
   the oscillator's `OscProcessData` and timer-specific wrappers before
   replacing `SnexSource::preprocess()` and `addDummy*` boilerplate. Transform a copy of the editable
   source before `jit::Preprocessor`; keep its URI/content unchanged and
   distinguish diagnostics in the generated suffix from user-source locations.
   Do not use the legacy workbench compile-result hierarchy.
6. Connect `SnexSource::ComplexDataHandler` to `SnexSession` through its
   `ExternalDataHolder` forwarding interface; keep UI trees and listeners on
   the node. Bind free `setExternalData` for the selected backend before replaying
   existing external data. Migrate callback, parameter, complex-data, warning,
   and error publication for node, oscillator, shaper, and timer consumers under
   the safe execution boundary. Remove `SnexSource::object` and its implicit
   class-pointer injection only when no handlers need them; do not overwrite an
   interpreter free function's internal dispatch object.
7. Promote the reusable `SnexSessionEditor` from the standalone tool into a
   module. Bind the HISE `.h` editor to its `ExternalScriptFile` document and
   selected session, preserving separate editor-diagnostic and compiled-debug
   trees. Migrate `ScriptingPanelTypes.cpp`, the backend index/selection UI,
   and scriptnode floating tiles; delete the deprecated `PropertyIds::Code`
   editor path in `PropertyEditor.cpp` rather than migrating it.
8. Route composite SNEX processor IDs through their parent script processor
   to the selected node session for navigation, errors, DAP/REST breakpoints,
   evaluation, and stepping. `CodeEditorPanel` shows one registered file per
   source, even when two nodes use it; debug actions retain the selected
   session. Explicitly attach shared-source breakpoints to matching children
   if that behavior is wanted. Do not treat the composite ID as a Processor ID.
9. Separate the oscillator waveform preview from `SnexSource::Tester`; retain
   `JitFileTestCase` and the standalone playground fixture workflow. Remove
   the deprecated `DspNetwork::createTest()` and `ScriptNetworkTest` APIs and
   update their metadata, without porting them to sessions.
10. Remove `WorkbenchData`, `WorkbenchManager`, `SnexPlayground`, their
    compile/test/editor panels and disabled workbench sources after all live
    consumers are migrated. Remove obsolete floating-tile entries and unity
    includes; retain runtime/export code required by existing SNEX nodes.
11. Verify the completed operation: use the scoped playground workflow, then
    have the maintainer build HISE and test state continuity across backend
    toggles, `process1`/`process2` and `processFrame1`/`processFrame2` selection,
    channel changes within/above compiled capacity, shared-file node isolation,
    breakpoint wake/recompile, source navigation, external data, and
    backend/frontend configurations.

HiseScript's debugger already pauses a MIDI callback on the audio thread and
wakes it before recompilation. This behavior was verified in a HISE build and
is the preferred model for exact live SNEX buffer and scope inspection, rather
than diverting callbacks to worker jobs. Debug-mode dropouts are acceptable;
normal DSP execution must not acquire per-sample lookup or allocation costs.
The playground scheduler should share the pause/wake semantics without copying
the entire JavaScript thread-pool implementation.

## Keep and remove

Keep `JitFileTestCase`, the synchronous CI test-file runner, and its SNEX test
files and WAV fixtures. The playground may invoke that runner, but the session
must not own its audio fixtures. `core.expr` remains on its direct `JitExpression`
compilation path.

Remove after migrating their remaining consumers:

- The disabled `hi_backend/snex_workbench/DspNetworkWorkbench.h/.cpp` files,
  including `DspNetworkCodeProvider`, and their unity includes in
  `hi_backend/hi_backend.h` and `hi_backend/hi_backend.cpp`. Both files are
  entirely guarded by `#if 0`; do not confuse this with the active
  `DspNetwork::CodeManager` providers.
- `WorkbenchData`, its compile handlers, listener/result hierarchy, test-fixture
  state, and legacy debug presentation.
- The old `SnexSource::Tester` / `SnexTestBase` workbench test path only after
  separating its active waveform-preview use: `NewSnexOscillatorDisplay` calls
  `SnexOscillator::OscTester` to render its display buffer. Preserve that
  isolated-object preview through a small dedicated renderer, not the old
  workbench audio-test hierarchy. The shaper waveform uses its display buffer
  independently.
- The old test-fixture UI in `snex_ExtraComponents.h/.cpp`: `TestGraph`,
  `TestDataComponent`, `TestComplexDataManager`, `ParameterList`, and supporting
  controls with no remaining users. Remove their floating-tile registrations
  and menu entries after accounting for saved/custom layouts.
- The disabled `useValueTrees` branch in
  `tools/snex_playground/Source/MainComponent.cpp` that creates those panels.
- The deprecated ValueTree-backed `PropertyIds::Code` editor path in
  `hi_scripting/scripting/scriptnode/ui/PropertyEditor.cpp`; do not convert it
  to an `ExternalScriptFile` provider.
- Breakpoint-code injection and legacy editor log parsing, replaced by URI
  breakpoints and errors.
- Assembly from the shared compile result. MIR may expose assembly through an
  optional backend-specific view.
- The backend-only HiseScript `DspNetwork::createTest()` API and
  `ScriptNetworkTest` in `hi_scripting/scripting/scriptnode/api/`. They provide
  offline network audio tests, not SNEX compilation. Removing them changes the
  API for any external HiseScript callers; update related API metadata.

The maintainer builds and runs HISE and its tests. Do not build or run them from
this repository.
