# VM Guide

`npp run` executes programs on a stack virtual machine by default. It is the middle path between the tree interpreter and a compiled executable: the source still goes through the full lexer, parser and semantic analyzer, but execution runs on a small bytecode instruction set instead of walking the tree or emitting machine code. This guide describes how to select the VM, what the bytecode contains, which limits it has and when it is the right choice.

## Running the VM

The VM is already the default for the `run` command, so these two lines use the same executor:

```bash
npp run src/main.npp
npp run src/main.npp --vm
```

`npp build` never uses the VM; it always goes through a code generator. In a VM run, `--backend` is accepted but has no effect on execution, because no LLVM IR or native object is produced. Use `--interp=tree` to switch to the tree interpreter, or `--compile` to leave interpreted modes and build an executable instead.

```bash
npp check tests/golden/arg_order.npp
npp run tests/golden/arg_order.npp --vm
npp run tests/golden/arg_order.npp --interp=tree
npp build tests/golden/arg_order.npp -o arg_order --backend llvm
```

The golden case above prints the values 1, 2 and 3 in order because arguments are evaluated left to right. It is a quick way to verify that your local build has the same VM behavior as the checked-in contract. On Windows the built executable has an `.exe` suffix.

`--jit` also selects the VM and asks it to use the optional Cranelift path. That path is not part of a normal build: it needs `NPP_ENABLE_JIT=ON` and a Rust toolchain, and `--jit` reports an error when it was not compiled in. The current bytecode compiler marks a function as JIT-eligible only when it has two `i64` parameters and a body consisting of one `return a + b` over those parameters. Treat it as an experiment rather than a general speed switch.

## The stack machine model

Compilation to bytecode is a small pass over the analyzed `Program`. The result holds a flat vector of instructions, a function table and a list of struct field names. Each instruction carries an opcode plus an integer, a double, a string and a slot argument as needed. A function entry records its start index, parameter count, local count and JIT flag.

Local storage is assigned before code is emitted. Parameters and names found by walking `let` statements in nested blocks get numbered slots; a frame holds one shared cell per slot. Calls push a new frame with copies of the argument values, and `Ret` pops it and leaves the result on the operand stack. Most operations take their operands from the top of that stack and push a result: integer, float and string arithmetic, comparisons, jumps, calls, string conversions, array and slice construction, struct field access, enum tags and payloads, and pointer address/dereference operations.

A few details matter when reasoning about behavior:

- `Store` copies the value into the local slot, so struct and array copies follow value semantics.
- Deferred calls are appended to the function in reverse order after the body is compiled.
- `main` is the entry point; when its `Ret` executes with no caller frame left, the VM returns and the process ends.
- Printing handles `i64`, `f64`, `bool` and string values with the same formatting rules used by the golden tests.

There is no command that dumps this bytecode. The `Bytecode` structure is a C++ internal type in `src/compiler/vm/vm.hpp`, used by the driver after semantic analysis. If you need to inspect behavior, compare program output and diagnostics instead of expecting a disassembler.

## Budget, errors and lifecycle

The tree interpreter has an instruction budget that can be set through the embedding API. The VM does not. There is no `set_budget` function in the VM runtime and no CLI flag that applies a step limit to `npp run`. A loop that never ends must be stopped from outside the process. Runtime failures that do exist include `NX5001` for division by zero and `NX5000` for an unknown function; frontend errors keep their `NX1000` to `NX3001` codes because analysis happens before bytecode generation.

Hot reload is not part of this path either. Each `npp run` reads source, analyzes it, compiles bytecode and runs it in one process. There is no API to replace the bytecode while a VM is alive and no mechanism to preserve locals across runs. If you need reloadable game scripts, use the C embedding API, which is built on the tree interpreter and provides `npp_embed_reload`.

Do not treat VM indexing as a safety boundary. The `Index` instruction reads the backing value vector directly, and N++ as a language does not promise memory safety for raw pointers, FFI or arena-backed storage. Keep inputs within bounds in the source, use checked helpers where they exist, and prefer a compiled mode for programs where a crash would be costly.

## VM, interpreter and compiled modes

| Property | VM (`npp run`) | Tree (`--interp=tree`) | Compiled (`--backend llvm` or `native`) |
|---|---|---|---|
| Work before execution | Frontend plus bytecode build | Frontend only | Frontend plus code generation and link |
| Execution | Operand stack and frames | Recursive AST walk | Machine code in a process |
| Speed in the local loop benchmark | About 57 ms for 200,000 iterations | About 193 ms | Not part of that measurement |
| Host API | None | `npp_embed` C API | Runtime builtins and FFI on supported paths |
| Instruction budget | None | Via `npp_embed_set_budget` | Not applicable |
| Hot reload | None | `npp_embed_reload` | Build a new executable |
| Graphics modules | Limited; host support matters | Limited; host functions needed | LLVM path |
| Distribution | Source plus `npp` needed | Source plus `npp` needed | Standalone executable |

The benchmark figures come from one local Windows x64 run and include process startup; they are a relative hint, not a promise for a particular game. More context is on the [benchmark page](../benchmarks.md). The [mode matrix](../mode-matrix.md) records the real status of every shipped example: simple language examples finish in the VM, windowed game examples only start and wait, and several FFI, 3D and project-template files never reach VM execution.

## When to choose the VM

Use the VM for short console programs, quick iteration on language experiments, and differential checks against the interpreter or a compiled binary. It starts without external compiler tools and shares the frontend, so a passing `npp check` plus a VM run gives useful feedback before you commit to a release build.

Choose the tree interpreter when you are embedding, need an instruction budget, or want the clearest mapping from a source expression to what executes. Choose `--backend llvm` for graphics, growable lists, generics, `defer`, FFI declarations and distribution builds. Choose `--backend native` only for programs that stay inside its documented x86-64 subset; `npp check file.npp --backend native` tells you when they do not. The [backend support matrix](../backend-support-matrix.md) lists the exact constructs and targets.

A practical comparison session looks like this:

```bash
npp check src/main.npp
npp run src/main.npp --vm
npp run src/main.npp --interp=tree
npp build src/main.npp -o app --backend llvm
npp build src/main.npp -o app-native --backend native
```

If all four produce the same output, the difference is only performance and deployment. If they disagree, reduce the program to a golden-style case and report the mode in which it diverges. The golden contract is described in [defined behavior](../semantics.md), and the internal design notes for the other executors are in [interpreter design](../interpreter-design.md).
