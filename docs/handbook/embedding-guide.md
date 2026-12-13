# Embedding N++

N++ can run as a scripting language inside a larger native program. The embedding API is a small C interface declared in `src/embed/npp_embed.h`; the static library target is `npp_embed`. It uses the tree-walking interpreter rather than the compiled backends and does not link LLVM. A host creates a VM, loads source, registers the native functions it wants to expose, calls named functions and frees the VM when it is done.

This page describes the API as it is implemented in that header and in `src/embed/embed.cpp`. It is deliberately narrow: values crossing the boundary are integers, floats, booleans and strings, and the host controls which capabilities exist.

## Build and link

The header is C-compatible, so a host may be written in C or C++. Inside the repository, link against the `npp_embed` target. An external project can locate the installed header and archive instead.

```cmake
find_path(NPP_EMBED_INCLUDE npp_embed.h REQUIRED)
find_library(NPP_EMBED_LIBRARY npp_embed REQUIRED)

add_executable(host main.c)
target_include_directories(host PRIVATE ${NPP_EMBED_INCLUDE})
target_link_libraries(host PRIVATE ${NPP_EMBED_LIBRARY})
```

The installed archive contains the frontend and the interpreter. There is no separate runtime process, no JIT and no generated machine code for script functions. The shipped template under `examples/templates/embed/` shows the same setup with a small C++ host.

## Lifecycle and a complete host

`npp_embed_new` allocates a VM. `npp_embed_load` lexes, parses and semantically checks a source string, then builds the interpreter; it returns 0 on success and 1 on failure. `npp_embed_call` invokes a named function with an array of `NppValue` arguments. It also returns 0 on success and 1 on failure. `npp_embed_free` releases the VM, including the strings returned by earlier calls, so copy any string you need to keep.

The following program compiles as C. It registers a host function, loads a script, calls two functions, reloads new source and runs a second independent VM.

```c
#include "npp_embed.h"
#include <stdio.h>

static NppValue log_text(NppValue* args, int argc, void* user) {
    (void)user;
    if (argc == 1 && args[0].kind == NPP_STR)
        printf("[script] %s\n", args[0].s);
    NppValue out = { NPP_I64, 0, 0.0, NULL };
    return out;
}

static int call_i64(NppEmbed* vm, const char* name,
                    NppValue* args, int argc) {
    NppValue out = { NPP_VOID, 0, 0.0, NULL };
    if (npp_embed_call(vm, name, args, argc, &out) != 0) {
        printf("%s failed: %s\n", name, npp_embed_error(vm));
        return 0;
    }
    if (out.kind != NPP_I64) {
        printf("%s returned kind %d\n", name, out.kind);
        return 0;
    }
    printf("%s = %lld\n", name, out.i);
    return 1;
}

int main(void) {
    NppEmbed* vm = npp_embed_new();
    if (!vm) return 1;

    npp_embed_register(vm, "log", log_text, NULL);
    npp_embed_set_budget(vm, 100000);

    const char* source =
        "extern \"C\" fn log(text: string) -> i64;\n"
        "fn score(base: i64, bonus: i64) -> i64 { return base + bonus }\n"
        "fn main() { log(\"script loaded\") }\n";

    if (npp_embed_load(vm, source) != 0) {
        printf("load failed: %s\n", npp_embed_error(vm));
        npp_embed_free(vm);
        return 1;
    }

    NppValue args[2];
    args[0].kind = NPP_I64; args[0].i = 20; args[0].f = 0.0; args[0].s = NULL;
    args[1].kind = NPP_I64; args[1].i = 22; args[1].f = 0.0; args[1].s = NULL;

    if (!call_i64(vm, "score", args, 2)) { npp_embed_free(vm); return 1; }
    (void)npp_embed_call(vm, "main", NULL, 0, NULL);

    const char* updated =
        "extern \"C\" fn log(text: string) -> i64;\n"
        "fn score(base: i64, bonus: i64) -> i64 { return base + bonus + 1 }\n";
    if (npp_embed_reload(vm, updated) != 0) {
        printf("reload failed: %s\n", npp_embed_error(vm));
    } else {
        (void)call_i64(vm, "score", args, 2);
    }

    printf("steps used: %llu\n", npp_embed_steps(vm));

    NppEmbed* other = npp_embed_new();
    npp_embed_load(other, "fn twice(v: i64) -> i64 { return v * 2 }");
    args[0].i = 21;
    (void)call_i64(other, "twice", args, 1);
    npp_embed_free(other);

    npp_embed_free(vm);
    return 0;
}
```

