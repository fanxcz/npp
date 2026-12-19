#include "easyasm_ir.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace npp::backend::easyasm::ir {
namespace {

struct FunctionInfo {
    Type result;
    std::size_t parameters = 0;
};

class Lowerer {
public:
    Result run(const npp::Program& source) {
        for (const auto& function : source.functions) {
            if (function.typeParams.empty() && !function.external) {
                signatures_.emplace(function.name,
                    FunctionInfo{function.ret, function.params.size()});
                functions_.emplace(function.name, &function);
            }
        }

        const auto main = signatures_.find("main");
        if (main == signatures_.end()) {
            fail("expected a defined fn main() entry point");
        } else if (main->second.parameters != 0) {
            fail("fn main must have zero parameters in this backend milestone");
        } else if (main->second.result.kind != TypeKind::Void &&
                   main->second.result.kind != TypeKind::I64 &&
                   main->second.result.kind != TypeKind::Bool) {
            fail("fn main must return void, i64, or bool");
        }
        if (!error_.empty()) {
            result_.error = error_;
            return std::move(result_);
        }

        collectReachableFunctions();
        if (!error_.empty()) {
            result_.error = error_;
            return std::move(result_);
        }

        for (const auto& function : source.functions) {
            if (!reachable_.contains(function.name) ||
                !function.typeParams.empty() || function.external)
                continue;
            if (!function.body) {
                fail("function '" + function.name + "' has no body");
                break;
            }
            if (function.params.size() > 6) {
                fail("function '" + function.name +
                     "' has more than six parameters; stack-passed arguments are not supported");
                break;
            }
            if (!supportedType(function.ret)) {
                fail("function '" + function.name +
                     "' uses a return type not supported by the EasyASM backend");
                break;
            }
            Function output;
            output.name = function.name;
            output.return_type = function.ret;
            for (const auto& parameter : function.params) {
                if (!supportedType(parameter.type)) {
                    fail("parameter '" + parameter.name + "' in '" + function.name +
                         "' has an unsupported type");
                    break;
                }
                if (output.local_slots.contains(parameter.name)) {
                    fail("duplicate parameter '" + parameter.name + "'");
                    break;
                }
                output.parameters.push_back(parameter.name);
                output.local_slots.emplace(parameter.name, output.local_slot_count++);
                output.local_types.emplace(parameter.name, parameter.type.kind);
            }
            if (!error_.empty())
                break;
            collectLocals(function.body.get(), output);
            if (!error_.empty())
                break;
            current_ = &output;
            loops_.clear();
            lowerBlock(function.body.get());
            if (!error_.empty())
                break;
            if (output.instructions.empty() ||
                output.instructions.back().op != Op::Return) {
                Instruction ret;
                ret.op = Op::Return;
                ret.immediate = 0;
                output.instructions.push_back(std::move(ret));
            }
            result_.program.functions.push_back(std::move(output));
            current_ = nullptr;
        }
        result_.error = error_;
        return std::move(result_);
    }

private:
    Result result_;
    std::string error_;
    std::unordered_map<std::string, FunctionInfo> signatures_;
    std::unordered_map<std::string, const npp::Function*> functions_;
    std::set<std::string> reachable_;
    Function* current_ = nullptr;
    std::vector<std::pair<std::string, std::string>> loops_;
    unsigned label_id_ = 0;

    void fail(std::string message) {
        if (error_.empty())
            error_ = "EasyASM IR: " + std::move(message);
    }

    static bool supportedType(const Type& type) {
        return type.kind == TypeKind::Void || type.kind == TypeKind::I64 ||
               type.kind == TypeKind::Bool || type.kind == TypeKind::String;
    }

    std::string label(const char* prefix) {
        return "npp_" + std::string(prefix) + "_" + std::to_string(label_id_++);
    }

    int reg() { return current_->virtual_register_count++; }

    void emit(Instruction instruction) {
        current_->instructions.push_back(std::move(instruction));
    }

