// Minimal raylib host that runs game logic written in N++.
//
// Build: see README.md. Run: ./raylib_script_host [path/to/script.npp]
#include "npp_embed.h"
#include "raylib.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {
    bool g_left = false;
    bool g_right = false;

    NppValue i64_value(long long v) {
        NppValue out{};
        out.kind = NPP_I64;
        out.i = v;
        return out;
    }

    NppValue host_left(NppValue*, int, void*) {
        return i64_value(g_left ? 1 : 0);
    }

    NppValue host_right(NppValue*, int, void*) {
        return i64_value(g_right ? 1 : 0);
    }

    NppValue host_log(NppValue* args, int argc, void*) {
        if (argc == 1 && args[0].kind == NPP_STR && args[0].s)
            std::printf("[script] %s\n", args[0].s);
        return i64_value(0);
    }

    bool read_source(const char* path, std::string& out) {
        std::ifstream file(path, std::ios::binary);
        if (!file)
            return false;
        out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }

    long long call_i64(NppEmbed* vm, const char* name, NppValue* args, int argc) {
        NppValue out{};
        if (npp_embed_call(vm, name, args, argc, &out) != 0 || out.kind != NPP_I64)
            return 0;
        return out.i;
    }
} // namespace

int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "script.npp";
    std::string source;
    if (!read_source(path, source)) {
        std::printf("cannot read %s\n", path);
        return 1;
    }

    NppEmbed* vm = npp_embed_new();
    npp_embed_register(vm, "log", host_log, nullptr);
    npp_embed_register(vm, "input_left", host_left, nullptr);
    npp_embed_register(vm, "input_right", host_right, nullptr);
    npp_embed_set_budget(vm, 1000000);
    if (npp_embed_load(vm, source.c_str()) != 0) {
        std::printf("script load failed: %s\n", npp_embed_error(vm));
        npp_embed_free(vm);
        return 1;
    }
    call_i64(vm, "init", nullptr, 0);

    long long player_x = 0;
    long long score = 0;
    InitWindow(800, 450, "N++ script in raylib");
    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        g_left = IsKeyDown(KEY_LEFT);
        g_right = IsKeyDown(KEY_RIGHT);
        NppValue direction{};
        direction.kind = NPP_I64;
        direction.i = 0;
        player_x += call_i64(vm, "update", &direction, 1);
        score += 1;

        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawRectangle(220 + static_cast<int>(player_x), 200, 60, 60, BLUE);
        DrawText("Arrow keys move the N++ controlled square", 20, 20, 20, DARKGRAY);
        DrawText(("steps: " + std::to_string(score)).c_str(), 20, 50, 20, DARKGRAY);
        EndDrawing();
    }
    CloseWindow();
    npp_embed_free(vm);
    return 0;
}
