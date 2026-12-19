#include "easyasm_adapter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <system_error>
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

    const auto object_path = std::filesystem::temp_directory_path() /
        ("npp-easyasm-smoke-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".o");
    const auto object = npp::backend::easyasm::assemble_object(
        ".global _start\n"
        ".extern finish\n"
        "_start:\n"
        "    call finish\n",
        object_path.string());
    if (!object) {
        std::cerr << "EasyASM object adapter failed at line "
                  << object.error_line << ": " << object.error << '\n';
        return 1;
    }

    std::ifstream object_file(object.output_path, std::ios::binary);
    std::array<unsigned char, 4> elf_magic{};
    object_file.read(reinterpret_cast<char*>(elf_magic.data()),
                     static_cast<std::streamsize>(elf_magic.size()));
    std::error_code remove_error;
    std::filesystem::remove(object_path, remove_error);
    if (!object_file || elf_magic != std::array<unsigned char, 4>{0x7f, 'E', 'L', 'F'}) {
        std::cerr << "EasyASM object adapter did not produce an ELF64 object\n";
        return 1;
    }

    std::cout << "N++ EasyASM adapter API, diagnostics and ELF object tests passed\n";
    return 0;
}
