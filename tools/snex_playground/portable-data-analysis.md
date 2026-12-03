# Portable MIR pointer provenance audit

## Goal and scope

Reject process-specific addresses during SNEX-to-MIR lowering, before pointers
lose their type information. Do not infer pointer identity from integer size.
Normal JIT compilation remains permitted; portable export rejects a compiled
collection if lowering recorded any violations.

This is an exporter correctness check for the audited SNEX compiler, not a
sandbox or a validator for hostile, externally authored MIR. AST provenance
properties are internal compiler metadata, not signatures or security proofs.
The runtime accepts previously generated artifacts without requiring new
metadata. Only load artifacts from trusted producers.

## Emission-path inventory

| Path | Audit / reason it cannot embed an unchecked process address |
|------|------------------------------------------------------------|
| `TextLine::addImmOperand()` | Uses `State::immediateOperand()`, which records every non-null typed pointer, including small addresses. |
| Generic `MirCodeGenerator::_operands()` | Uses the same formatter for non-string operands; pointer arguments cannot bypass it through `mov`, `add`, etc. |
| AST `Operations::Immediate` | Preserves pointer identity and value before conversion to text. The MIR Immediate handler uses the formatter; missing provenance is a violation. |
| Bound external object arguments in `FunctionCall` | No longer cast an address directly to a numeric string. Emit through `addImmOperand()`. |
| Global / static stack `ComplexTypeDefinition` initialization | Audit typed initialization bytes before `InitValuesB64` packs them into i64 words. Missing provenance or an initializer audit failure becomes a violation. |
| Dynamic stack initialization | Uses audited child expressions and typed immediate formatting. Pointer-valued expression markers are child indices, consumed as indices rather than emitted addresses. The existing pointer-initializer branch does not emit a literal. |
| MIR-specific inliners | Pointer register sources are runtime arguments, members, dereferences, or symbolic operands. Remaining numeric strings are sizes, offsets, channel counts, and template integers, not casts of host pointers. |
| Root symbols, function labels, imports | MIR symbolic references, resolved during loading/linking. The import registry checks remain in place. |
| MIR inspection / layout dump address casts | Diagnostic output, not instruction or data emission. |
| Raw MIR text compilation | Has no typed provenance and is ineligible for portable export. Adding a raw module invalidates the collection's audit status. |

Raw operand strings still exist for registers, symbols, addressing expressions,
and already-audited packed numeric storage. They are not a general-purpose
escape hatch for native addresses. New native pointer emission must use typed
operands; new initializer representations must preserve an audit result.

At the MIR library layer, integers do not retain their pointer origin.
`MIR_new_int_op()` is therefore too late to make this distinction. MIR generation
duplicates function instructions and restores the originals after generating
machine code (`_MIR_duplicate_func_insns` / `_MIR_restore_func_insns`). Binary
writing emits symbolic reference names rather than linked process addresses.
The SNEX collection audit is retained independently of machine-code generation.

## Initializer audit

`TypeInfo::validatePortableInitialiser()` walks the original type and storage:

- Numeric fields and HiseEvent values are recognized as numeric storage.
- Span elements and struct members are visited recursively at their real offsets.
- Native pointer fields and references must contain null bytes.
- Dyn's integer header is distinguished from its pointer field at byte eight.
- Unknown or uncovered bytes must be zero. Nonzero opaque storage is a violation,
  not implicitly accepted as integers. Storage bounds are checked.
- Padding is zeroed before initialization; it is not guessed from numeric values.

Non-null pointers currently fail even if they point inside the same initializer.
Supporting those requires symbolic relocations, not copying their original
addresses. No pointer-size heuristic or numeric threshold is used.

## Why the old check rejected valid data

Global complex initializers are emitted as i64 storage words. Such words can
hold two ordinary ints, floating-point bits, or mixed struct fields:

| Fixture | Initializer bytes | MIR word |
|---------|-------------------|----------|
| `span/get.h` | Two ints: 1, 3 | `0x0000000300000001` |
| `struct/basic_copy.h` | Float 12.0f, int 9 | `0x0000000941400000` |
| `struct/basic_copy.h` | Double 16.0 | `0x4030000000000000` |
| `basic/assign_return_ref.h` | PolyData's 32-bit all-ones field | `0x00000000ffffffff` |

The previous signed-32-bit range check rejected these chunks. The stack-copy
path produced analogous false positives in the instruction-literal check.
Both range heuristics have been removed. Explicit MIR pointer-data checks,
long-double restrictions, native import checks, and existing library restrictions
remain.

## Regression coverage and results

`Portable MIR pointer provenance` tests cover typed pointer immediates, generic
instruction operands, AST pointer provenance, missing provenance, nested pointer
fields, dyn pointers, uncovered nonzero bytes, raw MIR rejection, bound native
object rejection, and packed numeric data / stack-literal replay.

On macOS ARM64:

- Full SNEX suite passes.
- Portable export: 307 Mac artifacts, 89 skips, zero failures.
- Portable verification: 307 Mac and 191 existing Windows artifacts pass.
- The 116 previous numeric-range rejections now export successfully. The only
  remaining compiler/exporter skips in this batch are two unsupported function
  signatures; other fixture-metadata skips are unchanged.

The newly exported cases still need Windows replay to establish cross-platform
coverage for that expanded subset. These tests do not establish portability to
big-endian targets, different pointer widths, or different native ABI layouts.
