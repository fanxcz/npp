#include "easyasm_codegen.hpp"
#include "easyasm_adapter.hpp"

#include <array>
#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <system_error>
#include <sys/wait.h>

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
    if (!generated || generated.assembly.find("add rax, rcx\n") == std::string::npos) {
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
    if (!file || magic != std::array<unsigned char, 4>{0x7f, 'E', 'L', 'F'}) {
        std::cerr << "AST lowering did not produce an ELF object\n";
        return 1;
    }
    file.close();

    auto executable_path = object_path;
    executable_path += ".bin";
    const std::string link_command =
        "ld -o \"" + executable_path.string() + "\" \"" +
        object_path.string() + "\"";
    if (std::system(link_command.c_str()) != 0) {
        std::cerr << "System linker failed to link the EasyASM object\n";
        std::error_code cleanup;
        std::filesystem::remove(object_path, cleanup);
        return 1;
    }
    const std::string execute_command = "\"" + executable_path.string() + "\"";
    const int execution_status = std::system(execute_command.c_str());
    std::error_code ec;
    std::filesystem::remove(object_path, ec);
    std::filesystem::remove(executable_path, ec);
    if (execution_status == -1 || !WIFEXITED(execution_status) ||
        WEXITSTATUS(execution_status) != 42) {
        std::cerr << "Generated N++ program did not exit with status 42\n";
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