Loading does not execute `main`. The example calls it explicitly to show that any declared function can be invoked by name. Passing `NULL` for arguments is fine when the function takes no parameters, and passing `NULL` for `out` discards the result.

## Values and host functions

`NppValue` has four fields: `int kind`, `long long i`, `double f` and `const char* s`. The `kind` is one of `NPP_VOID`, `NPP_I64`, `NPP_F64`, `NPP_BOOL` or `NPP_STR`. A boolean uses `i` with 0 for false; a string uses `s` as a NUL-terminated byte sequence. Structs, arrays, slices and pointers cannot cross this API, so keep aggregate state on the host side and pass small handles as `i64` values.

A native function has the signature `NppValue (*NppNativeFn)(NppValue* args, int argc, void* user)`. The `user` pointer comes from the fourth argument to `npp_embed_register`, which lets one C function serve several objects. Registering a name overwrites an earlier registration with that name. Registration works before or after `load`; after a load it is applied to the current interpreter as well as kept for future reloads.

The script must declare the function before calling it, for example `extern "C" fn log(text: string) -> i64`. This is needed because semantic analysis runs before execution. Registration alone does not make a name visible to the analyzer. The host is also responsible for the signature: a mismatch in argument count or type is not a safe operation, and the declaration mechanism has no C-string conversion or layout checking. See [FFI](../language/ffi.md) for what the declaration syntax does and does not provide.

Strings returned through `out` are owned by the VM. Copy them into host memory if they must outlive the VM or a later reload. Error text from `npp_embed_error` is likewise owned by the VM and should not be stored as a long-lived pointer.

## Budget and error handling

`npp_embed_set_budget(vm, steps)` sets an instruction limit on the interpreter; 0 disables the limit. The counter rises as expressions and statements are evaluated. Exceeding it raises `NX5004`, `npp_embed_call` returns 1, and the message is available from `npp_embed_error`. Setting a budget resets the counter, and `npp_embed_steps` reports how many steps the current interpreter has used. This is the main defense against a script that never returns, because the CLI interpreter itself has no default budget.

A load failure comes from lexing, parsing or semantic analysis. A call failure comes from runtime behavior such as division by zero, an out-of-bounds index, an unknown function name or the instruction budget. Always check the return value before reading `out`, and check `out.kind` before reading `i`, `f` or `s`. The error codes and their meaning are listed in [interpreter design](../interpreter-design.md).

The embedded interpreter does not read the clock or generate random numbers on its own. If a script needs either, register host functions and decide on the seed or time source yourself. That also makes script behavior repeatable for tests, which is hard to get from a Lua host that exposes global time directly.

## Hot reload

`npp_embed_reload(vm, source)` re-runs the same rebuild path as `load`: it replaces the program and creates a fresh interpreter, then reapplies registered native functions and the budget. It does not migrate global variables or local interpreter state. A reload while a script is between calls is safe in the sense that the old call has already finished, but any state you want to preserve must live in the host and be passed back in through arguments.

Treat a failed reload as a no-op for your own state: check the return value, read the diagnostic and keep using the previous script source on the host side. The API does not keep an automatic backup of the previous program. Do not hold pointers to strings returned before the reload; copy them into host memory first.

## Multiple VMs

Each `NppEmbed*` holds its own program, interpreter, native function table, budget, error string and returned strings. Create one per independent script or per level, and free each one explicitly. There is no shared global state between VMs and no API for calling one VM from another. If two scripts must communicate, route the exchange through host functions with a `user` pointer that identifies the shared state. This is more work than Lua's global registry but makes ownership explicit.

## Limits

This API is a scripting bridge for small values, not a general native interface. It has no ownership or memory-safety guarantees, no struct or array marshalling, no callbacks into compiled N++ code, no sandbox beyond the functions you choose to register, and no arena-size knob in the public header. A host function that can delete files makes every loaded script able to delete files. Keep the registered set small, set a budget for untrusted scripts, and use the compiled modes when you need throughput or a standalone executable. The [embedding reference](../embedding.md) and [mode matrix](../mode-matrix.md) put those trade-offs in the wider toolchain context.
