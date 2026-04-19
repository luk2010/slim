# Slim Language — VS Code Extension

Language support for the **Slim** programming language.

## Features

- **Syntax highlighting** — Full TextMate grammar for `.slim` files covering keywords, types, operators, strings, comments, attributes, and more.
- **Diagnostics** — Reports unterminated strings and unbalanced braces on save / as you type.
- **Autocompletion** — Keywords, built-in types, standard library functions, and document-local symbols.
- **Hover information** — Hover over keywords, types, stdlib functions, or your own symbols to see quick info.
- **Go-to-definition** — Jump to the definition of functions, classes, structs, modules, variables, and typedefs within the current document.
- **Document outline** — See all symbols in the Outline panel and breadcrumb bar.
- **Bracket matching & auto-close** — `{}`, `[]`, `()`, `<>`, `""`.
- **Comment toggling** — `//` line comments and `/* */` block comments.

## Getting Started

### Install from source

```bash
cd editors/vscode/slim-lang
npm install
npm run compile
```

### Run in VS Code

1. Open the `editors/vscode/slim-lang` folder in VS Code.
2. Press **F5** to launch the Extension Development Host.
3. Open any `.slim` file to activate the extension.

### Package as VSIX

```bash
npm install -g @vscode/vsce
cd editors/vscode/slim-lang
vsce package
```

Then install the generated `.vsix` file via **Extensions → … → Install from VSIX**.

## Extension Structure

```
editors/vscode/slim-lang/
├── package.json                  # Extension manifest
├── tsconfig.json                 # TypeScript config
├── language-configuration.json   # Brackets, comments, indentation
├── syntaxes/
│   └── slim.tmLanguage.json      # TextMate grammar
├── src/
│   ├── extension.ts              # LSP client (extension entry point)
│   └── server.ts                 # LSP server (diagnostics, hover, etc.)
└── out/                          # Compiled JS (generated)
```

## Roadmap

- [ ] Cross-file go-to-definition and workspace-wide symbols
- [ ] Semantic token highlighting
- [ ] Signature help for function calls
- [ ] Integration with `slimc` for full diagnostic reporting
- [ ] Code formatting
- [ ] Rename symbol support
