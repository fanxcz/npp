#include "easyasm_codegen.hpp"
#include "easyasm_adapter.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <system_error>

int main() {
    npp::Program program;
    npp::Function main;
    main.name = "main";
    main.ret = npp::Type::i64();
    main.body = std::make_unique<npp::Block>();

    auto expression = std::make_unique<npp::BinaryExpr>(
        npp::TokenKind::Plus,
        std::make_unique<npp::IntExpr>(40),
        std::make_unique<npp::IntExpr>(2));
    auto ret = std::make_unique<npp::ReturnStmt>();
    ret->expr = std::move(expression);
    main.body->statements.push_back(std::move(ret));
    program.functions.push_back(std::move(main));

    const auto generated = npp::backend::easyasm::generate(program);
    if (!generated || generated.assembly.find("mov rdi, 42\n") == std::string::npos) {
        std::cerr << "AST lowering failed: " << generated.error << '\n';
        return 1;
    }

    const auto object_path = std::filesystem::temp_directory_path() /
        ("npp-easyasm-codegen-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".o");
    const auto object = npp::backend::easyasm::assemble_object(
        generated.assembly, object_path.string());
    if (!object) {
        std::cerr << "Object emission failed: " << object.error << '\n';
        return 1;
    }

    std::ifstream file(object.output_path, std::ios::binary);
    std::array<unsigned char, 4> magic{};
    file.read(reinterpret_cast<char*>(magic.data()),
              static_cast<std::streamsize>(magic.size()));
    std::error_code ec;
    std::filesystem::remove(object_path, ec);
    if (!file || magic != std::array<unsigned char, 4>{0x7f, 'E', 'L', 'F'}) {
        std::cerr << "AST lowering did not produce an ELF object\n";
        return 1;
    }

    npp::Program unsupported;
    npp::Function badMain;
    badMain.name = "main";
    badMain.ret = npp::Type::i64();
    badMain.body = std::make_unique<npp::Block>();
    auto badReturn = std::make_unique<npp::ReturnStmt>();
    badReturn->expr = std::make_unique<npp::VarExpr>("runtime_value");
    badMain.body->statements.push_back(std::move(badReturn));
    unsupported.functions.push_back(std::move(badMain));
    const auto rejected = npp::backend::easyasm::generate(unsupported);
    if (rejected || rejected.error.empty()) {
        std::cerr << "Unsupported runtime expression was not rejected\n";
        return 1;
    }

    std::cout << "N++ AST -> EasyASM -> ELF object smoke test passed\n";
    return 0;
}
