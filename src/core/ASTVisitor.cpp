#include "slim/core/ASTVisitor.h"

namespace slim {
namespace ast {

// ─── Dispatch helpers ───────────────────────────────────────────────

void ASTVisitor::visitDecl(const Declaration& decl) {
    switch (decl.kind) {
        case DeclKind::Function:  visit(static_cast<const FunctionDecl&>(decl)); break;
        case DeclKind::Struct:    visit(static_cast<const StructDecl&>(decl)); break;
        case DeclKind::Module:    visit(static_cast<const ModuleDecl&>(decl)); break;
        case DeclKind::Import:    visit(static_cast<const ImportDecl&>(decl)); break;
        case DeclKind::GlobalVar: visit(static_cast<const GlobalVarDecl&>(decl)); break;
        case DeclKind::Class:     visit(static_cast<const ClassDecl&>(decl)); break;
        case DeclKind::Typedef:   visit(static_cast<const TypedefDecl&>(decl)); break;
        case DeclKind::Extern:    visit(static_cast<const ExternDecl&>(decl)); break;
    }
}

void ASTVisitor::visitStmt(const Statement& stmt) {
    switch (stmt.kind) {
        case StmtKind::ExprStmt: visit(static_cast<const ExprStmt&>(stmt)); break;
        case StmtKind::Return:   visit(static_cast<const ReturnStmt&>(stmt)); break;
        case StmtKind::VarDecl:  visit(static_cast<const VarDeclStmt&>(stmt)); break;
        case StmtKind::Block:    visit(static_cast<const BlockStmt&>(stmt)); break;
        case StmtKind::If:       visit(static_cast<const IfStmt&>(stmt)); break;
        case StmtKind::For:      visit(static_cast<const ForStmt&>(stmt)); break;
        case StmtKind::While:    visit(static_cast<const WhileStmt&>(stmt)); break;
    }
}

void ASTVisitor::visitExpr(const Expression& expr) {
    switch (expr.kind) {
        case ExprKind::IntLiteral:    visit(static_cast<const IntLiteralExpr&>(expr)); break;
        case ExprKind::FloatLiteral:  visit(static_cast<const FloatLiteralExpr&>(expr)); break;
        case ExprKind::BoolLiteral:   visit(static_cast<const BoolLiteralExpr&>(expr)); break;
        case ExprKind::StringLiteral: visit(static_cast<const StringLiteralExpr&>(expr)); break;
        case ExprKind::Identifier:    visit(static_cast<const IdentifierExpr&>(expr)); break;
        case ExprKind::BinaryOp:      visit(static_cast<const BinaryOpExpr&>(expr)); break;
        case ExprKind::UnaryOp:       visit(static_cast<const UnaryOpExpr&>(expr)); break;
        case ExprKind::Call:          visit(static_cast<const CallExpr&>(expr)); break;
        case ExprKind::MemberAccess:  visit(static_cast<const MemberAccessExpr&>(expr)); break;
        case ExprKind::Index:         visit(static_cast<const IndexExpr&>(expr)); break;
        case ExprKind::Cast:          visit(static_cast<const CastExpr&>(expr)); break;
        case ExprKind::This:          visit(static_cast<const ThisExpr&>(expr)); break;
    }
}

// ─── Default traversal implementations ──────────────────────────────

void ASTVisitor::visit(const TranslationUnit& unit) {
    for (auto& decl : unit.declarations) {
        visitDecl(*decl);
    }
}

void ASTVisitor::visit(const FunctionDecl& decl) {
    if (decl.body) visit(*decl.body);
}

void ASTVisitor::visit(const StructDecl&) {}

void ASTVisitor::visit(const ModuleDecl& decl) {
    for (auto& d : decl.declarations) {
        visitDecl(*d);
    }
}

void ASTVisitor::visit(const ImportDecl&) {}
void ASTVisitor::visit(const GlobalVarDecl& decl) {
    if (decl.initializer) visitExpr(*decl.initializer);
}

void ASTVisitor::visit(const ExprStmt& stmt) {
    visitExpr(*stmt.expr);
}

void ASTVisitor::visit(const ReturnStmt& stmt) {
    if (stmt.value) visitExpr(*stmt.value);
}

void ASTVisitor::visit(const VarDeclStmt& stmt) {
    if (stmt.initializer) visitExpr(*stmt.initializer);
}

void ASTVisitor::visit(const BlockStmt& stmt) {
    for (auto& s : stmt.statements) {
        visitStmt(*s);
    }
}

void ASTVisitor::visit(const IfStmt& stmt) {
    visitExpr(*stmt.condition);
    visitStmt(*stmt.thenBranch);
    if (stmt.elseBranch) visitStmt(*stmt.elseBranch);
}

void ASTVisitor::visit(const ForStmt& stmt) {
    if (stmt.init) visitStmt(*stmt.init);
    if (stmt.condition) visitExpr(*stmt.condition);
    if (stmt.increment) visitExpr(*stmt.increment);
    visitStmt(*stmt.body);
}

void ASTVisitor::visit(const WhileStmt& stmt) {
    visitExpr(*stmt.condition);
    visitStmt(*stmt.body);
}

void ASTVisitor::visit(const IntLiteralExpr&) {}
void ASTVisitor::visit(const FloatLiteralExpr&) {}
void ASTVisitor::visit(const BoolLiteralExpr&) {}
void ASTVisitor::visit(const StringLiteralExpr&) {}
void ASTVisitor::visit(const IdentifierExpr&) {}

void ASTVisitor::visit(const BinaryOpExpr& expr) {
    visitExpr(*expr.lhs);
    visitExpr(*expr.rhs);
}

void ASTVisitor::visit(const UnaryOpExpr& expr) {
    visitExpr(*expr.operand);
}

void ASTVisitor::visit(const CallExpr& expr) {
    visitExpr(*expr.callee);
    for (auto& arg : expr.arguments) {
        visitExpr(*arg);
    }
}

void ASTVisitor::visit(const MemberAccessExpr& expr) {
    visitExpr(*expr.object);
}

void ASTVisitor::visit(const IndexExpr& expr) {
    visitExpr(*expr.object);
    visitExpr(*expr.index);
}

void ASTVisitor::visit(const CastExpr& expr) {
    visitExpr(*expr.operand);
}

void ASTVisitor::visit(const ThisExpr&) {}

void ASTVisitor::visit(const ClassDecl& decl) {
    for (auto& member : decl.members) {
        if (member.method)       visit(*member.method);
        if (member.constructor)  visit(*member.constructor);
        if (member.destructor)   visit(*member.destructor);
    }
}

void ASTVisitor::visit(const TypedefDecl&) {}
void ASTVisitor::visit(const ExternDecl&) {}

} // namespace ast
} // namespace slim