    void emitLabel(const std::string& name) {
        Instruction instruction;
        instruction.op = Op::Label;
        instruction.symbol = name;
        emit(std::move(instruction));
    }

    void emitJump(Op op, const std::string& name, int condition = -1) {
        Instruction instruction;
        instruction.op = op;
        instruction.symbol = name;
        instruction.lhs = condition;
        emit(std::move(instruction));
    }

    void collectCallsExpr(const Expr* expr, std::set<std::string>& calls) const {
        if (!expr)
            return;
        if (const auto* call = dynamic_cast<const CallExpr*>(expr)) {
            if (call->callee != "print")
                calls.insert(call->callee);
            for (const auto& argument : call->args)
                collectCallsExpr(argument.get(), calls);
        } else if (const auto* unary = dynamic_cast<const UnaryExpr*>(expr)) {
            collectCallsExpr(unary->rhs.get(), calls);
        } else if (const auto* binaryExpr = dynamic_cast<const BinaryExpr*>(expr)) {
            collectCallsExpr(binaryExpr->lhs.get(), calls);
            collectCallsExpr(binaryExpr->rhs.get(), calls);
        } else if (const auto* member = dynamic_cast<const MemberExpr*>(expr)) {
            collectCallsExpr(member->object.get(), calls);
        } else if (const auto* index = dynamic_cast<const IndexExpr*>(expr)) {
            collectCallsExpr(index->object.get(), calls);
            collectCallsExpr(index->index.get(), calls);
        } else if (const auto* slice = dynamic_cast<const SliceExpr*>(expr)) {
            collectCallsExpr(slice->object.get(), calls);
            collectCallsExpr(slice->start.get(), calls);
            collectCallsExpr(slice->end.get(), calls);
        } else if (const auto* array = dynamic_cast<const ArrayExpr*>(expr)) {
            for (const auto& element : array->elements)
                collectCallsExpr(element.get(), calls);
        } else if (const auto* init = dynamic_cast<const StructInitExpr*>(expr)) {
            for (const auto& field : init->fields)
                collectCallsExpr(field.second.get(), calls);
        } else if (const auto* variant = dynamic_cast<const EnumVariantExpr*>(expr)) {
            collectCallsExpr(variant->payload.get(), calls);
        } else if (const auto* attempt = dynamic_cast<const TryExpr*>(expr)) {
            collectCallsExpr(attempt->expr.get(), calls);
        }
    }

    void collectCallsStmt(const Stmt* statement, std::set<std::string>& calls) const {
        if (!statement)
            return;
        if (const auto* block = dynamic_cast<const Block*>(statement)) {
            for (const auto& child : block->statements)
                collectCallsStmt(child.get(), calls);
        } else if (const auto* local = dynamic_cast<const LetStmt*>(statement)) {
            collectCallsExpr(local->init.get(), calls);
        } else if (const auto* assignment = dynamic_cast<const AssignStmt*>(statement)) {
            collectCallsExpr(assignment->value.get(), calls);
        } else if (const auto* assignment = dynamic_cast<const MemberAssignStmt*>(statement)) {
            collectCallsExpr(assignment->object.get(), calls);
            collectCallsExpr(assignment->value.get(), calls);
        } else if (const auto* assignment = dynamic_cast<const IndexAssignStmt*>(statement)) {
            collectCallsExpr(assignment->object.get(), calls);
            collectCallsExpr(assignment->index.get(), calls);
            collectCallsExpr(assignment->value.get(), calls);
        } else if (const auto* assignment = dynamic_cast<const DerefAssignStmt*>(statement)) {
            collectCallsExpr(assignment->target.get(), calls);
            collectCallsExpr(assignment->value.get(), calls);
        } else if (const auto* expression = dynamic_cast<const ExprStmt*>(statement)) {
            collectCallsExpr(expression->expr.get(), calls);
        } else if (const auto* deferred = dynamic_cast<const DeferStmt*>(statement)) {
            collectCallsExpr(deferred->call.get(), calls);
        } else if (const auto* ret = dynamic_cast<const ReturnStmt*>(statement)) {
            collectCallsExpr(ret->expr.get(), calls);
        } else if (const auto* branch = dynamic_cast<const IfStmt*>(statement)) {
            collectCallsExpr(branch->cond.get(), calls);
            collectCallsStmt(branch->thenBlock.get(), calls);
            collectCallsStmt(branch->elseBlock.get(), calls);
        } else if (const auto* loop = dynamic_cast<const WhileStmt*>(statement)) {
            collectCallsExpr(loop->cond.get(), calls);
            collectCallsStmt(loop->body.get(), calls);
        } else if (const auto* loop = dynamic_cast<const ForStmt*>(statement)) {
            collectCallsExpr(loop->start.get(), calls);
            collectCallsExpr(loop->rangeEnd.get(), calls);
            collectCallsExpr(loop->collection.get(), calls);
            collectCallsStmt(loop->body.get(), calls);
        } else if (const auto* match = dynamic_cast<const MatchStmt*>(statement)) {
            collectCallsExpr(match->value.get(), calls);
            for (const auto& arm : match->arms) {
                collectCallsExpr(arm.pattern.get(), calls);
                collectCallsExpr(arm.rangeEnd.get(), calls);
                collectCallsExpr(arm.guard.get(), calls);
                collectCallsStmt(arm.body.get(), calls);
            }
        }
    }

