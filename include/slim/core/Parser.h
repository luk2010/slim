#pragma once

#include "slim/core/AST.h"
#include "slim/core/Token.h"
#include "slim/core/Diagnostics.h"

#include <vector>
#include <string>

namespace slim {

/// Parses a stream of tokens into an AST.
class Parser {
public:
    explicit Parser(std::vector<Token> tokens, DiagnosticEngine& diag);

    /// Parse the token stream into a full translation unit.
    ast::TranslationUnit parse();

private:
    // Declarations
    ast::DeclPtr parseDeclaration();
    ast::DeclPtr parseFunctionDecl(std::vector<ast::Attribute> attrs);
    ast::DeclPtr parseStructDecl(std::vector<ast::Attribute> attrs);
    ast::DeclPtr parseModuleDecl();
    ast::DeclPtr parseImportDecl();
    ast::DeclPtr parseGlobalVarDecl(std::vector<ast::Attribute> attrs, bool isConst);
    ast::DeclPtr parseClassDecl(std::vector<ast::Attribute> attrs);
    ast::DeclPtr parseTypedefDecl();
    ast::DeclPtr parseExternDecl();

    /// Parse a function with optional virtual/override modifiers.
    ast::DeclPtr parseMethodDecl(std::vector<ast::Attribute> attrs,
                                 bool isVirtual, bool isOverride);

    // Statements
    ast::StmtPtr parseStatement();
    ast::StmtPtr parseBlockStmt();
    ast::StmtPtr parseIfStmt();
    ast::StmtPtr parseForStmt();
    ast::StmtPtr parseWhileStmt();
    ast::StmtPtr parseReturnStmt();
    ast::StmtPtr parseVarDeclStmt(bool isConst);

    // Expressions
    ast::ExprPtr parseExpression();
    ast::ExprPtr parseAssignment();
    ast::ExprPtr parseLogicalOr();
    ast::ExprPtr parseLogicalAnd();
    ast::ExprPtr parseEquality();
    ast::ExprPtr parseComparison();
    ast::ExprPtr parseAddition();
    ast::ExprPtr parseMultiplication();
    ast::ExprPtr parseUnary();
    ast::ExprPtr parsePostfix();
    ast::ExprPtr parsePrimary();

    // Types
    ast::TypeRef parseTypeRef();

    // Template parameters
    std::vector<std::string> parseTemplateParams();         // <T, U> in declarations
    std::vector<ast::TypeRef> tryParseTemplateArgs();       // <int, string> in expressions/types

    // Attributes
    std::vector<ast::Attribute> parseAttributes();
    ast::Attribute parseAttribute();

    // Parameters
    std::vector<ast::Parameter> parseParameterList();
    ast::Parameter parseParameter();

    // Utilities
    const Token& current() const;
    const Token& advance();
    const Token& peek(int offset = 1) const;
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    const Token& expect(TokenKind kind, const std::string& message);
    bool isAtEnd() const;

    std::vector<Token> m_tokens;
    size_t m_pos = 0;
    DiagnosticEngine& m_diag;
};

} // namespace slim
