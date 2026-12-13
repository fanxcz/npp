#include "backend/embedded_c.hpp"

#include "driver/driver_internal.hpp"

namespace npp {
    namespace {
        [[noreturn]] void unsupported(const SourceSpan& span, const char* message) {
            throw std::runtime_error("embedded C, line " + std::to_string(span.start.line) + ": " +
                                     message);
        }

        const char* cType(const Type& type, const SourceSpan& span) {
            switch (type.kind) {
            case TypeKind::U8:
                return "uint8_t";
            case TypeKind::U16:
                return "uint16_t";
            case TypeKind::U32:
                return "uint32_t";
            case TypeKind::I8:
                return "int8_t";
            case TypeKind::I16:
                return "int16_t";
            case TypeKind::I32:
                return "int32_t";
            case TypeKind::U64:
                return "uint64_t";
            case TypeKind::Bool:
                return "bool";
            case TypeKind::Void:
                return "void";
            default:
                unsupported(span, "only u64, u8/u16/u32, i8/i16/i32, bool and void are supported");
            }
        }

        class EmbeddedEmitter {
        public:
            std::string run(const Program& program) {
                if (!program.structs.empty() || !program.enums.empty() || !program.imports.empty())
                    throw std::runtime_error(
                        "embedded C: imports, structs and enums are unsupported");
                for (const auto& function : program.functions) {
                    if (!function.typeParams.empty())
                        unsupported(function.span, "generic functions are unsupported");
                    if (function.external && !function.name.starts_with("npp_hal_"))
                        unsupported(function.span,
                                    "external function names must start with npp_hal_");
                    names_.emplace(function.name,
                                   function.external ? function.name : "npp_fw_" + function.name);
                }
                out_ << "#include <stdint.h>\n#include <stdbool.h>\n\n";
                for (const auto& function : program.functions) {
                    signature(function);
                    out_ << ";\n";
                }
                for (const auto& function : program.functions) {
                    if (!function.external) {
                        out_ << '\n';
                        signature(function);
                        block(*function.body);
                        out_ << '\n';
                    }
                }
                return out_.str();
            }

        private:
            std::ostringstream out_;
            std::map<std::string, std::string> names_;
            std::map<std::string, Type> locals_;
            Type operandType(const Expr& expr) const {
                if (auto* i = dynamic_cast<const IntExpr*>(&expr))
                    return i->literalType;
                if (auto* v = dynamic_cast<const VarExpr*>(&expr))
                    return locals_.at(v->name);
                if (auto* b = dynamic_cast<const BinaryExpr*>(&expr))
                    return operandType(*b->lhs);
                if (auto* u = dynamic_cast<const UnaryExpr*>(&expr))
                    return operandType(*u->rhs);
                unsupported(expr.span, "expected scalar operand");
            }
            unsigned indentation_ = 0;

            void signature(const Function& function) {
                locals_.clear();
                out_ << cType(function.ret, function.span) << ' ' << names_.at(function.name)
                     << '(';
                if (function.params.empty())
                    out_ << "void";
                for (std::size_t i = 0; i < function.params.size(); i++) {
                    if (i)
                        out_ << ", ";
                    const auto& param = function.params[i];
                    locals_[param.name] = param.type;
                    out_ << cType(param.type, param.span) << " v_" << param.name;
                }
                out_ << ')';
            }

