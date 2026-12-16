#include "backend/embedded_c.hpp"

#include "driver/driver_internal.hpp"

namespace npp {
    namespace {
        [[noreturn]] void unsupported(const SourceSpan& span, const char* message) {
            throw std::runtime_error("embedded C, line " + std::to_string(span.start.line) + ": " +
                                     message);
        }

        std::string cType(const Type& type, const SourceSpan& span) {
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
            case TypeKind::I64:
                return "int64_t";
            case TypeKind::U64:
                return "uint64_t";
            case TypeKind::Bool:
                return "bool";
            case TypeKind::String:
                return "const char*";
            case TypeKind::Void:
                return "void";
            case TypeKind::Pointer:
                if (!type.pointee ||
                    (!isIntegerType(type.pointee->kind) && type.pointee->kind != TypeKind::Bool))
                    unsupported(span, "only pointers to integer and bool values are supported");
                return cType(*type.pointee, span) + "*";
            case TypeKind::Struct:
                return "npp_type_" + type.name;
            case TypeKind::Array:
                if (!type.element || type.arraySize == 0 || type.arraySize > 4096 ||
                    (!isIntegerType(type.element->kind) && type.element->kind != TypeKind::Bool))
                    unsupported(span, "only fixed scalar arrays of 1..4096 elements are supported");
                return "npp_array_" + cType(*type.element, span) + "_" +
                       std::to_string(type.arraySize);
            default:
                unsupported(
                    span,
                    "only u64, other integers, bool, string, void and scalar aggregates supported");
            }
        }

        class EmbeddedEmitter {
        public:
            std::string run(const Program& program) {
                if (!program.enums.empty())
                    throw std::runtime_error("embedded C: enums are unsupported");
                for (const auto& record : program.structs) {
                    records_.emplace(record.name, &record);
                    for (const auto& field : record.fields) {
                        if (field.type.kind == TypeKind::Struct)
                            unsupported(field.span, "nested records are unsupported");
                        registerType(field.type, field.span);
                    }
                }
                for (const auto& function : program.functions) {
                    if (!function.typeParams.empty())
                        unsupported(function.span, "generic functions are unsupported");
                    if (function.external && !function.name.starts_with("npp_hal_"))
                        unsupported(function.span,
                                    "external function names must start with npp_hal_");
                    registerType(function.ret, function.span);
                    for (const auto& param : function.params)
                        registerType(param.type, param.span);
                    if (function.body)
                        registerBlock(*function.body);
                    names_.emplace(function.name,
                                   function.external ? function.name : "npp_fw_" + function.name);
                }
                out_ << "#include <stdint.h>\n#include <stdbool.h>\n\n";
                emitTypes(program);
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
            std::map<std::string, const StructDecl*> records_;
            std::map<std::string, Type> arrays_;
            bool strings_ = false;

            void registerType(const Type& type, const SourceSpan& span) {
                const auto name = cType(type, span);
                if (type.kind == TypeKind::String)
                    strings_ = true;
                if (type.kind == TypeKind::Array)
                    arrays_.emplace(name, type);
            }

            void registerExpr(const Expr& expr) {
                if (dynamic_cast<const StringExpr*>(&expr)) {
                    strings_ = true;
                } else if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
                    registerExpr(*binary->lhs);
                    registerExpr(*binary->rhs);
                } else if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
                    registerExpr(*unary->rhs);
                } else if (const auto* call = dynamic_cast<const CallExpr*>(&expr)) {
                    for (const auto& arg : call->args)
                        registerExpr(*arg);
                } else if (const auto* record = dynamic_cast<const StructInitExpr*>(&expr)) {
                    for (const auto& field : record->fields)
                        registerExpr(*field.second);
                } else if (const auto* member = dynamic_cast<const MemberExpr*>(&expr)) {
                    registerExpr(*member->object);
                } else if (const auto* index = dynamic_cast<const IndexExpr*>(&expr)) {
                    registerExpr(*index->object);
                    registerExpr(*index->index);
                } else if (const auto* array = dynamic_cast<const ArrayExpr*>(&expr)) {
                    for (const auto& item : array->elements)
                        registerExpr(*item);
                }
            }

