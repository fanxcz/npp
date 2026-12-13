#include "embed/npp_embed.h"

#include <cstdio>
#include <cstring>

static NppValue native_mul(NppValue* args, int argc, void*) {
    NppValue out{};
    out.kind = NPP_I64;
    out.i = argc == 2 ? args[0].i * args[1].i : 0;
    return out;
}

int main() {
    NppEmbed* vm = npp_embed_new();
    const char* src = "extern \"C\" fn mul(a: i64, b: i64) -> i64;\n"
                      "fn add(a: i64, b: i64) -> i64 { return a + b }\n"
                      "fn use_mul(a: i64, b: i64) -> i64 { return mul(a, b) }\n";

    if (npp_embed_load(vm, src) != 0) {
        std::printf("load failed: %s\n", npp_embed_error(vm));
        return 1;
    }
    npp_embed_register(vm, "mul", native_mul, nullptr);

    NppValue args[2]{};
    args[0].kind = NPP_I64;
    args[0].i = 20;
    args[1].kind = NPP_I64;
    args[1].i = 22;
    NppValue out{};
    if (npp_embed_call(vm, "add", args, 2, &out) != 0 || out.kind != NPP_I64 || out.i != 42) {
        std::printf("add failed: %s\n", npp_embed_error(vm));
        return 1;
    }
    if (npp_embed_call(vm, "use_mul", args, 2, &out) != 0 || out.i != 440) {
        std::printf("native call failed: %s\n", npp_embed_error(vm));
        return 1;
    }

    npp_embed_set_budget(vm, 1);
    if (npp_embed_call(vm, "add", args, 2, nullptr) == 0) {
        std::printf("budget was not enforced\n");
        return 1;
    }
    if (std::strstr(npp_embed_error(vm), "NX5004") == nullptr) {
        std::printf("wrong budget diagnostic: %s\n", npp_embed_error(vm));
        return 1;
    }

    npp_embed_free(vm);
    std::puts("embed smoke: PASS");
    return 0;
}
