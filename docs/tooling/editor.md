# Editor Integration

N++ provides a language server for any LSP-capable editor and a small CLI
command that generates workspace files. The repository does not bundle a
source-code IDE.

## Generate workspace files

From a N++ project directory:

```sh
npp editor
```

This writes `.vscode/settings.json` and a basic `N++ Build` task in
`.vscode/tasks.json`. The files are plain JSON and can be adapted to any
editor setup.

## Graphical editor example

```sh
npp editor --gui
```

This experimental path compiles and launches the bundled editor example. It
can require the LLVM/Clang fallback and graphics runtime, depending on which
constructs are used and how N++ was packaged. It is not a full replacement for
a mature IDE.

## Language server

`npp lsp` provides live compiler diagnostics, completion, signature help,
hover, go-to-definition, references, rename, document/range formatting, quick
fixes and workspace-symbol search. Configure your editor to start the N++
executable with the `lsp` argument; see [LSP setup](lsp.md). Workspace
indexing uses lexical declarations and known inferred types rather than a
complete semantic model; import aliases and some cross-file field inference
remain limited. A source debugger/debug adapter and format-on-save workflow
are not included.

## Limits

The CLI has no command to open a specific file at a line, pipe-to-editor mode,
or configurable theme/keybinding system. Consult the [CLI command
reference](commands.md) for supported commands and the
[roadmap](../development/roadmap.md) for planned improvements.
