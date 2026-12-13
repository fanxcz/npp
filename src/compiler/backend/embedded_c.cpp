#include "backend/embedded_c.hpp"

#include "driver/driver_internal.hpp"

namespace npp {
    namespace {
        [[noreturn]] void unsupported(const SourceSpan& span, const char* message) {
            throw std::runtime_error("embedded C, line " + std::to_string(span.start.line)
                                     + ": " + message);
        }

        const char* cType(const Type& type, const SourceSpan& span) {
            switch (type.kind) {
            case TypeKind::U64: return "uint64_t";
            case TypeKind::Bool: return "bool";
            case TypeKind::Void: return "void";
            default: unsupported(span, "only u64, bool and void are supported");
            }
        }

        class EmbeddedEmitter {
        public:
            std::string run(const Program& program) {
                if (!program.structs.empty() || !program.enums.empty() || !program.imports.empty())
                    throw std::runtime_error("embedded C: imports, structs and enums are unsupported");
                for (const auto& function : program.functions) {
                    if (!function.typeParams.empty())
                        unsupported(function.span, "generic functions are unsupported");
                    if (function.external && !function.name.starts_with("npp_hal_"))
                        unsupported(function.span, "external function names must start with npp_hal_");
                    names_.emplace(function.name, function.external ? function.name : "npp_fw_" + function.name);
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
            std::map<std::string,std::string> names_;
            unsigned indentation_ = 0;

            void signature(const Function& function) {
                out_ << cType(function.ret,function.span) << ' ' << names_.at(function.name) << '(';
                if (function.params.empty()) out_ << "void";
                for (std::size_t i = 0; i < function.params.size(); i++) {
                    if (i) out_ << ", ";
                    const auto& param = function.params[i];
                    out_ << cType(param.type,param.span) << " v_" << param.name;
                }
                out_ << ')';
            }

            void expression(const Expr& expr, bool allowCall = false) {
                if (const auto* integer = dynamic_cast<const IntExpr*>(&expr)) {
                    if (integer->negative || integer->negativeMagnitude || integer->literalType.kind != TypeKind::U64)
                        unsupported(expr.span, "integer expressions must use u64");
                    out_ << "UINT64_C(" << integer->value << ')';
                } else if (const auto* boolean = dynamic_cast<const BoolExpr*>(&expr)) {
                    out_ << (boolean->value ? "true" : "false");
                } else if (const auto* variable = dynamic_cast<const VarExpr*>(&expr)) {
                    out_ << "v_" << variable->name;
                } else if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
                    if (unary->op != TokenKind::Bang) unsupported(expr.span, "only unary ! is supported");
                    out_ << "(!";
                    expression(*unary->rhs);
                    out_ << ')';
                } else if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
                    const char* op;
                    switch (binary->op) {
                    case TokenKind::Plus: op = "+"; break;
                    case TokenKind::Minus: op = "-"; break;
                    case TokenKind::Star: op = "*"; break;
                    case TokenKind::EqualEqual: op = "=="; break;
                    case TokenKind::BangEqual: op = "!="; break;
                    case TokenKind::Less: op = "<"; break;
                    case TokenKind::LessEqual: op = "<="; break;
                    case TokenKind::Greater: op = ">"; break;
                    case TokenKind::GreaterEqual: op = ">="; break;
                    case TokenKind::AndAnd: op = "&&"; break;
                    case TokenKind::OrOr: op = "||"; break;
                    default: unsupported(expr.span, "operator is unsupported");
                    }
                    out_ << '(';
                    expression(*binary->lhs);
                    out_ << ' ' << op << ' ';
                    expression(*binary->rhs);
                    out_ << ')';
                } else if (const auto* call = dynamic_cast<const CallExpr*>(&expr)) {
                    if (!allowCall || !names_.contains(call->callee))
                        unsupported(expr.span, "use declared calls as separate statements or assign their results to locals");
                    out_ << names_.at(call->callee) << '(';
                    for (std::size_t i = 0; i < call->args.size(); i++) {
                        if (i) out_ << ", ";
                        expression(*call->args[i]);
                    }
                    out_ << ')';
                } else {
                    unsupported(expr.span, "expression is unsupported");
                }
            }

            void block(const Block& value) {
                if (value.unsafe) unsupported(value.span, "unsafe blocks are unsupported");
                out_ << " {\n";
                ++indentation_;
                for (const auto& stmt : value.statements) {
                    out_ << std::string(indentation_ * 4,' ');
                    statement(*stmt);
                    out_ << '\n';
                }
                --indentation_;
                out_ << std::string(indentation_ * 4,' ') << '}';
            }

            void statement(const Stmt& stmt) {
                if (const auto* local = dynamic_cast<const LetStmt*>(&stmt)) {
                    if (local->type.kind == TypeKind::Unknown)
                        unsupported(stmt.span, "declare the type of each local explicitly");
                    out_ << cType(local->type,stmt.span) << " v_" << local->name << " = ";
                    expression(*local->init,true);
                    out_ << ';';
                } else if (const auto* assign = dynamic_cast<const AssignStmt*>(&stmt)) {
                    out_ << "v_" << assign->name << " = ";
                    expression(*assign->value,true);
                    out_ << ';';
                } else if (const auto* expr = dynamic_cast<const ExprStmt*>(&stmt)) {
                    out_ << "(void)(";
                    expression(*expr->expr,true);
                    out_ << ");";
                } else if (const auto* ret = dynamic_cast<const ReturnStmt*>(&stmt)) {
                    out_ << "return";
                    if (ret->expr) {
                        out_ << ' ';
                        expression(*ret->expr,true);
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
    }

    void emitEmbeddedC(const std::filesystem::path& input) {
        auto program = Parser(Lexer(driver::readFile(input)).tokenize(),input.string()).parseProgram();
        if (!program.imports.empty()) throw std::runtime_error("embedded C: imports are unsupported");
        SemanticAnalyzer().analyze(program);
        std::cout << EmbeddedEmitter().run(program);
        if (!std::cout) throw std::runtime_error("embedded C: could not write output");
    }
}
