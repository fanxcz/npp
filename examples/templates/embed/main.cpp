#include "npp_embed.h"

#include <cstdio>

static NppValue log_text(NppValue* args, int argc, void*) {
    if (argc == 1 && args[0].kind == NPP_STR)
        std::printf("[script] %s\n", args[0].s);
    NppValue out{};
    out.kind = NPP_I64;
    out.i = 0;
    return out;
}

int main() {
    NppEmbed* vm = npp_embed_new();
    npp_embed_register(vm, "log", log_text, nullptr);
    npp_embed_set_budget(vm, 100000);

    if (npp_embed_load(vm,
                       "extern \"C\" fn log(text: string) -> i64;\n"
                       "fn score(base: i64, bonus: i64) -> i64 { return base + bonus }\n"
                       "fn main() { log(\"script loaded\") }\n") != 0) {
        std::printf("load failed: %s\n", npp_embed_error(vm));
        npp_embed_free(vm);
        return 1;
    }

    NppValue args[2]{};
    args[0].kind = NPP_I64;
    args[0].i = 10;
    args[1].kind = NPP_I64;
    args[1].i = 5;
    NppValue out{};
    npp_embed_call(vm, "score", args, 2, &out);
    std::printf("score: %lld\n", out.i);

    npp_embed_free(vm);
    return 0;
}
