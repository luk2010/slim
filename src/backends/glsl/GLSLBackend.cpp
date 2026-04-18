#include "slim/backends/GLSLBackend.h"
#include "slim/plugin/PluginRegistry.h"

namespace slim {

SLIM_REGISTER_BACKEND("glsl", GLSLBackend);

bool GLSLBackend::emit(const ast::TranslationUnit& unit, std::ostream& out) {
    m_out = &out;
    m_indentLevel = 0;
    out << "#version 450\n\n";
    visit(unit);
    m_out = nullptr;
    return true;
}

void GLSLBackend::visit(const ast::TranslationUnit& unit) {
    for (auto& decl : unit.declarations) {
        visitDecl(*decl);
        *m_out << "\n";
    }
}

void GLSLBackend::visit(const ast::FunctionDecl& decl) {
    *m_out << mapType(decl.returnType.name) << " " << decl.name << "(";
    for (size_t i = 0; i < decl.params.size(); i++) {
        if (i > 0) *m_out << ", ";
        auto& p = decl.params[i];
        if (p.qualifier == ast::ParamQualifier::In)    *m_out << "in ";
        if (p.qualifier == ast::ParamQualifier::Out)   *m_out << "out ";
        if (p.qualifier == ast::ParamQualifier::InOut)  *m_out << "inout ";
        *m_out << mapType(p.type.name) << " " << p.name;
    }
    *m_out << ") ";
    if (decl.body) visit(*decl.body);
    *m_out << "\n";
}

void GLSLBackend::visit(const ast::StructDecl& decl) {
    *m_out << "struct " << decl.name << " {\n";
    m_indentLevel++;
    for (auto& f : decl.fields) {
        indent();
        *m_out << mapType(f.type.name) << " " << f.name << ";\n";
    }
    m_indentLevel--;
    *m_out << "};\n";
}

void GLSLBackend::visit(const ast::GlobalVarDecl& decl) {
    // Check for uniform attribute
    for (auto& attr : decl.attributes) {
        if (attr.name == "uniform" || attr.name == "binding") {
            *m_out << "uniform ";
            break;
        }
    }
    *m_out << mapType(decl.type.name) << " " << decl.name;
    if (decl.initializer) {
        *m_out << " = ";
        visitExpr(*decl.initializer);
    }
    *m_out << ";\n";
}

void GLSLBackend::visit(const ast::BlockStmt& stmt) {
    *m_out << "{\n";
    m_indentLevel++;
    for (auto& s : stmt.statements) {
        indent();
        visitStmt(*s);
    }
    m_indentLevel--;
    indent();
    *m_out << "}";
}

void GLSLBackend::visit(const ast::ReturnStmt& stmt) {
    *m_out << "return";
    if (stmt.value) {
        *m_out << " ";
        visitExpr(*stmt.value);
    }
    *m_out << ";\n";
}

void GLSLBackend::visit(const ast::VarDeclStmt& stmt) {
    *m_out << mapType(stmt.type.name) << " " << stmt.name;
    if (stmt.initializer) {
        *m_out << " = ";
        visitExpr(*stmt.initializer);
    }
    *m_out << ";\n";
}

void GLSLBackend::visit(const ast::ExprStmt& stmt) {
    visitExpr(*stmt.expr);
    *m_out << ";\n";
}

void GLSLBackend::visit(const ast::IfStmt& stmt) {
    *m_out << "if (";
    visitExpr(*stmt.condition);
    *m_out << ") ";
    visitStmt(*stmt.thenBranch);
    if (stmt.elseBranch) {
        *m_out << " else ";
        visitStmt(*stmt.elseBranch);
    }
    *m_out << "\n";
}

void GLSLBackend::visit(const ast::ForStmt& stmt) {
    *m_out << "for (";
    if (stmt.init) visitStmt(*stmt.init);
    else *m_out << "; ";
    if (stmt.condition) visitExpr(*stmt.condition);
    *m_out << "; ";
    if (stmt.increment) visitExpr(*stmt.increment);
    *m_out << ") ";
    visitStmt(*stmt.body);
    *m_out << "\n";
}

void GLSLBackend::visit(const ast::WhileStmt& stmt) {
    *m_out << "while (";
    visitExpr(*stmt.condition);
    *m_out << ") ";
    visitStmt(*stmt.body);
    *m_out << "\n";
}

void GLSLBackend::visit(const ast::IntLiteralExpr& expr) {
    *m_out << expr.value;
}

void GLSLBackend::visit(const ast::FloatLiteralExpr& expr) {
    *m_out << expr.value;
}

void GLSLBackend::visit(const ast::BoolLiteralExpr& expr) {
    *m_out << (expr.value ? "true" : "false");
}

void GLSLBackend::visit(const ast::StringLiteralExpr& expr) {
    *m_out << "\"" << expr.value << "\"";
}

void GLSLBackend::visit(const ast::IdentifierExpr& expr) {
    *m_out << expr.name;
}

void GLSLBackend::visit(const ast::BinaryOpExpr& expr) {
    *m_out << "(";
    visitExpr(*expr.lhs);
    *m_out << " " << tokenKindToString(expr.op) << " ";
    visitExpr(*expr.rhs);
    *m_out << ")";
}

void GLSLBackend::visit(const ast::UnaryOpExpr& expr) {
    if (expr.prefix) {
        *m_out << tokenKindToString(expr.op);
        visitExpr(*expr.operand);
    } else {
        visitExpr(*expr.operand);
        *m_out << tokenKindToString(expr.op);
    }
}

void GLSLBackend::visit(const ast::CallExpr& expr) {
    visitExpr(*expr.callee);
    *m_out << "(";
    for (size_t i = 0; i < expr.arguments.size(); i++) {
        if (i > 0) *m_out << ", ";
        visitExpr(*expr.arguments[i]);
    }
    *m_out << ")";
}

void GLSLBackend::visit(const ast::MemberAccessExpr& expr) {
    visitExpr(*expr.object);
    *m_out << "." << expr.member;
}

void GLSLBackend::visit(const ast::IndexExpr& expr) {
    visitExpr(*expr.object);
    *m_out << "[";
    visitExpr(*expr.index);
    *m_out << "]";
}

void GLSLBackend::visit(const ast::CastExpr& expr) {
    *m_out << mapType(expr.targetType.name) << "(";
    visitExpr(*expr.operand);
    *m_out << ")";
}

std::string GLSLBackend::mapType(const std::string& slimType) const {
    if (slimType == "int")    return "int";
    if (slimType == "float")  return "float";
    if (slimType == "bool")   return "bool";
    if (slimType == "void")   return "void";
    if (slimType == "vec2")   return "vec2";
    if (slimType == "vec3")   return "vec3";
    if (slimType == "vec4")   return "vec4";
    if (slimType == "mat2")   return "mat2";
    if (slimType == "mat3")   return "mat3";
    if (slimType == "mat4")   return "mat4";
    return slimType; // user-defined types pass through
}

void GLSLBackend::indent() {
    for (int i = 0; i < m_indentLevel; i++) *m_out << "    ";
}

void GLSLBackend::visit(const ast::ThisExpr&) {
    // GLSL has no 'this'; should not appear in shader code
    *m_out << "/* this */";
}

void GLSLBackend::visit(const ast::ClassDecl& decl) {
    // GLSL has no classes — flatten to struct with public fields/methods omitted
    *m_out << "struct " << decl.name << " {\n";
    m_indentLevel++;
    for (auto& member : decl.members) {
        if (member.field) {
            indent();
            *m_out << mapType(member.field->type.name) << " "
                   << member.field->name << ";\n";
        }
    }
    m_indentLevel--;
    *m_out << "};\n\n";
}

void GLSLBackend::visit(const ast::TypedefDecl& decl) {
    // GLSL has no typedef; emit as comment
    *m_out << "// typedef " << decl.newName << " = " << mapType(decl.aliasedType.name) << "\n";
}

} // namespace slim
