# Embedding N++ from C++

The C interface in [npp_embed.h](../../src/embed/npp_embed.h) is deliberately small. A C++ host can use it directly, but it has to check integer return codes, copy return values out of `NppValue`, and remember to free the VM on every exit path. The header `src/embed/npp_embed_cpp.hpp` is a thin C++17 layer over that interface. It does not add a runtime: you still link the `npp_embed` static library, and the interpreter is the same tree-walking one described in the [embedding guide](embedding-guide.md). Everything in this page refers to the API as it exists in the header, not to a planned interface.

## A complete host

The following program is a whole host. It registers two host functions, one with the C signature and one as a C++ callable, loads source, calls named functions, reloads new source and reports the instruction count. It compiles with `-std=c++17` against the `npp_embed` library with `src` (or `src/embed`) on the include path.

```cpp
#include "embed/npp_embed_cpp.hpp"
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <variant>
#include <vector>

using npp::embed::Error;
using npp::embed::Value;
using npp::embed::Vm;

static NppValue native_mul(NppValue* args, int argc, void* user) {
    (void)user;
    NppValue out{};
    out.kind = NPP_I64;
    out.i = (argc == 2) ? args[0].i * args[1].i : 0;
    return out;
}

int main() {
    try {
        Vm vm;
        vm.set_budget(100000);

        vm.register_host("mul", native_mul);
        std::vector<std::string> lines;
        vm.register_host("log", [&lines](const std::vector<Value>& args) -> Value {
            if (!args.empty()) {
                if (const auto* text = std::get_if<std::string>(&args[0]))
                    lines.push_back(*text);
            }
            return std::int64_t{0};
        });

        const std::string source =
            "extern \"C\" fn mul(a: i64, b: i64) -> i64;\n"
            "extern \"C\" fn log(text: string) -> i64;\n"
            "fn score(base: i64, bonus: i64) -> i64 { return base + bonus }\n"
            "fn use_mul(a: i64, b: i64) -> i64 { return mul(a, b) }\n"
            "fn main() { log(\"script loaded\") }\n";
        vm.load(source);

        Value score = vm.call("score", {std::int64_t{20}, std::int64_t{22}});
        if (const auto* n = std::get_if<std::int64_t>(&score))
            std::printf("score = %lld\n", static_cast<long long>(*n));

        (void)vm.call("main");
        for (const auto& line : lines)
            std::printf("[script] %s\n", line.c_str());

        const std::string updated =
            "extern \"C\" fn mul(a: i64, b: i64) -> i64;\n"
            "fn score(base: i64, bonus: i64) -> i64 { return base + bonus + 1 }\n";
        vm.reload(updated);
        std::printf("revised = %lld\n",
                    static_cast<long long>(std::get<std::int64_t>(
                        vm.call("score", {std::int64_t{20}, std::int64_t{22}}))));
        std::printf("steps = %llu\n", vm.steps());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "embedding failed: %s\n", e.what());
        return 1;
    }
    return 0;
}
```

Registration can happen before `load`; the rebuild keeps the host functions. `load` only parses and checks source, it does not run `main`, so the example calls it explicitly. The argument vector is passed as `std::vector<Value>`; an empty vector is allowed for functions with no parameters. Inspect a result with `std::get_if` rather than assuming its type, because the script chooses what a function returns.

## Lifecycle and moves

`Vm` owns one `NppEmbed*`. Its constructor calls `npp_embed_new`, and its destructor calls `npp_embed_free`, so leaving a scope, throwing an exception or returning early from a function all release the VM. Copy construction and copy assignment are deleted: two owners of one handle would free it twice. Move construction and move assignment transfer the pointer and leave the source VM empty.

An empty VM is still a valid object that can be destroyed, but every operation on it throws `npp::embed::Error` with the message `Vm is empty`. There is no implicit recreation, which keeps accidental use of a moved-from host visible. `native_handle()` returns the underlying `NppEmbed*` for the rare case where a C function must be called directly; do not free that pointer yourself. Each `Vm` has its own program, interpreter, native table and error text, so independent scripts should get independent `Vm` objects.

## Values and host functions

`npp::embed::Value` is a `std::variant` with five alternatives: `std::monostate` for `NPP_VOID`, `std::int64_t` for `NPP_I64`, `double` for `NPP_F64`, `bool` for `NPP_BOOL` and `std::string` for `NPP_STR`. Booleans and integers are distinct alternatives even though both use the `i` field in `NppValue`. Strings are copied into `std::string` when they come back from a call, so they survive later calls, reloads and the destruction of the VM. If the C layer ever reports an unknown `kind`, the wrapper throws instead of pretending the value is void.

There are two ways to register a host function. The first overload takes a real `NppNativeFn` plus an optional `void* user`, matching the C API exactly; that is the right choice if the callback is plain C code. The second overload takes any callable invocable as `Value(const std::vector<Value>&)`, so captures can hold host state and no manual `user` pointer is needed. Its name must still be declared in the script, for example `extern "C" fn log(text: string) -> i64;`, because semantic analysis runs before execution. See [FFI](../language/ffi.md) for the declaration rules. Calling with the wrong argument count or type remains the host's mistake; the declaration is not a checked conversion layer.

A C++ callable may throw. The trampoline catches the exception, and the wrapper turns it into an `Error` after `npp_embed_call` returns, with the exception text inside `what()`. This keeps exceptions out of the C frames while still reporting the failure. Registering the same name twice replaces the script-visible function; previously registered callback objects stay alive until the VM is destroyed, which makes reentrant registration safe.

## Errors, budgets and reload

Every failing wrapper operation throws `npp::embed::Error`, which derives from `std::runtime_error`. The message names the operation and includes the diagnostic from `npp_embed_error`, for example `call 'add' failed: NX5004: ...`. There is no error code to check and no return value to ignore. `last_error()` exposes the diagnostic text still held by the C VM; it is usually empty after success because the C API clears it at the start of a rebuild and on a successful call. Keep the exception object if you need the message later.

`set_budget(steps)` sets an instruction limit on the interpreter, and `0` removes the limit. `steps()` reports the count used by the current interpreter. Setting the budget also resets the counter, and the counter is only advanced while a nonzero budget is active. Exceeding the limit raises `NX5004` and makes `call` throw. A budget bounds interpreter work, not wall-clock time: a host function that blocks is still free to block. Set a budget before loading untrusted source so every call is covered.

`reload(source)` runs the same rebuild path as `load`: it replaces the program, builds a new interpreter, re-registers the host functions and reapplies the budget. Interpreter state is not carried over, so anything worth preserving should live in the host, either behind a `user` pointer or in a lambda capture. Keep your own copy of the current source. If `reload` throws, read the message and continue using that copy; the wrapper does not restore a previous program for you. Copy any string result before reloading, and do not hold raw `NppValue` pointers across calls.

The [embedding reference](../embedding.md) and [embedding guide](embedding-guide.md) put these choices in the wider toolchain context. Note that the current CMake install rules publish only the C header, so an out-of-tree project using this wrapper should add `src/embed` to its include path or copy the wrapper header beside the installed `npp_embed.h`.
