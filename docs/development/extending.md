# Extending N++

A task-oriented map of the files to touch. Most contributions need no compiler
change: a new stdlib module is just a `.npp` file plus docs and a test.

## New standard-library module (pure N++)

1. Add `stdlib/<name>.npp`. Keep the module a thin wrapper where possible;
   imported declarations are global, so avoid short generic names.
2. Register it in `stdlib/README.md` and `docs/std/index.md`.
3. Add `docs/std/<name>.md` — required by `scripts/check_versions.py`.
4. Add a fixture under `tests/regression_programs/` or a `*_smoke.cmake` test
   and register it in `CMakeLists.txt`.
5. Run `python3 scripts/check_versions.py` and the focused CTest.

Import resolution searches the importing file's sibling `stdlib/`, then
`NPP_STD_DIR`, the compiled-in source root, and portable install paths
(`src/compiler/driver/project/modules.cpp`).

## New builtin

1. Add the signature to the matching `src/compiler/builtins/builtins_<topic>.hpp`
   and make sure `src/compiler/builtins.hpp` chains that header.
2. Add the LLVM IR declaration in `src/compiler/backend/codegen/llvm_cg_program.cpp`.
3. Implement the function in `src/runtime/<topic>/*.inc` and include it in
   `src/runtime/runtime.cpp` in the documented order.
4. Decide the other modes explicitly: native rewrites live in
   `src/compiler/driver/support/native_json.cpp` or the native emitter; VM math
   builtins are registered in `src/compiler/vm/vm.cpp`; interpreter natives in
   `src/compiler/interp/interp.cpp`.
5. Add docs and a cross-mode test.

A builtin that works only in one backend must say so in the docs and in
`docs/backend-support-matrix.md`. Do not advertise a capability that fails in
the default execution mode.

## New syntax feature

Touch, in order: `src/compiler/frontend/lexer/token.hpp`,
`lexer_literal.cpp`, `lexer_scan.cpp`; `frontend/parser/parser.hpp`,
`parser.cpp`, `parser_internal.hpp`; `ast/ast.hpp`; `semantic/semantic.cpp`,
`semantic_expr.cpp`, `semantic_stmt.cpp`; then the LLVM, interpreter, VM and
native backends; the formatter (`src/compiler/format/formatter.cpp`) and LSP
(`src/compiler/driver/lsp/server.cpp`). Add docs under `docs/language/` and
both positive and negative tests.

The two most recent examples are useful templates: default arguments are
expanded during semantic analysis
(`semantic/semantic_expr.cpp`, `generics::cloneExpr`), and string interpolation
is lowered in the lexer/parser to ordinary concatenation, so no backend needed
special handling.

## New CLI command

Add dispatch in `src/compiler/driver/driver.cpp`, a declaration in
`driver_internal.hpp`, an implementation in `driver/commands/<cmd>.cpp`, the
source file to `CMakeLists.txt`, help text in `driver/cli/usage.cpp`, docs in
`docs/tooling/commands.md`, and a case in `tests/cli_arguments_smoke.cmake`.

## New backend target

See `docs/build/targets.md` and `docs/backend-support-matrix.md`. A native
target requires `src/compiler/backend/native/native.hpp`, `target.cpp`,
`native.cpp`, the image writers and the generators; an LLVM-only target still
needs a compatible toolchain, target sysroot and linker. Add a compile-and-run
test before claiming support.

## Validation checklist

```bash
python3 scripts/check_versions.py
python3 scripts/check_docs_links.py
python3 scripts/audit_repository.py
cmake --build build && ctest --test-dir build --output-on-failure
python3 scripts/build_site.py
```

`docs/` is not part of the installed release (`CMakeLists.txt` install rules),
so documentation work cannot bloat release archives.
