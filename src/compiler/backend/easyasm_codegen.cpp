#include "easyasm_codegen.hpp"

#include "easyasm_adapter.hpp"
#include "easyasm_ir.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace npp::backend::easyasm {
namespace {

using ir::Function;
using ir::Instruction;
using ir::Op;

constexpr std::array<const char*, 6> kArgumentRegisters = {
    "rdi", "rsi", "rdx", "rcx", "r8", "r9"
};
constexpr std::array<const char*, 5> kSavedRegisters = {
    "rbx", "r12", "r13", "r14", "r15"
};

struct Interval {
    int value = -1;
    int first = std::numeric_limits<int>::max();
    int last = -1;
};

struct Allocation {
    int physical = -1;
    std::size_t spill = 0;
};

struct FunctionLayout {
    std::vector<Allocation> values;
    std::vector<int> saved;
    std::size_t spill_count = 0;
    std::size_t frame_bytes = 0;
};

std::string functionLabel(const std::string& name) {
    return "npp_fn_" + name;
}

FunctionLayout allocateRegisters(const Function& function) {
    std::vector<Interval> intervals(
        static_cast<std::size_t>(function.virtual_register_count));
    for (int i = 0; i < function.virtual_register_count; ++i)
        intervals[static_cast<std::size_t>(i)].value = i;

    auto use = [&](int value, int position) {
        if (value < 0 || value >= function.virtual_register_count)
            return;
        auto& interval = intervals[static_cast<std::size_t>(value)];
        interval.first = std::min(interval.first, position);
        interval.last = std::max(interval.last, position);
    };

    for (std::size_t position = 0; position < function.instructions.size(); ++position) {
        const auto& instruction = function.instructions[position];
        const int p = static_cast<int>(position);
        if (instruction.dst >= 0)
            use(instruction.dst, p);
        use(instruction.lhs, p);
        use(instruction.rhs, p);
        for (const int argument : instruction.arguments)
            use(argument, p);
    }

    std::vector<Interval> ordered;
    for (const auto& interval : intervals) {
        if (interval.first != std::numeric_limits<int>::max())
            ordered.push_back(interval);
    }
    std::sort(ordered.begin(), ordered.end(), [](const Interval& a, const Interval& b) {
        if (a.first != b.first)
            return a.first < b.first;
        return a.value < b.value;
    });

    FunctionLayout layout;
    layout.values.resize(static_cast<std::size_t>(function.virtual_register_count));
    struct Active { int end; int physical; int value; };
    std::vector<Active> active;
    std::vector<int> freeRegisters{0, 1, 2, 3, 4};
    std::size_t nextSpill = 0;

    auto spill = [&](int value) {
        auto& allocation = layout.values[static_cast<std::size_t>(value)];
        allocation.physical = -1;
        allocation.spill = nextSpill++;
    };

    for (const auto& current : ordered) {
        active.erase(std::remove_if(active.begin(), active.end(), [&](const Active& item) {
            if (item.end >= current.first)
                return false;
            freeRegisters.push_back(item.physical);
            return true;
        }), active.end());

        if (!freeRegisters.empty()) {
            const int physical = freeRegisters.back();
            freeRegisters.pop_back();
            layout.values[static_cast<std::size_t>(current.value)].physical = physical;
            active.push_back({current.last, physical, current.value});
            continue;
        }

        const auto farthest = std::max_element(active.begin(), active.end(),
            [](const Active& a, const Active& b) { return a.end < b.end; });
        if (farthest != active.end() && farthest->end > current.last) {
            const int physical = farthest->physical;
            spill(farthest->value);
            *farthest = {current.last, physical, current.value};
            layout.values[static_cast<std::size_t>(current.value)].physical = physical;
        } else {
            spill(current.value);
        }
    }

    layout.spill_count = nextSpill;
    for (const auto& allocation : layout.values) {
        if (allocation.physical >= 0 &&
            std::find(layout.saved.begin(), layout.saved.end(), allocation.physical) == layout.saved.end())
            layout.saved.push_back(allocation.physical);
    }
    std::sort(layout.saved.begin(), layout.saved.end());

    const std::size_t stackSlots = function.local_slot_count + layout.spill_count;
    const std::size_t rawBytes = stackSlots * 8;
    layout.frame_bytes = ((rawBytes + 15) / 16) * 16;
    if ((layout.saved.size() & 1u) != 0)
        layout.frame_bytes += 8;
    return layout;
}

class Emitter {
public:
    CodegenResult run(const ir::Program& program) {
        CodegenResult result;
        output_ = ".global _start\n_start:\n"
                  "    call npp_fn_main\n"
                  "    mov rdi, rax\n"
                  "    mov rax, 60\n"
                  "    syscall\n";
        for (const auto& function : program.functions) {
            if (!emitFunction(function, result.error))
                return result;
        }
        if (!program.strings.empty()) {
            output_ += "npp_data_begin:\n";
            for (const auto& [name, value] : program.strings) {
                output_ += name + ":\n";
                output_ += "    db ";
                if (value.empty()) {
                    output_ += "0\n";
                } else {
                    for (std::size_t i = 0; i < value.size(); ++i) {
                        if (i)
                            output_ += ", ";
                        output_ += std::to_string(
                            static_cast<unsigned char>(value[i]));
                    }
                    output_ += "\n";
                }
            }
            output_ += "npp_data_end:\n";
        }
        result.assembly = std::move(output_);
        return result;
    }

private:
    std::string output_;
    const Function* current_ = nullptr;
    FunctionLayout layout_;

