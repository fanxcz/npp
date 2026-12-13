#include "native/native.hpp"

#include "native/image.hpp"
#include "native/native_generator.hpp"
#include "native/native_internal.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace npp::native {

    bool supports(const Program& program, std::string& reason) {
        reason.clear();
        std::map<std::string, const StructDecl*> structs;
        for (const auto& s : program.structs)
            structs[s.name] = &s;
        std::map<std::string, const EnumDecl*> enums;
        for (const auto& e : program.enums) {
            enums[e.name] = &e;
            for (const auto& v : e.variants) {
                if (v.payload && !detail::supportedType(*v.payload, structs, reason)) {
                    reason = "payload of enum variant '" + e.name + "::" + v.name +
                             "' is outside the builtin native v0 subset: " + reason;
                    return false;
                }
            }
        }
        for (const auto& s : program.structs) {
            for (const auto& f : s.fields) {
                if (!detail::supportedType(f.type, structs, reason)) {
                    reason = "field '" + f.name + "' of struct '" + s.name + "': " + reason;
                    return false;
                }
            }
        }
        std::map<std::string, detail::FnSig> fns;
        for (const auto& f : program.functions) {
            if (!f.typeParams.empty()) {
                reason = "generic function '" + f.name +
                         "' is outside the builtin native v0 subset (use --backend llvm; "
                         "monomorphized specializations are supported)";
                return false;
            }
            detail::FnSig sig;
            for (const auto& p : f.params) {
                if (!detail::supportedType(p.type, structs, reason)) {
                    reason = "parameter '" + p.name + "' of '" + f.name +
                             "' has a type outside the builtin native v0 subset: " + reason;
                    return false;
                }
                sig.params.push_back(p.type);
            }
            if (f.ret.kind != TypeKind::Void && !detail::supportedType(f.ret, structs, reason)) {
                reason = "result type of '" + f.name +
                         "' is outside the builtin native v0 subset: " + reason;
                return false;
            }
            sig.ret = f.ret;
            if (f.external) {
                reason = "extern function '" + f.name +
                         "' is outside the builtin native v0 subset (use --backend llvm)";
                return false;
            }
            fns[f.name] = sig;
        }
        if (!fns.contains("main")) {
            reason = "no main function: the builtin native v0 backend needs `fn main()` as the "
                     "entry point";
            return false;
        }
        for (const auto& f : program.functions) {
            if (f.name != "main")
                continue;
            if (!f.params.empty()) {
                reason = "main function of the builtin native v0 backend must not take parameters";
                return false;
            }
            const auto& resultKind = fns.at("main").ret.kind;
            if (resultKind != TypeKind::Void && resultKind != TypeKind::I64 &&
                resultKind != TypeKind::Bool) {
                reason = "main function of the builtin native v0 backend must return void, i64, "
                         "or bool";
                return false;
            }
            break;
        }
        for (const auto& f : program.functions) {
            std::map<std::string, Type> env;
            for (std::size_t i = 0; i < f.params.size(); ++i)
                env[f.params[i].name] = f.params[i].type;
            if (f.body)
                detail::checkBlock(f.body.get(), env, fns, structs, enums, false, true, reason);
            if (!reason.empty()) {
                reason = "in function '" + f.name + "': " + reason;
                return false;
            }
        }
        return true;
    }

    std::vector<std::uint8_t> buildExecutable(const Program& program, NativeTarget target) {
        std::string reason;
        if (!supports(program, reason))
            throw std::runtime_error(reason);
        CodeImage image;
        if (target == NativeTarget::WindowsX64) {
            image.imports = {"GetStdHandle",
                             "WriteFile",
                             "ExitProcess",
                             "VirtualAlloc",
                             "ReadFile",
                             "GetTickCount64",
                             "Sleep",
                             "GetFileAttributesA",
                             "GetCommandLineA",
                             "GetEnvironmentVariableA",
                             "CreateFileA",
                             "GetFileSize",
                             "CloseHandle",
                             "GetNumberOfConsoleInputEvents",
                             "ReadConsoleInputA"};
        }
        detail::Generator gen(image, target);
        gen.generate(program);
        if (target == NativeTarget::WindowsX64)
            return writeWindowsPE(image);
        if (target == NativeTarget::KernelX64)
            return writeKernelELF(image);
        return writeLinuxELF(image);
    }

} // namespace npp::native
