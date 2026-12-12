# AGENTS.md

A tree-sitter grammar for Yarn Spinner. `script/reference/README.md` names the Yarn Spinner version and the source files that the grammar is ported from, and lists the known differences.

## Rules

- The grammar accepts every file that the Yarn Spinner ANTLR parser accepts, with the same tree structure. The exceptions are listed in `script/reference/README.md`. A new exception is added there and to `script/reference/differences/`.
- Text is a `markup` node only if `LineParser.cs` accepts it as markup. Other text with a `[` stays `text`, so markup never makes a line an error.
- Node and field names are used by queries in other projects, such as the [Zed extension](https://github.com/yuna0x0/zed-yarn-spinner). Every rename goes in `CHANGELOG.md`.
- `src/parser.c`, `src/grammar.json`, `src/node-types.json` and `src/tree_sitter/` are generated: change `grammar.js` and run `tree-sitter generate`. `src/scanner.c` is written by hand.
- The `externals` list in `grammar.js` and the `TokenType` enum in `src/scanner.c` have the same order.
- The bindings and build files follow the templates of `tree-sitter init --update`.
- The version is changed with `tree-sitter version`, followed by `uv lock`. `tree-sitter version` does not update `pom.xml`: its version is changed by hand.
- The Java group id is `com.yuna0x0` and the package is `com.yuna0x0.jtreesitter.yarnspinner`. `pom.xml` differs from the template in the group id and in the `ci` profile, which leaves `publish.auto` off.
- The Java package is not published. `.github/workflows/maven-publish.yml.disabled` is a workflow for Maven Central that GitHub does not load under that name. It needs a Sonatype user token and a GPG signing key as secrets of the `release` environment.
- Commit and push only when asked.

## Checks

```bash
pnpm exec tree-sitter generate
pnpm exec tree-sitter test
script/reference/run.sh
```

Run `script/reference/run.sh` after any change to `grammar.js` or `src/scanner.c`. It needs the .NET SDK and takes about two minutes. `script/reference/README.md` explains the result and how to update to a new Yarn Spinner version.

## Notes

- With CLI 0.27.2, `tree-sitter init --update` does not read a Java namespace from `tree-sitter.json`. Each run recreates `bindings/java/main/io/github/treesitter/` and adds a second `let dir` line to `Package.swift`: delete the directory and revert the line.
- The Java test needs the tree-sitter library and the parser as shared libraries. On macOS, `DYLD_LIBRARY_PATH` does not reach the test JVM, so pass the directories with `JAVA_TOOL_OPTIONS=-Djava.library.path=<dirs> mvn test`. CI runs the Java test on Linux only.
- Corpus tests use 18-character delimiters, since `---` and `===` occur in the inputs.
- `zig build` needs Zig 0.17. `zig build test -Dtest` fails there: the `zig-tree-sitter` commit that the tree-sitter 0.27.2 template pins depends on a tree-sitter commit whose build file needs Zig 0.16.
