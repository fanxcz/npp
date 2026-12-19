#include "interp/integer_ops.hpp"
#include "../runtime/math/cube_root.hpp"
#include "vm/vm.hpp"
#include "interp/string_ops.hpp"
#include "jit/jit.hpp"

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace npp::vm {
    namespace {

        using interp::Value;

        bool vmMathBuiltin(const std::string& name, const std::vector<Value>& args, Value& result) {
            const auto isNumber = [](const Value& value) {
                return value.kind == Value::Kind::I64 || value.kind == Value::Kind::F64;
            };
            const auto number = [](const Value& value) {
                return value.kind == Value::Kind::F64 ? value.f : static_cast<double>(value.i);
            };
            if (args.size() == 1 && isNumber(args[0])) {
                const double x = number(args[0]);
                if (name == "sqrt")
                    result = Value::f64(std::sqrt(x));
                else if (name == "abs")
                    result = Value::f64(std::fabs(x));
                else if (name == "cbrt")
                    result = Value::f64(npp_math::cubeRoot(x));
                else if (name == "sin")
                    result = Value::f64(std::sin(x));
                else if (name == "cos")
                    result = Value::f64(std::cos(x));
                else if (name == "tan")
                    result = Value::f64(std::tan(x));
                else if (name == "asin")
                    result = Value::f64(std::asin(x));
                else if (name == "acos")
                    result = Value::f64(std::acos(x));
                else if (name == "atan")
                    result = Value::f64(std::atan(x));
                else if (name == "sinh")
                    result = Value::f64(std::sinh(x));
                else if (name == "cosh")
                    result = Value::f64(std::cosh(x));
                else if (name == "tanh")
                    result = Value::f64(std::tanh(x));
                else if (name == "asinh")
                    result = Value::f64(std::asinh(x));
                else if (name == "acosh")
                    result = Value::f64(std::acosh(x));
                else if (name == "atanh")
                    result = Value::f64(std::atanh(x));
                else if (name == "exp")
                    result = Value::f64(std::exp(x));
                else if (name == "exp2")
                    result = Value::f64(std::exp2(x));
                else if (name == "log" || name == "ln")
                    result = Value::f64(std::log(x));
                else if (name == "log2")
                    result = Value::f64(std::log2(x));
                else if (name == "log10")
                    result = Value::f64(std::log10(x));
                else if (name == "floor")
                    result = Value::f64(std::floor(x));
                else if (name == "ceil")
                    result = Value::f64(std::ceil(x));
                else if (name == "trunc")
                    result = Value::f64(std::trunc(x));
                else if (name == "round")
                    result = Value::f64(std::round(x));
                else if (name == "erf")
                    result = Value::f64(std::erf(x));
                else if (name == "erfc")
                    result = Value::f64(std::erfc(x));
                else if (name == "tgamma")
                    result = Value::f64(std::tgamma(x));
                else if (name == "lgamma")
                    result = Value::f64(std::lgamma(x));
                else if (name == "square")
                    result = Value::f64(x * x);
                else if (name == "cube")
                    result = Value::f64(x * x * x);
                else if (name == "is_nan")
                    result = Value::boolean(std::isnan(x));
                else if (name == "is_finite")
                    result = Value::boolean(std::isfinite(x));
                else if (name == "is_infinite")
                    result = Value::boolean(std::isinf(x));
                else if (name == "signbit")
                    result = Value::boolean(std::signbit(x));
                else
                    return false;
                return true;
            }
            if (args.size() == 2 && isNumber(args[0]) && isNumber(args[1])) {
                const double x = number(args[0]);
                const double y = number(args[1]);
                if (name == "pow")
                    result = Value::f64(std::pow(x, y));
                else if (name == "atan2")
                    result = Value::f64(std::atan2(x, y));
                else if (name == "hypot")
                    result = Value::f64(std::hypot(x, y));
                else if (name == "fmod")
                    result = Value::f64(std::fmod(x, y));
                else if (name == "remainder")
                    result = Value::f64(std::remainder(x, y));
                else if (name == "copysign")
                    result = Value::f64(std::copysign(x, y));
                else if (name == "nextafter")
                    result = Value::f64(std::nextafter(x, y));
                else
                    return false;
                return true;
            }
            if (args.size() == 3 && name == "fma" && isNumber(args[0]) && isNumber(args[1]) &&
                isNumber(args[2])) {
                result = Value::f64(std::fma(number(args[0]), number(args[1]), number(args[2])));
                return true;
            }
            return false;
        }

        jit::BinaryOp jitBinaryOp(TokenKind op) {
            switch (op) {
            case TokenKind::Plus:
                return jit::BinaryOp::Add;
            case TokenKind::Minus:
                return jit::BinaryOp::Sub;
            case TokenKind::Star:
                return jit::BinaryOp::Mul;
            case TokenKind::Slash:
                return jit::BinaryOp::Div;
            case TokenKind::EqualEqual:
                return jit::BinaryOp::Eq;
            case TokenKind::Less:
                return jit::BinaryOp::Lt;
            default:
                return jit::BinaryOp::None;
            }
        }

        std::string forScratchName(const ForStmt* loop, const char* part) {
            std::string name = "__npp_for_";
            name += std::to_string(reinterpret_cast<std::uintptr_t>(loop));
            name += "_";
            name += part;
            return name;
        }

        std::size_t utf8Width(unsigned char lead) {
            if (lead < 0x80)
                return 1;
            if ((lead & 0xE0) == 0xC0)
                return 2;
            if ((lead & 0xF0) == 0xE0)
                return 3;
            return 4;
        }

        void collect_locals(Block* b, std::set<std::string>& names) {
            if (!b)
                return;
            for (auto& s : b->statements) {
                if (auto* l = dynamic_cast<LetStmt*>(s.get()))
                    names.insert(l->name);
                else if (auto* br = dynamic_cast<IfStmt*>(s.get())) {
                    collect_locals(br->thenBlock.get(), names);
                    collect_locals(br->elseBlock.get(), names);
                } else if (auto* loop = dynamic_cast<WhileStmt*>(s.get()))
                    collect_locals(loop->body.get(), names);
                else if (auto* loop = dynamic_cast<ForStmt*>(s.get())) {
                    names.insert(loop->name);
                    names.insert(forScratchName(loop, "index"));
                    names.insert(forScratchName(loop, loop->rangeEnd ? "end" : "collection"));
                    collect_locals(loop->body.get(), names);
                } else if (auto* match = dynamic_cast<MatchStmt*>(s.get())) {
                    for (auto& arm : match->arms) {
                        if (!arm.binding.empty())
                            names.insert(arm.binding);
                        collect_locals(arm.body.get(), names);
                    }
                } else if (auto* nested = dynamic_cast<Block*>(s.get()))
                    collect_locals(nested, names);
            }
        }

        struct Compiler {
            Bytecode out;
            ::npp::Program* ast = nullptr;
            std::vector<std::unordered_map<std::string, std::uint32_t>> slots;
            // Parallel to slots.back(): which locals hold string values. The
            // compiler needs this to emit AddS for `name + str_i64(value)` and
            // similar expressions instead of treating them as integer addition.
            std::vector<std::vector<std::uint8_t>> stringSlots;
            std::vector<std::vector<Ins>> deferredCalls;
            struct LoopContext {
                std::uint32_t continueTarget = 0;
                std::vector<std::uint32_t> breaks;
                std::vector<std::uint32_t> continues;
            };
            std::vector<LoopContext> loopStack;

            std::uint32_t field_index(const std::string& type, const std::string& field) {
                for (const auto& decl : ast->structs)
                    if (decl.name == type)
                        for (std::uint32_t i = 0; i < decl.fields.size(); ++i)
                            if (decl.fields[i].name == field)
                                return i;
                throw std::runtime_error("VM: unknown field " + type + "." + field);
            }

            std::uint32_t here() const {
                return static_cast<std::uint32_t>(out.code.size());
            }
            void emit(Ins ins) {
                out.code.push_back(std::move(ins));
            }
            void emit_op(Op op) {
                Ins i;
                i.op = op;
                emit(i);
            }
            void patch(std::uint32_t at, std::uint32_t target) {
                out.code[at].arg = target;
            }
            std::uint32_t slot(const std::string& name) {
                auto& map = slots.back();
                auto found = map.find(name);
                if (found == map.end())
                    throw std::runtime_error("VM: unknown local " + name);
                return found->second;
            }

            bool exprIsString(Expr* e) {
                if (!e)
                    return false;
                if (dynamic_cast<StringExpr*>(e))
                    return true;
                if (auto* v = dynamic_cast<VarExpr*>(e)) {
                    auto found = slots.back().find(v->name);
                    if (found != slots.back().end())
                        return stringSlots.back()[found->second] != 0;
                    return false;
                }
                if (auto* c = dynamic_cast<CallExpr*>(e)) {
                    const std::string& name = c->callee;
                    if (name == "str_i64" || name == "str_f64" || name == "str_bool" ||
                        name.rfind("string.", 0) == 0)
                        return true;
                    if (ast)
                        for (auto& f : ast->functions)
                            if (f.name == name && f.ret.kind == TypeKind::String)
                                return true;
                }
                return false;
            }

            void collectStringSlots(Block* b,
                                    const std::unordered_map<std::string, std::uint32_t>& map,
                                    std::vector<std::uint8_t>& flags) {
                if (!b)
                    return;
                for (auto& s : b->statements) {
                    if (auto* l = dynamic_cast<LetStmt*>(s.get())) {
                        auto found = map.find(l->name);
                        const bool stringInit =
                            dynamic_cast<StringExpr*>(l->init.get()) ||
                            (l->init && dynamic_cast<CallExpr*>(l->init.get()) &&
                             (dynamic_cast<CallExpr*>(l->init.get())->callee == "str_i64" ||
                              dynamic_cast<CallExpr*>(l->init.get())->callee == "str_f64" ||
                              dynamic_cast<CallExpr*>(l->init.get())->callee == "str_bool"));
                        if (found != map.end() && (l->type.kind == TypeKind::String || stringInit))
                            flags[found->second] = 1;
                    } else if (auto* i = dynamic_cast<IfStmt*>(s.get())) {
                        collectStringSlots(i->thenBlock.get(), map, flags);
                        collectStringSlots(i->elseBlock.get(), map, flags);
                    } else if (auto* loop = dynamic_cast<WhileStmt*>(s.get())) {
                        collectStringSlots(loop->body.get(), map, flags);
                    } else if (auto* forLoop = dynamic_cast<ForStmt*>(s.get())) {
                        collectStringSlots(forLoop->body.get(), map, flags);
                    } else if (auto* match = dynamic_cast<MatchStmt*>(s.get())) {
                        for (auto& arm : match->arms)
                            collectStringSlots(arm.body.get(), map, flags);
                    } else if (dynamic_cast<Block*>(s.get())) {
                        collectStringSlots(static_cast<Block*>(s.get()), map, flags);
                    }
                }
            }

            void expr(Expr* e) {
                if (!e)
                    return;
                if (auto* v = dynamic_cast<IntExpr*>(e)) {
                    Ins i;
                    i.op = Op::PushI;
                    i.i = v->negative ? -static_cast<std::int64_t>(v->value)
                                      : static_cast<std::int64_t>(v->value);
                    emit(i);
                    return;
                }
                if (auto* v = dynamic_cast<FloatExpr*>(e)) {
                    Ins i;
                    i.op = Op::PushF;
                    i.f = v->value;
                    emit(i);
                    return;
                }
                if (auto* v = dynamic_cast<BoolExpr*>(e)) {
                    Ins i;
                    i.op = Op::PushB;
                    i.i = v->value ? 1 : 0;
                    emit(i);
                    return;
                }
                if (auto* v = dynamic_cast<StringExpr*>(e)) {
                    Ins i;
                    i.op = Op::PushS;
                    i.s = v->value;
                    emit(i);
                    return;
                }
                if (auto* v = dynamic_cast<VarExpr*>(e)) {
                    Ins i;
                    i.op = Op::Load;
                    i.arg = slot(v->name);
                    emit(i);
                    return;
                }
                if (auto* u = dynamic_cast<UnaryExpr*>(e)) {
                    if (u->op == TokenKind::Ampersand) {
                        if (auto* var = dynamic_cast<VarExpr*>(u->rhs.get())) {
                            Ins i;
                            i.op = Op::Addr;
                            i.arg = slot(var->name);
                            emit(i);
                            return;
                        }
                        throw std::runtime_error("VM: address-of needs a variable");
                    }
                    if (u->op == TokenKind::Star) {
                        expr(u->rhs.get());
                        emit_op(Op::Deref);
                        return;
                    }
                    if (u->op == TokenKind::Bang) {
                        expr(u->rhs.get());
                        emit_op(Op::Not);
                        return;
                    }
                    if (u->op == TokenKind::Minus) {
                        expr(u->rhs.get());
                        emit_op(Op::Negate);
                        return;
                    }
                    if (u->op == TokenKind::KwMut) {
                        // mut[]T shares the slice runtime representation;
                        // borrow rules were enforced during semantic analysis.
                        expr(u->rhs.get());
                        return;
                    }
                    throw std::runtime_error("VM: unsupported unary operator");
                }
                if (auto* b = dynamic_cast<BinaryExpr*>(e)) {
                    if (b->op == TokenKind::AndAnd) {
                        expr(b->lhs.get());
                        Ins skip;
                        skip.op = Op::Jz;
                        emit(skip);
                        const std::uint32_t skipRight = here() - 1;
                        expr(b->rhs.get());
                        Ins done;
                        done.op = Op::Jmp;
                        emit(done);
                        const std::uint32_t jumpEnd = here() - 1;
                        patch(skipRight, here());
                        Ins value;
                        value.op = Op::PushB;
                        value.i = 0;
                        emit(value);
                        patch(jumpEnd, here());
                        return;
                    }
                    if (b->op == TokenKind::OrOr) {
                        expr(b->lhs.get());
                        Ins evaluateRight;
                        evaluateRight.op = Op::Jz;
                        emit(evaluateRight);
                        const std::uint32_t evaluateRightAt = here() - 1;
                        Ins value;
                        value.op = Op::PushB;
                        value.i = 1;
                        emit(value);
                        Ins done;
                        done.op = Op::Jmp;
                        emit(done);
                        const std::uint32_t jumpEnd = here() - 1;
                        patch(evaluateRightAt, here());
                        expr(b->rhs.get());
                        patch(jumpEnd, here());
                        return;
                    }
                    expr(b->lhs.get());
                    expr(b->rhs.get());
                    if (isIntegerType(b->operandKind) && b->operandKind != TypeKind::I64 &&
                        b->op != TokenKind::Power) {
                        emit_op(Op::TypedInteger);
                        out.code.back().arg = static_cast<std::uint32_t>(b->operandKind);
                        out.code.back().i = static_cast<std::int64_t>(b->op);
                        return;
                    }
                    const bool text = exprIsString(b->lhs.get()) || exprIsString(b->rhs.get());
                    switch (b->op) {
                    case TokenKind::Plus:
                        emit_op(text ? Op::AddS : Op::Numeric);
                        if (!text)
                            out.code.back().i = static_cast<std::int64_t>(TokenKind::Plus);
                        return;
                    case TokenKind::Minus:
                    case TokenKind::Star:
                    case TokenKind::Slash:
                    case TokenKind::Power: {
                        emit_op(Op::Numeric);
                        out.code.back().i = static_cast<std::int64_t>(b->op);
                        return;
                    }
                    case TokenKind::Percent:
                        emit_op(Op::ModI);
                        return;
                    case TokenKind::Ampersand:
                        emit_op(Op::BitAnd);
                        return;
                    case TokenKind::Pipe:
                        emit_op(Op::BitOr);
                        return;
                    case TokenKind::Caret:
                        emit_op(Op::BitXor);
                        return;
                    case TokenKind::ShiftLeft:
                        emit_op(Op::ShiftLeft);
                        return;
                    case TokenKind::ShiftRight:
                        emit_op(Op::ShiftRight);
                        return;
                    case TokenKind::EqualEqual:
                    case TokenKind::BangEqual:
                    case TokenKind::Less:
                    case TokenKind::LessEqual:
                    case TokenKind::Greater:
                    case TokenKind::GreaterEqual: {
                        Ins compare;
                        compare.op = Op::Compare;
                        compare.i = static_cast<std::int64_t>(b->op);
                        emit(compare);
                        return;
                    }
                    default:
                        throw std::runtime_error("VM: unsupported binary operator");
                    }
                }
                if (auto* a = dynamic_cast<ArrayExpr*>(e)) {
                    for (auto& item : a->elements)
                        expr(item.get());
                    Ins make;
                    make.op = Op::MakeArray;
                    make.arg = static_cast<std::uint32_t>(a->elements.size());
                    emit(make);
                    return;
                }
                if (auto* sl = dynamic_cast<SliceExpr*>(e)) {
                    expr(sl->object.get());
                    expr(sl->start.get());
                    expr(sl->end.get());
                    emit_op(Op::Slice);
                    return;
                }
                if (auto* ix = dynamic_cast<IndexExpr*>(e)) {
                    expr(ix->object.get());
                    expr(ix->index.get());
                    emit_op(Op::Index);
                    return;
                }
                if (auto* si = dynamic_cast<StructInitExpr*>(e)) {
                    for (auto& field : si->fields)
                        expr(field.second.get());
                    Ins make;
                    make.op = Op::MakeStruct;
                    make.s = si->typeName;
                    make.arg = static_cast<std::uint32_t>(si->fields.size());
                    emit(make);
                    return;
                }
                if (auto* me = dynamic_cast<MemberExpr*>(e)) {
                    expr(me->object.get());
                    Ins i;
                    i.op = Op::Member;
                    i.s = me->member;
                    emit(i);
                    return;
                }
                if (auto* ev = dynamic_cast<EnumVariantExpr*>(e)) {
                    if (ev->payload)
                        expr(ev->payload.get());
                    Ins i;
                    i.op = Op::MakeEnum;
                    i.s = ev->enumName + "::" + ev->variant;
                    i.arg = ev->payload ? 1 : 0;
                    emit(i);
                    return;
                }

                if (auto* c = dynamic_cast<CallExpr*>(e)) {
                    if (c->callee == "print" && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::Print);
                        return;
                    }
                    if (c->callee == "str_i64" && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::StrI64);
                        return;
                    }
                    if (c->callee == "str_bool" && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::StrBool);
                        return;
                    }
                    if (c->callee == "str_f64" && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::StrF64);
                        return;
                    }
                    if ((c->callee == "len" || c->callee == "string.len") && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::LenStr);
                        return;
                    }
                    if (c->callee == "string.chars" && c->args.size() == 1) {
                        expr(c->args[0].get());
                        emit_op(Op::CharsStr);
                        return;
                    }
                    if (c->callee == "string.slice" && c->args.size() == 3) {
                        for (auto& a : c->args)
                            expr(a.get());
                        emit_op(Op::SliceStr);
                        return;
                    }
                    if (c->callee == "string.byte_at" && c->args.size() == 2) {
                        for (auto& a : c->args)
                            expr(a.get());
                        emit_op(Op::ByteAt);
                        return;
                    }
                    for (auto& a : c->args)
                        expr(a.get());
                    Ins call;
                    call.op = Op::Call;
                    call.s = c->callee;
                    call.arg = static_cast<std::uint32_t>(c->args.size());
                    emit(call);
                    return;
                }
                throw std::runtime_error("VM: unsupported expression");
            }

            void stmt(Stmt* s) {
                if (!s)
                    return;
                if (auto* l = dynamic_cast<LetStmt*>(s)) {
                    expr(l->init.get());
                    Ins store;
                    store.op = Op::Store;
                    store.arg = slot(l->name);
                    emit(store);
                    return;
                }
                if (auto* a = dynamic_cast<AssignStmt*>(s)) {
                    expr(a->value.get());
                    Ins store;
                    store.op = Op::Store;
                    store.arg = slot(a->name);
                    emit(store);
                    return;
                }
                if (auto* m = dynamic_cast<MemberAssignStmt*>(s)) {
                    expr(m->object.get());
                    expr(m->value.get());
                    Ins i;
                    i.op = Op::MemberStore;
                    i.s = m->member;
                    i.i = static_cast<std::int64_t>(m->op);
                    emit(i);
                    return;
                }
                if (auto* ix = dynamic_cast<IndexAssignStmt*>(s)) {
                    expr(ix->object.get());
                    expr(ix->index.get());
                    expr(ix->value.get());
                    Ins i;
                    i.op = Op::IndexStore;
                    i.i = static_cast<std::int64_t>(ix->op);
                    emit(i);
                    return;
                }
                if (auto* d = dynamic_cast<DerefAssignStmt*>(s)) {
                    expr(d->target.get());
                    expr(d->value.get());
                    Ins i;
                    i.op = Op::DerefStore;
                    i.i = static_cast<std::int64_t>(d->op);
                    emit(i);
                    return;
                }
                if (auto* d = dynamic_cast<DeferStmt*>(s)) {
                    if (auto* c = dynamic_cast<CallExpr*>(d->call.get())) {
                        std::vector<Ins> body = std::move(out.code);
                        out.code.clear();
                        for (auto& a : c->args)
                            expr(a.get());
                        Ins call;
                        call.op = Op::Call;
                        call.s = c->callee;
                        call.arg = static_cast<std::uint32_t>(c->args.size());
                        emit(call);
                        out.code.push_back(Ins{Op::Pop});
                        deferredCalls.push_back(std::move(out.code));
                        out.code = std::move(body);
                        return;
                    }
                    throw std::runtime_error("VM: defer needs a call");
                }
                if (auto* x = dynamic_cast<ExprStmt*>(s)) {
                    expr(x->expr.get());
                    return;
                }
                if (auto* r = dynamic_cast<ReturnStmt*>(s)) {
                    expr(r->expr.get());
                    emit_op(Op::Ret);
                    return;
                }
                if (auto* branch = dynamic_cast<IfStmt*>(s)) {
                    expr(branch->cond.get());
                    Ins jz;
                    jz.op = Op::Jz;
                    emit(jz);
                    const std::uint32_t jump = here() - 1;
                    block(branch->thenBlock.get());
                    if (branch->elseBlock) {
                        Ins jmp;
                        jmp.op = Op::Jmp;
                        emit(jmp);
                        const std::uint32_t toEnd = here() - 1;
                        patch(jump, here());
                        block(branch->elseBlock.get());
                        patch(toEnd, here());
                    } else {
                        patch(jump, here());
                    }
                    return;
                }
                if (auto* match = dynamic_cast<MatchStmt*>(s)) {
                    std::vector<std::uint32_t> exits;
                    for (auto& arm : match->arms) {
                        std::vector<std::uint32_t> failJumps;
                        expr(match->value.get());
                        emit_op(Op::Dup);
                        auto* wildcardVar = dynamic_cast<VarExpr*>(arm.pattern.get());
                        const bool wildcardName = wildcardVar && wildcardVar->name == "_";
                        if (arm.rangeEnd) {
                            // Inclusive integer range `lo..hi`: two compares
                            // against the duplicated subject value. Each failed
                            // bound jumps to the next arm, like the single Jz
                            // used for literal patterns.
                            expr(arm.pattern.get());
                            Ins ge;
                            ge.op = Op::Compare;
                            ge.i = static_cast<std::int64_t>(TokenKind::GreaterEqual);
                            emit(ge);
                            Ins jzLo;
                            jzLo.op = Op::Jz;
                            emit(jzLo);
                            failJumps.push_back(here() - 1);
                            emit_op(Op::Dup);
                            expr(arm.rangeEnd.get());
                            Ins le;
                            le.op = Op::Compare;
                            le.i = static_cast<std::int64_t>(TokenKind::LessEqual);
                            emit(le);
                            Ins jzHi;
                            jzHi.op = Op::Jz;
                            emit(jzHi);
                            failJumps.push_back(here() - 1);
                        } else if (auto* ev = dynamic_cast<EnumVariantExpr*>(arm.pattern.get())) {
                            Ins tag;
                            tag.op = Op::EnumTag;
                            tag.s = ev->enumName + "::" + ev->variant;
                            emit(tag);
                            Ins jz;
                            jz.op = Op::Jz;
                            emit(jz);
                            failJumps.push_back(here() - 1);
                        } else if (arm.pattern && !wildcardName) {
                            expr(arm.pattern.get());
                            emit_op(dynamic_cast<BoolExpr*>(arm.pattern.get()) ? Op::EqB : Op::EqI);
                            Ins jz;
                            jz.op = Op::Jz;
                            emit(jz);
                            failJumps.push_back(here() - 1);
                        } else {
                            // Wildcard with no pattern: keep the duplicated value
                            // and compare it with itself so the arm always matches.
                            emit_op(Op::Dup);
                            emit_op(Op::EqI);
                            Ins jz;
                            jz.op = Op::Jz;
                            emit(jz);
                            failJumps.push_back(here() - 1);
                        }
                        if (!arm.binding.empty() && arm.binding != "_") {
                            const bool scalarBinding =
                                arm.rangeEnd || dynamic_cast<IntExpr*>(arm.pattern.get()) ||
                                dynamic_cast<BoolExpr*>(arm.pattern.get()) || !arm.pattern;
                            if (scalarBinding)
                                emit_op(Op::Dup);
                            else
                                emit_op(Op::Payload);
                            Ins store;
                            store.op = Op::Store;
                            store.arg = slot(arm.binding);
                            emit(store);
                        }
                        block(arm.body.get());
                        Ins jmp;
                        jmp.op = Op::Jmp;
                        emit(jmp);
                        exits.push_back(here() - 1);
                        for (auto at : failJumps)
                            patch(at, here());
                    }
                    for (auto at : exits)
                        patch(at, here());
                    return;
                }
                if (dynamic_cast<BreakStmt*>(s)) {
                    if (loopStack.empty())
                        throw std::runtime_error("VM: break outside a loop");
                    Ins jump;
                    jump.op = Op::Jmp;
                    emit(jump);
                    loopStack.back().breaks.push_back(here() - 1);
                    return;
                }
                if (dynamic_cast<ContinueStmt*>(s)) {
                    if (loopStack.empty())
                        throw std::runtime_error("VM: continue outside a loop");
                    Ins jump;
                    jump.op = Op::Jmp;
                    emit(jump);
                    loopStack.back().continues.push_back(here() - 1);
                    return;
                }
                if (auto* loop = dynamic_cast<WhileStmt*>(s)) {
                    const std::uint32_t start = here();
                    expr(loop->cond.get());
                    Ins jz;
                    jz.op = Op::Jz;
                    emit(jz);
                    const std::uint32_t exit = here() - 1;
                    loopStack.push_back(LoopContext{start, {}, {}});
                    block(loop->body.get());
                    Ins jmp;
                    jmp.op = Op::Jmp;
                    jmp.arg = start;
                    emit(jmp);
                    const std::uint32_t end = here();
                    patch(exit, end);
                    for (auto at : loopStack.back().breaks)
                        patch(at, end);
                    for (auto at : loopStack.back().continues)
                        patch(at, start);
                    loopStack.pop_back();
                    return;
                }
                if (auto* loop = dynamic_cast<ForStmt*>(s)) {
                    const std::string indexName = forScratchName(loop, "index");
                    const std::string payloadName =
                        forScratchName(loop, loop->rangeEnd ? "end" : "collection");
                    const auto indexSlot = slot(indexName);
                    const auto payloadSlot = slot(payloadName);
                    if (loop->rangeEnd) {
                        expr(loop->start.get());
                        Ins storeIndex;
                        storeIndex.op = Op::Store;
                        storeIndex.arg = indexSlot;
                        emit(storeIndex);
                        expr(loop->rangeEnd.get());
                        Ins storeEnd;
                        storeEnd.op = Op::Store;
                        storeEnd.arg = payloadSlot;
                        emit(storeEnd);
                    } else {
                        Ins zero;
                        zero.op = Op::PushI;
                        emit(zero);
                        Ins storeIndex;
                        storeIndex.op = Op::Store;
                        storeIndex.arg = indexSlot;
                        emit(storeIndex);
                        expr(loop->collection.get());
                        Ins storeCollection;
                        storeCollection.op = Op::Store;
                        storeCollection.arg = payloadSlot;
                        emit(storeCollection);
                    }
                    const std::uint32_t start = here();
                    Ins loadIndex;
                    loadIndex.op = Op::Load;
                    loadIndex.arg = indexSlot;
                    emit(loadIndex);
                    Ins loadBound;
                    loadBound.op = Op::Load;
                    loadBound.arg = payloadSlot;
                    emit(loadBound);
                    if (loop->rangeEnd) {
                        Ins compare;
                        compare.op = Op::Compare;
                        compare.i = static_cast<std::int64_t>(TokenKind::Less);
                        emit(compare);
                    } else {
                        emit_op(Op::IterLen);
                        Ins compare;
                        compare.op = Op::Compare;
                        compare.i = static_cast<std::int64_t>(TokenKind::Less);
                        emit(compare);
                    }
                    Ins exitJump;
                    exitJump.op = Op::Jz;
                    emit(exitJump);
                    const std::uint32_t exit = here() - 1;
                    if (loop->rangeEnd) {
                        Ins current;
                        current.op = Op::Load;
                        current.arg = indexSlot;
                        emit(current);
                    } else {
                        Ins collection;
                        collection.op = Op::Load;
                        collection.arg = payloadSlot;
                        emit(collection);
                        Ins index;
                        index.op = Op::Load;
                        index.arg = indexSlot;
                        emit(index);
                        emit_op(Op::IterAt);
                    }
                    Ins storeValue;
                    storeValue.op = Op::Store;
                    storeValue.arg = slot(loop->name);
                    emit(storeValue);
                    loopStack.push_back(LoopContext{0, {}, {}});
                    block(loop->body.get());
                    const std::uint32_t continueTarget = here();
                    for (auto at : loopStack.back().continues)
                        patch(at, continueTarget);
                    Ins current;
                    current.op = Op::Load;
                    current.arg = indexSlot;
                    emit(current);
                    Ins one;
                    one.op = Op::PushI;
                    one.i = 1;
                    emit(one);
                    Ins add;
                    add.op = Op::Numeric;
                    add.i = static_cast<std::int64_t>(TokenKind::Plus);
                    emit(add);
                    Ins store;
                    store.op = Op::Store;
                    store.arg = indexSlot;
                    emit(store);
                    Ins repeat;
                    repeat.op = Op::Jmp;
                    repeat.arg = start;
                    emit(repeat);
                    const std::uint32_t end = here();
                    patch(exit, end);
                    for (auto at : loopStack.back().breaks)
                        patch(at, end);
                    loopStack.pop_back();
                    return;
                }
                if (dynamic_cast<Block*>(s)) {
                    block(static_cast<Block*>(s));
                    return;
                }
                throw std::runtime_error("VM: unsupported statement");
            }

            void block(Block* b) {
                if (!b)
                    return;
                for (auto& s : b->statements)
                    stmt(s.get());
            }
        };

        struct Frame {
            std::uint32_t pc = 0;
            std::uint32_t ret = 0;
            std::vector<std::shared_ptr<Value>> locals;
        };

        Value copy_value(const Value& v) {
            if (v.kind == Value::Kind::Struct && v.items) {
                std::vector<Value> fields;
                fields.reserve(v.items->size());
                for (const auto& item : *v.items)
                    fields.push_back(copy_value(item));
                return Value::structure(v.name, std::move(fields));
            }
            if (v.kind == Value::Kind::Array && v.items) {
                std::vector<Value> items;
                items.reserve(v.items->size());
                for (const auto& item : *v.items)
                    items.push_back(copy_value(item));
                return Value::array(std::move(items));
            }
            return v;
        }

        std::string fmt_f64(double v) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.15g", v);
            return buf;
        }

        bool truthy(const Value& v) {
            return v.kind == Value::Kind::Bool  ? v.b
                   : v.kind == Value::Kind::I64 ? v.i != 0
                                                : false;
        }

        // Applies a compound-assignment operator (`+=`, `-=`, ...) to the
        // current value `acc` and the right-hand side `rhs`, mirroring the
        // semantics of the corresponding binary-op instructions.
        void applyCompoundOp(TokenKind op, Value& acc, const Value& rhs) {
            if (op == TokenKind::Plus && acc.kind == Value::Kind::Str &&
                rhs.kind == Value::Kind::Str) {
                acc = Value::str(acc.s + rhs.s);
                return;
            }
            if (op == TokenKind::Plus || op == TokenKind::Minus || op == TokenKind::Star ||
                op == TokenKind::Slash) {
                if (acc.kind == Value::Kind::F64 && rhs.kind == Value::Kind::F64) {
                    switch (op) {
                    case TokenKind::Plus:
                        acc.f += rhs.f;
                        return;
                    case TokenKind::Minus:
                        acc.f -= rhs.f;
                        return;
                    case TokenKind::Star:
                        acc.f *= rhs.f;
                        return;
                    case TokenKind::Slash:
                        acc.f /= rhs.f;
                        return;
                    default:
                        break;
                    }
                } else if (acc.kind == Value::Kind::I64 && rhs.kind == Value::Kind::I64) {
                    const auto left = static_cast<std::uint64_t>(acc.i);
                    const auto right = static_cast<std::uint64_t>(rhs.i);
                    switch (op) {
                    case TokenKind::Plus:
                        acc.i = static_cast<std::int64_t>(left + right);
                        return;
                    case TokenKind::Minus:
                        acc.i = static_cast<std::int64_t>(left - right);
                        return;
                    case TokenKind::Star:
                        acc.i = static_cast<std::int64_t>(left * right);
                        return;
                    case TokenKind::Slash:
                        if (rhs.i == 0)
                            throw std::runtime_error("[runtime NX5001] division by zero");
                        if (acc.i == std::numeric_limits<std::int64_t>::min() && rhs.i == -1)
                            throw std::runtime_error("[runtime NX5001] integer division overflow");
                        acc.i /= rhs.i;
                        return;
                    default:
                        break;
                    }
                }
                throw std::runtime_error("VM: numeric operation received non-numeric values");
            }
            if (acc.kind != Value::Kind::I64 || rhs.kind != Value::Kind::I64)
                throw std::runtime_error("VM: compound assignment needs integer operands");
            const auto lhs = static_cast<std::uint64_t>(acc.i);
            const auto r = static_cast<std::uint64_t>(rhs.i);
            const auto shift = static_cast<unsigned>(r & 63U);
            switch (op) {
            case TokenKind::Percent:
                if (rhs.i == 0)
                    throw std::runtime_error("[runtime NX5001] division by zero");
                if (acc.i == std::numeric_limits<std::int64_t>::min() && rhs.i == -1)
                    throw std::runtime_error("[runtime NX5001] integer remainder overflow");
                acc.i %= rhs.i;
                break;
            case TokenKind::Ampersand:
                acc.i = static_cast<std::int64_t>(lhs & r);
                break;
            case TokenKind::Pipe:
                acc.i = static_cast<std::int64_t>(lhs | r);
                break;
            case TokenKind::Caret:
                acc.i = static_cast<std::int64_t>(lhs ^ r);
                break;
            case TokenKind::ShiftLeft:
                acc.i = static_cast<std::int64_t>(lhs << shift);
                break;
            case TokenKind::ShiftRight:
                acc.i = acc.i >> shift;
                break;
            default:
                throw std::runtime_error("VM: invalid compound assignment operator");
            }
        }

    } // namespace

    Bytecode compile(::npp::Program& program) {
        Compiler c;
        c.ast = &program;
        for (const auto& s : program.structs) {
            std::vector<std::string> fields;
            for (const auto& f : s.fields)
                fields.push_back(f.name);
            c.out.structs.emplace_back(s.name, std::move(fields));
        }
        for (auto& f : program.functions) {
            const std::uint32_t entry = c.here();
            std::set<std::string> names;
            for (auto& p : f.params)
                names.insert(p.name);
            collect_locals(f.body.get(), names);

            std::unordered_map<std::string, std::uint32_t> map;
            // Parameters must occupy slots 0..arity-1 in declaration order:
            // the call path copies arguments into those positions.
            std::uint32_t idx = 0;
            for (auto& p : f.params)
                map[p.name] = idx++;
            for (auto& name : names)
                if (!map.contains(name))
                    map[name] = idx++;
            std::vector<std::uint8_t> flags(map.size(), 0);
            for (auto& p : f.params) {
                auto found = map.find(p.name);
                if (found != map.end() && p.type.kind == TypeKind::String)
                    flags[found->second] = 1;
            }
            c.collectStringSlots(f.body.get(), map, flags);
            c.slots.push_back(std::move(map));
            c.stringSlots.push_back(std::move(flags));
            c.deferredCalls.clear();
            c.block(f.body.get());
            for (auto it = c.deferredCalls.rbegin(); it != c.deferredCalls.rend(); ++it)
                for (const auto& ins : *it)
                    c.emit(ins);
            c.emit_op(Op::Ret);
            c.slots.pop_back();
            c.stringSlots.pop_back();

            jit::BinaryOp jitBinary = jit::BinaryOp::None;
            if (f.params.size() == 2 && f.body && f.body->statements.size() == 1) {
                if (auto* ret = dynamic_cast<ReturnStmt*>(f.body->statements[0].get())) {
                    if (auto* bin = dynamic_cast<BinaryExpr*>(ret->expr.get())) {
                        auto* a = dynamic_cast<VarExpr*>(bin->lhs.get());
                        auto* b = dynamic_cast<VarExpr*>(bin->rhs.get());
                        if (bin->operandKind == TypeKind::I64 && a && b &&
                            a->name == f.params[0].name && b->name == f.params[1].name)
                            jitBinary = jitBinaryOp(bin->op);
                    }
                }
            }
            c.out.funcs[f.name] =
                FuncInfo{entry, static_cast<std::uint32_t>(f.params.size()), idx, jitBinary};
        }
        return std::move(c.out);
    }

    Value run(const Bytecode& code) {
        std::vector<Value> stack;
        std::vector<Frame> frames;
        std::vector<Value> args;
        frames.reserve(16);
        stack.reserve(32);
        std::uint32_t pc = 0;
        auto found = code.funcs.find("main");
        if (found == code.funcs.end())
            throw std::runtime_error("VM: no main");
        pc = found->second.entry;
        Frame mainFrame;
        mainFrame.pc = pc;
        mainFrame.locals.reserve(found->second.locals);
        for (std::uint32_t i = 0; i < found->second.locals; ++i)
            mainFrame.locals.push_back(std::make_shared<Value>(Value::void_()));
        frames.push_back(std::move(mainFrame));

        while (true) {
            const Ins& in = code.code[pc++];
            switch (in.op) {
            case Op::PushI:
                stack.push_back(Value::i64(in.i));
                break;
            case Op::PushF:
                stack.push_back(Value::f64(in.f));
                break;
            case Op::PushB:
                stack.push_back(Value::boolean(in.i != 0));
                break;
            case Op::PushS:
                stack.push_back(Value::str(in.s));
                break;
            case Op::Load:
                stack.push_back(*frames.back().locals[in.arg]);
                break;
            case Op::Store:
                *frames.back().locals[in.arg] = copy_value(stack.back());
                stack.pop_back();
                break;
            case Op::Pop:
                stack.pop_back();
                break;
            case Op::TypedInteger: {
                const auto rhs = stack.back().i;
                stack.pop_back();
                try {
                    stack.back() = interp::integerBinary(static_cast<TokenKind>(in.i),
                                                         static_cast<TypeKind>(in.arg),
                                                         stack.back().i,
                                                         rhs);
                } catch (const std::domain_error& error) {
                    throw std::runtime_error(std::string("[runtime NX5001] ") + error.what());
                }
                break;
            }
            case Op::AddF: {
                const auto b = stack.back().f;
                stack.pop_back();
                stack.back().f += b;
                break;
            }
            case Op::SubF: {
                const auto b = stack.back().f;
                stack.pop_back();
                stack.back().f -= b;
                break;
            }
            case Op::MulF: {
                const auto b = stack.back().f;
                stack.pop_back();
                stack.back().f *= b;
                break;
            }
            case Op::DivF: {
                const auto b = stack.back().f;
                stack.pop_back();
                stack.back().f /= b;
                break;
            }
            case Op::Numeric: {
                const auto op = static_cast<TokenKind>(in.i);
                const Value rhs = stack.back();
                stack.pop_back();
                Value& lhs = stack.back();
                if (op == TokenKind::Power) {
                    const double left =
                        lhs.kind == Value::Kind::F64 ? lhs.f : static_cast<double>(lhs.i);
                    const double right =
                        rhs.kind == Value::Kind::F64 ? rhs.f : static_cast<double>(rhs.i);
                    lhs = Value::f64(std::pow(left, right));
                } else if (lhs.kind == Value::Kind::F64 && rhs.kind == Value::Kind::F64) {
                    switch (op) {
                    case TokenKind::Plus:
                        lhs.f += rhs.f;
                        break;
                    case TokenKind::Minus:
                        lhs.f -= rhs.f;
                        break;
                    case TokenKind::Star:
                        lhs.f *= rhs.f;
                        break;
                    case TokenKind::Slash:
                        lhs.f /= rhs.f;
                        break;
                    default:
                        throw std::runtime_error("VM: invalid floating-point operation");
                    }
                } else if (lhs.kind == Value::Kind::I64 && rhs.kind == Value::Kind::I64) {
                    const auto left = static_cast<std::uint64_t>(lhs.i);
                    const auto right = static_cast<std::uint64_t>(rhs.i);
                    switch (op) {
                    case TokenKind::Plus:
                        lhs.i = static_cast<std::int64_t>(left + right);
                        break;
                    case TokenKind::Minus:
                        lhs.i = static_cast<std::int64_t>(left - right);
                        break;
                    case TokenKind::Star:
                        lhs.i = static_cast<std::int64_t>(left * right);
                        break;
                    case TokenKind::Slash:
                        if (rhs.i == 0)
                            throw std::runtime_error("[runtime NX5001] division by zero");
                        if (lhs.i == std::numeric_limits<std::int64_t>::min() && rhs.i == -1)
                            throw std::runtime_error("[runtime NX5001] integer division overflow");
                        lhs.i /= rhs.i;
                        break;
                    default:
                        throw std::runtime_error("VM: invalid integer operation");
                    }
                } else {
                    throw std::runtime_error("VM: numeric operation received non-numeric values");
                }
                break;
            }
            case Op::ModI: {
                const auto rhs = stack.back().i;
                stack.pop_back();
                if (rhs == 0)
                    throw std::runtime_error("[runtime NX5001] division by zero");
                if (stack.back().i == std::numeric_limits<std::int64_t>::min() && rhs == -1)
                    throw std::runtime_error("[runtime NX5001] integer remainder overflow");
                stack.back().i %= rhs;
                break;
            }
            case Op::BitAnd:
            case Op::BitOr:
            case Op::BitXor:
            case Op::ShiftLeft:
            case Op::ShiftRight: {
                const auto rhs = stack.back().i;
                stack.pop_back();
                const auto lhs = stack.back().i;
                const auto shift = static_cast<unsigned>(static_cast<std::uint64_t>(rhs) & 63U);
                std::uint64_t result = 0;
                if (in.op == Op::BitAnd)
                    result = static_cast<std::uint64_t>(lhs) & static_cast<std::uint64_t>(rhs);
                else if (in.op == Op::BitOr)
                    result = static_cast<std::uint64_t>(lhs) | static_cast<std::uint64_t>(rhs);
                else if (in.op == Op::BitXor)
                    result = static_cast<std::uint64_t>(lhs) ^ static_cast<std::uint64_t>(rhs);
                else if (in.op == Op::ShiftLeft)
                    result = static_cast<std::uint64_t>(lhs) << shift;
                else
                    stack.back().i = lhs >> shift;
                if (in.op != Op::ShiftRight)
                    stack.back().i = static_cast<std::int64_t>(result);
                break;
            }
            case Op::Compare: {
                const auto op = static_cast<TokenKind>(in.i);
                const Value rhs = stack.back();
                stack.pop_back();
                const Value lhs = stack.back();
                bool result = false;
                if (lhs.kind == Value::Kind::I64 && rhs.kind == Value::Kind::I64) {
                    switch (op) {
                    case TokenKind::EqualEqual:
                        result = lhs.i == rhs.i;
                        break;
                    case TokenKind::BangEqual:
                        result = lhs.i != rhs.i;
                        break;
                    case TokenKind::Less:
                        result = lhs.i < rhs.i;
                        break;
                    case TokenKind::LessEqual:
                        result = lhs.i <= rhs.i;
                        break;
                    case TokenKind::Greater:
                        result = lhs.i > rhs.i;
                        break;
                    case TokenKind::GreaterEqual:
                        result = lhs.i >= rhs.i;
                        break;
                    default:
                        throw std::runtime_error("VM: invalid integer comparison");
                    }
                } else if (lhs.kind == Value::Kind::F64 && rhs.kind == Value::Kind::F64) {
                    switch (op) {
                    case TokenKind::EqualEqual:
                        result = lhs.f == rhs.f;
                        break;
                    case TokenKind::BangEqual:
                        result = lhs.f != rhs.f;
                        break;
                    case TokenKind::Less:
                        result = lhs.f < rhs.f;
                        break;
                    case TokenKind::LessEqual:
                        result = lhs.f <= rhs.f;
                        break;
                    case TokenKind::Greater:
                        result = lhs.f > rhs.f;
                        break;
                    case TokenKind::GreaterEqual:
                        result = lhs.f >= rhs.f;
                        break;
                    default:
                        throw std::runtime_error("VM: invalid floating-point comparison");
                    }
                } else if (lhs.kind == Value::Kind::Bool && rhs.kind == Value::Kind::Bool &&
                           (op == TokenKind::EqualEqual || op == TokenKind::BangEqual)) {
                    result = op == TokenKind::EqualEqual ? lhs.b == rhs.b : lhs.b != rhs.b;
                } else if (lhs.kind == Value::Kind::Str && rhs.kind == Value::Kind::Str &&
                           (op == TokenKind::EqualEqual || op == TokenKind::BangEqual)) {
                    result = op == TokenKind::EqualEqual ? lhs.s == rhs.s : lhs.s != rhs.s;
                } else if (lhs.kind == Value::Kind::Enum && rhs.kind == Value::Kind::Enum &&
                           (op == TokenKind::EqualEqual || op == TokenKind::BangEqual)) {
                    const bool equal = lhs.name == rhs.name && lhs.s == rhs.s;
                    result = op == TokenKind::EqualEqual ? equal : !equal;
                } else {
                    throw std::runtime_error("VM: unsupported comparison for runtime values");
                }
                stack.back() = Value::boolean(result);
                break;
            }
            case Op::Negate:
                if (stack.back().kind == Value::Kind::F64)
                    stack.back().f = -stack.back().f;
                else if (stack.back().kind == Value::Kind::I64)
                    stack.back().i = static_cast<std::int64_t>(
                        std::uint64_t{0} - static_cast<std::uint64_t>(stack.back().i));
                else
                    throw std::runtime_error("VM: unary minus requires a number");
                break;
            case Op::IterLen: {
                const Value& value = stack.back();
                if (value.kind == Value::Kind::Array)
                    stack.back() = Value::i64(static_cast<std::int64_t>(value.items->size()));
                else if (value.kind == Value::Kind::Slice)
                    stack.back() = Value::i64(static_cast<std::int64_t>(value.count));
                else if (value.kind == Value::Kind::Str) {
                    std::size_t count = 0;
                    for (unsigned char ch : value.s)
                        if ((ch & 0xC0) != 0x80)
                            ++count;
                    stack.back() = Value::i64(static_cast<std::int64_t>(count));
                } else {
                    throw std::runtime_error("VM: for iteration expects an array or string");
                }
                break;
            }
            case Op::IterAt: {
                const auto index = stack.back().i;
                stack.pop_back();
                const Value object = stack.back();
                stack.pop_back();
                if (index < 0)
                    throw std::runtime_error("VM: iteration index out of range");
                if (object.kind == Value::Kind::Array || object.kind == Value::Kind::Slice) {
                    const std::size_t base = object.kind == Value::Kind::Slice ? object.offset : 0;
                    const std::size_t count =
                        object.kind == Value::Kind::Slice ? object.count : object.items->size();
                    if (static_cast<std::uint64_t>(index) >= count)
                        throw std::runtime_error("VM: iteration index out of range");
                    stack.push_back(
                        copy_value((*object.items)[base + static_cast<std::size_t>(index)]));
                } else if (object.kind == Value::Kind::Str) {
                    std::size_t offset = 0;
                    std::int64_t current = 0;
                    while (current < index && offset < object.s.size()) {
                        const unsigned char lead = static_cast<unsigned char>(object.s[offset]);
                        offset += utf8Width(lead);
                        ++current;
                    }
                    if (offset >= object.s.size())
                        throw std::runtime_error("VM: iteration index out of range");
                    const unsigned char lead = static_cast<unsigned char>(object.s[offset]);
                    std::uint32_t codepoint = 0;
                    const std::size_t width = utf8Width(lead);
                    if (width == 1) {
                        codepoint = lead;
                    } else if (width == 2) {
                        codepoint = lead & 0x1F;
                    } else if (width == 3) {
                        codepoint = lead & 0x0F;
                    } else {
                        codepoint = lead & 0x07;
                    }
                    for (std::size_t byte = 1; byte < width; ++byte)
                        codepoint = (codepoint << 6) |
                                    (static_cast<unsigned char>(object.s[offset + byte]) & 0x3F);
                    stack.push_back(Value::i64(static_cast<std::int64_t>(codepoint)));
                } else {
                    throw std::runtime_error("VM: for iteration expects an array or string");
                }
                break;
            }
            case Op::AddS: {
                const std::string b = std::move(stack.back().s);
                stack.pop_back();
                stack.back().s += b;
                break;
            }
            case Op::EqI: {
                const auto b = stack.back();
                stack.pop_back();
                const auto& a = stack.back();
                stack.back() = Value::boolean(a.i == b.i);
                break;
            }
            case Op::EqS: {
                const auto b = stack.back();
                stack.pop_back();
                const auto& a = stack.back();
                stack.back() = Value::boolean(a.s == b.s);
                break;
            }
            case Op::EqB: {
                const auto b = stack.back();
                stack.pop_back();
                const auto& a = stack.back();
                stack.back() = Value::boolean(a.b == b.b);
                break;
            }
            case Op::LtI: {
                const auto b = stack.back();
                stack.pop_back();
                const auto& a = stack.back();
                stack.back() = Value::boolean(a.i < b.i);
                break;
            }
            case Op::Not:
                stack.back() = Value::boolean(!truthy(stack.back()));
                break;
            case Op::Jmp:
                pc = in.arg;
                break;
            case Op::Jz: {
                const bool cond = truthy(stack.back());
                stack.pop_back();
                if (!cond)
                    pc = in.arg;
                break;
            }
            case Op::Call: {
                args.clear();
                args.reserve(in.arg);
                for (std::uint32_t k = 0; k < in.arg; ++k) {
                    args.push_back(std::move(stack.back()));
                    stack.pop_back();
                }
                std::reverse(args.begin(), args.end());

                auto found = code.funcs.find(in.s);
                if (found == code.funcs.end()) {
                    if (auto result = interp::stringOperation(in.s, args)) {
                        stack.push_back(std::move(*result));
                        break;
                    }
                    Value builtinResult;
                    if (vmMathBuiltin(in.s, args, builtinResult)) {
                        stack.push_back(std::move(builtinResult));
                        break;
                    }
                    throw std::runtime_error("[runtime NX5000] unknown function: " + in.s);
                }

                const FuncInfo* target = &found->second;
                if (jit::available() && target->jitBinary != jit::BinaryOp::None &&
                    args.size() == 2 && args[0].kind == Value::Kind::I64 &&
                    args[1].kind == Value::Kind::I64) {
                    if (target->jitBinary == jit::BinaryOp::Div && args[1].i == 0)
                        throw std::runtime_error("[runtime NX5001] division by zero");
                    if (target->jitBinary == jit::BinaryOp::Div && args[0].i == INT64_MIN &&
                        args[1].i == -1)
                        throw std::runtime_error("[runtime NX5001] integer division overflow");
                    if (auto fn = jit::binary(target->jitBinary)) {
                        const std::int64_t result = fn(args[0].i, args[1].i);
                        if (target->jitBinary == jit::BinaryOp::Eq ||
                            target->jitBinary == jit::BinaryOp::Lt)
                            stack.push_back(Value::boolean(result != 0));
                        else
                            stack.push_back(Value::i64(result));
                        break;
                    }
                }
                Frame frame;
                frame.pc = pc;
                frame.locals.reserve(target->locals);
                for (std::uint32_t k = 0; k < target->locals; ++k)
                    frame.locals.push_back(std::make_shared<Value>(
                        k < args.size() ? copy_value(args[k]) : Value::void_()));
                frames.push_back(std::move(frame));
                pc = target->entry;
                break;
            }
            case Op::Ret: {
                Value result = stack.empty() ? Value::void_() : std::move(stack.back());
                if (!stack.empty())
                    stack.pop_back();
                const auto returnPc = frames.back().pc;
                frames.pop_back();
                if (frames.empty())
                    return result;
                stack.push_back(std::move(result));
                pc = returnPc;
                break;
            }
            case Op::Print: {
                const Value v = stack.back();
                stack.pop_back();
                if (v.kind == Value::Kind::Str)
                    std::cout << v.s << '\n';
                else if (v.kind == Value::Kind::I64)
                    std::cout << v.i << '\n';
                else if (v.kind == Value::Kind::F64)
                    std::cout << fmt_f64(v.f) << '\n';
                else if (v.kind == Value::Kind::Bool)
                    std::cout << (v.b ? "true" : "false") << '\n';
                break;
            }
            case Op::StrI64:
                stack.back() = Value::str(std::to_string(stack.back().i));
                break;
            case Op::StrBool:
                stack.back() = Value::str(stack.back().b ? "true" : "false");
                break;
            case Op::StrF64:
                stack.back() = Value::str(fmt_f64(stack.back().f));
                break;
            case Op::LenStr: {
                const Value& v = stack.back();
                const std::size_t n = v.kind == Value::Kind::Slice   ? v.count
                                      : v.kind == Value::Kind::Array ? v.items->size()
                                                                     : v.s.size();
                stack.back() = Value::i64(static_cast<std::int64_t>(n));
                break;
            }
            case Op::CharsStr: {
                std::size_t n = 0;
                for (unsigned char ch : stack.back().s)
                    if ((ch & 0xC0) != 0x80)
                        ++n;
                stack.back() = Value::i64(static_cast<std::int64_t>(n));
                break;
            }
            case Op::SliceStr: {
                const auto end = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                const auto from = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                const std::string text = std::move(stack.back().s);
                stack.back() = Value::str(
                    from <= end && end <= text.size() ? text.substr(from, end - from) : "");
                break;
            }
            case Op::ByteAt: {
                const auto at = stack.back().i;
                stack.pop_back();
                const std::string text = std::move(stack.back().s);
                stack.back() = Value::i64(at < 0 || static_cast<std::size_t>(at) >= text.size()
                                              ? -1
                                              : static_cast<unsigned char>(text[at]));
                break;
            }
            case Op::Dup:
                stack.push_back(stack.back());
                break;
            case Op::MakeArray: {
                std::vector<Value> items;
                for (std::uint32_t k = 0; k < in.arg; ++k) {
                    items.push_back(copy_value(stack.back()));
                    stack.pop_back();
                }
                std::reverse(items.begin(), items.end());
                stack.push_back(Value::array(std::move(items)));
                break;
            }
            case Op::Slice: {
                const auto end = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                const auto from = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                Value src = stack.back();
                stack.pop_back();
                const std::size_t base = src.kind == Value::Kind::Slice ? src.offset : 0;
                const std::size_t size =
                    src.kind == Value::Kind::Slice ? src.count : src.items->size();
                if (from > end || end > size)
                    throw std::runtime_error("[runtime NX5002] slice bounds out of range");
                stack.push_back(Value::slice(src.items, base + from, end - from));
                break;
            }
            case Op::Index: {
                const auto idx = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                Value obj = stack.back();
                stack.pop_back();
                const std::size_t base = obj.kind == Value::Kind::Slice ? obj.offset : 0;
                if (idx >= (obj.kind == Value::Kind::Slice ? obj.count : obj.items->size()))
                    throw std::runtime_error("[runtime NX5002] index out of bounds");
                stack.push_back((*obj.items)[base + idx]);
                break;
            }
            case Op::IndexStore: {
                Value val = stack.back();
                stack.pop_back();
                const auto idx = static_cast<std::size_t>(stack.back().i);
                stack.pop_back();
                Value obj = stack.back();
                stack.pop_back();
                const std::size_t base = obj.kind == Value::Kind::Slice ? obj.offset : 0;
                if (idx >= (obj.kind == Value::Kind::Slice ? obj.count : obj.items->size()))
                    throw std::runtime_error("[runtime NX5002] index out of bounds");
                Value& slot = (*obj.items)[base + idx];
                if (static_cast<TokenKind>(in.i) != TokenKind::Equal) {
                    Value combined = slot;
                    applyCompoundOp(static_cast<TokenKind>(in.i), combined, val);
                    slot = combined;
                } else {
                    slot = val;
                }
                break;
            }
            case Op::MakeStruct: {
                std::vector<Value> fields;
                for (std::uint32_t k = 0; k < in.arg; ++k) {
                    fields.push_back(copy_value(stack.back()));
                    stack.pop_back();
                }
                std::reverse(fields.begin(), fields.end());
                stack.push_back(Value::structure(in.s, std::move(fields)));
                break;
            }
            case Op::Member: {
                Value obj = stack.back();
                stack.pop_back();
                std::uint32_t idx = 0;
                for (const auto& decl : code.structs)
                    if (decl.first == obj.name)
                        for (std::uint32_t i = 0; i < decl.second.size(); ++i)
                            if (decl.second[i] == in.s)
                                idx = i;
                stack.push_back((*obj.items)[idx]);
                break;
            }
            case Op::MemberStore: {
                Value val = stack.back();
                stack.pop_back();
                Value obj = stack.back();
                stack.pop_back();
                std::uint32_t idx = 0;
                for (const auto& decl : code.structs)
                    if (decl.first == obj.name)
                        for (std::uint32_t i = 0; i < decl.second.size(); ++i)
                            if (decl.second[i] == in.s)
                                idx = i;
                Value& slot = (*obj.items)[idx];
                if (static_cast<TokenKind>(in.i) != TokenKind::Equal) {
                    Value combined = slot;
                    applyCompoundOp(static_cast<TokenKind>(in.i), combined, val);
                    slot = combined;
                } else {
                    slot = val;
                }
                break;
            }
            case Op::MakeEnum: {
                std::shared_ptr<Value> payload;
                if (in.arg) {
                    payload = std::make_shared<Value>(stack.back());
                    stack.pop_back();
                }
                const auto sep = in.s.find("::");
                stack.push_back(
                    Value::enumeration(in.s.substr(0, sep), in.s.substr(sep + 2), payload));
                break;
            }
            case Op::EnumTag: {
                Value v = stack.back();
                stack.pop_back();
                stack.push_back(
                    Value::boolean(v.kind == Value::Kind::Enum && in.s == v.name + "::" + v.s));
                break;
            }
            case Op::Payload: {
                Value v = stack.back();
                stack.pop_back();
                stack.push_back(v.payload ? *v.payload : Value::void_());
                break;
            }
            case Op::Addr: {
                stack.push_back(Value::pointer(frames.back().locals[in.arg]));
                break;
            }
            case Op::Deref: {
                Value p = stack.back();
                stack.pop_back();
                stack.push_back(p.ref ? *p.ref : Value::void_());
                break;
            }
            case Op::DerefStore: {
                Value val = stack.back();
                stack.pop_back();
                Value p = stack.back();
                stack.pop_back();
                if (p.ref) {
                    if (static_cast<TokenKind>(in.i) != TokenKind::Equal) {
                        Value combined = *p.ref;
                        applyCompoundOp(static_cast<TokenKind>(in.i), combined, val);
                        *p.ref = combined;
                    } else {
                        *p.ref = val;
                    }
                }
                break;
            }
            case Op::Halt:
                return Value::void_();
            }
        }
    }

} // namespace npp::vm
