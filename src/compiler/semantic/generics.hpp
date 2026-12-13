#pragma once
#include "ast/ast.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace npp {
    namespace generics {

        using TypeBindings = std::map<std::string, Type>;

        // Deep-copy an expression tree. Nodes own their children through
        // unique_ptr, so the implicit copy constructors cannot be used.
        std::unique_ptr<Expr> cloneExpr(const Expr* expression);
        std::unique_ptr<Block> cloneBlock(const Block* block);
        std::unique_ptr<Stmt> cloneStmt(const Stmt* statement);

        // Replace TypeParam nodes according to `bindings`.
        void substituteType(Type& type, const TypeBindings& bindings);
        void substituteExpr(Expr* expression, const TypeBindings& bindings);
        void substituteBlock(Block* block, const TypeBindings& bindings);

        // Traverse every call in a function body, including nested blocks.
        void walkCalls(Block& block, const std::function<void(CallExpr&)>& visit);

        // Best-effort type of an argument expression for generic inference.
        // Returns std::nullopt when the expression needs full semantic analysis.
        std::optional<Type> inferExprType(const Expr* expression,
                                          const std::map<std::string, Type>& locals);

        // Collect local binding types in source order for inference.
        void collectLocalTypes(Block& block, std::map<std::string, Type>& locals);

        // Stable, readable mangled name for a monomorphized function.
        std::string specializeName(const std::string& name,
                                   const TypeBindings& bindings,
                                   const std::vector<std::string>& typeParams);

    } // namespace generics
} // namespace npp
