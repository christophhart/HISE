# Hizywizard foundation checks

Open `hizywizard.jucer` with the repository's Projucer, save it and build the Debug console target
in the generated IDE project. The project uses repository-relative modules. Only `Source/Main.cpp`
is compiled directly. No SNEX compiler, builtin catalogue or live editor is needed.

From the repository root or `tools/hizywizard`, run the built executable (use its full path if needed):

```sh
hizywizard --test
hizywizard --test:parser
hizywizard --test:native
```

`--test` runs both suites. The parser suite finds `tests/parser` from the working directory or the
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
Native checks exercise JUCE types, invalid trees, reentry and mapped locations. Discovery and resource
generation are not part of this target yet.
