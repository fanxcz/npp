#include "easyasm_adapter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <iostream>
#include <string>

int main() {
    constexpr std::array<std::uint8_t, 11> expected{
        0x48, 0xB8, 0x2A, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xC3
    };

    const auto assembled = npp::backend::easyasm::assemble(
        "mov rax, 42\n"
        "ret\n"
    );

    if (!assembled) {
        std::cerr << "EasyASM adapter failed at line "
                  << assembled.error_line << ": " << assembled.error << '\n';
        return 1;
    }

    if (assembled.bytes.size() != expected.size() ||
        !std::equal(assembled.bytes.begin(), assembled.bytes.end(),
                    expected.begin())) {
        std::cerr << "EasyASM adapter emitted unexpected machine code\n";
        return 1;
    }

    const auto invalid = npp::backend::easyasm::assemble("mov rax, missing\n");
    if (invalid || invalid.error_line != 1 || invalid.error.empty()) {
        std::cerr << "EasyASM adapter did not preserve source diagnostics\n";
        return 1;
    }

    const std::string embedded_nul("nop\0ret", 7);
    const auto nul_result = npp::backend::easyasm::assemble(embedded_nul);
    if (nul_result || nul_result.error_line != 1 ||
        nul_result.error.find("NUL") == std::string::npos) {
        std::cerr << "EasyASM adapter accepted a truncated NUL-containing source\n";
        return 1;
    }

    std::cout << "N++ EasyASM adapter API and diagnostic tests passed\n";
    return 0;
}