            void registerBlock(const Block& block) {
                for (const auto& stmt : block.statements) {
                    if (const auto* local = dynamic_cast<const LetStmt*>(stmt.get())) {
                        registerType(local->type, local->span);
                        registerExpr(*local->init);
                    } else if (const auto* branch = dynamic_cast<const IfStmt*>(stmt.get())) {
                        registerExpr(*branch->cond);
                        registerBlock(*branch->thenBlock);
                        if (branch->elseBlock)
                            registerBlock(*branch->elseBlock);
                    } else if (const auto* loop = dynamic_cast<const WhileStmt*>(stmt.get())) {
                        registerExpr(*loop->cond);
                        registerBlock(*loop->body);
                    } else if (const auto* ret = dynamic_cast<const ReturnStmt*>(stmt.get())) {
                        if (ret->expr)
                            registerExpr(*ret->expr);
                    } else if (const auto* value = dynamic_cast<const ExprStmt*>(stmt.get())) {
                        registerExpr(*value->expr);
                    } else if (const auto* assign = dynamic_cast<const AssignStmt*>(stmt.get())) {
                        registerExpr(*assign->value);
                    } else if (const auto* member =
                                   dynamic_cast<const MemberAssignStmt*>(stmt.get())) {
                        registerExpr(*member->object);
                        registerExpr(*member->value);
                    } else if (const auto* index =
                                   dynamic_cast<const IndexAssignStmt*>(stmt.get())) {
                        registerExpr(*index->object);
                        registerExpr(*index->index);
                        registerExpr(*index->value);
                    } else if (const auto* pointer =
                                   dynamic_cast<const DerefAssignStmt*>(stmt.get())) {
                        registerExpr(*pointer->target);
                        registerExpr(*pointer->value);
                    }
                }
            }

            void emitTypes(const Program& program) {
                if (!arrays_.empty()) {
                    out_ << "static inline uint64_t npp_checked_index(int64_t i, uint64_t n) {\n"
                            "    if (i < 0 || (uint64_t)i >= n) __builtin_trap();\n"
                            "    return (uint64_t)i;\n}\n";
                }
                // Helpers are inline so unused operations do not require a runtime.
                if (strings_) {
                    out_ << "static inline int64_t npp_emb_strlen(const char* s) {\n"
                            "    int64_t n = 0; while (s[n]) ++n; return n;\n}\n"
                            "static inline int64_t npp_emb_byte_at(const char* s, int64_t i) {\n"
                            "    return i >= 0 && i < npp_emb_strlen(s) ? (unsigned char)s[i] : "
                            "-1;\n}\n"
                            "static inline bool npp_emb_streq(const char* a, const char* b) {\n"
                            "    while (*a && *a == *b) { ++a; ++b; } return *a == *b;\n}\n";
                }
                for (const auto& [name, type] : arrays_) {
                    out_ << "typedef struct { " << cType(*type.element, {}) << " data["
                         << type.arraySize << "]; } " << name << ";\n";
                }
                for (const auto& record : program.structs) {
                    if (record.fields.empty())
                        unsupported(record.span, "empty records are unsupported");
                    out_ << "typedef struct {\n";
                    for (const auto& field : record.fields)
                        out_ << "    " << cType(field.type, field.span) << " f_" << field.name
                             << ";\n";
                    out_ << "} npp_type_" << record.name << ";\n";
                }
            }

