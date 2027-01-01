# Strict JSON contracts

Ordinary `ValidatedJSON` construction retains HISE validation rules. Opt in once at registration by
compiling a native definition with `Schema::fromMetadata` or importing an already parsed schema.
Both create independent metadata trees. Schema export returns a detached `juce::var` object.

```cpp
using V = hise::ValidatedJSON;
using K = V::MetadataItem::Key;
V definition({ { K::id, "settings" }, { K::type, "JSON" }, { K::additionalProperties, false } });
definition.addProperty({ { K::id, "gain" }, { K::type, "double" }, { K::minimum, 0 }, { K::maximum, 1 } });
definition.addProperty({ { K::id, "mute" }, { K::type, "bool" }, { K::optional, true } });

V validator(nullptr);
if (auto r = V::Schema::fromMetadata(validator, definition); r.failed()) return r;
juce::var descriptor;
if (auto r = V::Schema::exportSchema(descriptor, validator); r.failed()) return r;
V independent(nullptr);
if (auto r = V::Schema::importSchema(independent, "settings", descriptor); r.failed()) return r;

V::ScopedEvaluator evaluation(validator);
validator = input;
if (!validator.wasOk())
{
    const auto error = validator.getError(); // Copy before cleanup: category, path fragments and detail.
    return juce::Result::fail(error.getErrorMessage());
}
return juce::Result::ok();
```

A wrapper copy aliases the tree. Give each concurrent worker its own imported root, including a separate
output validator. `ScopedEvaluator` releases evaluated values and rejects reentry; it is not a lock.
Read the result only on success. Error paths are stored leaf first and formatted by `getErrorMessage()`.

## Supported subset

- One explicit `type`: `object`, `array`, `integer`, `number`, `boolean` or `string`.
- `description` and `default` are annotations. Missing keys are not inserted. An explicit null is not
  an absent key and does not satisfy a typed property. Unconstrained extra fields may contain null.
- Objects: `properties`, unique declared names in `required`, boolean `additionalProperties` (default true).
- Arrays: one `items` schema, `minItems` and `maxItems`. Required arrays may be empty. For a native
  `Array[JSON]` supply one `JSON` child defining the record. Imported items may also be nested arrays.
- Numeric `minimum` and `maximum` are inclusive. Integral doubles satisfy `integer`; booleans are not
  numbers. String `enum` values must be unique. Unsupported keywords and native unions fail conversion.
- `Schema::checkJSON` rejects non-finite numbers, undefined, methods, script functions, buffers and other
  non-JSON values. Traversal is bounded to 64 levels. This is value checking, not a wire parser. Check
  strict syntax separately before accepting JSON text. A parsed `var` cannot recover discarded syntax.
- `ValidatedOpenAPI.h` is optional. Its base field projection uses the same recursive writer with
  OpenAPI formats; operation envelopes, documentation hooks and SNEX symbolic types stay separate.

## Extraction

From the reviewed baseline revision copy `ValidatedJSON.h`, `ValidatedJSON.cpp`, `ValidatedOpenAPI.h`,
`ValidatedSchema.h`, `ValidatedSchema.cpp` and `ValidatedSchemaTests.cpp` together. In `hi_tools.h`
include `ValidatedSchema.h` after `ValidatedJSON.h`. In `hi_tools_01.cpp` include both implementation
files in that order and the schema tests under `HI_RUN_UNIT_TESTS`. Do not replace whole unity files.

Run the registered JUCE suites `JSON Validator tests` and `JSON Schema tests` on the destination's JUCE
revision. The SNEX playground selector is a local convenience and is not required by the shared files.
