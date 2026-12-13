# Testing N++

N++ verification is split across C++ unit tests, CMake-script integration tests, golden output contracts, cross-backend parity checks, and deterministic fuzz runners. They answer different questions: whether a component behaves, whether all execution modes agree, and whether a compiler change survives a clean checkout. This page maps the suite, shows how to run it locally, explains how to add a case, and gives guidance on reading failures. The repository reference is [development testing](../development/testing.md).

## Run the suite locally

```bash
cmake --preset=debug
cmake --build --preset=debug
ctest --test-dir build --output-on-failure
```

The `debug` preset inherits `default`, uses Ninja, writes to `build`, and enables `NPP_BUILD_TESTS`. To narrow a run, use a name filter:

```bash
ctest --test-dir build -R npp_lsp_smoke --output-on-failure
ctest --test-dir build -R npp_native_smoke --output-on-failure
ctest --test-dir build -R 'npp_(golden|interp_golden|vm_golden)' --output-on-failure
```

CMake script tests can also be invoked directly when they need custom variables, for example with `-DNPP_BIN=... -DNPP_SOURCE_DIR=...`. Those variables are required by the parity runners. The exact test list depends on CMake options and host platform.

## The test map

| Test | Purpose |
| --- | --- |
| `npp_tests` | C++ lexer, parser, semantic, and compiler unit checks |
| `npp_runtime_memory_test`, `npp_runtime_json_test`, `npp_runtime_http_test` | Runtime memory behavior, JSON grammar and escapes, HTTP argument handling |
| `npp_version_smoke`, `npp_self_test`, `npp_doctor_json_smoke` | CLI version, compile-and-run smoke, doctor JSON shape |
| `npp_diagnostics_smoke`, `npp_negative_tests` | Diagnostic formatting and rejected source inputs |
| `npp_lsp_smoke` | Real LSP initialize, change, completion, definition, formatting, and shutdown messages |
| `npp_frontend_fuzz_smoke` | 5,000 deterministic generated inputs through lexer and parser |
| `npp_fuzz_lexer_smoke`, `npp_fuzz_parser_smoke` | LibFuzzer harnesses when `NPP_BUILD_LIBFUZZER=ON` |
| `npp_regression_check` | Selected regression programs |
| `npp_native_smoke` | Builtin machine-code backend execution on supported platforms |
| `npp_golden`, `npp_interp_golden`, `npp_vm_golden` | Golden contract for compiled, tree, and VM modes |
| `npp_backend_parity`, `npp_differential_smoke` | Native versus LLVM output comparison |
| `npp_native_parity` | Every `stdlib/*.npp` module checked under both backends |
| `npp_all_npp_matrix`, `npp_mode_fuzz` | Every tracked `.npp` file across modes; generated cross-mode comparisons |
| `npp_jit_golden` | Golden contract through `--jit`, only in a JIT-enabled build |
| `npp_repository_sources`, `npp_check_versions` | Per-file format and lint checks, version consistency |

`npp test` is separate from CTest. It belongs to a N++ project with `npp.toml`, discovers `.npp` files under `tests/programs/`, compiles each with the builtin native backend, and requires exit status 0. There is no filter option and no test-attribute discovery. A missing `tests/programs/` directory means no project tests.

## Golden, parity, and differential tests

The golden contract comes from [semantics](../semantics.md): the compiler, LLVM path, tree walker, VM, and JIT must produce the same result for `tests/golden/`. `tests/golden/cases.cmake` lists twelve cases, from integer wraparound and argument order to `defer` order, float formatting, UTF-8 strings, struct copying, slice reads, pointer out-parameters, generics, and enum matching. Each case declares expected lines and exit status, or an expected diagnostic for check-mode cases. Runners normalize CRLF and trailing newlines before comparing.

```bash
ctest --test-dir build -R 'npp_(golden|interp_golden|vm_golden)' --output-on-failure
ctest --test-dir build -R 'npp_(backend_parity|differential_smoke|native_parity)' --output-on-failure
ctest --test-dir build -R npp_all_npp_matrix --output-on-failure
```