    std::size_t localOffset(std::size_t slot) const {
        return (layout_.saved.size() + slot + 1) * 8;
    }

    std::size_t spillOffset(std::size_t slot) const {
        return (layout_.saved.size() + current_->local_slot_count + slot + 1) * 8;
    }

    std::string mem(std::size_t offset) const {
        return "[rbp - " + std::to_string(offset) + "]";
    }

    std::string valueRegister(int value) const {
        const auto& allocation = layout_.values.at(static_cast<std::size_t>(value));
        if (allocation.physical < 0)
            return {};
        return kSavedRegisters.at(static_cast<std::size_t>(allocation.physical));
    }

    void loadValue(int value, const char* destination) {
        const auto& allocation = layout_.values.at(static_cast<std::size_t>(value));
        if (allocation.physical >= 0) {
            const auto source = kSavedRegisters.at(
                static_cast<std::size_t>(allocation.physical));
            if (source != destination)
                output_ += "    mov " + std::string(destination) + ", " + source + "\n";
        } else {
            output_ += "    mov " + std::string(destination) + ", " +
                       mem(spillOffset(allocation.spill)) + "\n";
        }
    }

    void storeValue(int value, const char* source) {
        const auto& allocation = layout_.values.at(static_cast<std::size_t>(value));
        if (allocation.physical >= 0) {
            const auto destination = kSavedRegisters.at(
                static_cast<std::size_t>(allocation.physical));
            if (destination != source)
                output_ += "    mov " + destination + ", " + source + "\n";
        } else {
            output_ += "    mov " + mem(spillOffset(allocation.spill)) +
                       ", " + source + "\n";
        }
    }

    void emitCompare(const Instruction& instruction) {
        loadValue(instruction.lhs, "rax");
        loadValue(instruction.rhs, "rcx");
        output_ += "    cmp rax, rcx\n";
        const std::string yes = "npp_cmp_true_" +
            std::to_string(labelCounter_++);
        const std::string done = "npp_cmp_end_" +
            std::to_string(labelCounter_++);
        const char* branch = "je";
        switch (instruction.comparison) {
        case TokenKind::EqualEqual: branch = "je"; break;
        case TokenKind::BangEqual: branch = "jne"; break;
        case TokenKind::Less: branch = "jl"; break;
        case TokenKind::LessEqual: branch = "jle"; break;
        case TokenKind::Greater: branch = "jg"; break;
        case TokenKind::GreaterEqual: branch = "jge"; break;
        default: break;
        }
        output_ += "    " + std::string(branch) + " " + yes + "\n";
        output_ += "    mov rax, 0\n";
        output_ += "    jmp " + done + "\n";
        output_ += yes + ":\n    mov rax, 1\n";
        output_ += done + ":\n";
        storeValue(instruction.dst, "rax");
    }

