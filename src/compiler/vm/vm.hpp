#pragma once
#include "jit/jit.hpp"
#include "ast/ast.hpp"
#include "interp/value.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace npp::vm {

    enum class Op : std::uint8_t {
        PushI,
        PushF,
        PushB,
        PushS,
        Load,
        Store,
        AddI,
        AddF,
        AddS,
        SubI,
        SubF,
        MulI,
        MulF,
        DivI,
        DivF,
        Numeric,
        ModI,
        BitAnd,
        BitOr,
        BitXor,
        ShiftLeft,
        ShiftRight,
        Compare,
        Negate,
        IterLen,
        IterAt,
        EqI,
        EqS,
        EqB,
        LtI,
        Not,
        Jmp,
        Jz,
        Call,
        Ret,
        Print,
        Pop,
        Halt,
        StrI64,
        StrBool,
        StrF64,
        LenStr,
        CharsStr,
        SliceStr,
        ByteAt,
        Dup,
        MakeArray,
        Slice,
        Index,
        IndexStore,
        MakeStruct,
        Member,
        MemberStore,
        MakeEnum,
        EnumTag,
        Addr,
        Deref,
        DerefStore,
        Payload
    };

    struct Ins {
        Op op = Op::Halt;
        std::int64_t i = 0;
        double f = 0;
        std::string s;
        std::uint32_t arg = 0;
    };

    struct FuncInfo {
        std::uint32_t entry = 0;
        std::uint32_t arity = 0;
        std::uint32_t locals = 0;
        jit::BinaryOp jitBinary = jit::BinaryOp::None;
    };

    struct Bytecode {
        std::vector<Ins> code;
        std::unordered_map<std::string, FuncInfo> funcs;
        std::vector<std::pair<std::string, std::vector<std::string>>> structs;
    };

    Bytecode compile(::npp::Program& program);
    interp::Value run(const Bytecode& code);

} // namespace npp::vm
