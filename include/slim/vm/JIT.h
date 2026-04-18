#pragma once

#include "slim/vm/VM.h"
#include "slim/vm/VMContext.h"
#include "slim/vm/Value.h"
#include "slim/core/AST.h"

#include <string>
#include <unordered_map>
#include <vector>
#include <functional>

namespace slim {
namespace vm {

/// Simple JIT cache that compiles frequently-called Slim functions
/// into optimized native function objects.
///
/// The JIT works by specializing the tree-walker for known argument types:
/// it "pre-evaluates" the AST into a fast closure that captures type-specific
/// evaluation paths, avoiding repeated dispatch overhead.
///
/// Usage is transparent — the VM checks the JIT cache before tree-walking.
class JIT {
public:
    explicit JIT(VM& vm);

    using CompiledFn = std::function<Value(VMContext&, const std::vector<Value>&)>;

    /// Try to get a JIT-compiled version of a function.
    /// Returns nullptr if not compiled yet.
    CompiledFn* lookup(const std::string& name);

    /// Compile a function. Returns true on success.
    bool compile(const std::string& name, const ast::FunctionDecl& decl);

    /// Record a call to a function. When the threshold is reached,
    /// the function is automatically compiled.
    void recordCall(const std::string& name, const ast::FunctionDecl& decl);

    /// Set the call-count threshold for auto-compilation.
    void setThreshold(uint32_t threshold) { m_threshold = threshold; }

    /// Get compilation stats.
    size_t compiledCount() const { return m_compiled.size(); }

    /// Check if a function is JIT-compiled.
    bool isCompiled(const std::string& name) const;

    /// Invalidate all compiled functions (e.g., after context changes).
    void invalidateAll();

private:
    /// Build a compiled closure for a function body.
    CompiledFn compileBody(const ast::FunctionDecl& decl);

    /// Compile a statement into a closure.
    std::function<void(VMContext&)> compileStmt(const ast::Statement& stmt);

    /// Compile an expression into a value-producing closure.
    std::function<Value(VMContext&)> compileExpr(const ast::Expression& expr);

    VM& m_vm;
    uint32_t m_threshold = 8; // calls before JIT fires

    std::unordered_map<std::string, CompiledFn> m_compiled;
    std::unordered_map<std::string, uint32_t> m_callCounts;
};

} // namespace vm
} // namespace slim
