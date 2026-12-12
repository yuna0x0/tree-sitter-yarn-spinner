# AGENTS.md

A tree-sitter grammar for Yarn Spinner. `script/reference/README.md` names the Yarn Spinner version and the source files that the grammar is ported from, and lists the known differences.

## Rules

- The grammar accepts every file that the Yarn Spinner ANTLR parser accepts, with the same tree structure. The exceptions are listed in `script/reference/README.md`. A new exception is added there and to `script/reference/differences/`.
- Text is a `markup` node only if `LineParser.cs` accepts it as markup. Other text with a `[` stays `text`, so markup never makes a line an error.
- Node and field names are used by queries in other projects, such as the [Zed extension](https://github.com/yuna0x0/zed-yarn-spinner). Every rename goes in `CHANGELOG.md`.
- `src/parser.c`, `src/grammar.json`, `src/node-types.json` and `src/tree_sitter/` are generated: change `grammar.js` and run `tree-sitter generate`. `src/scanner.c` is written by hand.
- The `externals` list in `grammar.js` and the `TokenType` enum in `src/scanner.c` have the same order.
- The bindings and build files follow the templates of `tree-sitter init --update`.
- The version is changed with `tree-sitter version`, followed by `uv lock`.
- Commit and push only when asked.

## Checks

```bash
pnpm exec tree-sitter generate
pnpm exec tree-sitter test
script/reference/run.sh
```

Run `script/reference/run.sh` after any change to `grammar.js` or `src/scanner.c`. It needs the .NET SDK and takes about two minutes. `script/reference/README.md` explains the result and how to update to a new Yarn Spinner version.

## Notes

- Corpus tests use 18-character delimiters, since `---` and `===` occur in the inputs.
- `zig build` needs Zig 0.17. `zig build test -Dtest` fails there: the `zig-tree-sitter` commit that the tree-sitter 0.27.2 template pins depends on a tree-sitter commit whose build file needs Zig 0.16.
