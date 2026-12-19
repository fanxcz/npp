# Changelog

All notable changes to N++ are documented in this file.

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [4.0.0-dev.3] - 2026-12-19

- Check array indexes and slice bounds in the VM before accessing the backing array.
- Preserve escaped Unicode, including surrogate pairs, in LSP formatting. Skip a repeated parse when the formatter produces identical bytes.
- Build repeated strings by doubling, handle empty strings immediately and strip TOML comments when locking dependencies.
- Keep Make and CMake version reporting in sync. [Install the toolchain](https://github.com/fanxcz/npp/blob/v4.0.0-dev.3/docs/getting-started/installation.md).
- Development packages for Windows, Linux and macOS. ESP32-S3 hardware validation is pending.

## [4.0.0-dev.2] - 2026-12-19

- Correct narrow integer arithmetic and shifts in interpreted and native execution. Diagnose signed division overflow and excessively long expression chains.
- Reuse VM argument storage, avoid copying return frames and remove redundant LLVM instructions.
- Run workspace commands in Studio with Ctrl+`. See the [installation guide](https://github.com/fanxcz/npp/blob/v4.0.0-dev.2/docs/getting-started/installation.md).
- Development build for Linux x64, Windows x64 and macOS. Studio on macOS targets Intel, the CLI targets Apple Silicon. Hardware validation remains open.

## [4.0.0-dev.1] - 2026-12-19

- Retire the separate RV32 teaching compiler, simulated workbenches and trace website. Keep host HAL regression tests and the real compiler pipeline.
- Verify eight platform packages, include source and compare every downloaded draft asset before publication.
- [Install the compiler](https://github.com/fanxcz/npp/blob/v4.0.0-dev.1/docs/getting-started/installation.md) or unpack Studio and use its launcher.

Development preview, not a stable release. The compiler's embedded C backend adds scalar records, checked fixed arrays, typed pointers, immutable strings and 64-bit arithmetic. Native SDK previews expose GPIO, USB HID, read-only MSC, WPA2, TCP, BLE mailbox, HTTP/WebSocket, FAT, OTA, memory statistics, cryptography, tasks, IRQ counters and watchdog through ESP-IDF adapters. Studio adds board enumeration, verified-backup flashing, ELF inspection, external GDB integration and a deterministic host peripheral simulator.

The freestanding RAM targets remain separate. Full independent Xtensa/RISC-V machine code generation and physical peripheral validation are not complete. BLE and OTA security and the USB storage profile remain experimental. Do not treat this development tag as a certified hardware release.


## [3.1.0-rc.2] - 2026-12-14

- Check the compiler version against prerelease documentation as well as stable releases.
- Package the native SDK with Windows Studio and test a repeatable ESP32-S3
  RAM build, image inspection, live LSP and software serial loopback.

## [3.1.0-rc.1] - 2026-12-14

This prerelease includes the compiler packages. The device SDK and Studio
remain previews. Firmware build and desktop smoke checks are automated.
Physical-device validation is pending.

### Embedded SDK and Studio

- Build experimental freestanding RAM images for ESP32, S2, S3, C3 and C6
  with target-specific startup, linker scripts and image checks.
- Resolve embedded imports through the compiler's module loader. The SDK
  includes GPIO, timer, PWM, SPI and I²C examples, board profiles and tests.
- Studio includes split editing, navigation, serial tools and an S3 RAM lab.
  Device discovery does not write or erase flash.

### Reliability

- Align string builtins across the tree interpreter, VM and LLVM execution.
- Preserve exact integer cube roots and stabilize nested-borrow diagnostics.
- Run the SDL input test headlessly and make the Windows ASan runtime
  available to compiled test programs.

### Added

- The builtin native backend now supports inclusive integer range patterns
  (`lo..hi`) in `match` for scalar integer values, with signed/unsigned
  comparison following the matched type. `tests/native_programs/match_ranges.npp`
  covers literal bounds, variable bounds and `u64` ranges.
- `npp build`/`npp run --compile` accept `--sanitize`: the LLVM backend links
  the program and `runtime.cpp` with AddressSanitizer and UndefinedBehaviorSanitizer
  (`-fsanitize=address,undefined -fno-omit-frame-pointer -g`). Linux links the
  sanitizer runtimes statically; Windows deploys `clang_rt.asan_dynamic-*.dll`
  next to the executable; `--backend native` is rejected with a diagnostic.
- `tests/execution_fuzz.py` (`npp_execution_fuzz` CTest) generates deterministic
  programs and compares tree-interpreter, VM, JIT, builtin-native and LLVM
  outputs, extending the mode-only fuzz coverage to compiled backends.
- The builtin native backend now supports the `abs(f64)` math builtin
  (`__nx_math_abs`, SSE2 `andpd` sign-bit clear).
- The builtin native backend now supports `mut []T` mutable slices for the
  documented lexical exclusive-borrow subset: `mut array[start..end]`
  creation, index reads and writes (with runtime bounds checks), `len()`,
  function parameters/returns. Borrow rules remain
  enforced by semantic analysis; the `{data, len}` header representation is
  shared with read-only slices.
- Mutable-slice reborrows: `let sub = mut view[start..end]` where `view` is
  itself a `mut []T` now creates a nested exclusive borrow instead of being
  rejected. The new binding freezes every intermediate slice binding on the
  borrow chain (accessing `view` or the root array while `sub` is live is a
  semantic error), sibling borrows through any chain member are rejected,
  and reborrows work through function parameters and call arguments.
- LSP improvements: hover and signature help now render generic type
  parameters (`fn map<T>(value: T) -> T`, `T` resolves to its parameter
  name), completion suggests user-defined function names from the workspace
  index, and completion inside `match` arms offers the scrutinee enum's
  variants plus the `_` wildcard.

### Fixed

- The tree interpreter and stack VM ignored `MatchArm::rangeEnd` and matched
  range patterns as lower-bound equality only; both now implement the
  documented inclusive `lo..hi` semantics, verified identical to the LLVM and
  native backends.
- The tree interpreter rejected the `**` exponentiation operator with
  NX5000; it now produces `f64` via `pow`, matching the semantic rule and
  the VM/LLVM/native backends.
- String interpolation no longer treats `{` followed by a backslash as an
  interpolation start, so JSON object literals inside strings
  (`"{\"a\":1}"`) keep working without `\{` escapes. Braces also stay literal
  when the would-be body cannot be an expression (statement keywords,
  top-level assignments, non-expression leading characters, unterminated
  braces before the end of the string), which keeps strings embedding
  source code compilable.
- `npp fmt` no longer corrupts `==`, `<<` and `>>`: the formatter's
  double-operator table was missing them, so it rewrote `a == b` as
  `a = = b`.
- `npp fmt` output applied to 27 shipped `.npp` files that had drifted
  from the canonical style.
- The tree interpreter and stack VM rejected the `mut` unary operator
  (NX5000 / "unsupported unary operator"); `mut[]T` now evaluates as its
  slice operand, matching the other backends.
- The tree interpreter and stack VM now apply compound operators on
  aggregate assignment targets (`a[i] += 1`, `s.f += 1`, `*p += 1`,
  `s.label += "x"`) instead of storing the right-hand side unchanged.
  The tree interpreter shares one binary-operator implementation between
  `BinaryExpr` and compound stores; the VM carries the operator on
  `IndexStore`/`MemberStore`/`DerefStore` and applies it to the current
  value at runtime, mirroring the LLVM backend's load-op-store sequence.

### Documentation

- `docs/language/undefined-behavior.md` defines the guaranteed, checked,
  unspecified and undefined behavior contract for N++ 3.x.
- `docs/language/borrowing.md` specifies the enforced `mut []T` borrow rules
  and their limits.

## [3.0.0] - 2026-12-08

### Added

- String interpolation: `{expression}` inside a string literal is lowered to
  concatenation, reusing the existing string/number/bool coercion. Literal
  braces use `\{` and `\}`; all backends and both runtime modes share the
  same result.
- Trailing default parameter values (`fn f(a: i64, b: i64 = 5)`). Omitted
  arguments are filled with cloned default expressions during semantic
  analysis, so the interpreter, VM, LLVM and native backends share one
  behaviour. A non-trailing default is rejected with a source-located error.

## [2.2.0] - 2026-12-02

### Added

- Graphics runtime gains `gfx_window_focused` for auto-pause on focus loss,
  optional SDL game controller queries (`gfx_gamepad_count`,
  `gfx_gamepad_connected`, `gfx_gamepad_axis`, `gfx_gamepad_button`) exposed by
  `std.engine2d`, and `+`, `-`, `[`, `]` key-name aliases. Game controller
  support is optional: a missing SDL game-controller subsystem only disables
  these queries, not window/rendering features.
- `std.platform` adds pure-N++ host detection (`platform_os`, `platform_arch`,
  Windows/Linux/macOS predicates) and portable path helpers (`platform_join`,
  `platform_normalize_path`, `platform_asset_path`, `platform_data_dir`,
  `platform_save_path`, `platform_newline`) so games and tools can ship one
  source file across Windows, Linux and macOS without new runtime APIs.
- `ln` is the built-in natural logarithm; `std.math.math_log` wraps it without reserving the common user-defined name `log`.

- Mathematical expansion: right-associative `**` exponentiation across the parser, interpreter, VM, LLVM and native backend, plus extended scalar math built-ins and `std.math` wrappers for powers, roots, logarithms, trigonometry, hyperbolic functions, rounding, IEEE-754 classification and special functions.

- New standard-library modules: `std.cli` for argument and option parsing,
  `std.log` for console log levels, `std.test` for executable assertions,
  `std.toml` for flat scalar TOML settings, and `std.yaml` for flat scalar
  YAML mappings. The TOML/YAML parsers document their supported subsets
  instead of claiming full format compatibility.
- `std.process` adds shell-free process wrappers; stdout capture remains
  limited to the LLVM runtime.
- `std.json` adds escaped string and scalar JSON encoding helpers, plus a
  member-fragment helper for manually composed objects.
- New game/runtime facades: `std.ecs`, `std.image`, `std.audio`, `std.input`
  and `std.navigation`, plus deterministic 2D gradient Perlin/value/fBm
  noise in `std.noise`. Existing `std.random` gains stateless seeded
  generation helpers. The new ECS facade reflects the current fixed-field
  entity store, not a generic component registry.
- `std.regex` adds a bounded, byte-oriented regex subset with literals, dot,
  anchors, escapes and `*`, `+`, `?` quantifiers; it is not PCRE compatible.
- `std.datetime` adds validated UTC ISO-8601 parsing, civil-date to epoch-ms
  conversion and UTC component accessors. `std.particles` exposes the existing
  particle runtime with creation, update, lifetime, draw and cleanup helpers.
- `std.crypto` adds pure-N++ HMAC-SHA-256 with RFC 4231 test vectors.
- `std.compress` adds optional dynamically loaded zlib-wrapped DEFLATE and GZIP
  for UTF-8 text with hex transport, checked output limits and runtime
  availability detection. ZIP containers and arbitrary binary buffers remain
  unsupported.


## [2.1.3] - 2026-12-02

### Fixed

- Stack VM binary operations now cover numeric arithmetic, remainder, comparisons, bitwise operations, floating-point negation and short-circuit boolean expressions.
- Stack VM range and collection loops now compile with break and continue support; Unicode string iteration uses code points.
- Tree interpreter now short-circuits logical expressions, implements integer bitwise and shift operators, and handles break/continue plus UTF-8 string iteration.
- Windows Explorer source-file launches now use the automatic backend and keep the console open until Enter is pressed.

### Changed

- The Windows portable archive now includes the same `npp-run.cmd` launcher used by the installer and development file-association script.

### Removed

- Removed an obsolete game prototype and its dedicated documentation and CI references; reusable standard-library modules remain.

## [2.1.2] - 2026-12-01

### Added

- Accounting library: `std.money`, `std.accounts`, `std.periods`, `std.ledger`,
  `std.statements`, `std.vat`, `std.assets` and `std.fx`. Money is kept in
  integer kopeks; the modules provide a chart of accounts, double-entry
  postings, trial balance, VAT, depreciation and currency conversion. This is a
  calculation layer, not a replacement for 1C or regulatory reporting.
- End-to-end `npp_accounting_smoke` test that compares VM, tree interpreter,
  native and LLVM output for the same programs.

- Deterministic four-way grid pathfinding in `std.pathfinding2d`, with route ownership helpers and bounds-safe coordinate access.
- `std.projectile2d` adds immutable projectile stepping, acceleration, bounded frame deltas, lifetime expiry and circle/AABB hit tests.
- Godot 4 GDExtension and raylib embedding templates provide starter integrations for native applications and games.

### Changed

- CLI help now lists the embedding template and the supported run modes.
- Documentation site navigation and game/engine integration guidance cover the new libraries and templates.

### Fixed

- VM parameter slots now stay in declaration order, string locals are tracked
  for concatenation and equality, and string equality compares text instead of
  integer fields.
- Tree interpreter compares string and scalar match values by type.
- `npp run file.npp --backend llvm|native|auto` now executes the selected
  compiled backend instead of falling through to the default VM. Direct
  `.npp` launches use backend auto; explicitly selected `--vm`, `--interp`
  and `--jit` modes remain available.

- Release CI can build from a dedicated `release/*` branch and creates the matching tag at the exact tested commit.


## [2.1.1] - 2026-11-30

### Added

- The Cranelift JIT now lowers two-argument integer functions returning `+`,
  `-`, `*`, `/`, `==` or `<`, not just `a + b`. A guarded division keeps the
  runtime `NX5001` diagnostic instead of trapping in generated code. New test
  `npp_jit_binary` checks every supported operation against the VM, and a
  dedicated Linux workflow builds the adapter with Rust.
- Header-only C++17 RAII wrapper for the C embedding API
  (`src/embed/npp_embed_cpp.hpp`): ownership, exceptions, callable host
  functions, instruction budgets and hot reload.
- Native `match` accepts integer and bool scalars with literal patterns,
  wildcard and guards. The VM and tree interpreter now compare matched values
  by type instead of truthiness; the new `scalar_match` golden case keeps all
  modes aligned.

### Changed

- Release notes are generated from this changelog by `scripts/release_notes.py`
  instead of a generic sentence.
- Windows LLVM installation retries on transient Chocolatey gateway timeouts,
  and actions/checkout uses the Node 24 release.

## [2.1.0] - 2026-11-29

### Added

- Tree-walking interpreter on the shared AST. `npp run --interp=tree` runs a
  program without invoking a code generator; it uses the same semantic checks
  and the same golden contract as the compiled backends.
- Stack VM and VM bytecode. `npp run` now uses the VM by default, with a
  configurable instruction budget for embedded use.
- Optional Cranelift JIT adapter (`NPP_ENABLE_JIT=ON`, `--jit`). Rust is not
  required for the normal binary; the JIT lowers two-argument integer functions
  with `+`, `-`, `*`, `/`, `==` or `<` in their return expression.
- C embedding API (`src/embed/npp_embed.h`) with register/load/reload/call,
  instruction budgets and a `npp new --template embed` project template.
  A header-only C++17 RAII wrapper (`src/embed/npp_embed_cpp.hpp`) adds
  exceptions, callable host functions and safe result copying.
- Native backend now accepts `match` over integer and bool scalars with
  literal patterns, wildcard and guards. The VM and tree interpreter were
  corrected to compare matched values by type instead of truthiness, and all
  modes share the new `scalar_match` golden case.
- Static documentation site generated from `docs/` by `scripts/build_site.py`
  and published to https://fanxcz.github.io/npp/.
- A large reference handbook under `docs/handbook/`: migration from Lua,
  embedding, interpreter, VM, JIT, backends, performance, memory, diagnostics,
  testing, tooling, stdlib cookbook, deployment, FAQ and glossary.

### Fixed

- Native allocator now tracks the arena cursor as an absolute pointer, which
  matches the string helpers and works with high `mmap` addresses on Linux.
- `fstat` in the native `file_read` helper no longer writes past the stack
  frame and clobbers the saved return address.
- LLVM IR emits exact hexadecimal float constants accepted by older and newer
  Clang versions.
- macOS SDL smoke finds Homebrew dylibs and links via the reported library
  directories; native golden cases are skipped where the emitter is absent.
- Windows no-LLVM CI configures through MSVC and Ninja; the vcpkg binary
  directory is on PATH for the Windows SDL smoke.

## [2.0.4] - 2026-11-28

### Added

- Native parity audit (`tests/native_parity.cmake`, CTest target
  `npp_native_parity`) that checks every `stdlib/*.npp` module with
  `npp check --backend native` and writes `native-parity-report.txt`.
- Native smoke fixture `option_result.npp` covering `std.option` and
  `std.result`. These modules were always pure N++; they are now verified on
  the native backend.

## [2.0.3] - 2026-11-28

### Added

- Native backend support for `std.crypto`: pure-N++ SHA-256 in
  `stdlib/crypto.npp`, plus lowering of direct `sha256` builtin calls to
  `crypto_sha256` when `--backend native` is selected.
- Native smoke fixtures `crypto.npp` and `crypto_builtins.npp` with known
  SHA-256 vectors.

## [2.0.2] - 2026-11-28

### Added

- Native backend support for `std.json`: `stdlib/json.npp` is now a pure N++
  implementation using string builtins, so `import std.json` compiles on the
  builtin x86-64 backend. Direct `json_valid`, `json_get`, `json_type`,
  `json_array_len` and `json_array_get` calls are lowered to those helpers
  when `--backend native` is selected.
- Native smoke fixtures `json.npp` and `json_builtins.npp`.

## [2.0.1] - 2026-11-28

### Fixed

- A directly invoked `.npp` file (for example through the Windows file
  association) no longer tries to write its executable into the process
  working directory, which is often `C:\Windows\system32`. The output is now
  written next to the source file unless `-o` is given.

## [2.0.0] - 2026-11-28

### Added

- Generic function templates: `fn name<T>(...) -> T` with argument-based type
  inference and monomorphization before code generation. The LLVM backend
  compiles specializations end to end; generic templates are rejected by the
  builtin native backend with `NX3001`. See `docs/language/generics.md` and
  `tests/generics_smoke.cmake`.
- `unsafe { ... }` blocks are now parsed and preserved in the AST as a
  preparation for future pointer/FFI safety checks. They do not yet change
  semantic analysis.
- `npp check <file> --backend native` validates a program against the builtin
  native subset without invoking a backend compiler.
- `NX3001` for backend capability failures, with a dedicated diagnostic range
  (`NX3xxx`); see `docs/error-codes.md`.
- Normative documents for defined behavior (`docs/language/semantics.md`) and
  stdlib error conventions (`docs/std/error-conventions.md`).
- `npp doc` also generates a standalone searchable `docs/API.html`;
  `npp bench` reports average, min, median and max run times.

### Changed

- The safety status is now stated explicitly: N++ is statically typed with
  limited lifetime checks and is **not** memory-safe. See
  `docs/architecture/memory-model.md`.

## [1.2.2] - 2026-11-28

### Added

- Native backend fixed-width integers: `i8`/`i16`/`i32` and
  `u8`/`u16`/`u32`/`u64` now compile to machine code with canonical
  sign/zero-extended slot representation, wrap-around arithmetic,
  unsigned division/remainder and unsigned comparisons, plus a
  `__nx_print_u64` decimal printer for the full u64 range.
- Native backend `f32`: scalar-single SSE ops (`movss`/`addss`/`subss`/
  `mulss`/`divss`/`ucomiss`), f32 literals rounded to float precision,
  struct/array/parameter/return/payload support, and print via
  cvtss2sd + the shared f64 formatter — bit-identical to the LLVM
  backend including f32 rounding (`0.1f + 0.1f + 0.1f`).
- Native backend `json_*` now explicitly rejects with actionable error
  (use --backend llvm); full emitter port is future work (runtime parser
  is 350 lines C++).
  with tombstones and 70% load-factor growth), `std.set` (`i64` set on
  top of the map) and `std.deque` (double-ended `i64` queue over
  `ilist`). All three run on the builtin native backend.
- `npp doctor` now reports the `.npp` file-association state
  (`associated` / `NOT associated` / `unknown`) in text and `--json`
  output, checking the registry on Windows and `mimeapps.list` on Linux.
- Error-code reference documentation (`docs/error-codes.md`) covering
  the `NX0000`–`NX9002` diagnostic ranges.

- Native backend aggregate support: fixed-size arrays (`[T; n]`
  annotations, `[a, b, c]` literals, bounds-checked `xs[i]` reads and
  `xs[i] = v` writes, `len(array)`) and structs (fields, `P { ... }`
  literals, `p.field` access/assignment, nesting). Aggregates are
  arena-allocated and deep-copied on `let`/`=`/call boundaries, matching
  value semantics; they can be passed to and returned from functions.
  Compound assignment (`+=`, `-=`, `*=`, `/=`, `%=`) works on variables,
  struct fields and array elements (including `string +=`), and
  `for x in array` iterates element copies.
- New native smoke fixtures: `arrays.npp`, `structs.npp`.
- Native backend `f64` support: SSE2 scalar arithmetic, `f64`
  parameters/returns, `print(f64)`/`str_f64` (shortest-round-trip decimal,
  fixed notation for exponents in `[-4, 14]`, scientific otherwise),
  `input_f64`/`str_to_f64` parsing, `to_f64`/`to_i64` conversions.
- New native smoke fixtures: `f64.npp`, `input_f64.npp`.
- Native backend pointers (`*T`, `&x`, `*p` read/write) for output
  parameters and raw memory, plus `mem_alloc`/`mem_read`/`mem_set`/
  `mem_copy`/`mem_free`.
- Native backend system surface: `os.args_count`/`os.args_get`, `env`,
  `file_exists`, `file_read`/`file_read_checked`/`file_write`,
  `beep`, `key_pressed`, `read_key`.
- Native backend string builtins: `string.len`, `string.byte_at`,
  `string.char_at`, `string.chars`, `string.contains`, `string.find`,
  `string.slice`, `string.split_at`, `string.split_count`,
  `string.trim`, `string.upper`, `string.lower`, `string.from_char`,
  `string.valid_utf8` (UTF-8 aware), used by `std.string`/`std.text`.
- Native backend collections: `ilist_*` and `slist_*` handles (new,
  push, push_checked, len, get/try_get/set/set_checked/try_pop, insert,
  remove, reserve, clear, free) with `*T` out-parameters, and top-level
  `defer call()` support used by `std.collections` cleanup.
- Native backend math: `sin`, `cos`, `tan`, `sqrt`, `floor`, `ceil`,
  `atan2`, `pow` (x87 FPU), and physics helpers `physics_aabb` /
  `physics_circle` (SSE2).
- Native-compilable stdlib modules: `io`, `os`, `env`, `fs`, `sys`,
  `string`, `text`, `math`, `random`, `time`, `memory`, `collections`,
  `physics2d`, `collision2d`, `tilemap`, `vec2`, `vec3`, `animation2d`.
- Native backend read-only slices `[]T`: `values[start..end]` views with
  unsigned bounds checks, indexing, `len`, nested slicing, and
  parameters/returns; slice arguments pass through without copying.
  Mutable slices `mut []T` remain LLVM-only.
- Native backend enums and `match`: payload enums lower to a
  `{tag, payload}` arena block; `match` supports variant patterns with
  payload bindings, wildcard/catch-all arms, bare `v =>` bindings, and
  `if` guards. Non-enum match values and range patterns remain
  LLVM-only. This makes `std.option` and `std.result` native-capable.
- New stdlib modules `std.base64` (RFC 4648 encode/decode), `std.uuid`
  (version-4 UUIDs) and `std.datetime` (epoch-ms UTC formatting) — all
  pure N++ and compatible with the builtin native backend.
- Native bump arena grows from 16 MiB to 64 MiB.
- New native smoke fixtures: `lists.npp`, `math_phys.npp`, `defer.npp`,
  `slices.npp`, `enums.npp`.
- `.npp` file icon: `assets/npp-file.ico` (N mark + C++-style `++`,
  generated by `scripts/make_file_icon.py`) and `assets/npp-icon-256.png`.
  The same icon is embedded into `npp.exe` via `assets/npp.rc`, so
  `DefaultIcon` can point at `npp.exe,0` — the form the Windows shell
  resolves most reliably for file types. The NSIS installer uses it for
  `DefaultIcon`, the *Run with N++* verb and the Start-menu shortcut;
  `scripts/set-file-icon.ps1` (Windows, HKCU) and
  `scripts/set-file-icon.sh` (Linux, per-user XDG) register the same
  association without installing.

### Fixed

- `npp run` / direct `.npp` invocation now also pauses on interactive
  consoles when compilation fails, so error messages stay visible.

## [1.2.1] - 2026-11-15

### Added

- `npp run` and direct `.npp` file invocation now pause with
  `Press Enter to exit...` when stdin is an interactive console, so the
  window stays open after the program finishes. Piped input is unaffected.

### Fixed

- LLVM backend: added missing `npp_json_valid`, `npp_json_type`,
  `npp_json_array_len` and `npp_json_array_get` declarations, fixing
  compilation of programs using `std.json` wrappers such as
  `examples/npp_v1_full_stack.npp`.

## [1.2.0] - 2026-11-15

### Added

- Native backend builtins: `exit`, `time_ms`, `sleep`, `random_i64`,
  `str_bool`, `input_i64`, `file_exists`, `os.args_count`,
  `os.args_get`, `string.len`, `string.byte_at`, plus reworked Windows
  `ReadFile`/`WriteFile` paths and Linux syscall I/O.
- New native smoke fixtures: `sys_io.npp`, `exit_builtin.npp`,
  `input_i64.npp`.

### Removed

- N++ Studio (`apps/studio`) and its CI workflow. Releases now contain
  only the compiler toolchain.

### Changed

- NSIS installer registers `.npp` files under `HKCU\Software\Classes`
  with `open` and `run` shell verbs (`npp <file>` runs the program) and
  removes the PATH entry plus associations on uninstall.

## [1.1.0] - 2026-11-15

### Added

- `std.sys` module: `sys_exit`, `sys_beep`, `sys_key_pending`,
  `sys_read_key`, `sys_read_key_char`.
- `std.string`: `char_count`, `char_at`, `from_char`, `valid_utf8` wrappers.
- `std.text`: `text_char_count`, `text_valid_utf8`, `text_lines`,
  `text_remove_prefix`, `text_remove_suffix`.
- `std.collections`: `int_list_shuffle`/`int_list_pick` and
  `string_list_shuffle`/`string_list_pick` (Fisher-Yates + uniform pick).
- Bug fix: `text_ends_with` and `text_remove_prefix` used `string.slice`
  with an end index where a length was intended.
- Documentation: `docs/cheatsheet.md`, `docs/guides/` (graphics, audio,
  game loop, UI), `docs/std/sys.md`.
- Examples: `sys_demo.npp`, `collections_demo.npp`.
- VS Code extension: Check/Build/Run/Format commands with keybindings and
  a configurable `npp.compilerPath`.
- Release pipeline: NSIS `npp-setup` Windows installer (registers `.npp`
  files), SHA-256 sidecars for every asset.
- `scripts/uninstall.sh` / `uninstall.ps1`; `check_versions.py` now also
  enforces a docs page per stdlib module.
- `.clang-format`: `SortIncludes` disabled — runtime `.inc` files depend
  on deliberate include order.

## [1.0.0] - 2026-11-14

First release of N++, the renamed continuation of the NEXUS language project.

### Added

- C++20 compiler with a built-in x86-64 machine-code backend for a documented
  language subset and an LLVM backend for the full language.
- Statically checked language: fixed-width numeric types, checked slices,
  exhaustive `match`, enums with payloads, `defer`, and `?` error propagation.
- Standard library modules under `stdlib/` for I/O, files, JSON, networking,
  SQLite, crypto, math, collections, UI, sprites, tilemaps, physics, particles
  and audio.
- Project tooling: `npp new`, `build`, `run`, `check`, `fmt`, `lint`, `doc`,
  `bench`, `test`, `pkg`, `lsp`, `doctor`, `repl` and `self-test`.
- Language server (`npp lsp`), interactive REPL, and a VS Code extension in
  `editors/vscode/`.
- Self-hosted compiler stages (lexer, parser, type checker, codegen) in
  `selfhost/`.
- Comprehensive test suite: unit tests, per-feature smoke tests, negative
  diagnostics, backend parity and differential checks, plus opt-in libFuzzer
  harnesses.

### Changed

- Language and tooling renamed from NEXUS to N++: sources use the `.npp`
  extension, the CLI is `npp`, project manifests use `npp.toml`, and the
  repository lives at `github.com/fanxcz/npp`.