    void collectReachableFunctions() {
        std::vector<std::string> pending{"main"};
        while (!pending.empty() && error_.empty()) {
            std::string name = std::move(pending.back());
            pending.pop_back();
            if (!reachable_.insert(name).second)
                continue;
            const auto found = functions_.find(name);
            if (found == functions_.end())
                continue;
            std::set<std::string> calls;
            collectCallsStmt(found->second->body.get(), calls);
            for (const auto& called : calls) {
                if (functions_.contains(called) && !reachable_.contains(called))
                    pending.push_back(called);
            }
        }
    }

    void collectLocals(const Block* block, Function& output) {
        if (!block || !error_.empty())
            return;
        for (const auto& statement : block->statements) {
            if (const auto* local = dynamic_cast<const LetStmt*>(statement.get())) {
                if (!supportedType(local->type)) {
                    fail("local '" + local->name + "' has an unsupported type");
                    return;
                }
                if (!output.local_slots.contains(local->name))
                    output.local_slots.emplace(local->name, output.local_slot_count++);
                output.local_types[local->name] = local->type.kind;
            } else if (const auto* nested = dynamic_cast<const Block*>(statement.get())) {
                collectLocals(nested, output);
            } else if (const auto* branch = dynamic_cast<const IfStmt*>(statement.get())) {
                collectLocals(branch->thenBlock.get(), output);
                collectLocals(branch->elseBlock.get(), output);
            } else if (const auto* loop = dynamic_cast<const WhileStmt*>(statement.get())) {
                collectLocals(loop->body.get(), output);
            } else if (const auto* loop = dynamic_cast<const ForStmt*>(statement.get())) {
                if (!loop->rangeEnd) {
                    fail("only integer range for-loops are supported in this backend milestone");
                    return;
                }
                if (!output.local_slots.contains(loop->name))
                    output.local_slots.emplace(loop->name, output.local_slot_count++);
                output.local_types[loop->name] = TypeKind::I64;
                const std::string limit = "__easyasm_for_limit_" +
                                          std::to_string(output.local_slot_count);
                output.local_slots.emplace(limit, output.local_slot_count++);
                for_limits_[loop] = limit;
                collectLocals(loop->body.get(), output);
            } else if (const auto* match = dynamic_cast<const MatchStmt*>(statement.get())) {
                (void)match;
                fail("match statements are not yet supported by the EasyASM IR backend");
                return;
            }
        }
    }

    std::unordered_map<const ForStmt*, std::string> for_limits_;

