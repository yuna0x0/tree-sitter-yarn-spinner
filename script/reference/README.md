# Reference comparison

Compares this grammar with the Yarn Spinner parsers. Requires git, Python 3, the .NET SDK (8 or later) and `pnpm install`. Runs on Linux and macOS.

```bash
script/reference/run.sh [SEED]
```

The script fetches Yarn Spinner at the commit in `REF`, builds its ANTLR parser (`antlr/`) and its markup parser (`markup/`), and parses the corpus tests, the Yarn Spinner test files and generated files with both. Everything it creates is in `work/`.

It fails when:

- a tree differs (`differ`)
- a file is an error only here (`ts-only-error`)
- text is markup here and invalid for `LineParser.cs`

Files that only the ANTLR parser rejects (`antlr-only-error`) are printed. Each should be one of the differences below.

## Sources

Yarn Spinner v3.3.2 ([`66f9f23`](https://github.com/YarnSpinnerTool/YarnSpinner/tree/66f9f236152dba1f6a3c0ac6c4fa8a557f04480b)). `grammar.js` and `src/scanner.c` are ported from:

- `YarnSpinner.Compiler/Grammars/YarnSpinnerParser.g4`
- `YarnSpinner.Compiler/Grammars/YarnSpinnerLexer.g4`
- `YarnSpinner.Compiler/IndentAwareLexer.cs`
- `YarnSpinner/YarnSpinner.Markup/LineParser.cs`, for character names and markup

## Differences

Accepted here, rejected by the ANTLR parser. `differences/` has a file for each:

- Hashtags after a command at the end of a line: `<<wait 1>> #tag`
- A `/` in a header value: `url: a/b`
- A file without nodes
- `null` as a function, type or member name
- `if(` at the start of a `when` header

Rejected here:

- Input after the last node. The ANTLR parser stops reading there. `antlr/Program.cs` reports it as an error, so `differences/trailing.yarn` is an error in both.

In the tree:

- Character names and markup are nodes. The ANTLR parser has them as text.
- An escape such as `\{` is an `escape_sequence` node.
- Whitespace at the end of a line, a command or a header value is not part of the node.
- A byte order mark is whitespace.

Character names and markup, compared with `LineParser.cs`:

- A `[` that does not start valid markup is a `text` node, so markup never makes a line an error.
- A marker name that starts with a digit or contains `|` is text.
- `#`, `//`, `<<`, `\` and `{` end text inside brackets too: `[color=#ff0000]` is text and a hashtag.
- Text before the first `:` is a `character_name` only when no expression, escape or `[` comes before the colon.
- Between `[nomarkup]` and `[/nomarkup]`, only `[/nomarkup]` is markup.
- Opening and closing markers are not paired.

## New Yarn Spinner version

1. Put the commit in `REF`.
2. Port the changes to the source files above.
3. Add corpus tests and run `run.sh`.
4. Update the version here, in the main README and in `CHANGELOG.md`.
