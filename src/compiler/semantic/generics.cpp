#include "semantic/generics.hpp"

#include "semantic/semantic.hpp"
#include "semantic/semantic_internal.hpp"

#include <cctype>
#include <utility>

namespace npp {
    namespace generics {

        std::unique_ptr<Expr> cloneExpr(const Expr* expression) {
            if (!expression)
                return nullptr;
            if (const auto* value = dynamic_cast<const IntExpr*>(expression)) {
                auto result = std::make_unique<IntExpr>(value->value, value->negative);
                result->negativeMagnitude = value->negativeMagnitude;
                result->literalType = value->literalType;
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const FloatExpr*>(expression)) {
                auto result = std::make_unique<FloatExpr>(value->value);
                result->literalType = value->literalType;
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const BoolExpr*>(expression)) {
                auto result = std::make_unique<BoolExpr>(value->value);
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const StringExpr*>(expression)) {
                auto result = std::make_unique<StringExpr>(value->value);
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const VarExpr*>(expression)) {
                auto result = std::make_unique<VarExpr>(value->name);
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const EnumVariantExpr*>(expression)) {
                auto result = std::make_unique<EnumVariantExpr>(value->enumName, value->variant);
                result->payload = cloneExpr(value->payload.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const TryExpr*>(expression)) {
                auto result = std::make_unique<TryExpr>(cloneExpr(value->expr.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const ArrayExpr*>(expression)) {
                auto result = std::make_unique<ArrayExpr>();
                for (const auto& element : value->elements)
                    result->elements.push_back(cloneExpr(element.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const IndexExpr*>(expression)) {
                auto result = std::make_unique<IndexExpr>(cloneExpr(value->object.get()),
                                                          cloneExpr(value->index.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const SliceExpr*>(expression)) {
                auto result = std::make_unique<SliceExpr>(cloneExpr(value->object.get()),
                                                          cloneExpr(value->start.get()),
                                                          cloneExpr(value->end.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const UnaryExpr*>(expression)) {
                auto result = std::make_unique<UnaryExpr>(value->op, cloneExpr(value->rhs.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const BinaryExpr*>(expression)) {
                auto result = std::make_unique<BinaryExpr>(
                    value->op, cloneExpr(value->lhs.get()), cloneExpr(value->rhs.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const CallExpr*>(expression)) {
                auto result = std::make_unique<CallExpr>(value->callee, std::vector<Expr::Ptr>{});
                for (const auto& argument : value->args)
                    result->args.push_back(cloneExpr(argument.get()));
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const MemberExpr*>(expression)) {
                auto result =
                    std::make_unique<MemberExpr>(cloneExpr(value->object.get()), value->member);
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const StructInitExpr*>(expression)) {
                auto result = std::make_unique<StructInitExpr>(value->typeName);
                for (const auto& field : value->fields)
                    result->fields.emplace_back(field.first, cloneExpr(field.second.get()));
                result->span = value->span;
                return result;
            }
            return nullptr;
        }

        std::unique_ptr<Block> cloneBlock(const Block* block) {
            if (!block)
                return nullptr;
            auto result = std::make_unique<Block>();
            result->span = block->span;
            result->unsafe = block->unsafe;
            for (const auto& statement : block->statements)
                result->statements.push_back(cloneStmt(statement.get()));
            return result;
        }

        std::unique_ptr<Stmt> cloneStmt(const Stmt* statement) {
            if (!statement)
                return nullptr;
            if (const auto* value = dynamic_cast<const Block*>(statement))
                return cloneBlock(value);
            if (const auto* value = dynamic_cast<const LetStmt*>(statement)) {
                auto result = std::make_unique<LetStmt>();
                result->name = value->name;
                result->mut = value->mut;
                result->type = value->type;
                result->init = cloneExpr(value->init.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const AssignStmt*>(statement)) {
                auto result = std::make_unique<AssignStmt>();
                result->name = value->name;
                result->value = cloneExpr(value->value.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const MemberAssignStmt*>(statement)) {
                auto result = std::make_unique<MemberAssignStmt>();
                result->object = cloneExpr(value->object.get());
                result->member = value->member;
                result->value = cloneExpr(value->value.get());
                result->op = value->op;
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const IndexAssignStmt*>(statement)) {
                auto result = std::make_unique<IndexAssignStmt>();
                result->object = cloneExpr(value->object.get());
                result->index = cloneExpr(value->index.get());
                result->value = cloneExpr(value->value.get());
                result->op = value->op;
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const DerefAssignStmt*>(statement)) {
                auto result = std::make_unique<DerefAssignStmt>();
                result->target = cloneExpr(value->target.get());
                result->value = cloneExpr(value->value.get());
                result->op = value->op;
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const ExprStmt*>(statement)) {
                auto result = std::make_unique<ExprStmt>();
                result->expr = cloneExpr(value->expr.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const DeferStmt*>(statement)) {
                auto result = std::make_unique<DeferStmt>();
                result->call = cloneExpr(value->call.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const ReturnStmt*>(statement)) {
                auto result = std::make_unique<ReturnStmt>();
                result->expr = cloneExpr(value->expr.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const IfStmt*>(statement)) {
                auto result = std::make_unique<IfStmt>();
                result->cond = cloneExpr(value->cond.get());
                result->thenBlock = cloneBlock(value->thenBlock.get());
                result->elseBlock = cloneBlock(value->elseBlock.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const WhileStmt*>(statement)) {
                auto result = std::make_unique<WhileStmt>();
                result->cond = cloneExpr(value->cond.get());
                result->body = cloneBlock(value->body.get());
                result->span = value->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const ForStmt*>(statement)) {
                auto result = std::make_unique<ForStmt>();
                result->name = value->name;
                result->start = cloneExpr(value->start.get());
                result->rangeEnd = cloneExpr(value->rangeEnd.get());
                result->collection = cloneExpr(value->collection.get());
                result->body = cloneBlock(value->body.get());
                result->span = value->span;
                return result;
            }
            if (dynamic_cast<const BreakStmt*>(statement)) {
                auto result = std::make_unique<BreakStmt>();
                result->span = statement->span;
                return result;
            }
            if (dynamic_cast<const ContinueStmt*>(statement)) {
                auto result = std::make_unique<ContinueStmt>();
                result->span = statement->span;
                return result;
            }
            if (const auto* value = dynamic_cast<const MatchStmt*>(statement)) {
                auto result = std::make_unique<MatchStmt>();
                result->value = cloneExpr(value->value.get());
                for (const auto& arm : value->arms) {
                    MatchArm copied;
                    copied.pattern = cloneExpr(arm.pattern.get());
                    copied.rangeEnd = cloneExpr(arm.rangeEnd.get());
                    copied.binding = arm.binding;
                    copied.guard = cloneExpr(arm.guard.get());
                    copied.body = cloneBlock(arm.body.get());
                    copied.wildcard = arm.wildcard;
                    result->arms.push_back(std::move(copied));
                }
                result->span = value->span;
                return result;
            }
            return nullptr;
        }

        void substituteType(Type& type, const TypeBindings& bindings) {
            if (type.kind == TypeKind::TypeParam) {
                const auto found = bindings.find(type.name);
                if (found != bindings.end())
                    type = found->second;
                return;
            }
            if (type.pointee)
                substituteType(*type.pointee, bindings);
            if (type.element)
                substituteType(*type.element, bindings);
        }

        void substituteExpr(Expr* expression, const TypeBindings& bindings) {
            if (!expression)
                return;
            if (auto* value = dynamic_cast<IntExpr*>(expression)) {
                substituteType(value->literalType, bindings);
            } else if (auto* value = dynamic_cast<FloatExpr*>(expression)) {
                substituteType(value->literalType, bindings);
            } else if (auto* value = dynamic_cast<EnumVariantExpr*>(expression)) {
                substituteExpr(value->payload.get(), bindings);
            } else if (auto* value = dynamic_cast<TryExpr*>(expression)) {
                substituteExpr(value->expr.get(), bindings);
            } else if (auto* value = dynamic_cast<ArrayExpr*>(expression)) {
                for (auto& element : value->elements)
                    substituteExpr(element.get(), bindings);
            } else if (auto* value = dynamic_cast<IndexExpr*>(expression)) {
                substituteExpr(value->object.get(), bindings);
                substituteExpr(value->index.get(), bindings);
            } else if (auto* value = dynamic_cast<SliceExpr*>(expression)) {
                substituteExpr(value->object.get(), bindings);
                substituteExpr(value->start.get(), bindings);
                substituteExpr(value->end.get(), bindings);
            } else if (auto* value = dynamic_cast<UnaryExpr*>(expression)) {
                substituteExpr(value->rhs.get(), bindings);
            } else if (auto* value = dynamic_cast<BinaryExpr*>(expression)) {
                substituteExpr(value->lhs.get(), bindings);
                substituteExpr(value->rhs.get(), bindings);
            } else if (auto* value = dynamic_cast<CallExpr*>(expression)) {
                for (auto& argument : value->args)
                    substituteExpr(argument.get(), bindings);
            } else if (auto* value = dynamic_cast<MemberExpr*>(expression)) {
                substituteExpr(value->object.get(), bindings);
            } else if (auto* value = dynamic_cast<StructInitExpr*>(expression)) {
                if (bindings.contains(value->typeName))
                    value->typeName = describeType(bindings.at(value->typeName));
                for (auto& field : value->fields)
                    substituteExpr(field.second.get(), bindings);
            }
        }

        void substituteBlock(Block* block, const TypeBindings& bindings) {
            if (!block)
                return;
            for (auto& statement : block->statements) {
                if (auto* let = dynamic_cast<LetStmt*>(statement.get())) {
                    substituteType(let->type, bindings);
                    substituteExpr(let->init.get(), bindings);
                } else if (auto* assign = dynamic_cast<AssignStmt*>(statement.get())) {
                    substituteExpr(assign->value.get(), bindings);
                } else if (auto* assign = dynamic_cast<MemberAssignStmt*>(statement.get())) {
                    substituteExpr(assign->object.get(), bindings);
                    substituteExpr(assign->value.get(), bindings);
                } else if (auto* assign = dynamic_cast<IndexAssignStmt*>(statement.get())) {
                    substituteExpr(assign->object.get(), bindings);
                    substituteExpr(assign->index.get(), bindings);
                    substituteExpr(assign->value.get(), bindings);
                } else if (auto* assign = dynamic_cast<DerefAssignStmt*>(statement.get())) {
                    substituteExpr(assign->target.get(), bindings);
                    substituteExpr(assign->value.get(), bindings);
                } else if (auto* expression = dynamic_cast<ExprStmt*>(statement.get())) {
                    substituteExpr(expression->expr.get(), bindings);
                } else if (auto* defer = dynamic_cast<DeferStmt*>(statement.get())) {
                    substituteExpr(defer->call.get(), bindings);
                } else if (auto* result = dynamic_cast<ReturnStmt*>(statement.get())) {
                    substituteExpr(result->expr.get(), bindings);
                } else if (auto* branch = dynamic_cast<IfStmt*>(statement.get())) {
                    substituteExpr(branch->cond.get(), bindings);
                    substituteBlock(branch->thenBlock.get(), bindings);
                    substituteBlock(branch->elseBlock.get(), bindings);
                } else if (auto* loop = dynamic_cast<WhileStmt*>(statement.get())) {
                    substituteExpr(loop->cond.get(), bindings);
                    substituteBlock(loop->body.get(), bindings);
                } else if (auto* loop = dynamic_cast<ForStmt*>(statement.get())) {
                    substituteExpr(loop->start.get(), bindings);
                    substituteExpr(loop->rangeEnd.get(), bindings);
                    substituteExpr(loop->collection.get(), bindings);
                    substituteBlock(loop->body.get(), bindings);
                } else if (auto* match = dynamic_cast<MatchStmt*>(statement.get())) {
                    substituteExpr(match->value.get(), bindings);
                    for (auto& arm : match->arms) {
                        substituteExpr(arm.pattern.get(), bindings);
                        substituteExpr(arm.rangeEnd.get(), bindings);
                        substituteExpr(arm.guard.get(), bindings);
                        substituteBlock(arm.body.get(), bindings);
                    }
                }
            }
        }

        static void walkExprCalls(Expr* expression, const std::function<void(CallExpr&)>& visit) {
            if (!expression)
                return;
            if (auto* value = dynamic_cast<EnumVariantExpr*>(expression)) {
                walkExprCalls(value->payload.get(), visit);
            } else if (auto* value = dynamic_cast<TryExpr*>(expression)) {
                walkExprCalls(value->expr.get(), visit);
            } else if (auto* value = dynamic_cast<ArrayExpr*>(expression)) {
                for (auto& element : value->elements)
                    walkExprCalls(element.get(), visit);
            } else if (auto* value = dynamic_cast<IndexExpr*>(expression)) {
                walkExprCalls(value->object.get(), visit);
                walkExprCalls(value->index.get(), visit);
            } else if (auto* value = dynamic_cast<SliceExpr*>(expression)) {
                walkExprCalls(value->object.get(), visit);
                walkExprCalls(value->start.get(), visit);
                walkExprCalls(value->end.get(), visit);
            } else if (auto* value = dynamic_cast<UnaryExpr*>(expression)) {
                walkExprCalls(value->rhs.get(), visit);
            } else if (auto* value = dynamic_cast<BinaryExpr*>(expression)) {
                walkExprCalls(value->lhs.get(), visit);
                walkExprCalls(value->rhs.get(), visit);
            } else if (auto* value = dynamic_cast<CallExpr*>(expression)) {
                visit(*value);
                for (auto& argument : value->args)
                    walkExprCalls(argument.get(), visit);
            } else if (auto* value = dynamic_cast<MemberExpr*>(expression)) {
                walkExprCalls(value->object.get(), visit);
            } else if (auto* value = dynamic_cast<StructInitExpr*>(expression)) {
                for (auto& field : value->fields)
                    walkExprCalls(field.second.get(), visit);
            }
        }

        void walkCalls(Block& block, const std::function<void(CallExpr&)>& visit) {
            for (auto& statement : block.statements) {
                if (auto* let = dynamic_cast<LetStmt*>(statement.get())) {
                    walkExprCalls(let->init.get(), visit);
                } else if (auto* assign = dynamic_cast<AssignStmt*>(statement.get())) {
                    walkExprCalls(assign->value.get(), visit);
                } else if (auto* assign = dynamic_cast<MemberAssignStmt*>(statement.get())) {
                    walkExprCalls(assign->object.get(), visit);
                    walkExprCalls(assign->value.get(), visit);
                } else if (auto* assign = dynamic_cast<IndexAssignStmt*>(statement.get())) {
                    walkExprCalls(assign->object.get(), visit);
                    walkExprCalls(assign->index.get(), visit);
                    walkExprCalls(assign->value.get(), visit);
                } else if (auto* assign = dynamic_cast<DerefAssignStmt*>(statement.get())) {
                    walkExprCalls(assign->target.get(), visit);
                    walkExprCalls(assign->value.get(), visit);
                } else if (auto* expression = dynamic_cast<ExprStmt*>(statement.get())) {
                    walkExprCalls(expression->expr.get(), visit);
                } else if (auto* defer = dynamic_cast<DeferStmt*>(statement.get())) {
                    walkExprCalls(defer->call.get(), visit);
                } else if (auto* result = dynamic_cast<ReturnStmt*>(statement.get())) {
                    walkExprCalls(result->expr.get(), visit);
                } else if (auto* branch = dynamic_cast<IfStmt*>(statement.get())) {
                    walkExprCalls(branch->cond.get(), visit);
                    if (branch->thenBlock)
                        walkCalls(*branch->thenBlock, visit);
                    if (branch->elseBlock)
                        walkCalls(*branch->elseBlock, visit);
                } else if (auto* loop = dynamic_cast<WhileStmt*>(statement.get())) {
                    walkExprCalls(loop->cond.get(), visit);
                    if (loop->body)
                        walkCalls(*loop->body, visit);
                } else if (auto* loop = dynamic_cast<ForStmt*>(statement.get())) {
                    walkExprCalls(loop->start.get(), visit);
                    walkExprCalls(loop->rangeEnd.get(), visit);
                    walkExprCalls(loop->collection.get(), visit);
                    if (loop->body)
                        walkCalls(*loop->body, visit);
                } else if (auto* match = dynamic_cast<MatchStmt*>(statement.get())) {
                    walkExprCalls(match->value.get(), visit);
                    for (auto& arm : match->arms) {
                        walkExprCalls(arm.pattern.get(), visit);
                        walkExprCalls(arm.rangeEnd.get(), visit);
                        walkExprCalls(arm.guard.get(), visit);
                        if (arm.body)
                            walkCalls(*arm.body, visit);
                    }
                } else if (auto* nested = dynamic_cast<Block*>(statement.get())) {
                    walkCalls(*nested, visit);
                }
            }
        }

        std::optional<Type> inferExprType(const Expr* expression,
                                          const std::map<std::string, Type>& locals) {
            if (!expression)
                return std::nullopt;
            if (const auto* value = dynamic_cast<const IntExpr*>(expression))
                return value->literalType;
            if (const auto* value = dynamic_cast<const FloatExpr*>(expression))
                return value->literalType;
            if (dynamic_cast<const BoolExpr*>(expression))
                return Type::boolean();
            if (dynamic_cast<const StringExpr*>(expression))
                return Type::string();
            if (const auto* value = dynamic_cast<const VarExpr*>(expression)) {
                const auto found = locals.find(value->name);
                return found == locals.end() ? std::nullopt : std::optional<Type>(found->second);
            }
            if (const auto* value = dynamic_cast<const UnaryExpr*>(expression))
                return inferExprType(value->rhs.get(), locals);
            if (const auto* value = dynamic_cast<const BinaryExpr*>(expression)) {
                const auto left = inferExprType(value->lhs.get(), locals);
                if (left)
                    return left;
                return inferExprType(value->rhs.get(), locals);
            }
            if (const auto* value = dynamic_cast<const ArrayExpr*>(expression)) {
                if (value->elements.empty())
                    return std::nullopt;
                const auto element = inferExprType(value->elements.front().get(), locals);
                if (!element)
                    return std::nullopt;
                return Type::array(*element, value->elements.size());
            }
            return std::nullopt;
        }

        void collectLocalTypes(Block& block, std::map<std::string, Type>& locals) {
            for (auto& statement : block.statements) {
                if (auto* let = dynamic_cast<LetStmt*>(statement.get())) {
                    if (let->type.kind != TypeKind::Unknown)
                        locals[let->name] = let->type;
                    else if (const auto inferred = inferExprType(let->init.get(), locals))
                        locals[let->name] = *inferred;
                } else if (auto* branch = dynamic_cast<IfStmt*>(statement.get())) {
                    if (branch->thenBlock)
                        collectLocalTypes(*branch->thenBlock, locals);
                    if (branch->elseBlock)
                        collectLocalTypes(*branch->elseBlock, locals);
                } else if (auto* loop = dynamic_cast<WhileStmt*>(statement.get())) {
                    if (loop->body)
                        collectLocalTypes(*loop->body, locals);
                } else if (auto* loop = dynamic_cast<ForStmt*>(statement.get())) {
                    if (loop->body)
                        collectLocalTypes(*loop->body, locals);
                } else if (auto* nested = dynamic_cast<Block*>(statement.get())) {
                    collectLocalTypes(*nested, locals);
                }
            }
        }

        std::string specializeName(const std::string& name,
                                   const TypeBindings& bindings,
                                   const std::vector<std::string>& typeParams) {
            std::string result = name;
            for (const auto& parameter : typeParams) {
                result += "__";
                const auto found = bindings.find(parameter);
                const std::string described =
                    found == bindings.end() ? "unknown" : describeType(found->second);
                for (const char character : described)
                    result += std::isalnum(static_cast<unsigned char>(character)) ? character : '_';
            }
            return result;
        }

        // A binding that still contains a type parameter cannot be emitted;
        // it will become concrete once the enclosing specialization is built.
        static bool containsTypeParam(const Type& type) {
            if (type.kind == TypeKind::TypeParam)
                return true;
            if (type.pointee && containsTypeParam(*type.pointee))
                return true;
            return type.element && containsTypeParam(*type.element);
        }

        static void unify(const Type& pattern, const Type& actual, TypeBindings& bindings) {
            if (pattern.kind == TypeKind::TypeParam) {
                if (!containsTypeParam(actual))
                    bindings[pattern.name] = actual;
                return;
            }
            if (pattern.kind != actual.kind)
                return;
            if (pattern.kind == TypeKind::Pointer && pattern.pointee && actual.pointee)
                unify(*pattern.pointee, *actual.pointee, bindings);
            if ((pattern.kind == TypeKind::Array || pattern.kind == TypeKind::Slice ||
                 pattern.kind == TypeKind::MutableSlice) &&
                pattern.element && actual.element) {
                if (pattern.kind != TypeKind::Array || pattern.arraySize == actual.arraySize)
                    unify(*pattern.element, *actual.element, bindings);
            }
        }

    } // namespace generics

    using namespace generics;

    std::size_t SemanticAnalyzer::instantiateGenerics(Program& program) {
        std::size_t created = 0;
        for (std::size_t round = 0; round < 256; ++round) {
            bool changed = false;
            const std::size_t available = program.functions.size();
            for (std::size_t index = 0; index < available; ++index) {
                auto& function = program.functions[index];
                if (!function.body || !function.typeParams.empty())
                    continue; // Templates are analyzed through their specializations.

                std::map<std::string, Type> locals;
                for (const auto& parameter : function.params)
                    locals[parameter.name] = parameter.type;
                collectLocalTypes(*function.body, locals);

                walkCalls(*function.body, [&](CallExpr& call) {
                    const auto found = funcs_.find(call.callee);
                    if (found == funcs_.end())
                        return;
                    auto* const templateFunction = &program.functions[found->second];
                    if (templateFunction->typeParams.empty())
                        return;
                    if (templateFunction->params.size() != call.args.size())
                        return; // The normal validation pass reports the arity error.

                    TypeBindings bindings;
                    for (std::size_t argument = 0; argument < call.args.size(); ++argument) {
                        const auto actual = inferExprType(call.args[argument].get(), locals);
                        if (actual)
                            unify(templateFunction->params[argument].type, *actual, bindings);
                    }
                    bool inferenceFailed = false;
                    for (const auto& parameter : templateFunction->typeParams) {
                        if (bindings.contains(parameter))
                            continue;
                        inferenceFailed = true;
                        diagnostics_.push_back(
                            "cannot infer type parameter '" + parameter + "' of '" + call.callee +
                            "' from the call arguments" + sourceLocation(call.span));
                    }
                    if (inferenceFailed)
                        return;

                    const std::string name =
                        specializeName(call.callee, bindings, templateFunction->typeParams);
                    if (!funcs_.contains(name)) {
                        Function specialization;
                        specialization.name = name;
                        specialization.params = templateFunction->params;
                        for (auto& parameter : specialization.params)
                            substituteType(parameter.type, bindings);
                        specialization.ret = templateFunction->ret;
                        substituteType(specialization.ret, bindings);
                        specialization.body = cloneBlock(templateFunction->body.get());
                        substituteBlock(specialization.body.get(), bindings);
                        specialization.span = templateFunction->span;
                        const std::size_t specializationIndex = program.functions.size();
                        program.functions.push_back(std::move(specialization));
                        funcs_[name] = specializationIndex;
                        ++created;
                        changed = true;
                    }
                    call.callee = name;
                });
            }
            if (!changed)
                break;
        }
        return created;
    }

} // namespace npp