    int constant(std::int64_t value) {
        Instruction instruction;
        instruction.op = Op::Constant;
        instruction.dst = reg();
        instruction.immediate = value;
        emit(std::move(instruction));
        return current_->instructions.back().dst;
    }

    int expression(const Expr* expr) {
        if (!expr || !error_.empty())
            return -1;
        if (const auto* integer = dynamic_cast<const IntExpr*>(expr)) {
            if (integer->value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) &&
                !integer->negative) {
                fail("unsigned 64-bit literals above INT64_MAX are not supported yet");
                return -1;
            }
            const auto bits = integer->negative
                ? std::uint64_t{0} - integer->value : integer->value;
            return constant(std::bit_cast<std::int64_t>(bits));
        }
        if (const auto* boolean = dynamic_cast<const BoolExpr*>(expr))
            return constant(boolean->value ? 1 : 0);
        if (const auto* string = dynamic_cast<const StringExpr*>(expr)) {
            if (string->value.find('\0') != std::string::npos) {
                fail("embedded NUL bytes in string values are not supported by the C-string runtime representation");
                return -1;
            }
            const std::string name = internString(string->value + '\0');
            Instruction instruction;
            instruction.op = Op::StringAddress;
            instruction.dst = reg();
            instruction.symbol = name;
            emit(std::move(instruction));
            return current_->instructions.back().dst;
        }
        if (const auto* variable = dynamic_cast<const VarExpr*>(expr)) {
            const auto slot = current_->local_slots.find(variable->name);
            if (slot == current_->local_slots.end()) {
                fail("unknown local variable '" + variable->name + "'");
                return -1;
            }
            Instruction instruction;
            instruction.op = Op::LoadLocal;
            instruction.dst = reg();
            instruction.local = slot->second;
            emit(std::move(instruction));
            return current_->instructions.back().dst;
        }
        if (const auto* unary = dynamic_cast<const UnaryExpr*>(expr)) {
            if (unary->op == TokenKind::Minus) {
                const int value = expression(unary->rhs.get());
                const int zero = constant(0);
                return binary(TokenKind::Minus, zero, value);
            }
            if (unary->op == TokenKind::Bang) {
                Instruction instruction;
                instruction.op = Op::LogicalNot;
                instruction.dst = reg();
                instruction.lhs = expression(unary->rhs.get());
                emit(std::move(instruction));
                return current_->instructions.back().dst;
            }
            fail("unsupported unary operator in expression");
            return -1;
        }
        if (const auto* binaryExpr = dynamic_cast<const BinaryExpr*>(expr)) {
            if (binaryExpr->op == TokenKind::AndAnd ||
                binaryExpr->op == TokenKind::OrOr) {
                const int result = reg();
                const std::string shortLabel = label("logic_short");
                const std::string endLabel = label("logic_end");
                const int lhs = expression(binaryExpr->lhs.get());
                emitJump(binaryExpr->op == TokenKind::AndAnd
                             ? Op::BranchZero : Op::BranchNonZero,
                         shortLabel, lhs);
                const int rhs = expression(binaryExpr->rhs.get());
                Instruction move;
                move.op = Op::Move;
                move.dst = result;
                move.lhs = rhs;
                emit(std::move(move));
                emitJump(Op::Jump, endLabel);
                emitLabel(shortLabel);
                Instruction shortValue;
                shortValue.op = Op::Constant;
                shortValue.dst = result;
                shortValue.immediate = binaryExpr->op == TokenKind::OrOr ? 1 : 0;
                emit(std::move(shortValue));
                emitLabel(endLabel);
                return result;
            }
            const int lhs = expression(binaryExpr->lhs.get());
            const int rhs = expression(binaryExpr->rhs.get());
            return binary(binaryExpr->op, lhs, rhs);
        }
        if (const auto* call = dynamic_cast<const CallExpr*>(expr)) {
            if (call->callee == "print") {
                if (call->args.size() != 1) {
                    fail("print expects exactly one argument");
                    return -1;
                }
                const Expr* arg = call->args.front().get();
                if (const auto* literal = dynamic_cast<const StringExpr*>(arg)) {
                    const std::string text = literal->value + "\n";
                    const std::string name = internString(text);
                    Instruction instruction;
                    instruction.op = Op::PrintString;
                    instruction.symbol = name;
                    instruction.immediate = static_cast<std::int64_t>(text.size());
                    emit(std::move(instruction));
                    return constant(0);
                }
                if (const auto* integer = dynamic_cast<const IntExpr*>(arg)) {
                    if (integer->value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
                        fail("print of u64 values above INT64_MAX is not supported");
                        return -1;
                    }
                    const auto bits = integer->negative
                        ? std::uint64_t{0} - integer->value : integer->value;
                    const std::string text = std::to_string(std::bit_cast<std::int64_t>(bits)) + "\n";
                    const std::string name = internString(text);
                    Instruction instruction;
                    instruction.op = Op::PrintString;
                    instruction.symbol = name;
                    instruction.immediate = static_cast<std::int64_t>(text.size());
                    emit(std::move(instruction));
                    return constant(0);
                }
                if (const auto* boolean = dynamic_cast<const BoolExpr*>(arg)) {
                    const std::string text = boolean->value ? "true\n" : "false\n";
                    const std::string name = internString(text);
                    Instruction instruction;
                    instruction.op = Op::PrintString;
                    instruction.symbol = name;
                    instruction.immediate = static_cast<std::int64_t>(text.size());
                    emit(std::move(instruction));
                    return constant(0);
                }

                const TypeKind kind = inferType(arg);
                const int value = expression(arg);
                Instruction instruction;
                instruction.lhs = value;
                if (kind == TypeKind::String) {
                    instruction.op = Op::PrintCString;
                    instruction.symbol = internString("\n");
                } else if (isIntegerType(kind)) {
                    instruction.op = Op::PrintInteger;
                    instruction.symbol = internString("\n");
                } else if (kind == TypeKind::Bool) {
                    instruction.op = Op::PrintBoolean;
                    instruction.symbol = internString("true\n");
                    instruction.symbol2 = internString("false\n");
                    instruction.immediate = 5;
                    instruction.immediate2 = 6;
                } else {
                    fail("print supports integer, bool, and string values in this backend");
                    return -1;
                }
                emit(std::move(instruction));
                return constant(0);
            }
            const auto signature = signatures_.find(call->callee);
            if (signature == signatures_.end()) {
                fail("unknown function or builtin '" + call->callee + "'");
                return -1;
            }
            if (call->args.size() != signature->second.parameters) {
                fail("argument count mismatch in call to '" + call->callee + "'");
                return -1;
            }
            if (call->args.size() > 6) {
                fail("System V calls with more than six arguments are not supported yet");
                return -1;
            }
            Instruction instruction;
            instruction.op = Op::Call;
            instruction.dst = reg();
            instruction.symbol = call->callee;
            for (const auto& argument : call->args)
                instruction.arguments.push_back(expression(argument.get()));
            emit(std::move(instruction));
            return current_->instructions.back().dst;
        }
        fail("expression kind is not supported by the EasyASM IR backend");
        return -1;
    }