            Type operandType(const Expr& expr) const {
                if (auto* i = dynamic_cast<const IntExpr*>(&expr))
                    return i->literalType;
                if (dynamic_cast<const BoolExpr*>(&expr))
                    return Type::boolean();
                if (dynamic_cast<const StringExpr*>(&expr))
                    return Type::string();
                if (auto* v = dynamic_cast<const VarExpr*>(&expr))
                    return locals_.at(v->name);
                if (auto* b = dynamic_cast<const BinaryExpr*>(&expr)) {
                    switch (b->op) {
                    case TokenKind::EqualEqual:
                    case TokenKind::BangEqual:
                    case TokenKind::Less:
                    case TokenKind::LessEqual:
                    case TokenKind::Greater:
                    case TokenKind::GreaterEqual:
                    case TokenKind::AndAnd:
                    case TokenKind::OrOr:
                        return Type::boolean();
                    default:
                        return operandType(*b->lhs);
                    }
                }
                if (auto* u = dynamic_cast<const UnaryExpr*>(&expr)) {
                    const auto inner = operandType(*u->rhs);
                    if (u->op == TokenKind::Ampersand)
                        return Type::ptr(inner);
                    if (u->op == TokenKind::Star && inner.pointee)
                        return *inner.pointee;
                    return inner;
                }
                if (auto* record = dynamic_cast<const StructInitExpr*>(&expr))
                    return Type::named(record->typeName);
                if (auto* member = dynamic_cast<const MemberExpr*>(&expr)) {
                    const auto type = operandType(*member->object);
                    const auto* record = records_.at(type.name);
                    for (const auto& field : record->fields)
                        if (field.name == member->member)
                            return field.type;
                }
                if (auto* index = dynamic_cast<const IndexExpr*>(&expr)) {
                    const auto type = operandType(*index->object);
                    if (type.kind == TypeKind::Array && type.element)
                        return *type.element;
                }
                if (auto* array = dynamic_cast<const ArrayExpr*>(&expr)) {
                    if (!array->elements.empty())
                        return Type::array(operandType(*array->elements.front()),
                                           array->elements.size());
                }
                unsupported(expr.span, "expected supported embedded operand");
            }

