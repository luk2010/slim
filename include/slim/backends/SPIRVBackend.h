#pragma once

#include "slim/plugin/Backend.h"
#include "slim/core/ASTVisitor.h"

#include <cstdint>
#include <vector>

namespace slim {

/// SPIR-V backend — emits a textual SPIR-V assembly representation.
/// A real implementation would emit binary SPIR-V; this generates
/// human-readable SPIR-V assembly as a starting scaffold.
class SPIRVBackend : public Backend, private ast::ASTVisitor {
public:
    const char* name() const override { return "SPIR-V"; }
    const char* fileExtension() const override { return ".spvasm"; }

    bool emit(const ast::TranslationUnit& unit, std::ostream& out) override;

private:
    void visit(const ast::TranslationUnit& unit) override;
    void visit(const ast::FunctionDecl& decl) override;
    void visit(const ast::StructDecl& decl) override;
    void visit(const ast::GlobalVarDecl& decl) override;
    void visit(const ast::ClassDecl& decl) override;
    void visit(const ast::TypedefDecl& decl) override;
    void visit(const ast::ThisExpr& expr) override;

    uint32_t nextId() { return m_nextId++; }

    std::ostream* m_out = nullptr;
    uint32_t m_nextId = 1;
};

} // namespace slim
