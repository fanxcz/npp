// Smoke test for the header-only C++ embedding wrapper.
// Same style as tests/embed_smoke.cpp: one main, plain asserts, no framework.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "embed/npp_embed_cpp.hpp"

#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using npp::embed::Error;
using npp::embed::Value;
using npp::embed::Vm;

static NppValue native_mul(NppValue* args, int argc, void*) {
    NppValue out{};
    out.kind = NPP_I64;
    out.i = argc == 2 ? args[0].i * args[1].i : 0;
    return out;
}

static std::int64_t as_i64(const Value& value) {
    const auto* p = std::get_if<std::int64_t>(&value);
    assert(p != nullptr);
    return *p;
}

int main() {
    Vm vm;
    const std::string src = "extern \"C\" fn mul(a: i64, b: i64) -> i64;\n"
                            "extern \"C\" fn log(text: string) -> i64;\n"
                            "extern \"C\" fn boom() -> i64;\n"
                            "fn add(a: i64, b: i64) -> i64 { return a + b }\n"
                            "fn use_mul(a: i64, b: i64) -> i64 { return mul(a, b) }\n"
                            "fn greet() -> i64 { log(\"hello from script\"); return 7 }\n"
                            "fn trigger() -> i64 { return boom() }\n";

    vm.load(src);
    vm.register_host("mul", native_mul);

    const std::vector<Value> args{std::int64_t{20}, std::int64_t{22}};
    assert(as_i64(vm.call("add", args)) == 42);
    assert(as_i64(vm.call("use_mul", args)) == 440);

    std::vector<std::string> logged;
    vm.register_host("log", [&logged](const std::vector<Value>& call_args) -> Value {
        if (!call_args.empty()) {
            if (const auto* text = std::get_if<std::string>(&call_args[0]))
                logged.push_back(*text);
        }
        return std::int64_t{0};
    });
    assert(as_i64(vm.call("greet")) == 7);
    assert(logged.size() == 1 && logged[0] == "hello from script");

    vm.register_host("boom", [](const std::vector<Value>&) -> Value {
        throw std::runtime_error("host exploded");
    });
    bool caught_host_error = false;
    try {
        (void)vm.call("trigger");
    } catch (const Error& e) {
        caught_host_error = std::string(e.what()).find("host exploded") != std::string::npos;
    }
    assert(caught_host_error);

    const std::string updated = "extern \"C\" fn mul(a: i64, b: i64) -> i64;\n"
                                "fn add(a: i64, b: i64) -> i64 { return a + b + 1 }\n"
                                "fn use_mul(a: i64, b: i64) -> i64 { return mul(a, b) }\n";
    vm.reload(updated);
    assert(as_i64(vm.call("add", args)) == 43);
    assert(as_i64(vm.call("use_mul", args)) == 440);

    vm.set_budget(1);
    bool caught_budget = false;
    try {
        (void)vm.call("add", args);
    } catch (const Error& e) {
        caught_budget = std::string(e.what()).find("NX5004") != std::string::npos;
    }
    assert(caught_budget);
    assert(vm.steps() > 0);
    vm.set_budget(0);
    assert(vm.steps() == 0);
    assert(as_i64(vm.call("add", args)) == 43);

    Vm moved = std::move(vm);
    assert(as_i64(moved.call("use_mul", args)) == 440);
    bool caught_empty = false;
    try {
        (void)vm.call("add", args);
    } catch (const Error&) {
        caught_empty = true;
    }
    assert(caught_empty);

    Vm bad;
    bool caught_load = false;
    try {
        bad.load("fn broken(");
    } catch (const Error&) {
        caught_load = true;
    }
    assert(caught_load && !bad.last_error().empty());

    std::puts("embed_cpp smoke: PASS");
    return 0;
}
