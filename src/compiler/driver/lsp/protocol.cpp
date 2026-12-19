#include "driver/lsp/protocol.hpp"

#include "unicode.hpp"
#include <cctype>
#include <iostream>
#include <string>

namespace npp {
    namespace driver {
        namespace lsp {

            // Position points at the u of a JSON escape on entry and at the last digit on success.
            static bool
            readCodeUnit(const std::string& json, std::size_t& pos, std::uint32_t& unit) {
                unit = 0;
                for (int i = 0; i < 4; ++i) {
                    if (++pos >= json.size())
                        return false;
                    const int digit = hexDigit(json[pos]);
                    if (digit < 0)
                        return false;
                    unit = (unit << 4) | static_cast<std::uint32_t>(digit);
                }
                return true;
            }

            std::string extractString(const std::string& json, const std::string& field) {
                const std::string key = "\"" + field + "\"";
                auto pos = json.find(key);
                if (pos == std::string::npos)
                    return std::string{};
                pos = json.find(':', pos + key.size());
                if (pos == std::string::npos)
                    return std::string{};
                ++pos;
                while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
                    ++pos;
                if (pos >= json.size() || json[pos] != '"')
                    return std::string{};
                std::string value;
                for (++pos; pos < json.size(); ++pos) {
                    const char c = json[pos];
                    if (c == '"')
                        return value;
                    if (c == '\\' && pos + 1 < json.size()) {
                        const char escaped = json[++pos];
                        switch (escaped) {
                        case 'b':
                            value.push_back('\b');
                            break;
                        case 'f':
                            value.push_back('\f');
                            break;
                        case 'u': {
                            std::uint32_t code = 0;
                            if (!readCodeUnit(json, pos, code))
                                return {};
                            if (code >= 0xd800 && code <= 0xdbff) {
                                if (json.compare(pos + 1, 2, "\\u") != 0)
                                    return {};
                                pos += 2;
                                std::uint32_t low = 0;
                                if (!readCodeUnit(json, pos, low) || low < 0xdc00 || low > 0xdfff)
                                    return {};
                                code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
                            } else if (code >= 0xdc00 && code <= 0xdfff) {
                                return {};
                            }
                            appendUtf8CodePoint(value, code);
                            break;
                        }
                        case 'n':
                            value.push_back('\n');
                            break;
                        case 'r':
                            value.push_back('\r');
                            break;
                        case 't':
                            value.push_back('\t');
                            break;
                        default:
                            value.push_back(escaped);
                            break;
                        }
                    } else {
                        value.push_back(c);
                    }
                }
                return std::string{};
            }

            std::string extractId(const std::string& json) {
                const auto key = json.find("\"id\"");
                if (key == std::string::npos)
                    return std::string{};
                auto pos = json.find(':', key + 4);
                if (pos == std::string::npos)
                    return std::string{};
                ++pos;
                while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
                    ++pos;
                if (pos >= json.size())
                    return std::string{};
                const auto begin = pos;
                if (json[pos] == '"') {
                    ++pos;
                    bool escaped = false;
                    while (pos < json.size()) {
                        if (!escaped && json[pos] == '"') {
                            ++pos;
                            break;
                        }
                        if (!escaped && json[pos] == '\\')
                            escaped = true;
                        else
                            escaped = false;
                        ++pos;
                    }
                } else {
                    while (pos < json.size() && json[pos] != ',' && json[pos] != '}' &&
                           !std::isspace(static_cast<unsigned char>(json[pos])))
                        ++pos;
                }
                return json.substr(begin, pos - begin);
            }

            std::size_t extractNumber(const std::string& json, const std::string& field) {
                const std::string key = "\"" + field + "\"";
                const auto keyPos = json.find(key);
                if (keyPos == std::string::npos)
                    return std::size_t{0};
                auto pos = json.find(':', keyPos + key.size());
                if (pos == std::string::npos)
                    return std::size_t{0};
                ++pos;
                while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
                    ++pos;
                const auto begin = pos;
                while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])))
                    ++pos;
                if (begin == pos)
                    return std::size_t{0};
                try {
                    return static_cast<std::size_t>(std::stoull(json.substr(begin, pos - begin)));
                } catch (const std::exception&) {
                    return std::size_t{0};
                }
            }

            bool supportsWatchedFilesRegistration(const std::string& json) {
                const auto workspace = json.find("\"workspace\"");
                if (workspace == std::string::npos)
                    return false;
                const auto watchedFiles = json.find("\"didChangeWatchedFiles\"", workspace);
                if (watchedFiles == std::string::npos)
                    return false;
                const auto dynamicRegistration = json.find("\"dynamicRegistration\"", watchedFiles);
                if (dynamicRegistration == std::string::npos)
                    return false;
                const auto colon = json.find(':', dynamicRegistration);
                if (colon == std::string::npos)
                    return false;
                const auto value = json.find_first_not_of(" \t\r\n", colon + 1);
                return value != std::string::npos && json.compare(value, 4, "true") == 0;
            }

            void send(const std::string& payload) {
                std::cout << "Content-Length: " << payload.size() << "\r\n\r\n"
                          << payload << std::flush;
            }

            std::string jsonEscape(const std::string& value) {
                std::string escaped;
                for (const unsigned char c : value) {
                    switch (c) {
                    case '"':
                        escaped += "\\\"";
                        break;
                    case '\\':
                        escaped += "\\\\";
                        break;
                    case '\n':
                        escaped += "\\n";
                        break;
                    case '\r':
                        escaped += "\\r";
                        break;
                    case '\t':
                        escaped += "\\t";
                        break;
                    case '\b':
                        escaped += "\\b";
                        break;
                    case '\f':
                        escaped += "\\f";
                        break;
                    default:
                        if (c < 0x20) {
                            constexpr char hex[] = "0123456789abcdef";
                            escaped += "\\u00";
                            escaped.push_back(hex[(c >> 4) & 0x0f]);
                            escaped.push_back(hex[c & 0x0f]);
                        } else
                            escaped.push_back(static_cast<char>(c));
                        break;
                    }
                }
                return escaped;
            }

        } // namespace lsp
    } // namespace driver
} // namespace npp
