#pragma once

#include "slim/plugin/Backend.h"
#include "slim/core/ASTVisitor.h"

namespace slim {

/// Metal Shading Language backend for Apple GPU targets.
class MSLBackend : public Backend, private ast::ASTVisitor {
public:
    const char* name() const override { return "MSL"; }
    const char* fileExtension() const override { return ".metal"; }

    bool emit(const ast::TranslationUnit& unit, std::ostream& out) override;

private:
    void visit(const ast::TranslationUnit& unit) override;
    void visit(const ast::FunctionDecl& decl) override;
    void visit(const ast::StructDecl& decl) override;
    void visit(const ast::GlobalVarDecl& decl) override;
    void visit(const ast::BlockStmt& stmt) override;
    void visit(const ast::ReturnStmt& stmt) override;
    void visit(const ast::VarDeclStmt& stmt) override;
    void visit(const ast::ExprStmt& stmt) override;
    void visit(const ast::IfStmt& stmt) override;
    void visit(const ast::ForStmt& stmt) override;
    void visit(const ast::WhileStmt& stmt) override;
    void visit(const ast::IntLiteralExpr& expr) override;
    void visit(const ast::FloatLiteralExpr& expr) override;
    void visit(const ast::BoolLiteralExpr& expr) override;
    void visit(const ast::StringLiteralExpr& expr) override;
    void visit(const ast::IdentifierExpr& expr) override;
    void visit(const ast::BinaryOpExpr& expr) override;
    void visit(const ast::UnaryOpExpr& expr) override;
    void visit(const ast::CallExpr& expr) override;
    void visit(const ast::MemberAccessExpr& expr) override;
    void visit(const ast::IndexExpr& expr) override;
    void visit(const ast::CastExpr& expr) override;
    void visit(const ast::ThisExpr& expr) override;
    void visit(const ast::ClassDecl& decl) override;
    void visit(const ast::TypedefDecl& decl) override;

    std::string mapType(const std::string& slimType) const;
    std::string mapFunctionQualifier(const ast::FunctionDecl& decl) const;
    void indent();

    std::ostream* m_out = nullptr;
    int m_indentLevel = 0;
};

} // namespace slim
