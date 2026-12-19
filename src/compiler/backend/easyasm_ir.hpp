#pragma once

#include "ast/ast.hpp"

#include <cstdint>
#include <string>
#include <map>
#include <unordered_map>
#include <vector>

namespace npp::backend::easyasm::ir {

enum class Op {
    Constant,
    Move,
    StringAddress,
    LoadLocal,
    StoreLocal,
    Add,
    Subtract,
    Multiply,
    BitAnd,
    BitOr,
    BitXor,
    Compare,
    LogicalNot,
    Call,
    PrintString,
    PrintCString,
    PrintInteger,
    PrintBoolean,
    Label,
    Jump,
    BranchZero,
    BranchNonZero,
    Return
};

struct Instruction {
    Op op = Op::Constant;
    int dst = -1;
    int lhs = -1;
    int rhs = -1;
    std::int64_t immediate = 0;
    std::int64_t immediate2 = 0;
    TokenKind comparison = TokenKind::EqualEqual;
    std::size_t local = 0;
    std::string symbol;
    std::string symbol2;
    std::vector<int> arguments;
};

struct Function {
    std::string name;
    Type return_type = Type::void_();
    std::vector<std::string> parameters;
    std::unordered_map<std::string, std::size_t> local_slots;
    std::unordered_map<std::string, TypeKind> local_types;
    std::vector<Instruction> instructions;
    int virtual_register_count = 0;
    std::size_t local_slot_count = 0;
};

struct Program {
    std::vector<Function> functions;
    std::map<std::string, std::string> strings;
};

struct Result {
    Program program;
    std::string error;
    [[nodiscard]] explicit operator bool() const noexcept { return error.empty(); }
};

// Lowers the checked N++ AST into a small, target-neutral scalar IR.
// Unsupported source constructs fail with a diagnostic; they are never guessed.
[[nodiscard]] Result lower(const npp::Program& source);

} // namespace npp::backend::easyasm::ir
