# Writing SNEX API documentation

Write for someone in the middle of implementing a node. The same registration feeds a small
completion popup, the API catalogue and, eventually, hover. Put the most useful information
first so the entry works even when the reader sees only the first two lines.

## Where to author documentation

Mirror `hi_snex/snex_library/snex_jit_<Library>.cpp` with
`hi_snex/snex_docs/snex_docs_<Library>.cpp`. Search for `namespace snex::docs::PolyData`
in `hi_snex/snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp` for the reference layout.
Keep shared builder implementations and static `snex::docs::Helpers` methods in
`hi_snex/snex_docs/Helpers.cpp`, with declarations in `Helpers.h`.

- Use `namespace snex::docs::ClassName` and do not indent the namespace contents. Keep the
  class summary, example, template parameter help, members and methods together, in that order.
- Use `inline auto` functions returning `Method("name").withDescription(...)` and a `create()`
  function returning `Class("Name")` with its template parameters, public members and methods.
  Arguments use `.withArgument(type, name, help)` and non-void results `.withReturnType(type, help)`.
- Append literal defaults after the help text, e.g. `.withArgument("int", "count", "Elements written.", 1)`
  or `.withIntTemplateParameter("CheckOnAssign", "Check bounds on assignment.", 0)`. Omit the last
  argument for a required value. Use numbers, not quoted digits. Do not repeat the literal in prose.
  Keep the compiler's default registration and argument name unchanged.
- Put raw examples between `R"cpp(` and `)cpp"` on separate lines, flush left with only the
  example's own indentation. `.withExample()` trims the outer whitespace.
- Include each new documentation `.cpp` in `hi_snex.cpp` before `snex_docs/Helpers.cpp`,
  inside `HISE_INCLUDE_SNEX_API_DOCS`. Add the class to `docs::Helpers::createApiMetadata()`.
- Bind the same definition with `SET_SNEX_DOCS(this, PolyData);` in a template builder or
  `SET_SNEX_DOCS(st, ModValue);` after registering a concrete struct's members and methods.
  The macro is a no-op without docs. Never guard callable registration. Check parity between
  exported and live signatures. The catalogue does not run the compiler.

## Templates, includes and overloads

Use the qualified SNEX name for the class, not its C++ wrapper name. Specify the bare library
ID only when an include is required. `wrap::fft_analyser` needs `.withInclude("wrap")`;
`index::wrapped` needs no include. Do not infer the library from the namespace.

```cpp
inline auto getParameter()
{
	return Method("getParameter")
		.withDescription("Accesses a parameter by its position in the list.")
		.withIntTemplateParameter("Index", "Zero-based parameter index.")
		.withReturnType("auto&", "Reference to the selected parameter.");
}
```

- Use `.withTypeTemplateParameter()`, `.withIntTemplateParameter()` and
  `.withVariadicTypeTemplateParameter()` on classes or methods. Preserve order and use the
  compiler's parameter names. A type pack gets one entry, not one per concrete instantiation.
- For direct `TemplateObject` registrations bind the generic declaration after populating
  `argList`, e.g. `SET_SNEX_DOCS(&object, ProcessData);`. Also bind each resulting native
  struct after adding its methods. The template builder handles both steps automatically.
- Repeat `.withMethod()` for each overload. Keep types exact, including `const` and `&`.
  Names, descriptions, defaults and return types cannot distinguish overloads. If dependent
  types make a match ambiguous, attach the specific method's `.toMetadata()` in its factory
  rather than guessing by registration order. Check that `applyDocumentation()` succeeds.
- Use `.withAvailability("Only available when `Segmented` is enabled.")` for a method
  omitted by some factories. This is display text, not a condition the documentation evaluates.
  Verify both enabled and disabled surfaces. Do not use it to hide a registration mismatch.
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
