#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace npp::backend::easyasm {

struct AssemblyResult {
    std::vector<std::uint8_t> bytes;
    unsigned error_line = 0;
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty();
    }
};

// Assemble a standalone EasyASM source buffer through the versioned C API.
// This adapter does not yet translate N++ AST nodes or link relocatable objects.
[[nodiscard]] AssemblyResult assemble(std::string_view source);

} // namespace npp::backend::easyasm