    std::string internString(const std::string& value) {
        const auto found = std::find_if(result_.program.strings.begin(),
            result_.program.strings.end(),
            [&](const auto& item) { return item.second == value; });
        if (found != result_.program.strings.end())
            return found->first;
        const std::string name = "npp_str_" +
            std::to_string(result_.program.strings.size());
        result_.program.strings.emplace(name, value);
        return name;
    }

    TypeKind inferType(const Expr* expr) const {
        if (dynamic_cast<const IntExpr*>(expr))
            return static_cast<const IntExpr*>(expr)->literalType.kind;
        if (dynamic_cast<const BoolExpr*>(expr))
            return TypeKind::Bool;
        if (dynamic_cast<const StringExpr*>(expr))
            return TypeKind::String;
        if (const auto* variable = dynamic_cast<const VarExpr*>(expr)) {
            const auto found = current_->local_types.find(variable->name);
            return found == current_->local_types.end() ? TypeKind::Unknown : found->second;
        }
        if (const auto* unary = dynamic_cast<const UnaryExpr*>(expr))
            return unary->op == TokenKind::Bang ? TypeKind::Bool : inferType(unary->rhs.get());
        if (const auto* binaryExpr = dynamic_cast<const BinaryExpr*>(expr)) {
            switch (binaryExpr->op) {
            case TokenKind::EqualEqual:
            case TokenKind::BangEqual:
            case TokenKind::Less:
            case TokenKind::LessEqual:
            case TokenKind::Greater:
            case TokenKind::GreaterEqual:
            case TokenKind::AndAnd:
            case TokenKind::OrOr:
                return TypeKind::Bool;
            default:
                return inferType(binaryExpr->lhs.get());
            }
        }
        if (const auto* call = dynamic_cast<const CallExpr*>(expr)) {
            const auto found = signatures_.find(call->callee);
            return found == signatures_.end() ? TypeKind::Unknown : found->second.result.kind;
        }
        return TypeKind::Unknown;
    }

