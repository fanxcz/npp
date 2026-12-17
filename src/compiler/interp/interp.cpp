#include "../runtime/math/cube_root.hpp"
#include "interp/interp.hpp"
#include "interp/string_ops.hpp"

#include "semantic/semantic_internal.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace npp::interp {
    namespace {

        [[noreturn]] void fail(const char* code, const std::string& what, const SourceSpan& span) {
            throw std::runtime_error(std::string("[runtime ") + code + "] " + what +
                                     sourceLocation(span));
        }

        std::string fmt_f64(double v) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.15g", v);
            return buf;
        }

        bool valuesEqual(const Value& a, const Value& b) {
            if (a.kind != b.kind)
                return false;
            switch (a.kind) {
            case Value::Kind::I64:
                return a.i == b.i;
            case Value::Kind::F64:
                return a.f == b.f;
            case Value::Kind::Bool:
                return a.b == b.b;
            case Value::Kind::Str:
                return a.s == b.s;
            default:
                return false;
            }
        }

        Value copy_value(const Value& v) {
            if (v.kind == Value::Kind::Struct && v.items) {
                Values fields;
                fields.reserve(v.items->size());
                for (const auto& item : *v.items)
                    fields.push_back(copy_value(item));
                return Value::structure(v.name, std::move(fields));
            }
            if (v.kind == Value::Kind::Array && v.items) {
                Values items;
                items.reserve(v.items->size());
                for (const auto& item : *v.items)
                    items.push_back(copy_value(item));
                return Value::array(std::move(items));
            }
            return v;
        }

        bool truthy(const Value& v) {
            if (v.kind == Value::Kind::Bool)
                return v.b;
            if (v.kind == Value::Kind::I64)
                return v.i != 0;
            return false;
        }

        std::size_t utf8_width(unsigned char lead) {
            if (lead < 0x80)
                return 1;
            if ((lead & 0xE0) == 0xC0)
                return 2;
            if ((lead & 0xF0) == 0xE0)
                return 3;
            return 4;
        }

        std::size_t utf8_count(const std::string& value) {
            std::size_t count = 0;
            for (unsigned char ch : value)
                if ((ch & 0xC0) != 0x80)
                    ++count;
            return count;
        }

        std::int64_t utf8_at(const std::string& value, std::size_t index) {
            std::size_t offset = 0;
            for (std::size_t current = 0; current < index && offset < value.size(); ++current)
                offset += utf8_width(static_cast<unsigned char>(value[offset]));
            if (offset >= value.size())
                return -1;

            const auto lead = static_cast<unsigned char>(value[offset]);
            std::uint32_t codepoint = 0;
            const std::size_t width = utf8_width(lead);
            if (width == 1)
                codepoint = lead;
            else if (width == 2)
                codepoint = lead & 0x1F;
            else if (width == 3)
                codepoint = lead & 0x0F;
            else
                codepoint = lead & 0x07;
            for (std::size_t byte = 1; byte < width && offset + byte < value.size(); ++byte) {
                const auto continuationByte = static_cast<unsigned char>(value[offset + byte]);
                codepoint = (codepoint << 6) | (continuationByte & 0x3F);
            }
            return static_cast<std::int64_t>(codepoint);
        }

    } // namespace

    Interp::Interp(Program& program) : prog_(program) {
        for (auto& f : prog_.functions)
            funcs_[f.name] = &f;
    }

    Value& Interp::lookup(const std::string& name) {
        return *slot(name);
    }

    std::shared_ptr<Value> Interp::slot(const std::string& name) {
        for (auto it = frames_.rbegin(); it != frames_.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end())
                return found->second;
        }
        fail("NX5000", "unknown variable: " + name, {});
    }

    Value Interp::binop(TokenKind op, const Value& l, const Value& r, const SourceSpan& span) {
        if (op == TokenKind::Plus && l.kind == Value::Kind::Str && r.kind == Value::Kind::Str)
            return Value::str(l.s + r.s);
        // `**` always yields f64, matching the semantic rule and the
        // other backends (LLVM emits a call to npp_pow).
        if (op == TokenKind::Power) {
            const bool ln = l.kind == Value::Kind::I64 || l.kind == Value::Kind::F64;
            const bool rn = r.kind == Value::Kind::I64 || r.kind == Value::Kind::F64;
            if (!ln || !rn)
                fail("NX5000", "unsupported operator", span);
            const double a = l.kind == Value::Kind::F64 ? l.f : static_cast<double>(l.i);
            const double c = r.kind == Value::Kind::F64 ? r.f : static_cast<double>(r.i);
            return Value::f64(std::pow(a, c));
        }
        if (l.kind == Value::Kind::F64 || r.kind == Value::Kind::F64) {
            const double a = l.kind == Value::Kind::F64 ? l.f : static_cast<double>(l.i);
            const double c = r.kind == Value::Kind::F64 ? r.f : static_cast<double>(r.i);
            switch (op) {
            case TokenKind::Plus:
                return Value::f64(a + c);
            case TokenKind::Minus:
                return Value::f64(a - c);
            case TokenKind::Star:
                return Value::f64(a * c);
            case TokenKind::Slash:
                return Value::f64(a / c);
            case TokenKind::Less:
                return Value::boolean(a < c);
            case TokenKind::Greater:
                return Value::boolean(a > c);
            case TokenKind::LessEqual:
                return Value::boolean(a <= c);
            case TokenKind::GreaterEqual:
                return Value::boolean(a >= c);
            case TokenKind::EqualEqual:
                return Value::boolean(a == c);
            case TokenKind::BangEqual:
                return Value::boolean(a != c);
            default:
                break;
            }
        }
        if (l.kind == Value::Kind::I64 && r.kind == Value::Kind::I64) {
            switch (op) {
            case TokenKind::Plus:
                return Value::i64(l.i + r.i);
            case TokenKind::Minus:
                return Value::i64(l.i - r.i);
            case TokenKind::Star:
                return Value::i64(l.i * r.i);
            case TokenKind::Slash:
                if (r.i == 0)
                    fail("NX5001", "division by zero", span);
                if (l.i == std::numeric_limits<std::int64_t>::min() && r.i == -1)
                    fail("NX5001", "integer division overflow", span);
                return Value::i64(l.i / r.i);
            case TokenKind::Percent:
                if (r.i == 0)
                    fail("NX5001", "division by zero", span);
                if (l.i == std::numeric_limits<std::int64_t>::min() && r.i == -1)
                    fail("NX5001", "integer remainder overflow", span);
                return Value::i64(l.i % r.i);
            case TokenKind::Ampersand: {
                const auto lhs = static_cast<std::uint64_t>(l.i);
                const auto rhs = static_cast<std::uint64_t>(r.i);
                return Value::i64(static_cast<std::int64_t>(lhs & rhs));
            }
            case TokenKind::Pipe: {
                const auto lhs = static_cast<std::uint64_t>(l.i);
                const auto rhs = static_cast<std::uint64_t>(r.i);
                return Value::i64(static_cast<std::int64_t>(lhs | rhs));
            }
            case TokenKind::Caret: {
                const auto lhs = static_cast<std::uint64_t>(l.i);
                const auto rhs = static_cast<std::uint64_t>(r.i);
                return Value::i64(static_cast<std::int64_t>(lhs ^ rhs));
            }
            case TokenKind::ShiftLeft: {
                const unsigned shift = static_cast<unsigned>(static_cast<std::uint64_t>(r.i) & 63U);
                const auto shifted = static_cast<std::uint64_t>(l.i) << shift;
                return Value::i64(static_cast<std::int64_t>(shifted));
            }
            case TokenKind::ShiftRight: {
                const unsigned shift = static_cast<unsigned>(static_cast<std::uint64_t>(r.i) & 63U);
                return Value::i64(l.i >> shift);
            }
            case TokenKind::Less:
                return Value::boolean(l.i < r.i);
            case TokenKind::Greater:
                return Value::boolean(l.i > r.i);
            case TokenKind::LessEqual:
                return Value::boolean(l.i <= r.i);
            case TokenKind::GreaterEqual:
                return Value::boolean(l.i >= r.i);
            case TokenKind::EqualEqual:
                return Value::boolean(l.i == r.i);
            case TokenKind::BangEqual:
                return Value::boolean(l.i != r.i);
            default:
                break;
            }
        }
        if (l.kind == Value::Kind::Str && r.kind == Value::Kind::Str) {
            if (op == TokenKind::EqualEqual)
                return Value::boolean(l.s == r.s);
            if (op == TokenKind::BangEqual)
                return Value::boolean(l.s != r.s);
        }
        if (l.kind == Value::Kind::Bool && r.kind == Value::Kind::Bool) {
            if (op == TokenKind::EqualEqual)
                return Value::boolean(l.b == r.b);
            if (op == TokenKind::BangEqual)
                return Value::boolean(l.b != r.b);
        }
        if (op == TokenKind::AndAnd)
            return Value::boolean(truthy(l) && truthy(r));
        if (op == TokenKind::OrOr)
            return Value::boolean(truthy(l) || truthy(r));
        fail("NX5000", "unsupported operator", span);
    }

    Value Interp::eval(Expr* e) {
        if (!e)
            return Value::void_();
        if (budget_ && ++steps_ > budget_)
            fail("NX5004", "instruction budget exceeded", e->span);

        if (auto* v = dynamic_cast<IntExpr*>(e))
            return Value::i64(v->negative ? -static_cast<std::int64_t>(v->value)
                                          : static_cast<std::int64_t>(v->value));
        if (auto* v = dynamic_cast<FloatExpr*>(e))
            return Value::f64(v->value);
        if (auto* v = dynamic_cast<BoolExpr*>(e))
            return Value::boolean(v->value);
        if (auto* v = dynamic_cast<StringExpr*>(e))
            return Value::str(v->value);
        if (auto* v = dynamic_cast<VarExpr*>(e))
            return lookup(v->name);

        if (auto* u = dynamic_cast<UnaryExpr*>(e)) {
            if (u->op == TokenKind::Ampersand) {
                if (auto* var = dynamic_cast<VarExpr*>(u->rhs.get()))
                    return Value::pointer(slot(var->name));
                fail("NX5000", "address-of needs a variable", u->span);
            }
            Value rhs = eval(u->rhs.get());
            if (u->op == TokenKind::KwMut)
                return rhs; // mut[]T shares the slice runtime representation
            if (u->op == TokenKind::Star) {
                if (rhs.kind != Value::Kind::Ptr || !rhs.ref)
                    fail("NX5000", "dereference needs a pointer", u->span);
                return *rhs.ref;
            }
            if (u->op == TokenKind::Bang)
                return Value::boolean(!truthy(rhs));
            if (u->op == TokenKind::Minus) {
                if (rhs.kind == Value::Kind::F64)
                    return Value::f64(-rhs.f);
                if (rhs.kind == Value::Kind::I64)
                    return Value::i64(-rhs.i);
            }
            fail("NX5000", "unsupported unary operator", u->span);
        }

        if (auto* b = dynamic_cast<BinaryExpr*>(e)) {
            const Value l = eval(b->lhs.get());
            if (b->op == TokenKind::AndAnd && !truthy(l))
                return Value::boolean(false);
            if (b->op == TokenKind::OrOr && truthy(l))
                return Value::boolean(true);
            const Value r = eval(b->rhs.get());
            return binop(b->op, l, r, b->span);
        }

        if (auto* a = dynamic_cast<ArrayExpr*>(e)) {
            Values items;
            for (auto& item : a->elements)
                items.push_back(eval(item.get()));
            return Value::array(std::move(items));
        }
        if (auto* sl = dynamic_cast<SliceExpr*>(e)) {
            Value src = eval(sl->object.get());
            Value from = eval(sl->start.get());
            Value to = eval(sl->end.get());
            if (src.kind != Value::Kind::Array && src.kind != Value::Kind::Slice)
                fail("NX5000", "slice source must be an array or slice", sl->span);
            std::size_t base = src.kind == Value::Kind::Slice ? src.offset : 0;
            std::size_t size = src.kind == Value::Kind::Slice ? src.count : src.items->size();
            std::size_t begin = static_cast<std::size_t>(from.i);
            std::size_t end = static_cast<std::size_t>(to.i);
            if (begin > size || end > size || begin > end)
                fail("NX5002", "slice bounds out of range", sl->span);
            return Value::slice(src.items, base + begin, end - begin);
        }
        if (auto* ix = dynamic_cast<IndexExpr*>(e)) {
            Value obj = eval(ix->object.get());
            Value idx = eval(ix->index.get());
            if (obj.kind != Value::Kind::Array && obj.kind != Value::Kind::Slice)
                fail("NX5000", "index needs an array or slice", ix->span);
            std::size_t at = static_cast<std::size_t>(idx.i);
            std::size_t size = obj.kind == Value::Kind::Slice ? obj.count : obj.items->size();
            std::size_t base = obj.kind == Value::Kind::Slice ? obj.offset : 0;
            if (idx.i < 0 || at >= size)
                fail("NX5002", "index out of bounds", ix->span);
            return (*obj.items)[base + at];
        }
        if (auto* si = dynamic_cast<StructInitExpr*>(e)) {
            Values fields;
            for (auto& field : si->fields)
                fields.push_back(eval(field.second.get()));
            return Value::structure(si->typeName, std::move(fields));
        }
        if (auto* ev = dynamic_cast<EnumVariantExpr*>(e)) {
            std::shared_ptr<Value> payload;
            if (ev->payload)
                payload = std::make_shared<Value>(eval(ev->payload.get()));
            return Value::enumeration(ev->enumName, ev->variant, payload);
        }
        if (auto* me = dynamic_cast<MemberExpr*>(e)) {
            Value obj = eval(me->object.get());
            if (obj.kind != Value::Kind::Struct || !obj.items)
                fail("NX5000", "member access needs a struct", me->span);
            const StructDecl* decl = nullptr;
            for (const auto& s : prog_.structs)
                if (s.name == obj.name)
                    decl = &s;
            if (!decl)
                fail("NX5000", "unknown struct: " + obj.name, me->span);
            for (std::size_t i = 0; i < decl->fields.size(); ++i)
                if (decl->fields[i].name == me->member)
                    return (*obj.items)[i];
            fail("NX5000", "unknown field: " + me->member, me->span);
        }

        if (auto* c = dynamic_cast<CallExpr*>(e)) {
            std::vector<Value> args;
            args.reserve(c->args.size());
            for (auto& a : c->args)
                args.push_back(eval(a.get()));
            return call(c->callee, args);
        }

        fail("NX5000", "unsupported expression", e->span);
    }

    Value Interp::call(const std::string& name, std::vector<Value>& args) {
        if (name == "print") {
            if (args.empty())
                return Value::void_();
            const Value& v = args[0];
            if (v.kind == Value::Kind::Str)
                std::cout << v.s << '\n';
            else if (v.kind == Value::Kind::I64)
                std::cout << v.i << '\n';
            else if (v.kind == Value::Kind::F64)
                std::cout << fmt_f64(v.f) << '\n';
            else if (v.kind == Value::Kind::Bool)
                std::cout << (v.b ? "true" : "false") << '\n';
            return Value::void_();
        }
        if (name == "str_i64" && args.size() == 1)
            return Value::str(std::to_string(args[0].i));
        if (name == "str_bool" && args.size() == 1)
            return Value::str(args[0].b ? "true" : "false");
        if (name == "str_f64" && args.size() == 1)
            return Value::str(fmt_f64(args[0].f));
        if (name == "to_i64" && args.size() == 1)
            return Value::i64(static_cast<std::int64_t>(args[0].f));
        if (name == "to_f64" && args.size() == 1)
            return Value::f64(static_cast<double>(args[0].i));

        const auto numericArgument = [&](std::size_t index) {
            return args[index].kind == Value::Kind::F64 ? args[index].f
                                                        : static_cast<double>(args[index].i);
        };
        const auto numericArgs = [&](std::size_t count) {
            if (args.size() != count)
                return false;
            for (const auto& value : args)
                if (value.kind != Value::Kind::I64 && value.kind != Value::Kind::F64)
                    return false;
            return true;
        };
        if (numericArgs(1)) {
            const double x = numericArgument(0);
            if (name == "sqrt")
                return Value::f64(std::sqrt(x));
            if (name == "cbrt")
                return Value::f64(npp_math::cubeRoot(x));
            if (name == "abs")
                return Value::f64(std::fabs(x));
            if (name == "sin")
                return Value::f64(std::sin(x));
            if (name == "cos")
                return Value::f64(std::cos(x));
            if (name == "tan")
                return Value::f64(std::tan(x));
            if (name == "asin")
                return Value::f64(std::asin(x));
            if (name == "acos")
                return Value::f64(std::acos(x));
            if (name == "atan")
                return Value::f64(std::atan(x));
            if (name == "sinh")
                return Value::f64(std::sinh(x));
            if (name == "cosh")
                return Value::f64(std::cosh(x));
            if (name == "tanh")
                return Value::f64(std::tanh(x));
            if (name == "asinh")
                return Value::f64(std::asinh(x));
            if (name == "acosh")
                return Value::f64(std::acosh(x));
            if (name == "atanh")
                return Value::f64(std::atanh(x));
            if (name == "exp")
                return Value::f64(std::exp(x));
            if (name == "exp2")
                return Value::f64(std::exp2(x));
            if (name == "log" || name == "ln")
                return Value::f64(std::log(x));
            if (name == "log2")
                return Value::f64(std::log2(x));
            if (name == "log10")
                return Value::f64(std::log10(x));
            if (name == "floor")
                return Value::f64(std::floor(x));
            if (name == "ceil")
                return Value::f64(std::ceil(x));
            if (name == "trunc")
                return Value::f64(std::trunc(x));
            if (name == "round")
                return Value::f64(std::round(x));
            if (name == "erf")
                return Value::f64(std::erf(x));
            if (name == "erfc")
                return Value::f64(std::erfc(x));
            if (name == "tgamma")
                return Value::f64(std::tgamma(x));
            if (name == "lgamma")
                return Value::f64(std::lgamma(x));
            if (name == "square")
                return Value::f64(x * x);
            if (name == "cube")
                return Value::f64(x * x * x);
            if (name == "is_nan")
                return Value::boolean(std::isnan(x));
            if (name == "is_finite")
                return Value::boolean(std::isfinite(x));
            if (name == "is_infinite")
                return Value::boolean(std::isinf(x));
            if (name == "signbit")
                return Value::boolean(std::signbit(x));
        }
        if (numericArgs(2)) {
            const double x = numericArgument(0);
            const double y = numericArgument(1);
            if (name == "pow")
                return Value::f64(std::pow(x, y));
            if (name == "atan2")
                return Value::f64(std::atan2(x, y));
            if (name == "hypot")
                return Value::f64(std::hypot(x, y));
            if (name == "fmod")
                return Value::f64(std::fmod(x, y));
            if (name == "remainder")
                return Value::f64(std::remainder(x, y));
            if (name == "copysign")
                return Value::f64(std::copysign(x, y));
            if (name == "nextafter")
                return Value::f64(std::nextafter(x, y));
        }
        if (numericArgs(3) && name == "fma")
            return Value::f64(std::fma(numericArgument(0), numericArgument(1), numericArgument(2)));
        if (auto result = stringOperation(name, args))
            return std::move(*result);
        if ((name == "len" || name == "string.len") && args.size() == 1) {
            if (args[0].kind == Value::Kind::Str)
                return Value::i64(static_cast<std::int64_t>(args[0].s.size()));
            if (args[0].kind == Value::Kind::Array)
                return Value::i64(static_cast<std::int64_t>(args[0].items->size()));
            if (args[0].kind == Value::Kind::Slice)
                return Value::i64(static_cast<std::int64_t>(args[0].count));
        }
        if (name == "string.chars" && args.size() == 1 && args[0].kind == Value::Kind::Str) {
            std::size_t n = 0;
            for (unsigned char c : args[0].s)
                if ((c & 0xC0) != 0x80)
                    ++n;
            return Value::i64(static_cast<std::int64_t>(n));
        }
        if (name == "string.byte_at" && args.size() == 2 && args[0].kind == Value::Kind::Str) {
            const std::size_t at = static_cast<std::size_t>(args[1].i);
            if (args[1].i < 0 || at >= args[0].s.size())
                return Value::i64(-1);
            return Value::i64(static_cast<unsigned char>(args[0].s[at]));
        }
        if (name == "string.slice" && args.size() == 3 && args[0].kind == Value::Kind::Str) {
            const std::size_t begin = static_cast<std::size_t>(args[1].i);
            const std::size_t end = static_cast<std::size_t>(args[2].i);
            if (args[1].i < 0 || args[2].i < 0 || begin > end || end > args[0].s.size())
                return Value::str("");
            return Value::str(args[0].s.substr(begin, end - begin));
        }

        auto native = natives_.find(name);
        if (native != natives_.end())
            return native->second(args);

        auto found = funcs_.find(name);
        if (found == funcs_.end())
            fail("NX5000", "unknown function: " + name, {});
        Function* f = found->second;
        if (f->params.size() != args.size())
            fail("NX5000", "wrong argument count for " + name, f->span);

        frames_.emplace_back();
        for (std::size_t i = 0; i < args.size(); ++i)
            frames_.back()[f->params[i].name] = std::make_shared<Value>(copy_value(args[i]));
        const bool outerReturn = returned_;
        const Value outerValue = return_;
        returned_ = false;
        try {
            execBlock(f->body.get());
        } catch (...) {
            runDefers();
            frames_.pop_back();
            throw;
        }
        runDefers();
        const Value result = returned_ ? return_ : Value::void_();
        returned_ = outerReturn;
        return_ = outerValue;
        frames_.pop_back();
        return result;
    }

    namespace {
        struct StudioDebug {
            const char* target = std::getenv("NPP_STUDIO_DEBUG_FILE");
            std::set<std::size_t> points;
            bool step = true;

            StudioDebug() {
                if (const auto* raw = std::getenv("NPP_STUDIO_LINES")) {
                    std::istringstream input(raw);
                    std::size_t n;
                    while (input >> n)
                        points.insert(n);
                }
            }

            void before(const SourceSpan& span, const Env& locals) {
                if (!target || !span.valid || (!step && !points.count(span.start.line)))
                    return;
                if (!span.sourcePath.empty() && span.sourcePath != target)
                    return;
                std::cerr << "\n@NPP_STOP " << span.start.line << '\n';
                for (auto& [name, value] : locals) {
                    if (!value)
                        continue;
                    std::cerr << "@NPP_VAR " << name << " = ";
                    switch (value->kind) {
                    case Value::Kind::I64:
                        std::cerr << value->i;
                        break;
                    case Value::Kind::F64:
                        std::cerr << value->f;
                        break;
                    case Value::Kind::Bool:
                        std::cerr << (value->b ? "true" : "false");
                        break;
                    case Value::Kind::Str:
                        for (unsigned char ch : value->s.substr(0, 256))
                            std::cerr << (ch < 32 ? ' ' : static_cast<char>(ch));
                        break;
                    default:
                        std::cerr << "<complex>";
                        break;
                    }
                    std::cerr << '\n';
                }
                std::cerr << "@NPP_READY" << std::endl;
                std::string action;
                if (!std::getline(std::cin, action) || (action != "step" && action != "continue"))
                    throw std::runtime_error("Debug session stopped");
                step = action == "step";
            }
        };
    } // namespace

    void Interp::exec(Stmt* s) {
        if (!s || returned_)
            return;
        static thread_local StudioDebug debugger;
        if (debugger.target && !frames_.empty())
            debugger.before(s->span, frames_.back());
        if (budget_ && ++steps_ > budget_)
            fail("NX5004", "instruction budget exceeded", s->span);
        if (auto* l = dynamic_cast<LetStmt*>(s)) {
            frames_.back()[l->name] = std::make_shared<Value>(copy_value(eval(l->init.get())));
            return;
        }
        if (auto* a = dynamic_cast<AssignStmt*>(s)) {
            lookup(a->name) = eval(a->value.get());
            return;
        }
        if (auto* x = dynamic_cast<ExprStmt*>(s)) {
            (void)eval(x->expr.get());
            return;
        }
        if (auto* d = dynamic_cast<DeferStmt*>(s)) {
            defers_.emplace_back(d->call.get(), frames_.back());
            return;
        }
        if (auto* m = dynamic_cast<MemberAssignStmt*>(s)) {
            Value obj = eval(m->object.get());
            Value val = eval(m->value.get());
            if (obj.kind != Value::Kind::Struct || !obj.items)
                fail("NX5000", "member assignment needs a struct", m->span);
            const StructDecl* decl = nullptr;
            for (const auto& st : prog_.structs)
                if (st.name == obj.name)
                    decl = &st;
            if (!decl)
                fail("NX5000", "unknown struct: " + obj.name, m->span);
            for (std::size_t i = 0; i < decl->fields.size(); ++i)
                if (decl->fields[i].name == m->member) {
                    Value stored = val;
                    if (m->op != TokenKind::Equal)
                        stored = binop(m->op, (*obj.items)[i], val, m->span);
                    (*obj.items)[i] = stored;
                    return;
                }
            fail("NX5000", "unknown field: " + m->member, m->span);
        }
        if (auto* ix = dynamic_cast<IndexAssignStmt*>(s)) {
            Value obj = eval(ix->object.get());
            Value idx = eval(ix->index.get());
            Value val = eval(ix->value.get());
            if (obj.kind != Value::Kind::Array && obj.kind != Value::Kind::Slice)
                fail("NX5000", "index assignment needs an array or slice", ix->span);
            const std::size_t at = static_cast<std::size_t>(idx.i);
            const std::size_t size = obj.kind == Value::Kind::Slice ? obj.count : obj.items->size();
            const std::size_t base = obj.kind == Value::Kind::Slice ? obj.offset : 0;
            if (idx.i < 0 || at >= size)
                fail("NX5002", "index out of bounds", ix->span);
            Value stored = val;
            if (ix->op != TokenKind::Equal)
                stored = binop(ix->op, (*obj.items)[base + at], val, ix->span);
            (*obj.items)[base + at] = stored;
            return;
        }
        if (auto* d = dynamic_cast<DerefAssignStmt*>(s)) {
            Value target = eval(d->target.get());
            Value val = eval(d->value.get());
            if (target.kind != Value::Kind::Ptr || !target.ref)
                fail("NX5000", "pointer assignment needs a pointer", d->span);
            Value stored = val;
            if (d->op != TokenKind::Equal)
                stored = binop(d->op, *target.ref, val, d->span);
            *target.ref = stored;
            return;
        }
        if (auto* r = dynamic_cast<ReturnStmt*>(s)) {
            return_ = eval(r->expr.get());
            returned_ = true;
            return;
        }
        if (auto* branch = dynamic_cast<IfStmt*>(s)) {
            if (truthy(eval(branch->cond.get())))
                execBlock(branch->thenBlock.get());
            else if (branch->elseBlock)
                execBlock(branch->elseBlock.get());
            return;
        }
        if (dynamic_cast<BreakStmt*>(s)) {
            breaking_ = true;
            return;
        }
        if (dynamic_cast<ContinueStmt*>(s)) {
            continuing_ = true;
            return;
        }
        if (auto* loop = dynamic_cast<WhileStmt*>(s)) {
            while (!returned_ && truthy(eval(loop->cond.get()))) {
                execBlock(loop->body.get());
                if (breaking_) {
                    breaking_ = false;
                    break;
                }
                if (continuing_)
                    continuing_ = false;
            }
            return;
        }
        if (auto* loop = dynamic_cast<ForStmt*>(s)) {
            if (loop->rangeEnd) {
                const std::int64_t from = eval(loop->start.get()).i;
                const std::int64_t to = eval(loop->rangeEnd.get()).i;
                for (std::int64_t v = from; v < to && !returned_; ++v) {
                    frames_.back()[loop->name] = std::make_shared<Value>(Value::i64(v));
                    execBlock(loop->body.get());
                    if (breaking_) {
                        breaking_ = false;
                        break;
                    }
                    if (continuing_)
                        continuing_ = false;
                }
                return;
            }
            Value items = eval(loop->collection.get());
            if (items.kind != Value::Kind::Array && items.kind != Value::Kind::Slice &&
                items.kind != Value::Kind::Str)
                fail("NX5000", "for-in needs an array, slice, or string", loop->span);
            std::size_t size = 0;
            if (items.kind == Value::Kind::Slice)
                size = items.count;
            else if (items.kind == Value::Kind::Array)
                size = items.items->size();
            else
                size = utf8_count(items.s);
            const std::size_t base = items.kind == Value::Kind::Slice ? items.offset : 0;
            for (std::size_t i = 0; i < size && !returned_; ++i) {
                std::shared_ptr<Value> current;
                if (items.kind == Value::Kind::Str)
                    current = std::make_shared<Value>(Value::i64(utf8_at(items.s, i)));
                else
                    current = std::make_shared<Value>((*items.items)[base + i]);
                frames_.back()[loop->name] = std::move(current);
                execBlock(loop->body.get());
                if (breaking_) {
                    breaking_ = false;
                    break;
                }
                if (continuing_)
                    continuing_ = false;
            }
            return;
        }
        if (auto* match = dynamic_cast<MatchStmt*>(s)) {
            Value subject = eval(match->value.get());
            for (auto& arm : match->arms) {
                bool hit = false;
                if (arm.wildcard || (!arm.pattern && !arm.binding.empty())) {
                    hit = true;
                    if (!arm.binding.empty())
                        frames_.back()[arm.binding] = std::make_shared<Value>(subject);
                } else if (auto* ev = dynamic_cast<EnumVariantExpr*>(arm.pattern.get())) {
                    hit = subject.kind == Value::Kind::Enum && subject.name == ev->enumName &&
                          subject.s == ev->variant;
                } else if (arm.pattern) {
                    if (arm.rangeEnd) {
                        // Inclusive integer range `lo..hi`, matching the LLVM
                        // backend. The interpreter keeps every integer in an
                        // i64 slot, so the comparison is signed — the same
                        // model the interpreter uses for `<`/`>` everywhere.
                        const Value lo = eval(arm.pattern.get());
                        const Value hi = eval(arm.rangeEnd.get());
                        hit = subject.kind == Value::Kind::I64 && lo.kind == Value::Kind::I64 &&
                              hi.kind == Value::Kind::I64 && subject.i >= lo.i && subject.i <= hi.i;
                    } else {
                        hit = valuesEqual(subject, eval(arm.pattern.get()));
                    }
                }
                if (!hit)
                    continue;
                if (!arm.binding.empty() && subject.payload)
                    frames_.back()[arm.binding] = std::make_shared<Value>(*subject.payload);
                if (arm.guard && !truthy(eval(arm.guard.get())))
                    continue;
                execBlock(arm.body.get());
                return;
            }
            fail("NX5000", "no match arm", match->span);
        }
        if (dynamic_cast<Block*>(s)) {
            execBlock(static_cast<Block*>(s));
            return;
        }
        fail("NX5000", "unsupported statement", s->span);
    }

    void Interp::execBlock(Block* b) {
        if (!b)
            return;
        for (auto& s : b->statements) {
            exec(s.get());
            if (returned_ || breaking_ || continuing_)
                return;
        }
    }

    void Interp::runDefers() {
        while (!defers_.empty()) {
            auto [expr, frame] = defers_.back();
            defers_.pop_back();
            frames_.push_back(std::move(frame));
            (void)eval(expr);
            frames_.pop_back();
        }
    }

    Value Interp::call_named(const std::string& name, std::vector<Value>& args) {
        return call(name, args);
    }

    void Interp::set_budget(std::size_t budget) {
        budget_ = budget;
        steps_ = 0;
    }

    std::size_t Interp::steps() const {
        return steps_;
    }

    void Interp::register_native(const std::string& name, NativeFn fn) {
        natives_[name] = std::move(fn);
    }

    Env Interp::globals() const {
        return frames_.empty() ? Env{} : frames_.front();
    }

    void Interp::restore(const Env& saved) {
        if (!frames_.empty())
            frames_.front() = saved;
    }

    Value Interp::run() {
        std::vector<Value> none;
        return call("main", none);
    }

} // namespace npp::interp
