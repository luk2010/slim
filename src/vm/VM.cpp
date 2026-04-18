#include "slim/vm/VM.h"
#include "slim/vm/GC.h"
#include "slim/vm/IncludeResolver.h"
#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"

#include <fstream>
#include <sstream>
#include <cmath>
#include <stdexcept>
#include <algorithm>

namespace slim {
namespace vm {

VM::VM(VMContext& ctx) : m_ctx(ctx) {
    // Hook GC sweep to call deinit chains before freeing objects
    m_ctx.gc().onSweep = [this](GCObject* obj) {
        Value instance = Value::makeInstance(obj);
        callDeinitChain(instance, obj->className);
    };
}

// ─── Loading ────────────────────────────────────────────────────────

bool VM::load(const std::string& filename) {
    std::ifstream ifs(filename);
    if (!ifs) {
        SourceLocation loc;
        loc.file = filename;
        m_ctx.diagnostics().error(loc, "cannot open file '" + filename + "'");
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return loadSource(ss.str(), filename);
}

bool VM::loadSource(const std::string& source, const std::string& filename) {
    Lexer lexer(source, filename);
    auto tokens = lexer.tokenize();

    Parser parser(std::move(tokens), m_ctx.diagnostics());
    auto unit = std::make_unique<ast::TranslationUnit>(parser.parse());
    unit->filename = filename;

    if (m_ctx.diagnostics().hasErrors()) return false;

    // Resolve imports
    IncludeResolver resolver(m_ctx);
    auto imported = resolver.resolveImports(*unit);
    for (auto& imp : imported) {
        m_units.push_back(std::move(imp));
    }
    m_units.push_back(std::move(unit));

    return !m_ctx.diagnostics().hasErrors();
}

void VM::loadUnit(std::unique_ptr<ast::TranslationUnit> unit) {
    IncludeResolver resolver(m_ctx);
    auto imported = resolver.resolveImports(*unit);
    for (auto& imp : imported) {
        m_units.push_back(std::move(imp));
    }
    m_units.push_back(std::move(unit));
}

// ─── Execution ──────────────────────────────────────────────────────

void VM::executeGlobals() {
    for (auto& unit : m_units) {
        for (auto& decl : unit->declarations) {
            execDecl(*decl);
        }
    }
}

Value VM::callFunction(const std::string& name, const std::vector<Value>& args) {
    // Check native functions first
    Value* val = m_ctx.resolve(name);
    if (val && val->type == ValueType::NativeFunction && val->nativeFn) {
        return val->nativeFn(m_ctx, args);
    }

    // Look up AST function
    auto* decl = m_ctx.findFunction(name);
    if (!decl) {
        SourceLocation loc;
        m_ctx.diagnostics().error(loc, "undefined function '" + name + "'");
        return Value::makeVoid();
    }

    // Push scope for function
    m_ctx.pushScope();

    // Bind parameters
    for (size_t i = 0; i < decl->params.size(); i++) {
        Value argVal = (i < args.size()) ? args[i] : Value::makeVoid();
        m_ctx.defineLocal(decl->params[i].name, argVal);
    }

    // Execute body
    Value result = Value::makeVoid();
    try {
        if (decl->body) {
            execBlock(*decl->body);
        }
    } catch (ReturnSignal& ret) {
        result = std::move(ret.value);
    }

    m_ctx.popScope();
    return result;
}

Value VM::run(const std::string& filename) {
    if (!load(filename)) return Value::makeVoid();
    executeGlobals();
    return callFunction("main", {});
}

Value VM::runSource(const std::string& source, const std::string& filename) {
    if (!loadSource(source, filename)) return Value::makeVoid();
    executeGlobals();
    return callFunction("main", {});
}

// ─── Declaration Execution ──────────────────────────────────────────

void VM::execDecl(const ast::Declaration& decl) {
    switch (decl.kind) {
        case ast::DeclKind::Function:
            // Already registered by IncludeResolver
            break;
        case ast::DeclKind::Struct:
            // Already registered by IncludeResolver
            break;
        case ast::DeclKind::Module:
            // Already registered by IncludeResolver
            break;
        case ast::DeclKind::Import:
            // Already handled by IncludeResolver
            break;
        case ast::DeclKind::GlobalVar: {
            auto& gv = static_cast<const ast::GlobalVarDecl&>(decl);
            Value val = Value::makeVoid();
            if (gv.initializer) {
                val = evalExpr(*gv.initializer);
            }
            m_ctx.bindValue(gv.name, val);
            break;
        }
        case ast::DeclKind::Class:
            // Already registered by IncludeResolver
            break;
        case ast::DeclKind::Typedef:
            // Type aliases are compile-time only; nothing to do at runtime
            break;
    }
}

// ─── Statement Execution ────────────────────────────────────────────

void VM::execStmt(const ast::Statement& stmt) {
    switch (stmt.kind) {
        case ast::StmtKind::ExprStmt: {
            auto& es = static_cast<const ast::ExprStmt&>(stmt);
            evalExpr(*es.expr);
            break;
        }
        case ast::StmtKind::Return:
            execReturn(static_cast<const ast::ReturnStmt&>(stmt));
            break;
        case ast::StmtKind::VarDecl:
            execVarDecl(static_cast<const ast::VarDeclStmt&>(stmt));
            break;
        case ast::StmtKind::Block:
            execBlock(static_cast<const ast::BlockStmt&>(stmt));
            break;
        case ast::StmtKind::If:
            execIf(static_cast<const ast::IfStmt&>(stmt));
            break;
        case ast::StmtKind::For:
            execFor(static_cast<const ast::ForStmt&>(stmt));
            break;
        case ast::StmtKind::While:
            execWhile(static_cast<const ast::WhileStmt&>(stmt));
            break;
    }
}

void VM::execBlock(const ast::BlockStmt& stmt) {
    m_ctx.pushScope();
    try {
        for (auto& s : stmt.statements) {
            execStmt(*s);
        }
    } catch (...) {
        m_ctx.popScope();
        throw;
    }
    m_ctx.popScope();
}

void VM::execIf(const ast::IfStmt& stmt) {
    Value cond = evalExpr(*stmt.condition);
    if (cond.toBool()) {
        execStmt(*stmt.thenBranch);
    } else if (stmt.elseBranch) {
        execStmt(*stmt.elseBranch);
    }
}

void VM::execFor(const ast::ForStmt& stmt) {
    m_ctx.pushScope();
    try {
        if (stmt.init) {
            execStmt(*stmt.init);
        }
        while (true) {
            if (stmt.condition) {
                Value cond = evalExpr(*stmt.condition);
                if (!cond.toBool()) break;
            }
            execStmt(*stmt.body);
            if (stmt.increment) {
                evalExpr(*stmt.increment);
            }
        }
    } catch (...) {
        m_ctx.popScope();
        throw;
    }
    m_ctx.popScope();
}

void VM::execWhile(const ast::WhileStmt& stmt) {
    while (true) {
        Value cond = evalExpr(*stmt.condition);
        if (!cond.toBool()) break;
        execStmt(*stmt.body);
    }
}

void VM::execVarDecl(const ast::VarDeclStmt& stmt) {
    Value val = Value::makeVoid();
    if (stmt.initializer) {
        val = evalExpr(*stmt.initializer);
    }
    m_ctx.defineLocal(stmt.name, val);
}

void VM::execReturn(const ast::ReturnStmt& stmt) {
    Value val = Value::makeVoid();
    if (stmt.value) {
        val = evalExpr(*stmt.value);
    }
    throw ReturnSignal{std::move(val)};
}

// ─── Expression Evaluation ──────────────────────────────────────────

Value VM::evalExpr(const ast::Expression& expr) {
    switch (expr.kind) {
        case ast::ExprKind::IntLiteral:
            return Value::makeInt(static_cast<const ast::IntLiteralExpr&>(expr).value);

        case ast::ExprKind::FloatLiteral:
            return Value::makeFloat(static_cast<const ast::FloatLiteralExpr&>(expr).value);

        case ast::ExprKind::BoolLiteral:
            return Value::makeBool(static_cast<const ast::BoolLiteralExpr&>(expr).value);

        case ast::ExprKind::StringLiteral:
            return Value::makeString(static_cast<const ast::StringLiteralExpr&>(expr).value);

        case ast::ExprKind::Identifier: {
            auto& id = static_cast<const ast::IdentifierExpr&>(expr);
            Value* val = m_ctx.resolve(id.name);
            if (!val) {
                // Could be a function reference
                auto* fn = m_ctx.findFunction(id.name);
                if (fn) {
                    return Value::makeFunction(id.name, fn);
                }
                m_ctx.diagnostics().error(expr.location,
                    "undefined variable '" + id.name + "'");
                return Value::makeVoid();
            }
            return *val;
        }

        case ast::ExprKind::BinaryOp:
            return evalBinaryOp(static_cast<const ast::BinaryOpExpr&>(expr));

        case ast::ExprKind::UnaryOp:
            return evalUnaryOp(static_cast<const ast::UnaryOpExpr&>(expr));

        case ast::ExprKind::Call:
            return evalCall(static_cast<const ast::CallExpr&>(expr));

        case ast::ExprKind::MemberAccess:
            return evalMemberAccess(static_cast<const ast::MemberAccessExpr&>(expr));

        case ast::ExprKind::Index:
            return evalIndex(static_cast<const ast::IndexExpr&>(expr));

        case ast::ExprKind::Cast: {
            auto& cast = static_cast<const ast::CastExpr&>(expr);
            Value operand = evalExpr(*cast.operand);
            // Basic type casts
            if (cast.targetType.name == "int") {
                return Value::makeInt(static_cast<int64_t>(operand.toNumber()));
            } else if (cast.targetType.name == "float") {
                return Value::makeFloat(operand.toNumber());
            } else if (cast.targetType.name == "bool") {
                return Value::makeBool(operand.toBool());
            } else if (cast.targetType.name == "string") {
                return Value::makeString(operand.toString());
            }
            return operand;
        }

        case ast::ExprKind::This: {
            Value* thisVal = m_ctx.resolve("this");
            if (thisVal) return *thisVal;
            m_ctx.diagnostics().error(expr.location, "'this' used outside of a method");
            return Value::makeVoid();
        }
    }
    return Value::makeVoid();
}

// ─── Binary Operations ──────────────────────────────────────────────

Value VM::evalBinaryOp(const ast::BinaryOpExpr& expr) {
    // Handle assignment
    if (expr.op == TokenKind::Equal) {
        Value rhs = evalExpr(*expr.rhs);
        assignToExpr(*expr.lhs, rhs);
        return rhs;
    }

    // Short-circuit for logical ops
    if (expr.op == TokenKind::AmpAmp) {
        Value lhs = evalExpr(*expr.lhs);
        if (!lhs.toBool()) return Value::makeBool(false);
        return Value::makeBool(evalExpr(*expr.rhs).toBool());
    }
    if (expr.op == TokenKind::PipePipe) {
        Value lhs = evalExpr(*expr.lhs);
        if (lhs.toBool()) return Value::makeBool(true);
        return Value::makeBool(evalExpr(*expr.rhs).toBool());
    }

    Value lhs = evalExpr(*expr.lhs);
    Value rhs = evalExpr(*expr.rhs);

    // String concatenation
    if (expr.op == TokenKind::Plus &&
        (lhs.type == ValueType::String || rhs.type == ValueType::String)) {
        return Value::makeString(lhs.toString() + rhs.toString());
    }

    // Vector arithmetic
    if ((lhs.type == ValueType::Vec2 || lhs.type == ValueType::Vec3 || lhs.type == ValueType::Vec4) ||
        (rhs.type == ValueType::Vec2 || rhs.type == ValueType::Vec3 || rhs.type == ValueType::Vec4)) {
        return evalVecBinaryOp(expr.op, lhs, rhs);
    }

    // Numeric arithmetic
    double l = lhs.toNumber();
    double r = rhs.toNumber();
    bool isIntOp = (lhs.type == ValueType::Int && rhs.type == ValueType::Int);

    switch (expr.op) {
        case TokenKind::Plus:
            return isIntOp ? Value::makeInt(lhs.intVal + rhs.intVal)
                           : Value::makeFloat(l + r);
        case TokenKind::Minus:
            return isIntOp ? Value::makeInt(lhs.intVal - rhs.intVal)
                           : Value::makeFloat(l - r);
        case TokenKind::Star:
            return isIntOp ? Value::makeInt(lhs.intVal * rhs.intVal)
                           : Value::makeFloat(l * r);
        case TokenKind::Slash:
            if (r == 0.0) {
                m_ctx.diagnostics().error(expr.location, "division by zero");
                return Value::makeInt(0);
            }
            return isIntOp ? Value::makeInt(lhs.intVal / rhs.intVal)
                           : Value::makeFloat(l / r);
        case TokenKind::Percent:
            if (isIntOp) {
                if (rhs.intVal == 0) {
                    m_ctx.diagnostics().error(expr.location, "modulo by zero");
                    return Value::makeInt(0);
                }
                return Value::makeInt(lhs.intVal % rhs.intVal);
            }
            return Value::makeFloat(std::fmod(l, r));

        // Comparison
        case TokenKind::EqualEqual:  return Value::makeBool(l == r);
        case TokenKind::BangEqual:   return Value::makeBool(l != r);
        case TokenKind::Less:        return Value::makeBool(l < r);
        case TokenKind::LessEqual:   return Value::makeBool(l <= r);
        case TokenKind::Greater:     return Value::makeBool(l > r);
        case TokenKind::GreaterEqual:return Value::makeBool(l >= r);

        // Bitwise
        case TokenKind::Ampersand:
            return Value::makeInt(static_cast<int64_t>(l) & static_cast<int64_t>(r));
        case TokenKind::Pipe:
            return Value::makeInt(static_cast<int64_t>(l) | static_cast<int64_t>(r));
        case TokenKind::Caret:
            return Value::makeInt(static_cast<int64_t>(l) ^ static_cast<int64_t>(r));

        default:
            m_ctx.diagnostics().error(expr.location, "unsupported binary operator");
            return Value::makeVoid();
    }
}

// ─── Unary Operations ───────────────────────────────────────────────

Value VM::evalUnaryOp(const ast::UnaryOpExpr& expr) {
    Value operand = evalExpr(*expr.operand);

    switch (expr.op) {
        case TokenKind::Minus:
            if (operand.type == ValueType::Int) return Value::makeInt(-operand.intVal);
            if (operand.type == ValueType::Float) return Value::makeFloat(-operand.floatVal);
            return Value::makeFloat(-operand.toNumber());

        case TokenKind::Bang:
            return Value::makeBool(!operand.toBool());

        case TokenKind::Tilde:
            return Value::makeInt(~static_cast<int64_t>(operand.toNumber()));

        default:
            m_ctx.diagnostics().error(expr.location, "unsupported unary operator");
            return Value::makeVoid();
    }
}

// ─── Function Call ──────────────────────────────────────────────────

Value VM::evalCall(const ast::CallExpr& expr) {
    // Evaluate arguments first
    std::vector<Value> args;
    args.reserve(expr.arguments.size());
    for (auto& arg : expr.arguments) {
        args.push_back(evalExpr(*arg));
    }

    // Check if callee is an identifier — could be a builtin constructor
    if (expr.callee->kind == ast::ExprKind::Identifier) {
        auto& id = static_cast<const ast::IdentifierExpr&>(*expr.callee);
        if (isBuiltinConstructor(id.name)) {
            return evalBuiltinConstructor(id.name, args);
        }

        // Check if it's a class constructor call: ClassName(args...)
        auto* cls = m_ctx.findClass(id.name);
        if (cls) {
            // Allocate instance on the GC heap
            GCObject* obj = m_ctx.gc().allocate(id.name);
            // Initialize ALL fields: base classes first, then derived
            collectAllFields(cls, obj);
            Value instance = Value::makeInstance(obj);
            // Call init chain: base inits first, then derived
            callInitChain(instance, id.name, args);
            return instance;
        }
    }

    // Method call on instance: obj.method(args) — check BEFORE evaluating callee
    if (expr.callee->kind == ast::ExprKind::MemberAccess) {
        auto& ma = static_cast<const ast::MemberAccessExpr&>(*expr.callee);

        // Handle super.method(args) FIRST — before evaluating the object
        if (ma.object->kind == ast::ExprKind::Identifier) {
            auto& objId = static_cast<const ast::IdentifierExpr&>(*ma.object);
            if (objId.name == "super") {
                Value* thisVal = m_ctx.resolve("this");
                if (thisVal && thisVal->type == ValueType::Instance && thisVal->gcObject) {
                    auto* cls = m_ctx.findClass(thisVal->gcObject->className);
                    if (cls) {
                        // Search all bases (left-to-right, depth-first) for the method
                        for (auto& base : cls->bases) {
                            std::string found = resolveMethod(base.name, ma.member);
                            if (!found.empty()) {
                                return callMethod(*thisVal, found, args);
                            }
                        }
                    }
                }
            }
            // Handle BaseClassName.method(args) — call a specific class's method on this
            auto* targetCls = m_ctx.findClass(objId.name);
            if (targetCls) {
                Value* thisVal = m_ctx.resolve("this");
                if (thisVal && thisVal->type == ValueType::Instance && thisVal->gcObject) {
                    std::string funcName = objId.name + "." + ma.member;
                    auto* fn = m_ctx.findFunction(funcName);
                    if (fn) {
                        return callMethod(*thisVal, funcName, args);
                    }
                }
            }
        }

        Value obj = evalExpr(*ma.object);
        if (obj.type == ValueType::Instance && obj.gcObject) {
            // Built-in copy(): deep-copy the instance and all reachable objects.
            // Yields to a user-defined copy() method if one exists on the class.
            if (ma.member == "copy") {
                auto* userCopy = m_ctx.findFunction(obj.gcObject->className + ".copy");
                if (!userCopy) {
                    GCObject* copy = m_ctx.gc().deepCopy(obj.gcObject);
                    return Value::makeInstance(copy);
                }
            }
            // Need to find the actual variable so mutations persist
            Value* objRef = nullptr;
            if (ma.object->kind == ast::ExprKind::Identifier) {
                auto& objId = static_cast<const ast::IdentifierExpr&>(*ma.object);
                objRef = m_ctx.resolve(objId.name);
            }
            if (objRef && objRef->type == ValueType::Instance && objRef->gcObject) {
                std::string resolved = resolveMethod(objRef->gcObject->className, ma.member);
                if (resolved.empty()) resolved = objRef->gcObject->className + "." + ma.member;
                return callMethod(*objRef, resolved, args);
            }
            {
                std::string resolved = resolveMethod(obj.gcObject->className, ma.member);
                if (resolved.empty()) resolved = obj.gcObject->className + "." + ma.member;
                return callMethod(obj, resolved, args);
            }
        }
    }

    // Evaluate callee
    Value callee = evalExpr(*expr.callee);

    if (callee.type == ValueType::NativeFunction && callee.nativeFn) {
        return callee.nativeFn(m_ctx, args);
    }

    if (callee.type == ValueType::Function) {
        auto* decl = m_ctx.findFunction(callee.functionName);
        if (decl) {
            return callFunction(callee.functionName, args);
        }
    }

    // Try looking up by name if callee is an identifier
    if (expr.callee->kind == ast::ExprKind::Identifier) {
        auto& id = static_cast<const ast::IdentifierExpr&>(*expr.callee);
        return callFunction(id.name, args);
    }

    m_ctx.diagnostics().error(expr.location, "expression is not callable");
    return Value::makeVoid();
}

// ─── Member Access ──────────────────────────────────────────────────

Value VM::evalMemberAccess(const ast::MemberAccessExpr& expr) {
    Value obj = evalExpr(*expr.object);

    // Vector swizzling / component access
    if (obj.type == ValueType::Vec2 || obj.type == ValueType::Vec3 || obj.type == ValueType::Vec4) {
        if (expr.member.size() == 1) {
            int idx = -1;
            char c = expr.member[0];
            if (c == 'x' || c == 'r') idx = 0;
            else if (c == 'y' || c == 'g') idx = 1;
            else if (c == 'z' || c == 'b') idx = 2;
            else if (c == 'w' || c == 'a') idx = 3;
            if (idx >= 0) return Value::makeFloat(obj.vec[idx]);
        }
        // Multi-component swizzle (e.g. .xyz, .rg)
        if (expr.member.size() >= 2 && expr.member.size() <= 4) {
            bool isSwizzle = true;
            std::vector<float> components;
            for (char c : expr.member) {
                int idx = -1;
                if (c == 'x' || c == 'r') idx = 0;
                else if (c == 'y' || c == 'g') idx = 1;
                else if (c == 'z' || c == 'b') idx = 2;
                else if (c == 'w' || c == 'a') idx = 3;
                else { isSwizzle = false; break; }
                components.push_back(obj.vec[idx]);
            }
            if (isSwizzle) {
                if (components.size() == 2) return Value::makeVec2(components[0], components[1]);
                if (components.size() == 3) return Value::makeVec3(components[0], components[1], components[2]);
                if (components.size() == 4) return Value::makeVec4(components[0], components[1], components[2], components[3]);
            }
        }
    }

    // Struct field access
    if (obj.type == ValueType::Struct && obj.fields) {
        auto it = obj.fields->find(expr.member);
        if (it != obj.fields->end()) {
            return it->second;
        }
    }

    // Class instance field access (GC-managed)
    if (obj.type == ValueType::Instance && obj.gcObject) {
        auto it = obj.gcObject->fields.find(expr.member);
        if (it != obj.gcObject->fields.end()) {
            return it->second;
        }
    }

    m_ctx.diagnostics().error(expr.location,
        "cannot access member '" + expr.member + "' on " + valueTypeName(obj.type));
    return Value::makeVoid();
}

// ─── Index Access ───────────────────────────────────────────────────

Value VM::evalIndex(const ast::IndexExpr& expr) {
    Value obj = evalExpr(*expr.object);
    Value idx = evalExpr(*expr.index);

    if (obj.type == ValueType::Array && obj.elements) {
        int64_t i = static_cast<int64_t>(idx.toNumber());
        if (i >= 0 && static_cast<size_t>(i) < obj.elements->size()) {
            return (*obj.elements)[i];
        }
        m_ctx.diagnostics().error(expr.location, "array index out of bounds");
        return Value::makeVoid();
    }

    // Vector indexing
    if (obj.type == ValueType::Vec2 || obj.type == ValueType::Vec3 || obj.type == ValueType::Vec4) {
        int64_t i = static_cast<int64_t>(idx.toNumber());
        if (i >= 0 && i < 4) {
            return Value::makeFloat(obj.vec[i]);
        }
    }

    m_ctx.diagnostics().error(expr.location, "cannot index into " + std::string(valueTypeName(obj.type)));
    return Value::makeVoid();
}

// ─── Builtin Constructors ───────────────────────────────────────────

bool VM::isBuiltinConstructor(const std::string& name) const {
    return name == "vec2" || name == "vec3" || name == "vec4" ||
           name == "mat2" || name == "mat3" || name == "mat4" ||
           name == "int" || name == "float" || name == "bool" || name == "string";
}

Value VM::evalBuiltinConstructor(const std::string& name, const std::vector<Value>& args) {
    if (name == "int") {
        return Value::makeInt(args.empty() ? 0 : static_cast<int64_t>(args[0].toNumber()));
    }
    if (name == "float") {
        return Value::makeFloat(args.empty() ? 0.0 : args[0].toNumber());
    }
    if (name == "bool") {
        return Value::makeBool(args.empty() ? false : args[0].toBool());
    }
    if (name == "string") {
        return Value::makeString(args.empty() ? "" : args[0].toString());
    }
    if (name == "vec2") {
        if (args.size() == 1) {
            float v = static_cast<float>(args[0].toNumber());
            return Value::makeVec2(v, v);
        }
        if (args.size() >= 2) {
            return Value::makeVec2(
                static_cast<float>(args[0].toNumber()),
                static_cast<float>(args[1].toNumber()));
        }
        return Value::makeVec2(0, 0);
    }
    if (name == "vec3") {
        if (args.size() == 1) {
            float v = static_cast<float>(args[0].toNumber());
            return Value::makeVec3(v, v, v);
        }
        if (args.size() >= 3) {
            return Value::makeVec3(
                static_cast<float>(args[0].toNumber()),
                static_cast<float>(args[1].toNumber()),
                static_cast<float>(args[2].toNumber()));
        }
        return Value::makeVec3(0, 0, 0);
    }
    if (name == "vec4") {
        if (args.size() == 1) {
            float v = static_cast<float>(args[0].toNumber());
            return Value::makeVec4(v, v, v, v);
        }
        if (args.size() >= 4) {
            return Value::makeVec4(
                static_cast<float>(args[0].toNumber()),
                static_cast<float>(args[1].toNumber()),
                static_cast<float>(args[2].toNumber()),
                static_cast<float>(args[3].toNumber()));
        }
        // vec4(vec3, float)
        if (args.size() == 2 && (args[0].type == ValueType::Vec3)) {
            return Value::makeVec4(args[0].vec[0], args[0].vec[1], args[0].vec[2],
                                   static_cast<float>(args[1].toNumber()));
        }
        return Value::makeVec4(0, 0, 0, 0);
    }
    if (name == "mat4") {
        Value m;
        m.type = ValueType::Mat4;
        std::fill(std::begin(m.mat), std::end(m.mat), 0.0f);
        if (args.size() == 1) {
            float v = static_cast<float>(args[0].toNumber());
            m.mat[0] = m.mat[5] = m.mat[10] = m.mat[15] = v;
        }
        return m;
    }
    return Value::makeVoid();
}

// ─── Vector Binary Operations ───────────────────────────────────────

Value VM::evalVecBinaryOp(TokenKind op, const Value& lhs, const Value& rhs) {
    // Determine the result vector size
    int size = 0;
    if (lhs.type == ValueType::Vec4 || rhs.type == ValueType::Vec4) size = 4;
    else if (lhs.type == ValueType::Vec3 || rhs.type == ValueType::Vec3) size = 3;
    else size = 2;

    auto getComp = [](const Value& v, int i) -> float {
        if (v.type == ValueType::Vec2 || v.type == ValueType::Vec3 || v.type == ValueType::Vec4) {
            return v.vec[i];
        }
        return static_cast<float>(v.toNumber());
    };

    float r[4] = {0, 0, 0, 0};
    for (int i = 0; i < size; i++) {
        float l = getComp(lhs, i);
        float rv = getComp(rhs, i);
        switch (op) {
            case TokenKind::Plus:    r[i] = l + rv; break;
            case TokenKind::Minus:   r[i] = l - rv; break;
            case TokenKind::Star:    r[i] = l * rv; break;
            case TokenKind::Slash:   r[i] = (rv != 0.0f) ? l / rv : 0.0f; break;
            default: break;
        }
    }

    if (size == 2) return Value::makeVec2(r[0], r[1]);
    if (size == 3) return Value::makeVec3(r[0], r[1], r[2]);
    return Value::makeVec4(r[0], r[1], r[2], r[3]);
}

// ─── Assignment ─────────────────────────────────────────────────────

void VM::assignToExpr(const ast::Expression& target, const Value& val) {
    if (target.kind == ast::ExprKind::Identifier) {
        auto& id = static_cast<const ast::IdentifierExpr&>(target);
        // Find existing and update
        Value* existing = m_ctx.resolve(id.name);
        if (existing) {
            *existing = val;
        } else {
            m_ctx.defineLocal(id.name, val);
        }
        return;
    }

    if (target.kind == ast::ExprKind::MemberAccess) {
        auto& ma = static_cast<const ast::MemberAccessExpr&>(target);

        // Resolve the object — works for identifiers, 'this', and nested accesses
        Value* obj = nullptr;
        if (ma.object->kind == ast::ExprKind::Identifier) {
            auto& objId = static_cast<const ast::IdentifierExpr&>(*ma.object);
            obj = m_ctx.resolve(objId.name);
        } else if (ma.object->kind == ast::ExprKind::This) {
            obj = m_ctx.resolve("this");
        }

        if (obj) {
            if (obj->type == ValueType::Struct && obj->fields) {
                (*obj->fields)[ma.member] = val;
                return;
            }
            // GC-managed instance field assignment
            if (obj->type == ValueType::Instance && obj->gcObject) {
                obj->gcObject->fields[ma.member] = val;
                return;
            }
            // Vector component assignment
            if (obj->type == ValueType::Vec2 || obj->type == ValueType::Vec3 || obj->type == ValueType::Vec4) {
                if (ma.member.size() == 1) {
                    int idx = -1;
                    char c = ma.member[0];
                    if (c == 'x' || c == 'r') idx = 0;
                    else if (c == 'y' || c == 'g') idx = 1;
                    else if (c == 'z' || c == 'b') idx = 2;
                    else if (c == 'w' || c == 'a') idx = 3;
                    if (idx >= 0) {
                        obj->vec[idx] = static_cast<float>(val.toNumber());
                        return;
                    }
                }
            }
        }
    }

    if (target.kind == ast::ExprKind::Index) {
        auto& ix = static_cast<const ast::IndexExpr&>(target);
        if (ix.object->kind == ast::ExprKind::Identifier) {
            auto& objId = static_cast<const ast::IdentifierExpr&>(*ix.object);
            Value* obj = m_ctx.resolve(objId.name);
            Value idx = evalExpr(*ix.index);
            int64_t i = static_cast<int64_t>(idx.toNumber());
            if (obj && obj->type == ValueType::Array && obj->elements) {
                if (i >= 0 && static_cast<size_t>(i) < obj->elements->size()) {
                    (*obj->elements)[i] = val;
                    return;
                }
            }
        }
    }

    m_ctx.diagnostics().error(target.location, "invalid assignment target");
}

// ─── Method Call ────────────────────────────────────────────────────

Value VM::callMethod(Value& instance, const std::string& methodName, const std::vector<Value>& args) {
    auto* decl = m_ctx.findFunction(methodName);
    if (!decl) {
        SourceLocation loc;
        m_ctx.diagnostics().error(loc, "undefined method '" + methodName + "'");
        return Value::makeVoid();
    }

    m_ctx.pushScope();

    // Bind 'this' to the instance
    m_ctx.defineLocal("this", instance);

    // Bind parameters
    for (size_t i = 0; i < decl->params.size(); i++) {
        Value argVal = (i < args.size()) ? args[i] : Value::makeVoid();
        m_ctx.defineLocal(decl->params[i].name, argVal);
    }

    Value result = Value::makeVoid();
    try {
        if (decl->body) {
            execBlock(*decl->body);
        }
    } catch (ReturnSignal& ret) {
        result = std::move(ret.value);
    }

    // GC-managed instances share the same GCObject*, so mutations
    // through 'this' are already visible on the caller's instance.
    // No need to copy back fields.

    m_ctx.popScope();
    return result;
}

// ─── Class Instance Helpers ─────────────────────────────────────────

void VM::collectAllFields(const ast::ClassDecl* cls, GCObject* obj) {
    if (!cls) return;

    // Recurse into bases first (depth-first, left-to-right)
    for (auto& base : cls->bases) {
        auto* baseCls = m_ctx.findClass(base.name);
        if (baseCls) {
            collectAllFields(baseCls, obj);
        }
    }

    // Then add this class's own fields (derived fields can override base defaults)
    for (auto& member : cls->members) {
        if (member.field) {
            // Only set if not already present (base may have set it)
            if (obj->fields.find(member.field->name) == obj->fields.end()) {
                obj->fields[member.field->name] = Value::makeVoid();
            }
        }
    }
}

void VM::callInitChain(Value& instance, const std::string& className,
                       const std::vector<Value>& args) {
    auto* cls = m_ctx.findClass(className);
    if (!cls) return;

    // Call base class inits first (depth-first, left-to-right) — C++ order
    for (auto& base : cls->bases) {
        auto* baseInit = m_ctx.findFunction(base.name + ".init");
        if (baseInit) {
            // Only auto-call base inits that take no arguments.
            // For base inits that require args, the derived init must call
            // them explicitly via BaseClass.init(args) syntax.
            if (baseInit->params.empty()) {
                callMethod(instance, base.name + ".init", {});
            }
        } else {
            // Even if no init, still chain up to grandparent bases
            callInitChain(instance, base.name, {});
        }
    }

    // Call the derived init last
    auto* init = m_ctx.findFunction(className + ".init");
    if (init) {
        callMethod(instance, className + ".init", args);
    }
}

void VM::callDeinitChain(Value& instance, const std::string& className) {
    auto* cls = m_ctx.findClass(className);
    if (!cls) return;

    // Call derived deinit first
    auto* deinit = m_ctx.findFunction(className + ".deinit");
    if (deinit) {
        callMethod(instance, className + ".deinit", {});
    }

    // Then base class deinits (left-to-right)
    for (auto& base : cls->bases) {
        callDeinitChain(instance, base.name);
    }
}

std::string VM::resolveMethod(const std::string& className,
                              const std::string& methodName) const {
    // Check this class first
    std::string qualified = className + "." + methodName;
    if (m_ctx.findFunction(qualified)) {
        return qualified;
    }

    // Search base classes (depth-first, left-to-right)
    auto* cls = m_ctx.findClass(className);
    if (cls) {
        for (auto& base : cls->bases) {
            std::string found = resolveMethod(base.name, methodName);
            if (!found.empty()) return found;
        }
    }

    return {};
}

} // namespace vm
} // namespace slim
