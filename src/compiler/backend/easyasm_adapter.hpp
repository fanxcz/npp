#pragma once

#include <cstdint>
#include <string>
#include <string>
#include <string_view>
#include <vector>

namespace npp::backend::easyasm {

struct ObjectResult {
    std::string output_path;
    unsigned error_line = 0;
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty();
    }
};

struct AssemblyResult {
    std::vector<std::uint8_t> bytes;
    unsigned error_line = 0;
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty();
    }
};

// Assemble raw EasyASM source to machine-code bytes.
[[nodiscard]] AssemblyResult assemble(std::string_view source);

// Assemble EasyASM source in object mode and write an ELF64 ET_REL object.
// This is an opt-in toolchain bridge, not yet an N++ IR lowering backend.
[[nodiscard]] ObjectResult assemble_object(std::string_view source,
                                            const std::string& output_path);

} // namespace npp::backend::easyasm