            void indexed(const Expr& object, const Expr& index) {
                const auto type = operandType(object);
                if (type.kind != TypeKind::Array)
                    unsupported(object.span, "only fixed array indexing is supported");
                out_ << '(';
                expression(object);
                out_ << ").data[npp_checked_index(";
                expression(index);
                out_ << ", " << type.arraySize << ")]";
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

            void expression(const Expr& expr, bool allowCall = false, bool inCondition = false) {
                if (const auto* integer = dynamic_cast<const IntExpr*>(&expr)) {
                    out_ << "((" << cType(integer->literalType, expr.span) << ")";
                    if (integer->negative)
                        out_ << '-';
                    out_ << "UINT64_C(" << integer->value << "))";
                } else if (const auto* boolean = dynamic_cast<const BoolExpr*>(&expr)) {
                    out_ << (boolean->value ? "true" : "false");
                } else if (const auto* string = dynamic_cast<const StringExpr*>(&expr)) {
                    if (string->value.find('\0') != std::string::npos)
                        unsupported(expr.span, "embedded strings cannot contain NUL bytes");
                    out_ << '"';
                    for (const unsigned char byte : string->value) {
                        out_ << '\\' << char('0' + ((byte >> 6) & 7))
                             << char('0' + ((byte >> 3) & 7)) << char('0' + (byte & 7));
                    }
                    out_ << '"';
                } else if (const auto* variable = dynamic_cast<const VarExpr*>(&expr)) {
                    out_ << "v_" << variable->name;
                } else if (const auto* array = dynamic_cast<const ArrayExpr*>(&expr)) {
                    const auto name = cType(operandType(expr), expr.span);
                    if (!arrays_.contains(name))
                        unsupported(expr.span, "array literal requires a declared array type");
                    out_ << "((" << name << "){.data = {";
                    for (std::size_t i = 0; i < array->elements.size(); ++i) {
                        if (i)
                            out_ << ", ";
                        expression(*array->elements[i]);
                    }
                    out_ << "}})";
                } else if (const auto* record = dynamic_cast<const StructInitExpr*>(&expr)) {
                    out_ << "((" << cType(Type::named(record->typeName), expr.span) << "){";
                    for (std::size_t i = 0; i < record->fields.size(); ++i) {
                        if (i)
                            out_ << ", ";
                        out_ << ".f_" << record->fields[i].first << " = ";
                        expression(*record->fields[i].second);
                    }
                    out_ << "})";
                } else if (const auto* member = dynamic_cast<const MemberExpr*>(&expr)) {
                    out_ << '(';
                    expression(*member->object);
                    out_ << ").f_" << member->member;
                } else if (const auto* index = dynamic_cast<const IndexExpr*>(&expr)) {
                    indexed(*index->object, *index->index);
                } else if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
                    if (unary->op == TokenKind::Ampersand || unary->op == TokenKind::Star) {
                        const auto type = operandType(expr);
                        (void)cType(type, expr.span);
                        out_ << (unary->op == TokenKind::Ampersand ? "(&" : "(*");
                        expression(*unary->rhs);
                        out_ << ')';
                        return;
                    }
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
                    if (operandType(*binary->lhs).kind == TypeKind::String) {
                        if (binary->op != TokenKind::EqualEqual &&
                            binary->op != TokenKind::BangEqual)
                            unsupported(expr.span, "embedded strings support equality only");
                        if (binary->op == TokenKind::BangEqual)
                            out_ << '!';
                        out_ << "npp_emb_streq(";
                        expression(*binary->lhs);
                        out_ << ", ";
                        expression(*binary->rhs);
                        out_ << ')';
                        return;
                    }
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
                             type.kind == TypeKind::I32 || type.kind == TypeKind::I64);
                        out_ << "((" << cType(type, expr.span) << ")(("
                             << (arithmeticRight ? "int64_t" : "uint64_t") << ")";
                        expression(*binary->lhs);
                        out_ << ' ' << op << " (";
                        expression(*binary->rhs);
                        out_ << (shift ? " & 63U)))" : ")))");
                        return;
                    }
                    // if/while already supply parentheses. Keep nested operators grouped.
                    if (!inCondition)
                        out_ << '(';
                    expression(*binary->lhs);
                    out_ << ' ' << op << ' ';
                    expression(*binary->rhs);
                    if (!inCondition)
                        out_ << ')';
                } else if (const auto* call = dynamic_cast<const CallExpr*>(&expr)) {
                    if (allowCall && (call->callee == "len" || call->callee == "string.len" ||
                                      call->callee == "string.byte_at")) {
                        const auto type = operandType(*call->args[0]);
                        if (type.kind == TypeKind::Array && call->callee == "len") {
                            out_ << "((void)(";
                            expression(*call->args[0]);
                            out_ << "), INT64_C(" << type.arraySize << "))";
                            return;
                        }
                        if (type.kind != TypeKind::String)
                            unsupported(expr.span,
                                        "embedded length expects a fixed array or string");
                        out_ << (call->callee == "string.byte_at" ? "npp_emb_byte_at("
                                                                  : "npp_emb_strlen(");
                        expression(*call->args[0]);
                        if (call->args.size() == 2) {
                            out_ << ", ";
                            expression(*call->args[1]);
                        }
                        out_ << ')';
                        return;
                    }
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
                } else if (const auto* member = dynamic_cast<const MemberAssignStmt*>(&stmt)) {
                    if (member->op != TokenKind::Equal)
                        unsupported(stmt.span, "use explicit assignment for record fields");
                    out_ << '(';
                    expression(*member->object);
                    out_ << ").f_" << member->member << " = ";
                    expression(*member->value, true);
                    out_ << ';';
                } else if (const auto* index = dynamic_cast<const IndexAssignStmt*>(&stmt)) {
                    if (index->op != TokenKind::Equal)
                        unsupported(stmt.span, "use explicit assignment for array elements");
                    indexed(*index->object, *index->index);
                    out_ << " = ";
                    expression(*index->value, true);
                    out_ << ';';
                } else if (const auto* pointer = dynamic_cast<const DerefAssignStmt*>(&stmt)) {
                    if (pointer->op != TokenKind::Equal)
                        unsupported(stmt.span, "use explicit assignment for pointer stores");
                    out_ << "(*";
                    expression(*pointer->target);
                    out_ << ") = ";
                    expression(*pointer->value, true);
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
                    expression(*condition->cond, false, true);
                    out_ << ')';
                    block(*condition->thenBlock);
                    if (condition->elseBlock) {
                        out_ << " else";
                        block(*condition->elseBlock);
                    }
                } else if (const auto* loop = dynamic_cast<const WhileStmt*>(&stmt)) {
                    out_ << "while (";
                    expression(*loop->cond, false, true);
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
        driver::ModuleLoadContext context;
        auto program = driver::loadProgram(input, context);
        SemanticAnalyzer().analyze(program);
        std::cout << EmbeddedEmitter().run(program);
        if (!std::cout)
            throw std::runtime_error("embedded C: could not write output");
    }
} // namespace npp
