# Writing SNEX API documentation

Write for someone in the middle of implementing a node. The same registration feeds a small
completion popup, the API catalogue and hover. Put the most useful information
first so the entry works even when the reader sees only the first two lines.

## Where to author documentation

Mirror `hi_snex/snex_library/snex_jit_<Library>.cpp` with
`hi_snex/snex_docs/snex_docs_<Library>.cpp`. For `snex_ExternalObjects.cpp` use
`snex_docs_ExternalObjects.cpp`. Search for `namespace snex::docs::PolyData`
in `hi_snex/snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp` for the typed registration.
The corresponding prose is beside `PolyData` in `hi_dsp_library/snex_basics/snex_Types.h`.
Write static prose in a marked Javadoc block beside the implementation or its typed registration.
For example, `snex_docs_ApiClasses.cpp` places shared `Math.gain2db` help and its float-only
example beside one registration. `Snex.hizy` scans `hi_snex/snex_docs` but excludes `generated`.
Use `""` for help supplied by the resource; keep argument types, names and defaults in the builder.
Keep shared builder implementations and static `snex::docs::Helpers` methods in
`hi_snex/snex_docs/Helpers.cpp`, with declarations in `Helpers.h`.

- Use `namespace snex::docs::ClassName` and do not indent the namespace contents. Keep the
  class summary, example, template parameter help, members and methods together, in that order.
- Use `inline auto` functions returning `Method("name")` and a `create()`
  function returning `Class("Name")` with its template parameters, public members and methods.
  Arguments use `.withArgument(type, name, help)` and non-void results `.withReturnType(type, help)`.
- Append literal defaults after the help slot, e.g. `.withArgument("int", "count", "", 1)`
  or `.withIntTemplateParameter("CheckOnAssign", "", 0)`. Omit the last
  argument for a required value. Use numbers, not quoted digits. Do not repeat the literal in prose.
  Keep the compiler's default registration and argument name unchanged.
- Use fenced `@example` blocks for standalone examples. For nested examples in fluent admonitions,
  use `R"cpp(...)cpp"` starting on the next line, one tab deeper than `.withExample()` or
  `.withBadExample()`. The first nonblank line establishes the indentation removed from every line.
- Keep shared or computed help fluent where extracting it would duplicate registration logic (ramp,
  process, sample, index and wrapper families, backend hints and availability). Constants and aliases
  use separate symbol groups, not `@member`. Keep ordered exceptions such as the `index::clamped`
  hint after its shared hint. Native node projection stays in `snex_docs_NodeLibrary.cpp`.
- Include each new documentation `.cpp` in `hi_snex.cpp` before `snex_docs/Helpers.cpp`,
  inside `HISE_INCLUDE_SNEX_API_DOCS`. Add the class to `docs::Helpers::createApiMetadata()`.
- Bind the same definition with `SET_SNEX_DOCS(this, PolyData);` in a template builder or
  `SET_SNEX_DOCS(st, ModValue);` after registering a concrete struct's members and methods.
  The macro is a no-op without docs. Never guard callable registration. Check parity between
  exported and live signatures. The catalogue does not run the compiler.

## Structured comments and builtin discovery

[Hizywizard](../../tools/hizywizard/README.md) extracts explicitly marked C++ blocks into separate
SNEX and scriptnode resources. Builtin metadata builders look up those resources at finalization.
Existing fluent definitions remain authoritative. Builtin discovery does not scan user-written code.

### SNEX API visibility

Put `@internal` on its own line inside a declaration's `/** ... */` block. For builtins,
keep `@class`, `@method` or `@field` first. Use an exact method signature for a single
constructor or method overload, and `@field Type.Name` for a field or constant. In live
SNEX, place the comment directly before the declaration:

```cpp
struct Filter
{
    /** @internal */
    float scratch = 0.0f;

    float process(float x) { return x; }
};
```

Declarations default to public discovery. An internal type makes all its members internal;
there is no `@public` override. Fluent registrations can use `.withVisibility(ApiVisibility::Internal)`
or the final visibility argument of `withMember` and `withConstant`. This metadata is only
used with SNEX docs enabled. It does not change language access, compilation or overload
resolution. Use `private:` for access restrictions, not `@internal`.

Autocomplete omits internal entries even on explicitly typed receivers. Hover and direct
lookup still work. Public documentation and OpenAPI omit the entries, but signatures
that use an internal type retain its exact spelling without a link to a hidden entry.

### Live SNEX declarations