            void expression(const Expr& expr, bool allowCall = false) {
                if (const auto* integer = dynamic_cast<const IntExpr*>(&expr)) {
                    out_ << "((" << cType(integer->literalType, expr.span) << ")";
                    if (integer->negative)
                        out_ << '-';
                    out_ << "UINT64_C(" << integer->value << "))";
                } else if (const auto* boolean = dynamic_cast<const BoolExpr*>(&expr)) {
                    out_ << (boolean->value ? "true" : "false");
                } else if (const auto* variable = dynamic_cast<const VarExpr*>(&expr)) {
                    out_ << "v_" << variable->name;
                } else if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
                    if (unary->op == TokenKind::Minus) {
                        out_ << "((" << cType(operandType(expr), expr.span) << ")(UINT64_C(0) - ";
                        expression(*unary->rhs);
                        out_ << "))";
                        return;
                    }
                    if (unary->op != TokenKind::Bang)
                        unsupported(expr.span, "only unary ! is supported");
                    out_ << "(!";
                    expression(*unary->rhs);
                    out_ << ')';
                } else if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
                    const char* op;
                    switch (binary->op) {
                    case TokenKind::Ampersand:
                        op = "&";
                        break;
                    case TokenKind::Pipe:
                        op = "|";
                        break;
                    case TokenKind::Caret:
                        op = "^";
                        break;
                    case TokenKind::ShiftLeft:
                        op = "<<";
                        break;
                    case TokenKind::ShiftRight:
                        op = ">>";
                        break;
                    case TokenKind::Plus:
                        op = "+";
                        break;
                    case TokenKind::Minus:
                        op = "-";
                        break;
                    case TokenKind::Star:
                        op = "*";
                        break;
                    case TokenKind::EqualEqual:
                        op = "==";
                        break;
                    case TokenKind::BangEqual:
                        op = "!=";
                        break;
                    case TokenKind::Less:
                        op = "<";
                        break;
                    case TokenKind::LessEqual:
                        op = "<=";
                        break;
                    case TokenKind::Greater:
                        op = ">";
                        break;
                    case TokenKind::GreaterEqual:
                        op = ">=";
                        break;
                    case TokenKind::AndAnd:
                        op = "&&";
                        break;
                    case TokenKind::OrOr:
                        op = "||";
                        break;
                    default:
                        unsupported(expr.span, "operator is unsupported");
                    }
                    // Widen before arithmetic to avoid C signed promotion overflow.
                    // Narrow each intermediate back to the N++ operand width.
                    const bool shift =
                        binary->op == TokenKind::ShiftLeft || binary->op == TokenKind::ShiftRight;
                    if (shift || op[0] == '+' || op[0] == '-' || op[0] == '*' ||
                        binary->op == TokenKind::Ampersand || binary->op == TokenKind::Pipe ||
                        binary->op == TokenKind::Caret) {
                        const auto type = operandType(*binary->lhs);
                        const bool arithmeticRight =
                            binary->op == TokenKind::ShiftRight &&
                            (type.kind == TypeKind::I8 || type.kind == TypeKind::I16 ||
                             type.kind == TypeKind::I32);
                        out_ << "((" << cType(type, expr.span) << ")(("
                             << (arithmeticRight ? "int64_t" : "uint64_t") << ")";
                        expression(*binary->lhs);
                        out_ << ' ' << op << " (";
                        expression(*binary->rhs);
                        out_ << (shift ? " & 63U)))" : ")))");
                        return;
                    }
                    out_ << '(';
                    expression(*binary->lhs);
                    out_ << ' ' << op << ' ';
                    expression(*binary->rhs);
                    out_ << ')';
                } else if (const auto* call = dynamic_cast<const CallExpr*>(&expr)) {
                    if (!allowCall || !names_.contains(call->callee))
                        unsupported(expr.span,
                                    "use declared calls as separate statements or assign their "
                                    "results to locals");
                    out_ << names_.at(call->callee) << '(';
                    for (std::size_t i = 0; i < call->args.size(); i++) {
                        if (i)
                            out_ << ", ";
                        expression(*call->args[i]);
                    }
                    out_ << ')';
                } else {
                    unsupported(expr.span, "expression is unsupported");
                }
            }

            void block(const Block& value) {
                const auto outer = locals_;
                if (value.unsafe)
                    unsupported(value.span, "unsafe blocks are unsupported");
                out_ << " {\n";
                ++indentation_;
                for (const auto& stmt : value.statements) {
                    out_ << std::string(indentation_ * 4, ' ');
                    statement(*stmt);
                    out_ << '\n';
                }
                locals_ = outer;
                --indentation_;
                out_ << std::string(indentation_ * 4, ' ') << '}';
            }

            void statement(const Stmt& stmt) {
                if (const auto* local = dynamic_cast<const LetStmt*>(&stmt)) {
                    if (local->type.kind == TypeKind::Unknown)
                        unsupported(stmt.span, "declare the type of each local explicitly");
                    out_ << cType(local->type, stmt.span) << " v_" << local->name << " = ";
                    expression(*local->init, true);
                    locals_[local->name] = local->type;
                    out_ << ';';
                } else if (const auto* assign = dynamic_cast<const AssignStmt*>(&stmt)) {
                    out_ << "v_" << assign->name << " = ";
                    expression(*assign->value, true);
                    out_ << ';';
                } else if (const auto* expr = dynamic_cast<const ExprStmt*>(&stmt)) {
                    out_ << "(void)(";
                    expression(*expr->expr, true);
                    out_ << ");";
                } else if (const auto* ret = dynamic_cast<const ReturnStmt*>(&stmt)) {
                    out_ << "return";
                    if (ret->expr) {
                        out_ << ' ';
                        expression(*ret->expr, true);
                    }
                    out_ << ';';
                } else if (const auto* condition = dynamic_cast<const IfStmt*>(&stmt)) {
                    out_ << "if (";
                    expression(*condition->cond);
                    out_ << ')';
                    block(*condition->thenBlock);
                    if (condition->elseBlock) {
                        out_ << " else";
                        block(*condition->elseBlock);
                    }
                } else if (const auto* loop = dynamic_cast<const WhileStmt*>(&stmt)) {
                    out_ << "while (";
                    expression(*loop->cond);
                    out_ << ')';
                    block(*loop->body);
                } else if (dynamic_cast<const BreakStmt*>(&stmt)) {
                    out_ << "break;";
                } else if (dynamic_cast<const ContinueStmt*>(&stmt)) {
                    out_ << "continue;";
                } else {
                    unsupported(stmt.span, "statement is unsupported");
                }
            }
        };
    } // namespace

    void emitEmbeddedC(const std::filesystem::path& input) {
        auto program =
            Parser(Lexer(driver::readFile(input)).tokenize(), input.string()).parseProgram();
        if (!program.imports.empty())
            throw std::runtime_error("embedded C: imports are unsupported");
        SemanticAnalyzer().analyze(program);
        std::cout << EmbeddedEmitter().run(program);
        if (!std::cout)
            throw std::runtime_error("embedded C: could not write output");
    }
} // namespace npp
