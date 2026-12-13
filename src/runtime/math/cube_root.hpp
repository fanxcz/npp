#pragma once
#include <cmath>

namespace npp_math {
    inline double cubeRoot(double x) {
        const double root = std::cbrt(x);
        // Some libm builds return an adjacent double even for exact integer cubes.
        // For |n| <= 2^17 both n^2 and n^3 are exactly representable in binary64.
        // Preserve signed zero, non-finite inputs and all non-cubes.
        if (x != 0.0 && std::isfinite(x) && std::abs(root) <= 131072.0) {
            const double n = std::round(root);
            if (n * n * n == x)
                return n;
        }
        return root;
    }
} // namespace npp_math
