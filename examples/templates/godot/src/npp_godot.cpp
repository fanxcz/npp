#include "npp_godot.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string>
#include <vector>

void NppScript::_bind_methods() {
    ClassDB::bind_method(D_METHOD("load_script", "source"), &NppScript::load_script);
    ClassDB::bind_method(D_METHOD("call_function", "name", "args"), &NppScript::call_function);
    ClassDB::bind_method(D_METHOD("set_budget", "steps"), &NppScript::set_budget);
    ClassDB::bind_method(D_METHOD("steps"), &NppScript::steps);
    ClassDB::bind_method(D_METHOD("last_error"), &NppScript::last_error);
}

NppScript::NppScript() : vm(npp_embed_new()) {
    if (vm)
        npp_embed_set_budget(vm, 1000000);
}

NppScript::~NppScript() {
    if (vm) {
        npp_embed_free(vm);
        vm = nullptr;
    }
}

Error NppScript::load_script(const String& p_source) {
    if (!vm)
        return Error::ERR_UNCONFIGURED;
    const std::string source = p_source.utf8(true).get_string();
    if (npp_embed_load(vm, source.c_str()) != 0)
        return Error::ERR_PARSE_ERROR;
    return Error::OK;
}

void NppScript::set_budget(int64_t p_steps) {
    if (vm && p_steps > 0)
        npp_embed_set_budget(vm, static_cast<unsigned long long>(p_steps));
}

int64_t NppScript::steps() const {
    return vm ? static_cast<int64_t>(npp_embed_steps(vm)) : 0;
}

String NppScript::last_error() const {
    const char* text = vm ? npp_embed_error(vm) : "no VM";
    return text ? String(text) : String();
}

namespace {
    NppValue to_npp(const Variant& p_value, std::vector<std::string>& strings) {
        NppValue out{};
        switch (p_value.get_type()) {
        case Variant::INT:
            out.kind = NPP_I64;
            out.i = static_cast<long long>(static_cast<int64_t>(p_value));
            break;
        case Variant::FLOAT:
            out.kind = NPP_F64;
            out.f = static_cast<double>(static_cast<float64_t>(p_value));
            break;
        case Variant::BOOL:
            out.kind = NPP_BOOL;
            out.i = static_cast<bool>(p_value) ? 1 : 0;
            break;
        case Variant::STRING: {
            out.kind = NPP_STR;
            const String text = static_cast<String>(p_value);
            strings.push_back(text.utf8(true).get_string());
            out.s = strings.back().c_str();
            break;
        }
        default:
            out.kind = NPP_VOID;
            break;
        }
        return out;
    }

    Variant from_npp(const NppValue& p_value) {
        switch (p_value.kind) {
        case NPP_I64: return Variant(static_cast<int64_t>(p_value.i));
        case NPP_F64: return Variant(static_cast<double>(p_value.f));
        case NPP_BOOL: return Variant(p_value.i != 0);
        case NPP_STR: return Variant(p_value.s ? String(p_value.s) : String());
        default: return Variant();
        }
    }
} // namespace

Variant NppScript::call_function(const StringName& p_name, const Array& p_args) {
    if (!vm)
        return Variant();

    std::vector<std::string> storage;
    std::vector<NppValue> args;
    args.reserve(static_cast<std::size_t>(p_args.size()));
    for (int i = 0; i < p_args.size(); ++i)
        args.push_back(to_npp(p_args[i], storage));

    NppValue out{};
    const std::string name = p_name.operator String().utf8(true).get_string();
    if (npp_embed_call(vm, name.c_str(), args.data(), static_cast<int>(args.size()), &out) != 0)
        return Variant();
    return from_npp(out);
}
