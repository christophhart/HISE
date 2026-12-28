# Hizywizard documentation extraction and checks

Open `hizywizard.jucer` with the repository's Projucer, save it and build the Debug console target
in the generated IDE project. The project uses repository-relative modules. Only `Source/Main.cpp`
is compiled directly. No SNEX compiler, builtin catalogue or live editor is needed.

## Windows Debug workflow

Once the maintainer has generated the Visual Studio 2026 solution, run from the repository root:

```sh
python tools/hizywizard/buildandtest.py
python tools/hizywizard/buildandtest.py --suite discovery
python tools/hizywizard/buildandtest.py --no-build --suite parser
python tools/hizywizard/buildandtest.py --verbose
```

The wrapper locates MSBuild via `vswhere` or PATH and incrementally builds Debug x64. It stops on
build failure. Use `--no-build` for fixture-only edits, not after changing C++. `--suite` accepts
`parser`, `native`, `discovery`, `generation` or `binding`. The default output shows timing, suite counts and
bounded failure details. Full output goes to ignored `Builds/logs/build.log` and `Builds/logs/test.log`
under this project. Each step overwrites its own log. `--verbose` also prints the logs to the console.
Python is optional and is not required by the executable.

## Generate documentation

From the repository root with the Debug executable on PATH:

```sh
hizywizard tools/hizywizard/Snex.hizy --validate
hizywizard tools/hizywizard/Scriptnode.hizy --output:Documentation.json
hizywizard tools/hizywizard/Snex.hizy
hizywizard tools/hizywizard/Scriptnode.hizy
hizywizard tools/hizywizard/Snex.hizy --check
hizywizard tools/hizywizard/Scriptnode.hizy --check
```

Run `hizywizard -g` in a new project to create a starter `Hizyfile` without replacing an existing one.
Run `hizywizard Hizyfile` to generate its `OUTPUT_FILE`. `ROOT_DIR` is relative to the config file;
`INPUT`, `EXCLUDE` and `OUTPUT_FILE` resolve under that root. `--output:path` instead resolves from
where you invoke the tool. Use double quotes around paths with spaces, `#` for comments, `=` to set,
`+=` to append and a trailing backslash to continue a line. Inputs can be files, directories filtered by
`FILE_PATTERNS`, or filename wildcards. `RECURSIVE` and `WARN_AS_ERROR` take `YES` or `NO`.

`DOCUMENT_TYPES` selects first-line markers (see the [authoring guide](../../guidelines/style/snex-api-documentation.md)).
Duplicate kind/id pairs fail even in inactive branches. `--validate` checks without publishing;
`--check` requires an existing byte-identical output without modifying it. Failures return 1.
Choose `.json` for ordered records, `.xml` for inspection, `.bin` for the Zstd-compressed ValueTree,
or `.cpp` for the same bytes and size in `NAMESPACE`. Regenerate the two checked-in C++ resources
explicitly when documentation changes. Normal builds include them under their respective documentation
guards and do not run the generator. An empty index is valid before prose migration.

## Direct test invocation

From the repository root or `tools/hizywizard`, run the built executable (use its full path if needed):

```sh
hizywizard --test
hizywizard --test:parser
hizywizard --test:native
hizywizard --test:discovery
hizywizard --test:generation
hizywizard --test:binding
```

`--test` runs all five suites. Binding checks cover field inheritance, exact member keys, overload
spelling and stable collection merging without a compiler or catalogue. For the real builders, see
[snex_compiler](../snex_compiler/README.md#builtin-javadoc-binding-checks).

The parser suite finds `tests/parser` from the working directory or the
executable's project ancestors. It loads JSON files recursively in sorted order. Exit status is 0 for
success, 1 for failed checks and 2 for invalid usage or missing fixtures.

## Add a parser case without rebuilding

Create a JSON file in `tests/parser`, for example:

```json
{
    "input": ["/** Level.", " * @param Gain: Decibels.", " * @param Gain: Duplicate.", " */"],
    "expected": {
        "description": "Level.",
        "members": [{"kind":"param", "id":"Gain", "description":"Decibels."}]
    },
    "warnings": [{"line":3, "token":"Gain"}]
}
```

Use one string per source line. `expected` is the complete parser result without locations. Warnings
are ordered. Each token identifies its first occurrence on the one-based line. Use `[]` for no warnings.
Each case runs with LF and CRLF, checks the original warning ranges, projects the parsed object through
binary ValueTree serialization and checks the reconstructed data and typed view. Object key order is
irrelevant; array order and scalar types matter.

Run the case before changing the parser, then rebuild after C++ changes and repeat `--test`.
Native checks exercise JUCE types, invalid trees, reentry and mapped locations.

## CLI integration fixtures

Each direct subdirectory of `tests/discovery` or `tests/generation` is a standalone project containing
`Hizyfile`, uncompiled C++ input and `expected.json`. The runner copies it to a temporary path with
spaces and launches the same executable with an absolute config path. Do not add these inputs to the
Projucer project. Keep paths relative and outputs inside the fixture. The runner removes its copies.

- `entries` specifies the exact ordered records expected under `entries` in the generated JSON.
  Each record has `kind`, opaque `id` and `documentation` matching the parser schema.
- `errors` instead requires exit 1, all listed diagnostic fragments and no published JSON file.
  Exit 2 (CLI usage) never satisfies a negative test.
- Generation also needs `Reversed.hizy` with the input order reversed, and `xmlContains` tokens.
  The runner checks validate/check write behavior, byte equality across two roots and input orders
  for JSON, XML, binary and C++ outputs, XML readability and Zstd expansion to a versioned tree.
  It also exercises lookup and rejects corrupt frames, truncated trees, malformed records, duplicate
  identities and incompatible versions without exposing a partial index.