`tests/backend_parity.cmake` and `tests/differential/run.cmake` compile each program in `tests/parity_programs.cmake` with `--backend native` and `--backend llvm`, execute both, and compare stdout and exit code. `tests/native_parity.cmake` writes `stdlib-parity-report.txt` into the build tree and fails if an expected native-supported module regresses. The current status of each construct is recorded in the [backend support matrix](../backend-support-matrix.md).

## Matrix, fuzz, and negative tests

`tests/all_npp_matrix.cmake` walks every tracked `.npp` file under `examples`, `stdlib`, `tests`, and `selfhost`. It runs `check --backend native` and `check --backend llvm` for every file, adds `run --interp=tree` and `run --vm` for files with `main`, and adds `run --jit` only in a JIT-enabled build. Exit status 0 or 2 is acceptable: a diagnostic is fine for an invalid fixture, while a crash is not. Each run has a five-second timeout and receives fixed stdin.

`tests/mode_fuzz.py` generates one hundred programs with a fixed seed, prints `a + b`, `a - b`, and `a * b` in each, and compares output across tree, VM, and, when configured, JIT. Because the seed is fixed, a failure can be reproduced exactly. The frontend fuzz smoke test uses five thousand deterministic generated inputs where malformed input is an expected outcome; it is a stress test, not coverage-guided fuzzing. Negative tests under `tests/negative/` check that rejected sources produce the expected diagnostics.

## Adding a case

Choose the level that exercises the actual contract. A parser bug belongs in a C++ unit test; a semantic regression may need both a unit test and a check-mode golden case; a code-generation difference needs a fixture in `tests/golden/` plus a native program in `tests/native_programs/`; a CLI or packaging change needs a smoke script. Register a new CMake-script test next to the existing registrations:

```cmake
add_test(NAME npp_my_feature_smoke
  COMMAND ${CMAKE_COMMAND}
    -DNPP_BIN=$<TARGET_FILE:npp>
    -DNPP_SOURCE_DIR=${CMAKE_SOURCE_DIR}
    -P ${CMAKE_SOURCE_DIR}/tests/my_feature_smoke.cmake)
```

After adding an executable fixture, include it in `tests/parity_programs.cmake` if native and LLVM output must match. Update the expected list in `tests/native_parity.cmake` only when a stdlib module genuinely gains native support. Keep expected output in the golden case file rather than hardcoding it in a runner. Do not call a feature done until the test passes on the declared platforms; the [roadmap](../development/roadmap.md) uses that as its completion criterion.

## CI jobs

The `build` workflow configures and tests on Ubuntu, Windows, and macOS with `NPP_BUILD_TESTS=ON`, plus explicit native-backend smoke steps. The `quality` workflow runs C++ format and clang-tidy checks, validates the CTest inventory with `scripts/check_ctest_inventory.py`, and runs the fuzz, negative, differential, parity, examples, matrix, and mode-fuzz tests. Documentation links and version consistency are checked there too. A repository audit, `python scripts/audit_repository.py`, runs before the compiler build. CI runners do not install SDL2, so the graphics and audio degraded path is pinned by `npp_runtime_backend_state_test`.

No workflow enables `NPP_ENABLE_JIT`, so JIT golden and JIT matrix legs are local-only. See the [JIT guide](jit-guide.md) for a JIT build tree. The sanitizer recipe in [debugging](../development/debugging.md) can be reproduced manually; check which workflow files exist in your checkout before assuming a sanitizer job runs on a given commit.

## Interpreting failures

- Golden runners print the expected and actual text plus the exit code. Compare after newline normalization; a trailing carriage return is usually a fixture problem, not a semantic difference.
- Backend parity and differential runners name the failing program and show both outputs. That localizes the bug to native code generation or LLVM lowering.
- Native parity prints the report path and the module diagnostics, which usually point to a single unsupported builtin.
- Mode fuzz prints the generated source and all mode outputs. A mismatch there is a real divergence.
- In the all-npp matrix, exit 2 is not a failure. Exit 1, a hang, or a timeout is.
- On macOS the native backend is expected to decline with a `no emitter` message; on Windows and Linux it should emit PE32+ and ELF64 images respectively.

Platform differences are the usual explanation for a failure that appears in only one CI leg. Start with the focused test, then widen to the full suite after the fix.
