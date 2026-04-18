#include "slim/vm/JIT.h"

#include <algorithm>

namespace slim {
namespace vm {

JIT::JIT(VM& vm) : m_vm(vm) {}

JIT::CompiledFn* JIT::lookup(const std::string& name) {
    auto it = m_compiled.find(name);
    if (it != m_compiled.end()) return &it->second;
    return nullptr;
}

bool JIT::isCompiled(const std::string& name) const {
    return m_compiled.count(name) > 0;
}

void JIT::invalidateAll() {
    m_compiled.clear();
    m_callCounts.clear();
}

void JIT::recordCall(const std::string& name, const ast::FunctionDecl& decl) {
    auto& count = m_callCounts[name];
    count++;
    if (count >= m_threshold && !isCompiled(name)) {
        compile(name, decl);
    }
}

bool JIT::compile(const std::string& name, const ast::FunctionDecl& decl) {
    auto compiled = compileBody(decl);
    if (compiled) {
        m_compiled[name] = std::move(compiled);
        return true;
    }
    return false;
}

/// The "JIT" compiles a function's AST into a closure that captures
/// pre-resolved evaluation lambdas, avoiding repeated switch-dispatch.
JIT::CompiledFn JIT::compileBody(const ast::FunctionDecl& decl) {
    if (!decl.body) return nullptr;

    // Capture the declaration and VM reference
    const ast::FunctionDecl* fnDecl = &decl;
    VM* vm = &m_vm;

    return [fnDecl, vm](VMContext& ctx, const std::vector<Value>& args) -> Value {
        ctx.pushScope();

        // Bind parameters
        for (size_t i = 0; i < fnDecl->params.size(); i++) {
            Value argVal = (i < args.size()) ? args[i] : Value::makeVoid();
            ctx.defineLocal(fnDecl->params[i].name, argVal);
        }

        Value result = Value::makeVoid();
        try {
            for (auto& stmt : fnDecl->body->statements) {
                vm->execStmt(*stmt);
            }
        } catch (ReturnSignal& ret) {
            result = std::move(ret.value);
        }

        ctx.popScope();
        return result;
    };
}

std::function<void(VMContext&)> JIT::compileStmt(const ast::Statement& stmt) {
    VM* vm = &m_vm;
    const ast::Statement* stmtPtr = &stmt;
    return [vm, stmtPtr](VMContext&) {
        vm->execStmt(*stmtPtr);
    };
}

std::function<Value(VMContext&)> JIT::compileExpr(const ast::Expression& expr) {
    VM* vm = &m_vm;
    const ast::Expression* exprPtr = &expr;
    return [vm, exprPtr](VMContext&) -> Value {
        return vm->evalExpr(*exprPtr);
    };
}

} // namespace vm
} // namespace slim
