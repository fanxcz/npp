#include "lexer/lexer.hpp"

#include "lexer/lexer_internal.hpp"

#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace npp {

    namespace {
        // Returns true when the would-be interpolation body cannot be an
        // expression, so the braces are literal text. This covers bodies
        // that embed source code or prose inside strings, e.g.
        // "fn main() { let x = 1 }", "use \u{...} escapes", or
        // "{ a = a + 1 }".
        bool interpBodyCannotStartExpression(const std::string& body) {
            std::size_t i = 0;
            while (i < body.size() &&
                   std::isspace(static_cast<unsigned char>(body[i])))
                ++i;
            if (i == body.size())
                return true;
            // Cheap prefix check first: statement keywords may be followed
            // by escapes the inner lexer cannot tokenize (e.g. \n inside
            // the braces), so they must not depend on tokenization.
            static const char* const kWords[] = {"let",   "fn",    "return", "for",
                                                 "while", "struct", "enum",  "import",
                                                 "defer", "break",  "continue", "extern",
                                                 "print"};
            for (const char* w : kWords) {
                const std::size_t n = std::char_traits<char>::length(w);
                if (body.compare(i, n, w) == 0 &&
                    (i + n == body.size() ||
                     !(std::isalnum(static_cast<unsigned char>(body[i + n])) ||
                       body[i + n] == '_')))
                    return true;
            }
            const unsigned char c = static_cast<unsigned char>(body[i]);
            const bool exprStart = std::isalnum(c) || c == '_' || c == '"' || c == '\'' ||
                                   c == '(' || c == '[' || c == '{' || c == '-' || c == '+' ||
                                   c == '!' || c == '~' || c == '&' || c == '*';
            if (!exprStart)
                return true;

            // Token-level check: top-level assignment operators and
            // statement keywords can never appear inside an expression.
            std::vector<Token> tokens;
            try {
                tokens = Lexer(body).tokenize();
            } catch (...) {
                return false; // let the real interpolation path report it
            }
            int depth = 0;
            for (const auto& t : tokens) {
                switch (t.kind) {
                case TokenKind::LParen:
                case TokenKind::LBracket:
                case TokenKind::LBrace:
                    ++depth;
                    break;
                case TokenKind::RParen:
                case TokenKind::RBracket:
                case TokenKind::RBrace:
                    --depth;
                    break;
                case TokenKind::KwLet:
                case TokenKind::KwFn:
                case TokenKind::KwReturn:
                case TokenKind::KwFor:
                case TokenKind::KwWhile:
                case TokenKind::KwStruct:
                case TokenKind::KwEnum:
                case TokenKind::KwImport:
                case TokenKind::KwDefer:
                case TokenKind::KwBreak:
                case TokenKind::KwContinue:
                case TokenKind::KwExtern:
                // print() returns void, so it can never be interpolated.
                case TokenKind::KwPrint:
                case TokenKind::Equal:
                case TokenKind::PlusEqual:
                case TokenKind::MinusEqual:
                case TokenKind::StarEqual:
                case TokenKind::SlashEqual:
                case TokenKind::PercentEqual:
                case TokenKind::AmpEqual:
                case TokenKind::PipeEqual:
                case TokenKind::CaretEqual:
                case TokenKind::ShiftLeftEqual:
                case TokenKind::ShiftRightEqual:
                case TokenKind::Semicolon:
                    if (depth == 0)
                        return true;
                    break;
                default:
                    break;
                }
            }
            return false;
        }
    } // namespace

    Token Lexer::identOrKeyword() {
        auto p = pos_;
        std::string s;

        while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')
            s += take();
        TokenKind k = TokenKind::Identifier;
        if (s == "fn")
            k = TokenKind::KwFn;
        else if (s == "let")
            k = TokenKind::KwLet;
        else if (s == "const")
            k = TokenKind::KwConst;
        else if (s == "mut")
            k = TokenKind::KwMut;
        else if (s == "return")
            k = TokenKind::KwReturn;
        else if (s == "if")
            k = TokenKind::KwIf;
        else if (s == "else")
            k = TokenKind::KwElse;
        else if (s == "while")
            k = TokenKind::KwWhile;
        else if (s == "for")
            k = TokenKind::KwFor;
        else if (s == "in")
            k = TokenKind::KwIn;
        else if (s == "break")
            k = TokenKind::KwBreak;
        else if (s == "continue")
            k = TokenKind::KwContinue;
        else if (s == "defer")
            k = TokenKind::KwDefer;
        else if (s == "struct")
            k = TokenKind::KwStruct;
        else if (s == "enum")
            k = TokenKind::KwEnum;
        else if (s == "import")
            k = TokenKind::KwImport;
        else if (s == "extern")
            k = TokenKind::KwExtern;
        else if (s == "unsafe")
            k = TokenKind::KwUnsafe;
        else if (s == "as")
            k = TokenKind::KwAs;
        else if (s == "match")
            k = TokenKind::KwMatch;
        else if (s == "true")
            k = TokenKind::KwTrue;
        else if (s == "false")
            k = TokenKind::KwFalse;
        else if (s == "print")
            k = TokenKind::KwPrint;
        return {k, s, p, pos_, true};
    }
    Token Lexer::number() {
        const auto p = pos_;
        std::string s;

        // Integer radix prefixes: hexadecimal (0x), binary (0b), octal (0o).
        // Separators remain valid only between digits of the selected radix.
        if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X' ||
                              peek(1) == 'b' || peek(1) == 'B' ||
                              peek(1) == 'o' || peek(1) == 'O')) {
            s += take();
            const char prefix = take();
            s += prefix;
            const int base = (prefix == 'x' || prefix == 'X') ? 16 :
                             (prefix == 'b' || prefix == 'B') ? 2 : 8;
            const auto validDigit = [base](char ch) {
                const int digit = hexDigit(ch);
                return digit >= 0 && digit < base;
            };

            bool consumedDigit = false;
            bool previousWasDigit = false;
            while (validDigit(peek()) || peek() == '_') {
                if (peek() == '_') {
                    if (!previousWasDigit || !validDigit(peek(1))) {
                        throw std::runtime_error("misplaced '_' in numeric literal at " +
                                                 std::to_string(pos_.line) + ":" +
                                                 std::to_string(pos_.column));
                    }
                    s += take();
                    previousWasDigit = false;
                } else {
                    s += take();
                    consumedDigit = true;
                    previousWasDigit = true;
                }
            }
            if (!consumedDigit || std::isalnum(static_cast<unsigned char>(peek()))) {
                throw std::runtime_error("invalid base-" + std::to_string(base) +
                                         " integer literal at " + std::to_string(pos_.line) +
                                         ":" + std::to_string(pos_.column));
            }
            return {TokenKind::Integer, s, p, pos_, true};
        }

        // Separators improve readability in large constants, but must occur
        // strictly between digits (for example, 1'000 is not this language's
        // syntax; use 1_000 instead).
        const auto consumeDigits = [this, &s]() {
            bool consumedDigit = false;
            bool previousWasDigit = false;
            while (std::isdigit(static_cast<unsigned char>(peek())) || peek() == '_') {
                if (peek() == '_') {
                    if (!previousWasDigit ||
                        !std::isdigit(static_cast<unsigned char>(peek(1)))) {
                        throw std::runtime_error("misplaced '_' in numeric literal at " +
                                                 std::to_string(pos_.line) + ":" +
                                                 std::to_string(pos_.column));
                    }
                    s += take();
                    previousWasDigit = false;
                } else {
                    s += take();
                    consumedDigit = true;
                    previousWasDigit = true;
                }
            }
            return consumedDigit;
        };

        consumeDigits(); // The caller enters here only when the first character is a digit.
        bool isFloat = false;
        if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
            isFloat = true;
            s += take();
            consumeDigits();
        }

        // Scientific notation is a floating-point literal even without a
        // decimal point: 1e3, 2E+4, and 1.25e-3 are all valid.
        if (peek() == 'e' || peek() == 'E') {
            isFloat = true;
            s += take();
            if (peek() == '+' || peek() == '-')
                s += take();

            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                throw std::runtime_error("expected exponent digits at " +
                                         std::to_string(pos_.line) + ":" +
                                         std::to_string(pos_.column));
            }
            consumeDigits();
        }

        return {isFloat ? TokenKind::Float : TokenKind::Integer, s, p, pos_, true};
    }
    std::vector<Token> Lexer::stringTokens() {
        const auto start = pos_;
        take(); // opening quote
        std::vector<Token> out;
        std::string text;
        const auto flush = [&]() {
            out.push_back({TokenKind::String, text, start, pos_, true});
            text.clear();
        };

        while (peek() && peek() != '"') {
            const char c = peek();
            if (c == '\\') {
                const auto charStart = pos_;
                take();
                const char escape = take();
                switch (escape) {
                case 'n':
                    text += '\n';
                    break;
                case 't':
                    text += '\t';
                    break;
                case 'r':
                    text += '\r';
                    break;
                case '\\':
                    text += '\\';
                    break;
                case '"':
                    text += '"';
                    break;
                // \{ and \} are literal braces and do not start interpolation.
                case '{':
                    text += '{';
                    break;
                case '}':
                    text += '}';
                    break;
                case 'u': {
                    if (peek() != '{')
                        throw escapeError("Unicode escape must use \\u{...}", charStart);
                    take();

                    std::uint32_t codePoint = 0;
                    std::size_t digits = 0;
                    while (peek() && peek() != '}') {
                        const int digit = hexDigit(peek());
                        if (digit < 0 || digits >= 6)
                            throw escapeError("invalid Unicode escape", charStart);
                        codePoint = codePoint * 16u + static_cast<std::uint32_t>(digit);
                        ++digits;
                        take();
                    }
                    if (peek() != '}' || digits == 0)
                        throw escapeError("invalid Unicode escape", charStart);
                    take();

                    if (codePoint == 0)
                        throw escapeError("U+0000 is not supported in string literals", charStart);
                    if (codePoint > 0x10ffff || (codePoint >= 0xd800 && codePoint <= 0xdfff))
                        throw escapeError("invalid Unicode scalar value", charStart);
                    appendUtf8CodePoint(text, codePoint);
                    break;
                }
                default:
                    throw escapeError("unknown string escape", charStart);
                }
                continue;
            }
            if (c == '{') {
                // A '{' followed by a backslash cannot open an interpolation:
                // no expression starts with an escape. Keeping it literal
                // preserves JSON-style strings like "{\"a\":1}" without
                // requiring \{ escapes everywhere.
                if (peek(1) == '\\') {
                    text += take();
                    continue;
                }
                // Lookahead: collect the would-be interpolation body
                // without consuming input. If it starts with a statement
                // keyword it cannot be an expression, so the brace stays
                // literal (e.g. "fn main() { let x = 1 }").
                {
                    std::string probe;
                    std::size_t off = 1;
                    int pdepth = 1;
                    bool closed = false;
                    bool badString = false;
                    while (peek(off) && !badString) {
                        const char d = peek(off);
                        if (d == '\\') {
                            probe += d;
                            ++off;
                            if (peek(off) == 'u' && peek(off + 1) == '{') {
                                probe += peek(off);
                                ++off;
                                probe += peek(off);
                                ++off;
                                while (peek(off) && peek(off) != '}') {
                                    probe += peek(off);
                                    ++off;
                                }
                                if (peek(off) == '}') {
                                    probe += '}';
                                    ++off;
                                }
                            } else if (peek(off)) {
                                probe += peek(off);
                                ++off;
                            }
                            continue;
                        }
                        if (d == '"') {
                            probe += d;
                            ++off;
                            // A nested string inside an interpolation must
                            // close before the interpolation's '}'. If it
                            // runs past a newline it has actually swallowed
                            // the outer string's terminator (e.g. the '{'
                            // in `"... {"` was meant literally), so the probe
                            // fails and the brace stays literal.
                            while (peek(off) && peek(off) != '"' && peek(off) != '\n' &&
                                   peek(off) != '\r') {
                                if (peek(off) == '\\') {
                                    probe += peek(off);
                                    ++off;
                                    if (peek(off)) {
                                        probe += peek(off);
                                        ++off;
                                    }
                                } else {
                                    probe += peek(off);
                                    ++off;
                                }
                            }
                            if (peek(off) == '\n' || peek(off) == '\r') {
                                badString = true;
                                break;
                            }
                            if (peek(off) == '"') {
                                probe += '"';
                                ++off;
                            }
                            continue;
                        }
                        if (d == '{') {
                            ++pdepth;
                            probe += d;
                            ++off;
                            continue;
                        }
                        if (d == '}') {
                            ++off;
                            --pdepth;
                            if (pdepth == 0) {
                                closed = true;
                                break;
                            }
                            probe += '}';
                            continue;
                        }
                        probe += d;
                        ++off;
                    }
                    // A brace with no closing '}' on its line is literal
                    // when it sits right before the end of the string
                    // ("...{") or when a quote inside the probe could not
                    // close before a newline (the '{' was literal text).
                    if ((!closed && (peek(1) == '"' || badString)) ||
                        (closed && interpBodyCannotStartExpression(probe))) {
                        text += take();
                        continue;
                    }
                }
                // Emit the literal prefix (possibly empty), then the inner
                // expression as ordinary tokens so the parser can reuse all
                // existing expression and type rules.
                flush();
                const auto ipos = pos_;
                take();
                std::string inner;
                int depth = 1;
                while (peek()) {
                    const char d = peek();
                    if (d == '\\') {
                        inner += take();
                        if (peek() == 'u' && peek(1) == '{' && peek(2)) {
                            inner += take();
                            inner += take();
                            while (peek() && peek() != '}')
                                inner += take();
                            if (peek() == '}')
                                inner += take();
                        } else if (peek()) {
                            inner += take();
                        }
                        continue;
                    }
                    if (d == '"') {
                        inner += take();
                        while (peek() && peek() != '"') {
                            if (peek() == '\\') {
                                inner += take();
                                if (peek())
                                    inner += take();
                            } else {
                                inner += take();
                            }
                        }
                        if (peek() == '"')
                            inner += take();
                        continue;
                    }
                    if (d == '{') {
                        ++depth;
                        inner += take();
                        continue;
                    }
                    if (d == '}') {
                        take();
                        --depth;
                        if (depth == 0)
                            break;
                        inner += '}';
                        continue;
                    }
                    inner += take();
                }
                if (depth != 0)
                    throw std::runtime_error("unterminated string interpolation at " +
                                             std::to_string(ipos.line) + ":" +
                                             std::to_string(ipos.column));
                out.push_back({TokenKind::InterpStart, "{", ipos, pos_, true});
                auto innerTokens = Lexer(inner).tokenize();
                if (!innerTokens.empty() && innerTokens.back().kind == TokenKind::End)
                    innerTokens.pop_back();
                for (auto& token : innerTokens) {
                    token.pos = ipos;
                    token.endPos = ipos;
                    token.hasEndPos = true;
                    out.push_back(std::move(token));
                }
                out.push_back({TokenKind::InterpEnd, "}", ipos, pos_, true});
                continue;
            }
            text += take();
        }
        if (peek() != '"')
            throw std::runtime_error("unterminated string at " + std::to_string(pos_.line) + ":" +
                                     std::to_string(pos_.column));
        take();
        flush();
        return out;
    }

} // namespace npp
