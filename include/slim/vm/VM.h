#pragma once

#include "slim/vm/VMContext.h"
#include "slim/vm/Value.h"
#include "slim/vm/IncludeResolver.h"
#include "slim/vm/FFI.h"
#include "slim/core/AST.h"

#include <string>
#include <vector>
#include <memory>

namespace slim {
namespace vm {

/// Sentinel exception used for return-value flow control inside the VM.
struct ReturnSignal {
    Value value;
};

/// Tree-walking interpreter that directly executes the Slim AST.
///
/// Usage:
///   VMContext ctx;
///   ctx.bindFunction("print", ...);
///   ctx.bindValue("screenWidth", Value::makeFloat(1920));
///
///   VM vm(ctx);
///   vm.load("program.slim");           // or vm.loadSource(src, "program.slim")
///   Value result = vm.callFunction("main", {});
///
class VM {
public:
    explicit VM(VMContext& ctx);

    // ─── Loading ────────────────────────────────────────────────

    /// Load and execute a Slim source file (resolves imports).
    bool load(const std::string& filename);

    /// Load from source string, with an optional filename for diagnostics.
    bool loadSource(const std::string& source, const std::string& filename = "<input>");

    /// Load a pre-parsed translation unit.
    void loadUnit(std::unique_ptr<ast::TranslationUnit> unit);

    // ─── Execution ──────────────────────────────────────────────

    /// Call a function by name with the given arguments.
    Value callFunction(const std::string& name, const std::vector<Value>& args);

    /// Call a method on a class instance.
    Value callMethod(Value& instance, const std::string& methodName, const std::vector<Value>& args);

    /// Execute all top-level global variable declarations.
    void executeGlobals();

    /// Convenience: load, execute globals, call "main()".
    Value run(const std::string& filename);

    /// Convenience: load from source, execute globals, call "main()".
    Value runSource(const std::string& source, const std::string& filename = "<input>");

    // ─── Evaluation ─────────────────────────────────────────────

    /// Evaluate an expression and return its value.
    Value evalExpr(const ast::Expression& expr);

    /// Execute a statement.
    void execStmt(const ast::Statement& stmt);

    /// Execute a declaration (registers it).
    void execDecl(const ast::Declaration& decl);

    /// Access the context.
    VMContext& context() { return m_ctx; }

private:
    // Expression evaluators
    Value evalBinaryOp(const ast::BinaryOpExpr& expr);
    Value evalUnaryOp(const ast::UnaryOpExpr& expr);
    Value evalCall(const ast::CallExpr& expr);
    Value evalMemberAccess(const ast::MemberAccessExpr& expr);
    Value evalIndex(const ast::IndexExpr& expr);

    // Built-in constructor calls (vec2, vec3, vec4, etc.)
    Value evalBuiltinConstructor(const std::string& name, const std::vector<Value>& args);
    bool isBuiltinConstructor(const std::string& name) const;

    // Statement executors
    void execBlock(const ast::BlockStmt& stmt);
    void execIf(const ast::IfStmt& stmt);
    void execFor(const ast::ForStmt& stmt);
    void execWhile(const ast::WhileStmt& stmt);
    void execVarDecl(const ast::VarDeclStmt& stmt);
    void execReturn(const ast::ReturnStmt& stmt);

    // Vector binary operations
    Value evalVecBinaryOp(TokenKind op, const Value& lhs, const Value& rhs);

    // Assignment into l-values
    void assignToExpr(const ast::Expression& target, const Value& val);

    // ─── Class instance helpers ─────────────────────────────────

    /// Collect all fields from a class and its bases (depth-first, left-to-right).
    void collectAllFields(const ast::ClassDecl* cls, GCObject* obj);

    /// Call init chain: base inits (depth-first, left-to-right) then derived.
    void callInitChain(Value& instance, const std::string& className,
                       const std::vector<Value>& args);

    /// Call deinit chain: derived first, then base deinits (reverse order).
    void callDeinitChain(Value& instance, const std::string& className);

    /// Resolve a method across the class hierarchy (MRO).
    /// Returns the fully-qualified method name, or empty if not found.
    std::string resolveMethod(const std::string& className,
                              const std::string& methodName) const;

    // ─── Generics (monomorphization) ────────────────────────────

    /// Build a mangled name from a base name and template args.
    static std::string mangleName(const std::string& baseName,
                                  const std::vector<ast::TypeRef>& args);

    /// Monomorphize a generic class with concrete type arguments.
    /// Registers the specialized class and its methods in the context.
    void monomorphizeClass(const ast::ClassDecl* generic,
                           const std::vector<ast::TypeRef>& typeArgs);

    /// Monomorphize a generic struct with concrete type arguments.
    void monomorphizeStruct(const ast::StructDecl* generic,
                            const std::vector<ast::TypeRef>& typeArgs);

    /// Monomorphize a generic function with concrete type arguments.
    void monomorphizeFunction(const ast::FunctionDecl* generic,
                              const std::vector<ast::TypeRef>& typeArgs);

    /// Owned monomorphized AST nodes (to keep them alive).
    std::vector<std::unique_ptr<ast::Declaration>> m_monomorphized;

    VMContext& m_ctx;
    FFI m_ffi;

    // Owned translation units (to keep ASTs alive)
    std::vector<std::unique_ptr<ast::TranslationUnit>> m_units;
};

} // namespace vm
} // namespace slim
