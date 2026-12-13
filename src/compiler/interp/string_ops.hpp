#pragma once
#include "interp/value.hpp"
#include <cctype>
#include <optional>
#include <string_view>

namespace npp::interp {
    // Keep tree and VM behavior consistent with runtime/strings/utf8.inc.
    inline std::optional<Value> stringOperation(std::string_view name, const Values& args) {
        if (!name.starts_with("string.") || args.empty())
            return std::nullopt;
        if (name == "string.from_char" && args.size() == 1) {
            auto cp = args[0].i;
            if (cp < 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
                cp = 0xfffd;
            if (!cp)
                return Value::str("");
            if (cp < 128)
                return Value::str(std::string(1, static_cast<char>(cp)));
            const int count = cp < 0x800 ? 2 : (cp < 0x10000 ? 3 : 4);
            std::string bytes(static_cast<std::size_t>(count), '\0');
            for (int i = count - 1; i > 0; --i) {
                bytes[static_cast<std::size_t>(i)] = static_cast<char>(0x80 | (cp & 63));
                cp >>= 6;
            }
            bytes[0] = static_cast<char>((count == 2 ? 0xc0 : count == 3 ? 0xe0 : 0xf0) | cp);
            return Value::str(std::move(bytes));
        }
        const auto& text = args[0].s;
        if (name == "string.trim" && args.size() == 1) {
            constexpr auto space = " \t\r\n\v\f";
            const auto begin = text.find_first_not_of(space);
            if (begin == std::string::npos)
                return Value::str("");
            return Value::str(text.substr(begin, text.find_last_not_of(space) - begin + 1));
        }
        if (name == "string.lower" && args.size() == 1) {
            auto copy = text;
            for (auto& ch : copy)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return Value::str(std::move(copy));
        }
        if (args.size() < 2)
            return std::nullopt;
        const auto& sep = args[1].s;
        if (name == "string.contains" && args.size() == 2)
            return Value::boolean(text.find(sep) != std::string::npos);
        const bool count = name == "string.split_count" && args.size() == 2;
        if (!count && !(name == "string.split_at" && args.size() == 3))
            return std::nullopt;
        if (sep.empty())
            return count ? Value::i64(1) : Value::str("");
        std::size_t start = 0;
        for (std::int64_t index = 0;; ++index) {
            const auto end = text.find(sep, start);
            if (!count && index == args[2].i)
                return Value::str(text.substr(start, end - start));
            if (end == std::string::npos)
                return count ? Value::i64(index + 1) : Value::str("");
            start = end + sep.size();
        }
    }
} // namespace npp::interp
