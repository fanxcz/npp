#pragma once
#include "ast/ast.hpp"
#include "interp/value.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace npp::interp {

    using Env = std::unordered_map<std::string, std::shared_ptr<Value>>;

    class Interp {
        Program& prog_;
        std::unordered_map<std::string, Function*> funcs_;
        std::vector<Env> frames_;
        std::vector<std::pair<Expr*, Env>> defers_;
        Value return_;
        bool returned_ = false;
        bool breaking_ = false;
        bool continuing_ = false;
        std::size_t steps_ = 0;
        std::size_t budget_ = 0;
        std::unordered_map<std::string, std::function<Value(std::vector<Value>&)>> natives_;

    public:
        using NativeFn = std::function<Value(std::vector<Value>&)>;

        explicit Interp(Program& program);
        Value run();
        Value call_named(const std::string& name, std::vector<Value>& args);
        void set_budget(std::size_t budget);
        std::size_t steps() const;
        void register_native(const std::string& name, NativeFn fn);
        Env globals() const;
        void restore(const Env& saved);

    private:
        Value eval(Expr* e);
        Value binop(TokenKind op,
                    const Value& l,
                    const Value& r,
                    const SourceSpan& span,
                    TypeKind kind = TypeKind::I64);
        void exec(Stmt* s);
        void execBlock(Block* b);
        Value call(const std::string& name, std::vector<Value>& args);
        Value& lookup(const std::string& name);
        std::shared_ptr<Value> slot(const std::string& name);
        void runDefers();
    };

} // namespace npp::interp