    int binary(TokenKind op, int lhs, int rhs) {
        Instruction instruction;
        instruction.dst = reg();
        instruction.lhs = lhs;
        instruction.rhs = rhs;
        switch (op) {
        case TokenKind::Plus: instruction.op = Op::Add; break;
        case TokenKind::Minus: instruction.op = Op::Subtract; break;
        case TokenKind::Star: instruction.op = Op::Multiply; break;
        case TokenKind::Ampersand: instruction.op = Op::BitAnd; break;
        case TokenKind::Pipe: instruction.op = Op::BitOr; break;
        case TokenKind::Caret: instruction.op = Op::BitXor; break;
        case TokenKind::EqualEqual:
        case TokenKind::BangEqual:
        case TokenKind::Less:
        case TokenKind::LessEqual:
        case TokenKind::Greater:
        case TokenKind::GreaterEqual:
            instruction.op = Op::Compare;
            instruction.comparison = op;
            break;
        default:
            fail("binary operator is not supported by the EasyASM IR backend");
            return -1;
        }
        emit(std::move(instruction));
        return current_->instructions.back().dst;
    }

    void lowerBlock(const Block* block) {
        if (!block || !error_.empty())
            return;
        for (const auto& statement : block->statements) {
            lowerStatement(statement.get());
            if (!error_.empty())
                return;
        }
    }

