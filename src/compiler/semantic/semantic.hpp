#pragma once
#include "ast/ast.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
namespace npp {

    struct BorrowOrigin {
        std::size_t scopeDepth = 0;
        std::string binding;
    };

    struct ManagedAllocationState {
        const Expr* allocation = nullptr;
        std::optional<std::size_t> parameter;
        bool freed = false;
    };

    struct Symbol {
        Type type{};
        bool mut = false;
        std::size_t scopeDepth = 0;
        // Tracks the shortest-lived lexical storage reachable through this value.
        // This is deliberately conservative for aggregates and is not a full borrow checker.
        std::optional<BorrowOrigin> borrowedFrom;
        // The syntactic mem_alloc site shared by direct local aliases, when known.
        const Expr* managedAllocation = nullptr;
        std::optional<std::size_t> managedAllocationParameter;
        bool managedAllocationFreed = false;
        // A mutable slice is an exclusive lexical borrow of its source binding.
        bool mutableBorrow = false;
        // Intermediate slice bindings frozen by this borrow. Populated for
        // reborrows (`let sub = mut view[a..b]`): the borrow covers the root
        // storage plus every slice binding on the path to it, so accesses and
        // further borrows through any of them must be rejected while it lives.
        std::vector<std::string> borrowAliases;
    };

    class SemanticAnalyzer {

        // Indices, not pointers: monomorphization appends specializations to
        // Program::functions, which would invalidate stored Function pointers.
        std::unordered_map<std::string, std::size_t> funcs_;
        Program* currentProgram_ = nullptr;

        std::unordered_map<std::string, StructDecl*> structs_;

        std::unordered_map<std::string, EnumDecl*> enums_;

        // Parameter indices whose pointer-bearing values may flow into a function result.
        std::unordered_map<std::string, std::vector<std::size_t>> returnedBorrowParams_;
        std::unordered_map<std::string, std::size_t> currentFunctionParameterIndices_;
        std::vector<std::size_t> currentFunctionReturnBorrowParams_;

        // Managed-handle summaries are intentionally limited to i64 return values
        // and direct parameter effects; opaque external functions remain unknown.
        std::unordered_map<std::string, std::vector<std::size_t>> returnedManagedParams_;
        std::unordered_map<std::string, bool> returnedManagedFresh_;
        std::unordered_map<std::string, bool> returnedManagedFreshFreed_;
        std::unordered_map<std::string, bool> returnedManagedUnknown_;
        std::unordered_map<std::string, std::vector<std::size_t>> freedManagedParams_;
        std::unordered_map<std::string, std::vector<std::size_t>> usedManagedParams_;
        std::vector<std::size_t> currentFunctionReturnManagedParams_;
        std::vector<std::size_t> currentFunctionFreedManagedParams_;
        std::vector<std::size_t> currentFunctionUsedManagedParams_;
        bool currentFunctionReturnManagedFresh_ = false;
        bool currentFunctionReturnManagedFreshFreed_ = false;
        bool currentFunctionReturnManagedUnknown_ = false;

        std::vector<std::string> diagnostics_;

        long long discardCounter_ = 0;
        Type currentFunctionReturnType_ = Type::void_();
        std::size_t scopeDepth_ = 0;
        bool analyzingDeferredCall_ = false;

    public:
        void analyze(Program& p);

    private:
        // Monomorphize every call to a generic function. Appends concrete
        // specializations to the program and rewrites call targets in place.
        // Must run before signature validation and interprocedural summaries.
        std::size_t instantiateGenerics(Program& p);

        Function* findFunction(const std::string& name) const;

        Type expr(Expr* e, std::unordered_map<std::string, Symbol>& env);

        Type exprImpl(Expr* e, std::unordered_map<std::string, Symbol>& env);

        std::optional<BorrowOrigin> pointerOrigin(
            const Expr* e, const std::unordered_map<std::string, Symbol>& env) const;

        std::optional<ManagedAllocationState> managedAllocationOrigin(
            const Expr* e, const std::unordered_map<std::string, Symbol>& env,
            bool trackAllocationSite) const;

        void checkManagedAllocationUse(
            const Expr* e, const std::unordered_map<std::string, Symbol>& env,
            const std::string& operation) const;

        void recordManagedAllocationUse(
            const Expr* e, const std::unordered_map<std::string, Symbol>& env);

        void releaseManagedAllocation(const Expr* e,
                                      std::unordered_map<std::string, Symbol>& env,
                                      bool deferred);

        std::optional<Type> provenanceType(
            const Expr* e, const std::unordered_map<std::string, Symbol>& env) const;

        bool typeMayContainPointer(const Type& type) const;

        void mergeBorrowState(std::unordered_map<std::string, Symbol>& destination,
                              const std::unordered_map<std::string, Symbol>& branch) const;

        void block(Block& b, std::unordered_map<std::string, Symbol>& env, Type ret, bool inLoop);

        const StructDecl& getStruct(const std::string& n) const;

        const EnumDecl& getEnum(const std::string& n) const;

        bool blockAlwaysReturns(const Block& block) const;

        // Parser produces Type::named for every identifier, so resolve names
        // against the declaration tables once they are known.
        void normalize(Type& type) const;
    };

} // namespace npp
