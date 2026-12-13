#pragma once

#include "builtins/builtin_signature.hpp"

#include <optional>
#include <string>

namespace npp {

    inline std::optional<BuiltinSignature> builtinMathSignature(const std::string& name) {

        using T = Type;

        if (name == "sqrt")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_sqrt"};

        // Core floating-point math used by 2D/3D games, animation and simulation.

        if (name == "sin")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_sin"};

        if (name == "cos")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_cos"};

        if (name == "tan")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_tan"};

        if (name == "atan2")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_atan2"};

        if (name == "floor")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_floor"};

        if (name == "ceil")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_ceil"};

        if (name == "pow")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_pow"};

        if (name == "abs")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_abs"};

        if (name == "cbrt")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_cbrt"};

        if (name == "exp")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_exp"};

        if (name == "exp2")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_exp2"};

        if (name == "ln")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_log"};

        if (name == "log2")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_log2"};

        if (name == "log10")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_log10"};

        if (name == "asin")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_asin"};

        if (name == "acos")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_acos"};

        if (name == "atan")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_atan"};

        if (name == "sinh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_sinh"};

        if (name == "cosh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_cosh"};

        if (name == "tanh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_tanh"};

        if (name == "asinh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_asinh"};

        if (name == "acosh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_acosh"};

        if (name == "atanh")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_atanh"};

        if (name == "trunc")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_trunc"};

        if (name == "round")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_round"};

        if (name == "erf")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_erf"};

        if (name == "erfc")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_erfc"};

        if (name == "tgamma")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_tgamma"};

        if (name == "lgamma")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_lgamma"};

        if (name == "square")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_square"};

        if (name == "cube")
            return BuiltinSignature{name, {T::f64()}, T::f64(), "npp_cube"};

        if (name == "hypot")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_hypot"};

        if (name == "fmod")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_fmod"};

        if (name == "remainder")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_remainder"};

        if (name == "copysign")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_copysign"};

        if (name == "nextafter")
            return BuiltinSignature{name, {T::f64(), T::f64()}, T::f64(), "npp_nextafter"};

        if (name == "is_nan")
            return BuiltinSignature{name, {T::f64()}, T::boolean(), "npp_is_nan"};

        if (name == "is_finite")
            return BuiltinSignature{name, {T::f64()}, T::boolean(), "npp_is_finite"};

        if (name == "is_infinite")
            return BuiltinSignature{name, {T::f64()}, T::boolean(), "npp_is_infinite"};

        if (name == "signbit")
            return BuiltinSignature{name, {T::f64()}, T::boolean(), "npp_signbit"};

        if (name == "fma")
            return BuiltinSignature{name, {T::f64(), T::f64(), T::f64()}, T::f64(), "npp_fma"};

        return std::nullopt;
    }

} // namespace npp
