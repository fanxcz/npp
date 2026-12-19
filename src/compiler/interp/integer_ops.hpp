#pragma once
#include "ast/ast.hpp"
#include "interp/value.hpp"
#include <stdexcept>

namespace npp::interp {
    // Both execution engines store integers in 64-bit slots. Narrow only after
    // computing in unsigned space so wrapping never invokes signed C++ overflow.
    inline Value integerBinary(TokenKind op, TypeKind kind, std::int64_t left, std::int64_t right) {
        const auto bits = integerBitWidth(kind);
        if (!bits)
            throw std::logic_error("expected integer operands");
        const auto mask = UINT64_MAX >> (64 - bits);
        const auto sign = std::uint64_t{1} << (bits - 1);
        const bool signedType = isSignedIntegerType(kind);
        const auto normalize = [=](std::uint64_t x) {
            x &= mask;
            return static_cast<std::int64_t>(signedType && (x & sign) ? x | ~mask : x);
        };
        const auto a = static_cast<std::uint64_t>(left) & mask;
        const auto b = static_cast<std::uint64_t>(right) & mask;
        const auto shift = b & (bits - 1);
        const auto x = normalize(a), y = normalize(b);
        switch (op) {
        case TokenKind::Plus:
            return Value::i64(normalize(a + b));
        case TokenKind::Minus:
            return Value::i64(normalize(a - b));
        case TokenKind::Star:
            return Value::i64(normalize(a * b));
        case TokenKind::Slash:
        case TokenKind::Percent:
            if (!b)
                throw std::domain_error("division by zero");
            if (signedType && a == sign && y == -1)
                throw std::domain_error("signed integer division overflow");
            if (signedType)
                return Value::i64(op == TokenKind::Slash ? x / y : x % y);
            return Value::i64(normalize(op == TokenKind::Slash ? a / b : a % b));
        case TokenKind::Ampersand:
            return Value::i64(normalize(a & b));
        case TokenKind::Pipe:
            return Value::i64(normalize(a | b));
        case TokenKind::Caret:
            return Value::i64(normalize(a ^ b));
        case TokenKind::ShiftLeft:
            return Value::i64(normalize(a << shift));
        case TokenKind::ShiftRight:
            return Value::i64(signedType ? x >> shift : normalize(a >> shift));
        case TokenKind::Less:
            return Value::boolean(signedType ? x < y : a < b);
        case TokenKind::Greater:
            return Value::boolean(signedType ? x > y : a > b);
        case TokenKind::LessEqual:
            return Value::boolean(signedType ? x <= y : a <= b);
        case TokenKind::GreaterEqual:
            return Value::boolean(signedType ? x >= y : a >= b);
        case TokenKind::EqualEqual:
            return Value::boolean(a == b);
        case TokenKind::BangEqual:
            return Value::boolean(a != b);
        default:
            throw std::logic_error("invalid integer operation");
        }
    }
} // namespace npp::interp
