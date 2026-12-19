#pragma once

#include "ast/ast.hpp"

#include <string>
#include <string_view>

namespace npp::backend::easyasm {

struct CodegenResult {
    std::string assembly;
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty();
    }
};

// Experimental AST-to-EasyASM lowering for the Linux x86-64 constant-return
// entry-point subset. Unsupported constructs are rejected explicitly.
[[nodiscard]] CodegenResult generate(const Program& program);

} // namespace npp::backend::easyasm
