#pragma once

#include "lexer/token.hpp"
#include "unicode.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>

namespace npp {

    inline std::runtime_error escapeError(const char* message, const SourcePos& pos) {
        return std::runtime_error(std::string(message) + " at " + std::to_string(pos.line) + ":" +
                                  std::to_string(pos.column));
    }

} // namespace npp