With `HISE_INCLUDE_SNEX_API_DOCS` enabled, put `/** ... */` directly before the class, struct,
field, method or free function. No builtin marker or resource generation is needed.

```cpp
/** Scales one sample.
 *  @member amount: Linear multiplier.
 */
struct Stage
{
    float amount = 1.0f;

    /** Applies the current multiplier.
     *  @param input: Unscaled sample.
     *  @returns The scaled sample.
     */
    float scale(float input) { return input * amount; }
};

float processSample(float x)
{
    Stage stage;
    return stage.scale(x);
}
```

Complete `stage.` to inspect the field and method, or hover over `scale` at the call site.
A field's own comment overrides `@member` on the enclosing type. `@param` matches argument and
template parameter names exactly. Document each overload separately, before `template` if present.

### Live graph declarations

In a live `#graph`, put an unmarked `/** ... */` immediately before the declaration. The graph parser
supplies the name. Completion uses the summary, not the tag lines. For example:

```cpp
#graph <Trim>
/** Adjusts the input level.
 *  @param Volume: Input gain in decibels.
 */
define @stage
{
    Graph: core.gain[@gain];
    Parameters: { Volume <=> @gain.Gain; };
};
export
{
    Graph: @stage;
    Parameters: { Input <=> @stage.Volume; };
};
#endgraph
```

The shared SNEX and graph tokenizer keeps `//` and `/* ... */` private. Commenting out a line
will not supply help or a node `Comment` for the next declaration.

Complete `@stage.Vo` or hover over `Volume` to see the explicit `@param` text. Use the exact
parameter ID, including any spaces. Remove `@param Volume:` to inherit the help for `core.gain.Gain`.
Only the first directly matched `<=>` target supplies help, recursively through public inputs.
Ordinary `=>`, raw `|=>` and transformed cables do not forward documentation.

### Live documentation warnings

The embedded editor and the SNEX language server publish documentation warnings after the normal
edit delay, without F5. They do not prevent compilation. For example:

```cpp
/** Adds a constant.
 *  @param Value A custom value.
 */
define @noise = math.add;
```

Inside a graph, change the second line to `@param Value: A custom value.` to clear the warning.
Use exact member names. Unknown tags, duplicate entries, malformed examples and unresolved or
ambiguous names are reported at the offending tag or name. `@see` can refer to a visible SNEX
symbol, a documented builtin, or, inside a graph, a graph symbol or factory path. HTTP and HTTPS
links are not checked. An undocumented declaration does not itself produce a warning.

### Builtin discovery markers

```cpp
/** @method Math.abs(float)
 *  Returns the absolute value of a float.
 */
```

Put the marker and exact public identity alone on the first meaningful line. Use `@class PolyData`,
`@namespace Math`, `@field PrepareSpecs.sampleRate`, `@method Math.abs` (shared), `@method Math.abs(float)`
(overload) or `@node core.gain`. The scanner does not infer a target from the following declaration.
Both sides of preprocessor branches are scanned, so define each kind and identity only once. The
builtin configs treat parser warnings as errors. Run `--validate` before regenerating the resources.

### Builtin examples

- `PolyData` uses `@class` for template help and a fenced example. The exact method marker
  `@method PolyData.getVoiceIndexForData(const ElementType&)` uses the registered generic type,
  not a particular specialization such as `float`.
- `@method Math.abs` in `hi_snex/snex_library/snex_jit_ApiClasses.h` supplies one description,
  argument and return value for all three registered numeric overloads.
- `heap` in `hi_dsp_library/snex_basics/snex_ArrayTypes.h` supplies the first titled warning.
  The remaining warnings stay fluent in `snex_docs_ComplexTypeLibrary.cpp` to preserve their order
  and nested positive and negative examples.

After editing a marked block, regenerate with `hizywizard tools/hizywizard/Snex.hizy` before rebuilding.
Run the same command with `--check` to verify regeneration. Compare the exported API and run
`Lifecycle.test_builtin_documentation_coverage` and `Lifecycle.test_openapi_matches_completion`
in `tools/snex_compiler/test_lsp.py`.

For discovered SNEX help, soft wraps in plain summaries, member summaries, return text and
admonition bodies become spaces to preserve existing popup and export text. Use details for
multiline Markdown and fenced examples for code. Explicit fluent text is not reflowed.

### Attachment and overrides

Treat discovered prose as the first builder call. Shared method help supplies defaults. An exact
`@method` overload overrides only the fields it supplies, including individual parameter descriptions.
Match registered types, including qualifiers, and use exact public parameter IDs. `@field` can refine
an individual `@member`. Missing help uses existing fallback text; prose never adds a callable or
changes its types, defaults, ranges, units or availability.

