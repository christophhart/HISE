# Original project introductions for confirmation

Temporary migration checklist, not a set of saved North Stars. Use the command in the matching project
session only. Compare the preview with the original wording before confirming. The source is each reviewed
package's introduction after the distilled field, with line wrapping removed. For interop the second sentence
is a separate paragraph. No sentence has been paraphrased to fit the validator.

## Single-sentence introductions

### snex

```text
/north-star Enable HISE developers to build, debug and deploy high-performance DSP processors using either visual scriptnode networks or handwritten SNEX, with consistent behavior across both workflows.
```

### snex-network-to-snob

```text
/north-star Implement the full pipeline that allows a scriptnode network to be compiled as a JIT compiled SNOB.
```

### snex-snob-project-integration

```text
/north-star Let developers use and distribute SNOB processors alongside native project nodes without shipping the original SNEX or XML files.
```

### snex-workbench-retirement

```text
/north-star Keep existing SNEX projects playable and exportable as HISE retires the legacy node editor and debugger.
```

### snex-api-catalogue

```text
/north-star Provide a fully documented API for SNEX for both external & internal code editors as well as other downstream consumers (website docs, MCP server, etc).
```

### snex-javadoc

```text
/north-star The work on the different metadata models surfaced the requirement of a Javadoc style comment parser and this project implements this in a reusable model that can also be used by HISE developers to provide the same inbuilt autocomplete facilities for client-written code.
```

### snex-scriptnode-metadata

```text
/north-star Fill the catalogue of metadata for the entire scriptnode library to allow production use of downstream consumers like the DSL parser or SNEX library nodes.
```

## Two sentences - requires a command version that accepts both verbatim

### snex-mir-instance-pointers

```text
/north-star Currently multiple instances of the same SNOB need to be recompiled because the data pointers are embedded in the JIT code. This project changes that to allow reusing JIT functions with different instance pointers to speed up compilation times for multiple SNOB objects.
```

### snex-graph-dsl

```text
/north-star A new language that allows text-based authoring of scriptnode networks. It sits on top of the existing ValueTree based data model but allows a better UX with more complex patches that require reusable building block abstractions as well as improved UX in agentic workflows.
```

### snex-interactive-graph

```text
/north-star With the introduction of the scriptnode DSL language we have a new text-based source of truth for DSP networks. The existing visual-programming based UX can still be useful for finetuning algorithms and this project aims to improve the editing and debugging experience when using these two authoring styles together.
```

### snex-external-editor

```text
/north-star Using an external code editor like Zed or VS-Code should provide feature parity with the internal HISE editor. Use the LSP and DAP protocols for standardised communication.
```

### snex-hisescript-interop

```text
/north-star The new ability of deploying SNEX code in plugins opens a new integration stream for SNEX where you can use a fast DSP language within the (slower) HiseScript interpreter for dedicated and scoped tasks. This project tries to define the interface layer on how these two languages interact with each other.
```