    bool emitFunction(const Function& function, std::string& error) {
        current_ = &function;
        layout_ = allocateRegisters(function);
        const std::string epilogue = functionLabel(function.name) + "_epilogue";

        output_ += "\n" + functionLabel(function.name) + ":\n";
        output_ += "    push rbp\n    mov rbp, rsp\n";
        for (const int reg : layout_.saved)
            output_ += "    push " + std::string(kSavedRegisters.at(
                static_cast<std::size_t>(reg))) + "\n";
        if (layout_.frame_bytes)
            output_ += "    sub rsp, " + std::to_string(layout_.frame_bytes) + "\n";

        for (std::size_t i = 0; i < function.parameters.size(); ++i) {
            const auto slot = function.local_slots.at(function.parameters[i]);
            output_ += "    mov rax, " + std::string(kArgumentRegisters[i]) + "\n";
            output_ += "    mov " + mem(localOffset(slot)) + ", rax\n";
        }

        for (const auto& instruction : function.instructions) {
            switch (instruction.op) {
            case Op::Constant:
                output_ += "    mov rax, " + std::to_string(instruction.immediate) + "\n";
                storeValue(instruction.dst, "rax");
                break;
            case Op::Move:
                loadValue(instruction.lhs, "rax");
                storeValue(instruction.dst, "rax");
                break;
            case Op::StringAddress:
                output_ += "    lea rax, [rel " + instruction.symbol + "]\n";
                storeValue(instruction.dst, "rax");
                break;
            case Op::LoadLocal:
                output_ += "    mov rax, " + mem(localOffset(instruction.local)) + "\n";
                storeValue(instruction.dst, "rax");
                break;
            case Op::StoreLocal:
                loadValue(instruction.lhs, "rax");
                output_ += "    mov " + mem(localOffset(instruction.local)) + ", rax\n";
                break;
            case Op::Add:
            case Op::Subtract:
            case Op::Multiply:
            case Op::BitAnd:
            case Op::BitOr:
            case Op::BitXor:
                loadValue(instruction.lhs, "rax");
                loadValue(instruction.rhs, "rcx");
                if (instruction.op == Op::Add) output_ += "    add rax, rcx\n";
                if (instruction.op == Op::Subtract) output_ += "    sub rax, rcx\n";
                if (instruction.op == Op::Multiply) output_ += "    imul rax, rcx\n";
                if (instruction.op == Op::BitAnd) output_ += "    and rax, rcx\n";
                if (instruction.op == Op::BitOr) output_ += "    or rax, rcx\n";
                if (instruction.op == Op::BitXor) output_ += "    xor rax, rcx\n";
                storeValue(instruction.dst, "rax");
                break;
            case Op::Compare:
                emitCompare(instruction);
                break;
            case Op::LogicalNot: {
                loadValue(instruction.lhs, "rax");
                output_ += "    cmp rax, 0\n";
                const std::string yes = "npp_not_true_" + std::to_string(labelCounter_++);
                const std::string done = "npp_not_end_" + std::to_string(labelCounter_++);
                output_ += "    je " + yes + "\n    mov rax, 0\n    jmp " + done +
                           "\n" + yes + ":\n    mov rax, 1\n" + done + ":\n";
                storeValue(instruction.dst, "rax");
                break;
            }
            case Op::Call:
                for (std::size_t i = 0; i < instruction.arguments.size(); ++i)
                    loadValue(instruction.arguments[i], kArgumentRegisters[i]);
                output_ += "    call " + functionLabel(instruction.symbol) + "\n";
                storeValue(instruction.dst, "rax");
                break;
            case Op::PrintString:
                output_ += "    lea rsi, [rel " + instruction.symbol + "]\n";
                output_ += "    mov rdx, " + std::to_string(instruction.immediate) + "\n";
                output_ += "    mov rdi, 1\n    mov rax, 1\n    syscall\n";
                break;
            case Op::PrintCString: {
                loadValue(instruction.lhs, "rsi");
                const std::string scan = "npp_strlen_" + std::to_string(labelCounter_++);
                const std::string done = "npp_strlen_done_" + std::to_string(labelCounter_++);
                output_ += "    mov rdx, 0\n" + scan + ":\n";
                output_ += "    movzx rax, byte [rsi + rdx]\n";
                output_ += "    cmp rax, 0\n    je " + done + "\n";
                output_ += "    add rdx, 1\n    jmp " + scan + "\n";
                output_ += done + ":\n";
                output_ += "    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                output_ += "    lea rsi, [rel " + instruction.symbol + "]\n";
                output_ += "    mov rdx, 1\n    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                break;
            }
            case Op::PrintInteger: {
                const std::string loop = "npp_print_i64_loop_" + std::to_string(labelCounter_++);
                const std::string nonnegative = "npp_print_i64_nonnegative_" + std::to_string(labelCounter_++);
                const std::string noSign = "npp_print_i64_no_sign_" + std::to_string(labelCounter_++);
                loadValue(instruction.lhs, "rax");
                output_ += "    sub rsp, 32\n";
                output_ += "    lea rsi, [rsp + 31]\n    mov r8, rsi\n";
                output_ += "    mov r11, 0\n    cmp rax, 0\n    jge " + nonnegative + "\n";
                output_ += "    mov r11, 1\n    xor rcx, rcx\n    sub rcx, rax\n    mov rax, rcx\n";
                output_ += nonnegative + ":\n    mov r10, 10\n";
                output_ += loop + ":\n    xor rdx, rdx\n    div r10\n";
                output_ += "    add rdx, 48\n    movb byte [rsi], dl\n    sub rsi, 1\n";
                output_ += "    cmp rax, 0\n    jne " + loop + "\n";
                output_ += "    cmp r11, 0\n    je " + noSign + "\n";
                output_ += "    mov rax, 45\n    movb byte [rsi], al\n    sub rsi, 1\n";
                output_ += noSign + ":\n    lea rsi, [rsi + 1]\n";
                output_ += "    mov rdx, r8\n    sub rdx, rsi\n    add rdx, 1\n";
                output_ += "    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                output_ += "    add rsp, 32\n";
                output_ += "    lea rsi, [rel " + instruction.symbol + "]\n";
                output_ += "    mov rdx, 1\n    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                break;
            }
            case Op::PrintBoolean: {
                const std::string falseLabel = "npp_print_bool_false_" + std::to_string(labelCounter_++);
                const std::string endLabel = "npp_print_bool_end_" + std::to_string(labelCounter_++);
                loadValue(instruction.lhs, "rax");
                output_ += "    cmp rax, 0\n    je " + falseLabel + "\n";
                output_ += "    lea rsi, [rel " + instruction.symbol + "]\n";
                output_ += "    mov rdx, " + std::to_string(instruction.immediate) + "\n";
                output_ += "    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                output_ += "    jmp " + endLabel + "\n" + falseLabel + ":\n";
                output_ += "    lea rsi, [rel " + instruction.symbol2 + "]\n";
                output_ += "    mov rdx, " + std::to_string(instruction.immediate2) + "\n";
                output_ += "    mov rax, 1\n    mov rdi, 1\n    syscall\n";
                output_ += endLabel + ":\n";
                break;
            }
            case Op::Label:
                output_ += instruction.symbol + ":\n";
                break;
            case Op::Jump:
                output_ += "    jmp " + instruction.symbol + "\n";
                break;
            case Op::BranchZero:
            case Op::BranchNonZero:
                loadValue(instruction.lhs, "rax");
                output_ += "    cmp rax, 0\n";
                output_ += instruction.op == Op::BranchZero ? "    je " : "    jne ";
                output_ += instruction.symbol + "\n";
                break;
            case Op::Return:
                if (instruction.lhs >= 0)
                    loadValue(instruction.lhs, "rax");
                else
                    output_ += "    xor rax, rax\n";
                output_ += "    jmp " + epilogue + "\n";
                break;
            default:
                error = "EasyASM code generator encountered an unknown IR opcode";
                return false;
            }
        }

        output_ += epilogue + ":\n";
        if (layout_.frame_bytes)
            output_ += "    add rsp, " + std::to_string(layout_.frame_bytes) + "\n";
        for (auto it = layout_.saved.rbegin(); it != layout_.saved.rend(); ++it)
            output_ += "    pop " + std::string(kSavedRegisters.at(
                static_cast<std::size_t>(*it))) + "\n";
        output_ += "    pop rbp\n    ret\n";
        current_ = nullptr;
        return true;
    }

    unsigned labelCounter_ = 0;
};

} // namespace

CodegenResult generate(const npp::Program& program) {
    const auto lowered = ir::lower(program);
    if (!lowered) {
        CodegenResult result;
        result.error = lowered.error;
        return result;
    }
    Emitter emitter;
    return emitter.run(lowered.program);
}

} // namespace npp::backend::easyasm
