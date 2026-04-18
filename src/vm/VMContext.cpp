#include "slim/vm/VMContext.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace slim {
namespace vm {

// ─── Scope ──────────────────────────────────────────────────────────

bool Scope::has(const std::string& name) const {
    if (variables.count(name)) return true;
    if (parent) return parent->has(name);
    return false;
}

Value& Scope::get(const std::string& name) {
    auto it = variables.find(name);
    if (it != variables.end()) return it->second;
    if (parent) return parent->get(name);
    // Should not happen if has() was checked first
    static Value nil;
    return nil;
}

const Value& Scope::get(const std::string& name) const {
    auto it = variables.find(name);
    if (it != variables.end()) return it->second;
    if (parent) return parent->get(name);
    static Value nil;
    return nil;
}

void Scope::set(const std::string& name, const Value& val) {
    auto it = variables.find(name);
    if (it != variables.end()) {
        it->second = val;
        return;
    }
    if (parent) {
        parent->set(name, val);
        return;
    }
    // Define in current scope as fallback
    variables[name] = val;
}

void Scope::define(const std::string& name, const Value& val) {
    variables[name] = val;
}

// ─── VMContext ──────────────────────────────────────────────────────

VMContext::VMContext() {
    m_diag.setHandler(defaultDiagnosticHandler);
    // Start with one global scope
    m_scopes.emplace_back();
}

void VMContext::bindFunction(const std::string& name, Value::NativeFn fn) {
    m_nativeFunctions[name] = std::move(fn);
    // Also put it in globals so resolve() finds it
    m_globals[name] = Value::makeNativeFunction(m_nativeFunctions[name]);
}

void VMContext::bindValue(const std::string& name, const Value& val) {
    m_globals[name] = val;
}

Value* VMContext::findValue(const std::string& name) {
    auto it = m_globals.find(name);
    if (it != m_globals.end()) return &it->second;
    return nullptr;
}

// ─── Include System ─────────────────────────────────────────────────

void VMContext::addIncludePath(const std::string& path) {
    m_includePaths.push_back(path);
}

std::string VMContext::resolveInclude(const std::string& importPath,
                                      const std::string& fromFile) const {
    // Try relative to the importing file first
    if (!fromFile.empty()) {
        fs::path base = fs::path(fromFile).parent_path();
        fs::path candidate = base / importPath;
        if (fs::exists(candidate)) {
            return fs::canonical(candidate).string();
        }
    }

    // Try each include path
    for (auto& dir : m_includePaths) {
        fs::path candidate = fs::path(dir) / importPath;
        if (fs::exists(candidate)) {
            return fs::canonical(candidate).string();
        }
    }

    // Try as absolute path
    if (fs::exists(importPath)) {
        return fs::canonical(importPath).string();
    }

    return ""; // not found
}

bool VMContext::isIncluded(const std::string& absolutePath) const {
    return m_includedFiles.count(absolutePath) > 0;
}

void VMContext::markIncluded(const std::string& absolutePath) {
    m_includedFiles.insert(absolutePath);
}

// ─── Function / Struct Registry ─────────────────────────────────────

void VMContext::registerFunction(const std::string& name, const ast::FunctionDecl* decl) {
    m_functions[name] = decl;
}

const ast::FunctionDecl* VMContext::findFunction(const std::string& name) const {
    auto it = m_functions.find(name);
    if (it != m_functions.end()) return it->second;
    return nullptr;
}

void VMContext::registerStruct(const std::string& name, const ast::StructDecl* decl) {
    m_structs[name] = decl;
}

const ast::StructDecl* VMContext::findStruct(const std::string& name) const {
    auto it = m_structs.find(name);
    if (it != m_structs.end()) return it->second;
    return nullptr;
}

void VMContext::registerClass(const std::string& name, const ast::ClassDecl* decl) {
    m_classes[name] = decl;
}

const ast::ClassDecl* VMContext::findClass(const std::string& name) const {
    auto it = m_classes.find(name);
    if (it != m_classes.end()) return it->second;
    return nullptr;
}

void VMContext::registerModule(const std::string& moduleName, const ast::ModuleDecl* decl) {
    for (auto& d : decl->declarations) {
        if (d->kind == ast::DeclKind::Function) {
            auto& fn = static_cast<const ast::FunctionDecl&>(*d);
            registerFunction(moduleName + "." + fn.name, &fn);
        } else if (d->kind == ast::DeclKind::Struct) {
            auto& s = static_cast<const ast::StructDecl&>(*d);
            registerStruct(moduleName + "." + s.name, &s);
        }
    }
}

void VMContext::registerBuiltinModule(const std::string& name) {
    m_builtinModules.insert(name);
}

bool VMContext::isBuiltinModule(const std::string& name) const {
    return m_builtinModules.count(name) > 0;
}

// ─── Scope Management ───────────────────────────────────────────────

void VMContext::pushScope() {
    Scope scope;
    if (!m_scopes.empty()) {
        scope.parent = &m_scopes.back();
    }
    m_scopes.push_back(std::move(scope));
}

void VMContext::popScope() {
    if (m_scopes.size() > 1) {
        m_scopes.pop_back();
    }
}

Scope& VMContext::currentScope() {
    return m_scopes.back();
}

void VMContext::defineLocal(const std::string& name, const Value& val) {
    currentScope().define(name, val);
}

Value* VMContext::resolve(const std::string& name) {
    // Check local scopes (innermost first)
    for (int i = static_cast<int>(m_scopes.size()) - 1; i >= 0; i--) {
        auto it = m_scopes[i].variables.find(name);
        if (it != m_scopes[i].variables.end()) {
            return &it->second;
        }
    }

    // Check globals (bound values)
    auto git = m_globals.find(name);
    if (git != m_globals.end()) {
        return &git->second;
    }

    return nullptr;
}

// ─── Garbage Collection ─────────────────────────────────────────────

std::vector<Value*> VMContext::getAllRoots() {
    std::vector<Value*> roots;

    // Globals
    for (auto& [name, val] : m_globals) {
        roots.push_back(&val);
    }

    // All scope variables
    for (auto& scope : m_scopes) {
        for (auto& [name, val] : scope.variables) {
            roots.push_back(&val);
        }
    }

    return roots;
}

void VMContext::collectGarbage() {
    auto roots = getAllRoots();
    m_gc.collectGarbage(roots);
}

} // namespace vm
} // namespace slim
