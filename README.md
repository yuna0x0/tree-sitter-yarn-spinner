# tree-sitter-yarn-spinner

A [tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for [Yarn Spinner](https://www.yarnspinner.dev), a dialogue system for interactive fiction and games.

Targets Yarn Spinner v3.3.2. Porting notes are in [script/reference](script/reference/README.md).

## Editors

### Zed

Use the [Yarn Spinner extension](https://github.com/yuna0x0/zed-yarn-spinner).

### Neovim

```bash
tree-sitter build -o ~/.local/share/nvim/site/parser/yarn_spinner.so
mkdir -p ~/.config/nvim/queries
cp -r queries ~/.config/nvim/queries/yarn_spinner
```

```lua
vim.filetype.add({ extension = { yarn = "yarn" } })
vim.treesitter.language.register("yarn_spinner", "yarn")
vim.api.nvim_create_autocmd("FileType", {
  pattern = "yarn",
  callback = function() vim.treesitter.start() end,
})
```

### Helix

`languages.toml`:

```toml
[[language]]
name = "yarn-spinner"
scope = "source.yarnspinner"
file-types = ["yarn"]
comment-token = "//"
indent = { tab-width = 4, unit = "    " }
grammar = "yarn_spinner"

[[grammar]]
name = "yarn_spinner"
source = { git = "https://github.com/yuna0x0/tree-sitter-yarn-spinner", rev = "<commit>" }
```

```bash
hx --grammar fetch
hx --grammar build
mkdir -p ~/.config/helix/runtime/queries
cp -r queries ~/.config/helix/runtime/queries/yarn-spinner
```

## Bindings

Rust:
```bash
cargo add tree-sitter-yarn-spinner
```

JavaScript / TypeScript / Node.js:
```bash
pnpm install tree-sitter-yarn-spinner
```

Python:
```bash
uv add tree-sitter-yarn-spinner
```

C, Go, Java, Swift and Zig bindings are in `bindings/`.

## Development

Requires a JavaScript runtime such as [Node.js](https://nodejs.org/) and a C compiler.

```bash
pnpm install
pnpm exec tree-sitter generate
pnpm exec tree-sitter test
pnpm exec tree-sitter parse YOUR_FILE.yarn
```

## License

This project is licensed under the [MIT License](LICENSE).
