# Changelog

All notable changes to this project are documented in this file. The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- A Java binding.

## [0.1.0] - 2026-12-12

The node types changed in this release. Queries written for 0.0.7 need to be updated.

### Added

- `character_name` nodes for the name of the character at the start of a line.
- `markup` and `markup_property` nodes for markup such as `[wave speed=2]`, `[/wave]` and `[pause /]`.
- `body`, `block`, `escape_sequence`, `true` and `false` nodes.
- `left` and `right` fields on `binary_expression`, and an `argument` field on `unary_expression`.
- `statement` and `expression` supertypes.
- `queries/highlights.scm` and `queries/tags.scm`.
- Corpus, highlight and tag tests.
- A CI workflow.
- Prebuilt Node.js binaries and a Wasm binary in the npm package.
- Scripts in `script/reference` that compare the grammar with the Yarn Spinner parsers.

### Changed

- The grammar and the scanner are a port of the Yarn Spinner v3.3.2 grammar.
- The parser is generated with tree-sitter 0.27.2. `grammar.js` is an ES module, and the bindings follow the 0.27.2 templates.
- Keywords, delimiters and operators are anonymous nodes: `"if"` instead of `if_kw`, `"<<"` instead of `command_start`, `"->"` instead of `shortcut_arrow`, and so on.
- `rest_of_line` is `header_value`, and the title of a node is an `identifier`.
- `paren_expression` is `parenthesized_expression`, `member_expression` is `type_member_reference`, and `once_clause` is `once_primary_clause`.
- `variable` is a single token.
- Newlines, indents and dedents are no longer nodes.

### Removed

- `call_statement`. Yarn Spinner removed the `call` statement, and `<<call ...>>` is a `command_statement`.
- `null_kw`.
- The `body_start` and `body_end` fields of `node`, and the `expr` field of `when_header`.

### Fixed

- A command on an indented line after an option was an error.
- A command needed a blank line before and after it in some places.
- Indented option bodies were not grouped under their option.

## [0.0.7] - 2025-08-08

### Changed

- Project description in the package metadata.
- Version of the Zig package.

## [0.0.6] - 2025-08-07

First published release.

[Unreleased]: https://github.com/yuna0x0/tree-sitter-yarn-spinner/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/yuna0x0/tree-sitter-yarn-spinner/compare/v0.0.7...v0.1.0
[0.0.7]: https://github.com/yuna0x0/tree-sitter-yarn-spinner/compare/v0.0.6...v0.0.7
[0.0.6]: https://github.com/yuna0x0/tree-sitter-yarn-spinner/releases/tag/v0.0.6
