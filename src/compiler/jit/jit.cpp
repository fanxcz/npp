#include "jit/jit.hpp"

#ifdef NPP_ENABLE_JIT
extern "C" void* npp_jit_compile_binary(std::int32_t op);
#endif

namespace npp::jit {

    bool available() {
#ifdef NPP_ENABLE_JIT
        return true;
#else
        return false;
#endif
    }

    BinaryFn binary(BinaryOp op) {
#ifdef NPP_ENABLE_JIT
        if (op == BinaryOp::None)
            return nullptr;
        return reinterpret_cast<BinaryFn>(npp_jit_compile_binary(static_cast<std::int32_t>(op)));
#else
        (void)op;
        return nullptr;
#endif
    }

    AddFn add() {
        return binary(BinaryOp::Add);
    }

} // namespace npp::jit
