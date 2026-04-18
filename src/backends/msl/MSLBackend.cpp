#include "slim/backends/MSLBackend.h"
#include "slim/plugin/PluginRegistry.h"

namespace slim {

SLIM_REGISTER_BACKEND("msl", MSLBackend);

bool MSLBackend::emit(const ast::TranslationUnit& unit, std::ostream& out) {
    m_out = &out;
    m_indentLevel = 0;
    out << "#include <metal_stdlib>\nusing namespace metal;\n\n";
    visit(unit);
    m_out = nullptr;
    return true;
}

void MSLBackend::visit(const ast::TranslationUnit& unit) {
    for (auto& decl : unit.declarations) { visitDecl(*decl); *m_out << "\n"; }
}

void MSLBackend::visit(const ast::FunctionDecl& decl) {
    auto qualifier = mapFunctionQualifier(decl);
    if (!qualifier.empty()) *m_out << qualifier << " ";
    *m_out << mapType(decl.returnType.name) << " " << decl.name << "(";
    for (size_t i = 0; i < decl.params.size(); i++) {
        if (i > 0) *m_out << ", ";
        auto& p = decl.params[i];
        *m_out << mapType(p.type.name) << " " << p.name;
    }
    *m_out << ") ";
    if (decl.body) visit(*decl.body);
    *m_out << "\n";
}

void MSLBackend::visit(const ast::StructDecl& decl) {
    *m_out << "struct " << decl.name << " {\n";
    m_indentLevel++;
    for (auto& f : decl.fields) {
        indent();
        *m_out << mapType(f.type.name) << " " << f.name << ";\n";
    }
    m_indentLevel--;
    *m_out << "};\n";
}

void MSLBackend::visit(const ast::GlobalVarDecl& decl) {
    if (decl.isConst) *m_out << "constant ";
    *m_out << mapType(decl.type.name) << " " << decl.name;
    if (decl.initializer) { *m_out << " = "; visitExpr(*decl.initializer); }
    *m_out << ";\n";
}

void MSLBackend::visit(const ast::BlockStmt& stmt) {
    *m_out << "{\n"; m_indentLevel++;
    for (auto& s : stmt.statements) { indent(); visitStmt(*s); }
    m_indentLevel--; indent(); *m_out << "}";
}

void MSLBackend::visit(const ast::ReturnStmt& stmt) {
    *m_out << "return";
    if (stmt.value) { *m_out << " "; visitExpr(*stmt.value); }
    *m_out << ";\n";
}

void MSLBackend::visit(const ast::VarDeclStmt& stmt) {
    if (stmt.isConst) *m_out << "const ";
    *m_out << mapType(stmt.type.name) << " " << stmt.name;
    if (stmt.initializer) { *m_out << " = "; visitExpr(*stmt.initializer); }
    *m_out << ";\n";
}

void MSLBackend::visit(const ast::ExprStmt& stmt) { visitExpr(*stmt.expr); *m_out << ";\n"; }

void MSLBackend::visit(const ast::IfStmt& stmt) {
    *m_out << "if ("; visitExpr(*stmt.condition); *m_out << ") ";
    visitStmt(*stmt.thenBranch);
    if (stmt.elseBranch) { *m_out << " else "; visitStmt(*stmt.elseBranch); }
    *m_out << "\n";
}

void MSLBackend::visit(const ast::ForStmt& stmt) {
    *m_out << "for (";
    if (stmt.init) visitStmt(*stmt.init); else *m_out << "; ";
    if (stmt.condition) visitExpr(*stmt.condition); *m_out << "; ";
    if (stmt.increment) visitExpr(*stmt.increment);
    *m_out << ") "; visitStmt(*stmt.body); *m_out << "\n";
}

void MSLBackend::visit(const ast::WhileStmt& stmt) {
    *m_out << "while ("; visitExpr(*stmt.condition); *m_out << ") ";
    visitStmt(*stmt.body); *m_out << "\n";
}

void MSLBackend::visit(const ast::IntLiteralExpr& expr) { *m_out << expr.value; }
void MSLBackend::visit(const ast::FloatLiteralExpr& expr) { *m_out << expr.value; }
void MSLBackend::visit(const ast::BoolLiteralExpr& expr) { *m_out << (expr.value ? "true" : "false"); }
void MSLBackend::visit(const ast::StringLiteralExpr& expr) { *m_out << "\"" << expr.value << "\""; }
void MSLBackend::visit(const ast::IdentifierExpr& expr) { *m_out << expr.name; }

void MSLBackend::visit(const ast::BinaryOpExpr& expr) {
    *m_out << "("; visitExpr(*expr.lhs);
    *m_out << " " << tokenKindToString(expr.op) << " ";
    visitExpr(*expr.rhs); *m_out << ")";
}

void MSLBackend::visit(const ast::UnaryOpExpr& expr) {
    if (expr.prefix) { *m_out << tokenKindToString(expr.op); visitExpr(*expr.operand); }
    else { visitExpr(*expr.operand); *m_out << tokenKindToString(expr.op); }
}

void MSLBackend::visit(const ast::CallExpr& expr) {
    visitExpr(*expr.callee); *m_out << "(";
    for (size_t i = 0; i < expr.arguments.size(); i++) {
        if (i > 0) *m_out << ", ";
        visitExpr(*expr.arguments[i]);
    }
    *m_out << ")";
}

void MSLBackend::visit(const ast::MemberAccessExpr& expr) {
    visitExpr(*expr.object); *m_out << "." << expr.member;
}

void MSLBackend::visit(const ast::IndexExpr& expr) {
    visitExpr(*expr.object); *m_out << "["; visitExpr(*expr.index); *m_out << "]";
}

void MSLBackend::visit(const ast::CastExpr& expr) {
    *m_out << "static_cast<" << mapType(expr.targetType.name) << ">(";
    visitExpr(*expr.operand); *m_out << ")";
}

std::string MSLBackend::mapType(const std::string& slimType) const {
    if (slimType == "vec2")  return "float2";
    if (slimType == "vec3")  return "float3";
    if (slimType == "vec4")  return "float4";
    if (slimType == "mat2")  return "float2x2";
    if (slimType == "mat3")  return "float3x3";
    if (slimType == "mat4")  return "float4x4";
    return slimType;
}

std::string MSLBackend::mapFunctionQualifier(const ast::FunctionDecl& decl) const {
    for (auto& attr : decl.attributes) {
        if (attr.name == "vertex")   return "vertex";
        if (attr.name == "fragment") return "fragment";
        if (attr.name == "kernel")   return "kernel";
        if (attr.name == "compute")  return "kernel";
    }
    return "";
}

void MSLBackend::indent() {
    for (int i = 0; i < m_indentLevel; i++) *m_out << "    ";
}

void MSLBackend::visit(const ast::ThisExpr&) {
    *m_out << "/* this */";
}

void MSLBackend::visit(const ast::ClassDecl& decl) {
    // MSL has no classes — flatten to struct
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

void MSLBackend::visit(const ast::TypedefDecl& decl) {
    *m_out << "using " << decl.newName << " = " << mapType(decl.aliasedType.name) << ";\n";
}

} // namespace slim
