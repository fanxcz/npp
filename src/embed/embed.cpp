#include "embed/npp_embed.h"

#include "interp/interp.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"

#include <exception>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct NppEmbed {
    npp::Program program;
    std::unique_ptr<npp::interp::Interp> interp;
    std::list<std::string> strings;
    std::unordered_map<std::string, std::pair<NppNativeFn, void*>> natives;
    std::string error;
    unsigned long long budget = 0;
};

namespace {

    npp::interp::Value from_c(NppValue v) {
        switch (v.kind) {
        case NPP_I64:
            return npp::interp::Value::i64(v.i);
        case NPP_F64:
            return npp::interp::Value::f64(v.f);
        case NPP_BOOL:
            return npp::interp::Value::boolean(v.i != 0);
        case NPP_STR:
            return npp::interp::Value::str(v.s ? v.s : "");
        default:
            return npp::interp::Value::void_();
        }
    }

    NppValue to_c(const npp::interp::Value& v) {
        NppValue out{};
        switch (v.kind) {
        case npp::interp::Value::Kind::I64:
            out.kind = NPP_I64;
            out.i = v.i;
            break;
        case npp::interp::Value::Kind::F64:
            out.kind = NPP_F64;
            out.f = v.f;
            break;
        case npp::interp::Value::Kind::Bool:
            out.kind = NPP_BOOL;
            out.i = v.b ? 1 : 0;
            break;
        case npp::interp::Value::Kind::Str:
            out.kind = NPP_STR;
            out.s = v.s.c_str();
            break;
        default:
            out.kind = NPP_VOID;
            break;
        }
        return out;
    }

    npp::interp::Interp::NativeFn adapter(NppNativeFn cfn, void* user) {
        return [cfn, user](std::vector<npp::interp::Value>& args) {
            std::vector<NppValue> values;
            values.reserve(args.size());
            for (const auto& arg : args)
                values.push_back(to_c(arg));
            return from_c(cfn(values.data(), static_cast<int>(values.size()), user));
        };
    }

    bool rebuild(NppEmbed* vm, const char* source) {
        try {
            vm->program = npp::Parser(npp::Lexer(source).tokenize()).parseProgram();
            npp::SemanticAnalyzer().analyze(vm->program);
            vm->interp = std::make_unique<npp::interp::Interp>(vm->program);
            for (const auto& [name, fn] : vm->natives)
                vm->interp->register_native(name, adapter(fn.first, fn.second));
            if (vm->budget)
                vm->interp->set_budget(static_cast<std::size_t>(vm->budget));
            vm->error.clear();
            return true;
        } catch (const std::exception& e) {
            vm->error = e.what();
            return false;
        }
    }

} // namespace

extern "C" {

NppEmbed* npp_embed_new(void) {
    return new NppEmbed();
}

void npp_embed_free(NppEmbed* vm) {
    delete vm;
}

int npp_embed_load(NppEmbed* vm, const char* source) {
    return source && rebuild(vm, source) ? 0 : 1;
}

int npp_embed_reload(NppEmbed* vm, const char* source) {
    return npp_embed_load(vm, source);
}

int npp_embed_call(NppEmbed* vm, const char* name, NppValue* args, int argc, NppValue* out) {
    if (!vm || !vm->interp || !name)
        return 1;
    try {
        std::vector<npp::interp::Value> values;
        values.reserve(static_cast<std::size_t>(argc > 0 ? argc : 0));
        for (int i = 0; i < argc; ++i)
            values.push_back(from_c(args[i]));
        npp::interp::Value result = vm->interp->call_named(name, values);
        if (out) {
            NppValue converted = to_c(result);
            if (converted.kind == NPP_STR) {
                vm->strings.push_back(result.s);
                converted.s = vm->strings.back().c_str();
            }
            *out = converted;
        }
        vm->error.clear();
        return 0;
    } catch (const std::exception& e) {
        vm->error = e.what();
        return 1;
    }
}

void npp_embed_register(NppEmbed* vm, const char* name, NppNativeFn fn, void* user) {
    if (!vm || !name || !fn)
        return;
    vm->natives[name] = {fn, user};
    if (vm->interp)
        vm->interp->register_native(name, adapter(fn, user));
}

void npp_embed_set_budget(NppEmbed* vm, unsigned long long steps) {
    if (!vm)
        return;
    vm->budget = steps;
    if (vm->interp)
        vm->interp->set_budget(static_cast<std::size_t>(steps));
}

unsigned long long npp_embed_steps(const NppEmbed* vm) {
    return vm && vm->interp ? vm->interp->steps() : 0;
}

const char* npp_embed_error(const NppEmbed* vm) {
    return vm ? vm->error.c_str() : "no vm";
}

} // extern "C"
