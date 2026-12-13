#include "driver/driver_internal.hpp"

#include "semantic/generics.hpp"

#include <set>
#include <string>

namespace npp {
    namespace driver {

        namespace {

            const char* jsonHelperName(const std::string& builtin) {
                if (builtin == "json_get")
                    return "json_field";
                if (builtin == "json_valid")
                    return "json_is_valid";
                if (builtin == "json_type")
                    return "json_value_type";
                if (builtin == "json_array_len")
                    return "json_array_length";
                if (builtin == "json_array_get")
                    return "json_array_item";
                return nullptr;
            }

            bool usesJsonBuiltin(Program& program) {
                bool used = false;
                for (auto& function : program.functions) {
                    if (!function.body)
                        continue;
                    generics::walkCalls(*function.body, [&](CallExpr& call) {
                        if (jsonHelperName(call.callee))
                            used = true;
                    });
                }
                return used;
            }

        } // namespace

        void appendHelperModule(Program& program,
                                const std::string& moduleName,
                                const fs::path& context) {
            const fs::path module = resolveStdlibModule(moduleName, context);
            if (module.empty())
                throw std::runtime_error("standard module not found: std." + moduleName);

            Program helpers =
                Parser(Lexer(readFile(module)).tokenize(), module.generic_string()).parseProgram();

            std::set<std::string> present;
            for (const auto& function : program.functions)
                present.insert(function.name);
            for (auto& function : helpers.functions) {
                if (!present.contains(function.name)) {
                    program.functions.push_back(std::move(function));
                    present.insert(program.functions.back().name);
                }
            }
        }

        void lowerJsonBuiltinsForNative(Program& program, const fs::path& context) {
            if (!usesJsonBuiltin(program))
                return;
            appendHelperModule(program, "json", context);
            for (auto& function : program.functions) {
                if (!function.body)
                    continue;
                generics::walkCalls(*function.body, [](CallExpr& call) {
                    if (const char* replacement = jsonHelperName(call.callee))
                        call.callee = replacement;
                });
            }
        }

        void lowerCryptoBuiltinsForNative(Program& program, const fs::path& context) {
            bool used = false;
            for (auto& function : program.functions) {
                if (!function.body)
                    continue;
                generics::walkCalls(*function.body, [&](CallExpr& call) {
                    if (call.callee == "sha256")
                        used = true;
                });
            }
            if (!used)
                return;
            appendHelperModule(program, "crypto", context);
            for (auto& function : program.functions) {
                if (!function.body)
                    continue;
                generics::walkCalls(*function.body, [](CallExpr& call) {
                    if (call.callee == "sha256")
                        call.callee = "crypto_sha256";
                });
            }
        }

    } // namespace driver
} // namespace npp
