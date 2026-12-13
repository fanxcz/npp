#pragma once
#include <cstdint>

namespace npp::jit {

    using BinaryFn = std::int64_t (*)(std::int64_t, std::int64_t);

    // The subset of two-argument integer expressions the JIT can lower.
    // Values must match npp_jit_compile_binary in jit/src/lib.rs.
    enum class BinaryOp : std::int32_t {
        None = 0,
        Add = 1,
        Sub = 2,
        Mul = 3,
        Div = 4,
        Eq = 5,
        Lt = 6,
    };

    bool available();
    BinaryFn binary(BinaryOp op);

    // Kept for source compatibility with callers that only need addition.
    using AddFn = BinaryFn;
    AddFn add();

} // namespace npp::jit