    void lowerStatement(const Stmt* statement) {
        if (const auto* block = dynamic_cast<const Block*>(statement)) {
            lowerBlock(block);
            return;
        }
        if (const auto* local = dynamic_cast<const LetStmt*>(statement)) {
            if (!local->init)
                return;
            const int value = expression(local->init.get());
            Instruction store;
            store.op = Op::StoreLocal;
            store.local = current_->local_slots.at(local->name);
            store.lhs = value;
            emit(std::move(store));
            return;
        }
        if (const auto* assignment = dynamic_cast<const AssignStmt*>(statement)) {
            const int value = expression(assignment->value.get());
            const auto slot = current_->local_slots.find(assignment->name);
            if (slot == current_->local_slots.end()) {
                fail("assignment to unknown local '" + assignment->name + "'");
                return;
            }
            Instruction store;
            store.op = Op::StoreLocal;
            store.local = slot->second;
            store.lhs = value;
            emit(std::move(store));
            return;
        }
        if (const auto* expr = dynamic_cast<const ExprStmt*>(statement)) {
            (void)expression(expr->expr.get());
            return;
        }
        if (const auto* ret = dynamic_cast<const ReturnStmt*>(statement)) {
            Instruction instruction;
            instruction.op = Op::Return;
            instruction.lhs = ret->expr ? expression(ret->expr.get()) : -1;
            emit(std::move(instruction));
            return;
        }
        if (const auto* branch = dynamic_cast<const IfStmt*>(statement)) {
            const std::string otherwise = label("if_else");
            const std::string done = label("if_done");
            const int condition = expression(branch->cond.get());
            emitJump(Op::BranchZero, otherwise, condition);
            lowerBlock(branch->thenBlock.get());
            emitJump(Op::Jump, done);
            emitLabel(otherwise);
            lowerBlock(branch->elseBlock.get());
            emitLabel(done);
            return;
        }
        if (const auto* loop = dynamic_cast<const WhileStmt*>(statement)) {
            const std::string conditionLabel = label("while_cond");
            const std::string endLabel = label("while_end");
            emitLabel(conditionLabel);
            const int condition = expression(loop->cond.get());
            emitJump(Op::BranchZero, endLabel, condition);
            loops_.emplace_back(endLabel, conditionLabel);
            lowerBlock(loop->body.get());
            loops_.pop_back();
            emitJump(Op::Jump, conditionLabel);
            emitLabel(endLabel);
            return;
        }
        if (const auto* loop = dynamic_cast<const ForStmt*>(statement)) {
            if (!loop->rangeEnd) {
                fail("only integer range for-loops are supported");
                return;
            }
            const auto valueSlot = current_->local_slots.at(loop->name);
            const auto limitSlot = current_->local_slots.at(for_limits_.at(loop));
            const int start = expression(loop->start.get());
            Instruction saveStart;
            saveStart.op = Op::StoreLocal;
            saveStart.local = valueSlot;
            saveStart.lhs = start;
            emit(std::move(saveStart));
            const int limit = expression(loop->rangeEnd.get());
            Instruction saveLimit;
            saveLimit.op = Op::StoreLocal;
            saveLimit.local = limitSlot;
            saveLimit.lhs = limit;
            emit(std::move(saveLimit));
            const std::string conditionLabel = label("for_cond");
            const std::string incrementLabel = label("for_increment");
            const std::string endLabel = label("for_end");
            emitLabel(conditionLabel);
            Instruction loadValue;
            loadValue.op = Op::LoadLocal;
            loadValue.dst = reg();
            loadValue.local = valueSlot;
            emit(std::move(loadValue));
            Instruction loadLimit;
            loadLimit.op = Op::LoadLocal;
            loadLimit.dst = reg();
            loadLimit.local = limitSlot;
            emit(std::move(loadLimit));
            const int condition = binary(TokenKind::Less,
                current_->instructions[current_->instructions.size()-2].dst,
                current_->instructions.back().dst);
            emitJump(Op::BranchZero, endLabel, condition);
            loops_.emplace_back(endLabel, incrementLabel);
            lowerBlock(loop->body.get());
            loops_.pop_back();
            emitLabel(incrementLabel);
            Instruction currentValue;
            currentValue.op = Op::LoadLocal;
            currentValue.dst = reg();
            currentValue.local = valueSlot;
            emit(std::move(currentValue));
            const int one = constant(1);
            const int next = binary(TokenKind::Plus,
                current_->instructions[current_->instructions.size()-2].dst, one);
            Instruction saveNext;
            saveNext.op = Op::StoreLocal;
            saveNext.local = valueSlot;
            saveNext.lhs = next;
            emit(std::move(saveNext));
            emitJump(Op::Jump, conditionLabel);
            emitLabel(endLabel);
            return;
        }
        if (dynamic_cast<const BreakStmt*>(statement)) {
            if (loops_.empty()) {
                fail("break used outside a loop");
                return;
            }
            emitJump(Op::Jump, loops_.back().first);
            return;
        }
        if (dynamic_cast<const ContinueStmt*>(statement)) {
            if (loops_.empty()) {
                fail("continue used outside a loop");
                return;
            }
            emitJump(Op::Jump, loops_.back().second);
            return;
        }
        fail("statement kind is not supported by the EasyASM IR backend");
    }
};

} // namespace

Result lower(const npp::Program& source) {
    Lowerer lowerer;
    return lowerer.run(source);
}

} // namespace npp::backend::easyasm::ir
