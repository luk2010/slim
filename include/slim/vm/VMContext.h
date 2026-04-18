#pragma once

#include "slim/vm/Value.h"
#include "slim/vm/GC.h"
#include "slim/core/AST.h"
#include "slim/core/Diagnostics.h"

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <filesystem>

namespace slim {
namespace vm {

/// A scope frame holding local variables.
struct Scope {
    std::unordered_map<std::string, Value> variables;
    Scope* parent = nullptr;

    bool has(const std::string& name) const;
    Value& get(const std::string& name);
    const Value& get(const std::string& name) const;
    void set(const std::string& name, const Value& val);
    void define(const std::string& name, const Value& val);
};

/// Provides execution context for the Slim VM.
///
/// Users create a VMContext, bind native functions and variables into it,
/// then pass it to the VM for execution. The context holds:
///  - Global variables (user-provided context values)
///  - Native function bindings
///  - All parsed translation units (including includes)
///  - Include guard tracking
///  - Include search paths
class VMContext {
public:
    VMContext();

    // ─── User Context Bindings ──────────────────────────────────

    /// Bind a native C++ function into the Slim environment.
    void bindFunction(const std::string& name, Value::NativeFn fn);

    /// Bind a value into the global scope (provides context to Slim programs).
    void bindValue(const std::string& name, const Value& val);

    /// Get a bound value by name. Returns nullptr if not found.
    Value* findValue(const std::string& name);

    // ─── Include System ─────────────────────────────────────────

    /// Add a directory to the include search path.
    void addIncludePath(const std::string& path);

    /// Resolve an import path to an absolute file path.
    /// Searches include paths and the directory of the importing file.
    std::string resolveInclude(const std::string& importPath,
                               const std::string& fromFile) const;

    /// Check if a file has already been included (include guard).
    bool isIncluded(const std::string& absolutePath) const;

    /// Mark a file as included.
    void markIncluded(const std::string& absolutePath);

    // ─── Function / Struct Registry ─────────────────────────────

    /// Register an AST function declaration (non-owning pointer).
    void registerFunction(const std::string& name, const ast::FunctionDecl* decl);

    /// Look up a function by name. Returns nullptr if not found.
    const ast::FunctionDecl* findFunction(const std::string& name) const;

    /// Register a struct declaration.
    void registerStruct(const std::string& name, const ast::StructDecl* decl);

    /// Look up a struct by name.
    const ast::StructDecl* findStruct(const std::string& name) const;

    /// Register a class declaration.
    void registerClass(const std::string& name, const ast::ClassDecl* decl);

    /// Look up a class by name.
    const ast::ClassDecl* findClass(const std::string& name) const;

    // ─── Module System ──────────────────────────────────────────

    /// Register all declarations from a module, prefixing with module name.
    void registerModule(const std::string& moduleName, const ast::ModuleDecl* decl);

    /// Register a built-in (virtual) module name so that `import "name"` succeeds
    /// without a backing file on disk.
    void registerBuiltinModule(const std::string& name);

    /// Check whether a module name is a registered built-in module.
    bool isBuiltinModule(const std::string& name) const;

    // ─── Scope Management ───────────────────────────────────────

    /// Push a new local scope.
    void pushScope();

    /// Pop the current local scope.
    void popScope();

    /// Get the current (innermost) scope.
    Scope& currentScope();

    /// Define a variable in the current scope.
    void defineLocal(const std::string& name, const Value& val);

    /// Look up a variable: walks scopes, then globals, then bound values.
    Value* resolve(const std::string& name);

    // ─── Diagnostics ────────────────────────────────────────────

    DiagnosticEngine& diagnostics() { return m_diag; }

    // ─── Garbage Collection ─────────────────────────────────────

    /// Access the garbage collector.
    GarbageCollector& gc() { return m_gc; }

    /// Collect all root Values reachable from scopes and globals.
    std::vector<Value*> getAllRoots();

    /// Trigger a garbage collection cycle.
    void collectGarbage();

private:
    // User bindings
    std::unordered_map<std::string, Value> m_globals;
    std::unordered_map<std::string, Value::NativeFn> m_nativeFunctions;

    // AST registries (non-owning)
    std::unordered_map<std::string, const ast::FunctionDecl*> m_functions;
    std::unordered_map<std::string, const ast::StructDecl*> m_structs;
    std::unordered_map<std::string, const ast::ClassDecl*> m_classes;

    // Include system
    std::vector<std::string> m_includePaths;
    std::unordered_set<std::string> m_includedFiles;
    std::unordered_set<std::string> m_builtinModules;

    // Scope stack
    std::vector<Scope> m_scopes;

    DiagnosticEngine m_diag;
    GarbageCollector m_gc;
};

} // namespace vm
} // namespace slim
