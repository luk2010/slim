#pragma once

#include "slim/core/AST.h"

namespace slim {
namespace ast {

/// Base visitor interface for traversing the AST.
/// Backends and analysis passes implement this to walk the tree.
class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    // Declarations
    virtual void visit(const TranslationUnit& unit);
    virtual void visit(const FunctionDecl& decl);
    virtual void visit(const StructDecl& decl);
    virtual void visit(const ModuleDecl& decl);
    virtual void visit(const ImportDecl& decl);
    virtual void visit(const GlobalVarDecl& decl);
    virtual void visit(const ClassDecl& decl);
    virtual void visit(const TypedefDecl& decl);
    virtual void visit(const ExternDecl& decl);

    // Statements
    virtual void visit(const ExprStmt& stmt);
    virtual void visit(const ReturnStmt& stmt);
    virtual void visit(const VarDeclStmt& stmt);
    virtual void visit(const BlockStmt& stmt);
    virtual void visit(const IfStmt& stmt);
    virtual void visit(const ForStmt& stmt);
    virtual void visit(const WhileStmt& stmt);

    // Expressions
    virtual void visit(const IntLiteralExpr& expr);
    virtual void visit(const FloatLiteralExpr& expr);
    virtual void visit(const BoolLiteralExpr& expr);
    virtual void visit(const StringLiteralExpr& expr);
    virtual void visit(const IdentifierExpr& expr);
    virtual void visit(const BinaryOpExpr& expr);
    virtual void visit(const UnaryOpExpr& expr);
    virtual void visit(const CallExpr& expr);
    virtual void visit(const MemberAccessExpr& expr);
    virtual void visit(const IndexExpr& expr);
    virtual void visit(const CastExpr& expr);
    virtual void visit(const ThisExpr& expr);

protected:
    /// Dispatch a declaration to the appropriate visit method.
    void visitDecl(const Declaration& decl);
    /// Dispatch a statement to the appropriate visit method.
    void visitStmt(const Statement& stmt);
    /// Dispatch an expression to the appropriate visit method.
    void visitExpr(const Expression& expr);
};

} // namespace ast
} // namespace slim
