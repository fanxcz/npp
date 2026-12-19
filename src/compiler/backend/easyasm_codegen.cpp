#include "easyasm_codegen.hpp"

#include "easyasm_adapter.hpp"

#include <bit>
#include <cstdint>
#include <limits>
#include <string>

namespace npp::backend::easyasm {
namespace {

using Bits = std::uint64_t;

std::int64_t signedValue(Bits value) {
    return std::bit_cast<std::int64_t>(value);
}

bool evaluate(const Expr* expression, Bits& result, std::string& error) {
    if (const auto* integer = dynamic_cast<const IntExpr*>(expression)) {
        result = integer->negative ? Bits{0} - integer->value : integer->value;
        return true;
    }
    if (const auto* boolean = dynamic_cast<const BoolExpr*>(expression)) {
        result = boolean->value ? 1u : 0u;
        return true;
    }
    if (const auto* unary = dynamic_cast<const UnaryExpr*>(expression)) {
        Bits operand = 0;
        if (!evaluate(unary->rhs.get(), operand, error))
            return false;
        switch (unary->op) {
        case TokenKind::Minus:
            result = Bits{0} - operand;
            return true;
        case TokenKind::Bang:
            result = operand == 0 ? 1u : 0u;
            return true;
        default:
            error = "EasyASM backend: unsupported unary operator in constant expression";
            return false;
        }
    }
    if (const auto* binary = dynamic_cast<const BinaryExpr*>(expression)) {
        Bits lhs = 0;
        if (!evaluate(binary->lhs.get(), lhs, error))
            return false;
        if (binary->op == TokenKind::AndAnd && lhs == 0) {
            result = 0;
            return true;
        }
        if (binary->op == TokenKind::OrOr && lhs != 0) {
            result = 1;
            return true;
        }
        Bits rhs = 0;
        if (!evaluate(binary->rhs.get(), rhs, error))
            return false;
        const auto a = signedValue(lhs);
        const auto b = signedValue(rhs);
        switch (binary->op) {
        case TokenKind::Plus: result = lhs + rhs; return true;
        case TokenKind::Minus: result = lhs - rhs; return true;
        case TokenKind::Star: result = lhs * rhs; return true;
        case TokenKind::Slash:
            if (b == 0) { error = "EasyASM backend: division by zero in constant expression"; return false; }
            if (a == std::numeric_limits<std::int64_t>::min() && b == -1) {
                result = lhs;
                return true;
            }
            result = static_cast<Bits>(a / b);
            return true;
        case TokenKind::Percent:
            if (b == 0) { error = "EasyASM backend: modulo by zero in constant expression"; return false; }
            if (a == std::numeric_limits<std::int64_t>::min() && b == -1) {
                result = 0;
                return true;
            }
            result = static_cast<Bits>(a % b);
            return true;
        case TokenKind::EqualEqual: result = lhs == rhs; return true;
        case TokenKind::BangEqual: result = lhs != rhs; return true;
        case TokenKind::Less: result = a < b; return true;
        case TokenKind::LessEqual: result = a <= b; return true;
        case TokenKind::Greater: result = a > b; return true;
        case TokenKind::GreaterEqual: result = a >= b; return true;
        case TokenKind::AndAnd: result = (lhs != 0 && rhs != 0); return true;
        case TokenKind::OrOr: result = (lhs != 0 || rhs != 0); return true;
        case TokenKind::Ampersand: result = lhs & rhs; return true;
        case TokenKind::Pipe: result = lhs | rhs; return true;
        case TokenKind::Caret: result = lhs ^ rhs; return true;
        default:
            error = "EasyASM backend: unsupported binary operator in constant expression";
            return false;
        }
    }
    error = "EasyASM backend: only integer and boolean constant expressions are supported in this milestone";
    return false;
}

} // namespace

CodegenResult generate(const Program& program) {
    CodegenResult result;
    const Function* entry = nullptr;
    for (const auto& function : program.functions) {
        if (function.name == "main") {
            if (entry) {
                result.error = "EasyASM backend: duplicate main function";
                return result;
            }
            entry = &function;
        }
    }
    if (!entry || !entry->body) {
        result.error = "EasyASM backend: expected a defined fn main() entry point";
        return result;
    }
    if (!entry->params.empty()) {
        result.error = "EasyASM backend: fn main() must not take parameters";
        return result;
    }
    if (entry->ret.kind != TypeKind::Void &&
        entry->ret.kind != TypeKind::I64 &&
        entry->ret.kind != TypeKind::Bool) {
        result.error = "EasyASM backend: fn main() must return void, i64, or bool";
        return result;
    }

    Bits exitCode = 0;
    const auto& statements = entry->body->statements;
    if (statements.size() > 1) {
        result.error = "EasyASM backend: this milestone supports only an optional single return statement in fn main()";
        return result;
    }
    if (!statements.empty()) {
        const auto* ret = dynamic_cast<const ReturnStmt*>(statements.front().get());
        if (!ret) {
            result.error = "EasyASM backend: fn main() may contain only a return statement in this milestone";
            return result;
        }
        if (entry->ret.kind == TypeKind::Void) {
            if (ret->expr) {
                result.error = "EasyASM backend: void main cannot return a value";
                return result;
            }
        } else {
            if (!ret->expr) {
                result.error = "EasyASM backend: non-void main must return a value";
                return result;
            }
            if (!evaluate(ret->expr.get(), exitCode, result.error))
                return result;
            if (entry->ret.kind == TypeKind::Bool)
                exitCode = exitCode != 0 ? 1u : 0u;
        }
    }

    // Linux process entry receives its status in RDI and exits via syscall 60.
    // The kernel exposes the low eight bits as the process exit status.
    result.assembly =
        ".global _start\n"
        "_start:\n"
        "    mov rdi, " + std::to_string(static_cast<unsigned>(exitCode & 0xffu)) + "\n"
        "    mov rax, 60\n"
        "    syscall\n";
    return result;
}

} // namespace npp::backend::easyasm