SNEX `Class` and `Method` accept explicit `withJavadoc()` calls without a discovery marker. Explicit
calls run in source order. The last supplied scalar wins; examples, hints and warnings append in
order. Tags and links keep their first occurrence. For example:

```cpp
auto add = Method("add")
    .withArgument("float", "a", "Earlier.")
    .withJavadoc(R"(/** @param a: Inline.
                     *  @param b: Inline.
                     */)")
    .withArgument("float", "b", "Later.");
```

This produces `Inline.` for `a` and `Later.` for `b`. Declare each argument once; `@param` describes
it, not its position. Keep specialized fluent hints such as `withVectorMath` and nested examples.
The scriptnode catalogue validates parameter, property, output and callback IDs separately, then
checks generated links after all families register. See the [Debug binding checks](../../tools/snex_compiler/README.md#builtin-javadoc-binding-checks).

Place `@node` immediately above the public class, template declaration or alias. For macro-generated
aliases, document each invocation, not the macro definition. See [fx.reverb](../../hi_dsp_library/dsp_nodes/FXNodes.h),
[envelope.ahdsr](../../hi_dsp_library/dsp_nodes/EnvelopeNodes.h) and the [math aliases](../../hi_dsp_library/dsp_nodes/MathNodes.h).
Keep the first paragraph of each node and parameter plain text for editor tooltips. Regenerate with
`hizywizard tools/hizywizard/Scriptnode.hizy`. Use `@callback process:` once for the registered overloads.
Keep `@param Gate:` distinct from `@output Gate:` and leave choice lists and defaults to registration.
Document observable callback effects, not empty handlers or delegation. Follow calls into the processor:
`fx.reverb` cuts off its tail on reset, whereas `filters.ring_mod` restarts its oscillator. Check exploration
notes against the implementation; the website need not mention callbacks. Keep the public parameter ID
when a shared wrapper exposes an unused input, and explain the limitation explicitly.
The pilot keeps related paths outside the registered catalogue fluent rather than adding unresolved `@see` links.

Scriptnode catalogue v4 keeps node details, returns, tags, related paths, ordered admonitions (kind, title,
body), examples (language, code) and member details separate. The renderer formats these records after
binding or reload. Do not put rendered Markdown sections or generated traits in the summary.

### Comment syntax

The shared `hi_tools` parser receives the comment without the discovery marker. An unmarked comment
like this one can be parsed directly but is ignored by builtin discovery:

````cpp
/** Applies gain with smoothing.
 *
 *  The gain is specified in decibels.
 *  @param Gain: The gain in decibels.
 *  @details Negative values attenuate the signal.
 *  @hint Set smoothing to zero for immediate changes.
 *  @warning Headroom: Positive gain may cause clipping.
 *  @example `core.gain[Gain:-6]`
 *  @example
 *  ```snex
 *  define @gain = core.gain;
 *  @gain { Folded:true; };
 *  export @gain;
 *  ```
 *  @see math.mul
 *  @tags gain, volume, attenuation
 */
````

- The first paragraph is short help (`@brief`); later paragraphs are details. `@description`
  and `@details` both introduce details. Preserve Markdown. Start each tag on its own logical
  line. Indentation does not change scope. When passed directly to the shared parser, `//` and `/* ... */` are literal prose.
- Use `@param` for arguments, template parameters and public parameters, `@member` for fields,
  `@property` for non-automatable properties, `@output` for modulation outputs and `@callback`
  for callback help. Put a colon after the entire exact ID, e.g. `@param Freq Ratio: text`.
  Do not add a type. `@param Gate:` and `@output Gate:` are distinct. Repeating the same kind
  and ID warns at the second name and keeps the first entry.
- Only short help and details belong to a member. `@returns`, `@hint`, `@warning`, `@example`,
  `@see` and `@tags` describe the declaration, even immediately after a member. Repeat `@see`
  for multiple targets. Separate search terms with commas.
- Hints and warnings retain their order. A title ends at a first-line colon followed by whitespace,
  not at `::` or `://`. Use single backticks for inline examples and triple fences for multiline
  code. A fence language is optional. Lines starting with `@` inside a fence are code.

## Templates, includes and overloads

Use the qualified SNEX name for the class, not its C++ wrapper name. Specify the bare library
ID only when an include is required. `wrap::fft_analyser` needs `.withInclude("wrap")`;
`index::wrapped` needs no include. Do not infer the library from the namespace.

```cpp
inline auto getParameter()
{
	/** @method MyList.getParameter
	 *  Accesses a parameter by its position in the list.
	 *  @param Index: Zero-based parameter index.
	 *  @returns Reference to the selected parameter.
	 */
	return Method("getParameter")
		.withIntTemplateParameter("Index", "")
		.withReturnType("auto&", "");
}
```

- Use `.withTypeTemplateParameter()`, `.withIntTemplateParameter()` and
  `.withVariadicTypeTemplateParameter()` on classes or methods. Preserve order and use the
  compiler's parameter names. A type pack gets one entry, not one per concrete instantiation.
- For direct `TemplateObject` registrations bind the generic declaration after populating
  `argList`, e.g. `SET_SNEX_DOCS(&object, ProcessData);`. Also bind each resulting native
  struct after adding its methods. The template builder handles both steps automatically.
- A direct method template such as `ProcessData::as<T>()` has no native method before its
  first use. Register it with `StructType::registerTemplateMethod()` before `SET_SNEX_DOCS` and
  use `addTemplateSpecialisation()` inside the factory. The shared provider can then show the
  declaration without running the factory. This path currently expects a unique method name.
- Repeat `.withMethod()` for each overload. Keep types exact, including `const` and `&`.
  Names, descriptions, defaults and return types cannot distinguish overloads. If dependent
  types make a match ambiguous, attach the specific method's `.toMetadata()` in its factory
  rather than guessing by registration order. Check that `applyDocumentation()` succeeds.
- Use `.withAvailability("Only available when `Segmented` is enabled.")` for a method
  omitted by some factories. This is display text, not a condition the documentation evaluates.
  Verify both enabled and disabled surfaces. Do not use it to hide a registration mismatch.
- For conditional fields use `.withMember(type, name, help, availability)`. See `index::normalised`
  and `index::unscaled` in `snex_docs_IndexLibrary.cpp`. The fourth argument is display text, not a
  default value. It makes the property optional and adds `x-snex-availability` without adding children
  to a primitive field. Test actual field presence and absence on concrete receivers.
- Use `.withConstant(type, name, help, value)` for fixed literals. Omit the value for a compile-time
  setting such as `NumChannels`. Use `.withAlias(targetType, name, help)` with symbolic channel counts.
  Neither is an instance member. The SNEX adapter exports the grouped `$constants` and `$aliases`
  directives as `x-snex-constants` and `x-snex-aliases` keyed by unqualified name.
- Never author `$returnType`, `$templateParameters`, `$include` or `$availability` manually.
  The builders emit these directives outside the positional argument list.

## Start with the class

The class popup is often the first thing a reader sees, before they know which method to look
up. Give it enough context to answer **when would I use this, and what do I do first?**

- Start with the job the class does. If there is a closely related alternative, explain the
  difference that matters when choosing between them.
- Follow with the usual calling pattern: who supplies the object, where to initialise it,
  or how it fits into a callback. Mention the most important constraint if getting it wrong
  changes behaviour: lifetime, allocation, voice selection, units or block boundaries.
- Aim for two or three short sentences. Do not spend the popup listing every member or
  describing the C++ implementation. Leave details specific to a method on that method.
- Consider a small example for every class. Include one when it teaches a pattern that is
  harder to infer from the signature than to see in code. Do not require one per class.

### Example: PolyData

A description like "Stores one element per voice" is true but leaves the reader to work out
why the voice count matters and how a node selects the right element. Prefer:

> Use `PolyData` for state that each voice needs to change independently, such as a gain
> value. Call `prepare()` with the node's `PrepareSpecs` before using `get()` to access
> the active voice's element.
>
> - `ElementType`: Type of the value stored separately for each voice.
> - `NumVoices`: Forward the node's `NV` template parameter.

```cpp
template <int NV> struct myClass
{
	PolyData<float, NV> gainValues;
};
```

The example shows where `NV` comes from. A declaration using `PolyData<float, 16>` would
compile but encourage readers to hardcode a voice count instead of following their node.

### Example: PrepareSpecs

> The host passes `PrepareSpecs` to `prepare()` so you can size buffers and calculate
> coefficients before processing starts. Use `blockSize` for capacity, but use the current
> block's `getNumSamples()` to decide how many samples to process.

Here the distinction between capacity and actual length is the useful part. A snippet that
just copies `specs.blockSize` into an integer would add nothing.

## Put details where readers need them

| Entry | What to explain |
| --- | --- |
| Template parameter | How to choose the argument, where it comes from and any constraints or defaults that affect usage. |
| Member | What the value means, its units or range, when it is valid and any easily confused value. |
| Method | When to call it, what changes, and any required ordering or side effects. |
| Argument | What the caller supplies or receives. Identify output references, units and meaningful boundary values. |
| Return value | How to interpret the result, especially failure, flags, borrowed references and `auto` results. |

Do not repeat the signature in prose. For instance, "Returns the changed value" misses the
important details of `ModValue.getChangedValue()`: it returns a flag, writes the output only
when an update is pending, and clears that pending update. A reader completing the method
should learn that even if they never opened the class documentation.

## Warnings and hints

Use `.withWarning()` for misuse that can break code and `.withHint()` for helpful techniques.
Both classes and methods accept a string or a titled builder. Keep the normal description useful
on its own. Do not duplicate the note there or embed the renderer's Markdown blockquote syntax.

```cpp
.withWarning(Warning("Not realtime-safe")
	.withDescription("Allocate in `prepare()`, not in `process()` or its helpers."))
.withHint("Reuse the allocation with `copyFrom()`.")
```

For methods marked `markRealtimeUnsafe()`, make the first warning `Warning("Not realtime-safe")`.
Repeat important restrictions on the class. Keep the native safety flag independent of documentation.
See `heap::setSize()` and `heap::makeCopyOf()`, which are restricted even when the sizes match.

`Warning` and `Hint` support `.withExample()` and `.withBadExample()` on the same note. Use a
self-contained positive example. The editor labels counterexamples **Avoid** and the normal example
validator skips them. Test any intended diagnostic separately. Never execute documentation examples.

`ValidatedJSON::MetadataItem::addAdmonition()` accepts only `warning` or `hint`, with optional
`Key::id` as the display title. The ordered `admonitions` list is separate from `children`. Titles can
repeat. `addProperty()` and `addAdmonition()` reject the wrong kind and return nullptr without inserting.
OpenAPI exposes these notes as `x-admonitions`, not schema properties or positional arguments.

For a method backed by `hise::VectorMath`, use `.withVectorMath<Op::Ramp>()` with the exact native
operation (see `snex_docs_ApiClasses.cpp`). Do not hand-author library lists or platform conditions.
`DocumentationContext::Catalogue` includes one SIMD hint per implemented optimized backend, with
`backend` set to `xsimd`, `ipp`, `accelerate` or `juce`. `DocumentationContext::Autocomplete` keeps
only the backend chosen by `resolveBackend()` in the running build. Scalar dispatch has no SIMD hint.
This describes kernel selection, not the instructions used for every sample or the target of an export.

## Choose examples that teach one thing

- Use a real SNEX context: a node template, `prepare`, `process`, `handleModulation`,
  an event handler or a scoped data lock. Include the surrounding lines that explain why
  the call belongs there. Omit unrelated node boilerplate.
- Show the usual path first. Good examples demonstrate forwarding `NV`, borrowing a view,
  checking a lock, consuming a change flag or iterating over a block. Skip obvious getters,
  arithmetic and examples that simply repeat the invocation shown by autocomplete.
- Put setup and relationships between objects on the class. Put a specific calling idiom on
  the method. Avoid copying the same example onto every related method or overload.
- Prefer a handful of lines with meaningful names. Include declarations and required includes
  so the snippet can be checked as written. Avoid ellipses, unavailable host objects and
  dependencies on fixture scripts. Never model allocation or blocking on the audio thread.
- Store raw SNEX source separately from the description (`.withExample()` on a class
  or method). The shared formatter adds the Markdown fence. If a registration
  lacks an example field, extend the shared metadata path rather than embedding fences in prose.

For example, the callback makes the meaning of the return flag clear:

```cpp
ModValue mod;

int handleModulation(double& value)
{
	return mod.getChangedValue(value);
}
```

## Review before merging a documentation batch

1. Check behaviour against the SNEX wrapper and implementation, not just the C++ method name.
   Verify units, ownership, side effects, defaults and any claims about realtime safety.
2. Read the class popup before its members. Can a new user choose the type and take the first
   step? Read a method in isolation too. Use backticks for identifiers and plain ASCII text.
3. Keep examples separate from prose length checks. Run `tools/snex_compiler/test_lsp.py`
   against the rebuilt Debug CLI. Extend its coverage for new receivers so the examples
   delivered to the editor are syntax-checked without execution. Syntax checks do not prove
   correct runtime behaviour.
4. Check representative popups in Zed and the embedded editor. If a popup feels crowded,
   remove repetition or move method-specific details out of the class summary before cutting
   the example that explains the usage pattern.
