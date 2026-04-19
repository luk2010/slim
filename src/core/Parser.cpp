#include "slim/core/Parser.h"

#include <stdexcept>

namespace slim {

Parser::Parser(std::vector<Token> tokens, DiagnosticEngine& diag)
    : m_tokens(std::move(tokens)), m_diag(diag) {}

ast::TranslationUnit Parser::parse() {
    ast::TranslationUnit unit;

    while (!isAtEnd()) {
        auto decl = parseDeclaration();
        if (decl) {
            unit.declarations.push_back(std::move(decl));
        }
    }

    return unit;
}

// ─── Declarations ───────────────────────────────────────────────────

ast::DeclPtr Parser::parseDeclaration() {
    auto attrs = parseAttributes();

    if (check(TokenKind::KwFunc) || check(TokenKind::KwExport)) {
        bool isExport = false;
        if (match(TokenKind::KwExport)) isExport = true;

        if (check(TokenKind::KwFunc)) {
            auto decl = parseFunctionDecl(std::move(attrs));
            if (decl && isExport) {
                static_cast<ast::FunctionDecl*>(decl.get())->isExport = true;
            }
            return decl;
        }

        if (check(TokenKind::KwStruct)) {
            auto decl = parseStructDecl(std::move(attrs));
            if (decl && isExport) {
                static_cast<ast::StructDecl*>(decl.get())->isExport = true;
            }
            return decl;
        }

        if (check(TokenKind::KwClass)) {
            auto decl = parseClassDecl(std::move(attrs));
            if (decl && isExport) {
                static_cast<ast::ClassDecl*>(decl.get())->isExport = true;
            }
            return decl;
        }

        if (check(TokenKind::KwVar)) {
            auto decl = parseGlobalVarDecl(std::move(attrs), false);
            if (decl && isExport) {
                static_cast<ast::GlobalVarDecl*>(decl.get())->isExport = true;
            }
            return decl;
        }

        if (check(TokenKind::KwLet)) {
            auto decl = parseGlobalVarDecl(std::move(attrs), true);
            if (decl && isExport) {
                static_cast<ast::GlobalVarDecl*>(decl.get())->isExport = true;
            }
            return decl;
        }
    }

    if (check(TokenKind::KwFunc))   return parseFunctionDecl(std::move(attrs));
    if (check(TokenKind::KwStruct)) return parseStructDecl(std::move(attrs));
    if (check(TokenKind::KwClass))  return parseClassDecl(std::move(attrs));
    if (check(TokenKind::KwModule)) return parseModuleDecl();
    if (check(TokenKind::KwImport)) return parseImportDecl();
    if (check(TokenKind::KwTypedef)) return parseTypedefDecl();
    if (check(TokenKind::KwExtern)) return parseExternDecl();
    if (check(TokenKind::KwVar))    return parseGlobalVarDecl(std::move(attrs), false);
    if (check(TokenKind::KwLet) || check(TokenKind::KwConst))
        return parseGlobalVarDecl(std::move(attrs), true);

    m_diag.error(current().location, "unexpected token: " + current().value);
    advance();
    return nullptr;
}

ast::DeclPtr Parser::parseFunctionDecl(std::vector<ast::Attribute> attrs) {
    auto loc = current().location;
    expect(TokenKind::KwFunc, "expected 'func'");

    auto name = expect(TokenKind::Identifier, "expected function name").value;

    // Optional template parameters: func swap<T>(...) { ... }
    auto templateParams = parseTemplateParams();

    auto params = parseParameterList();

    ast::TypeRef retType;
    if (match(TokenKind::Arrow)) {
        retType = parseTypeRef();
    } else {
        retType.name = "void";
    }

    auto body = parseBlockStmt();
    auto block = std::unique_ptr<ast::BlockStmt>(
        static_cast<ast::BlockStmt*>(body.release()));

    auto decl = std::make_unique<ast::FunctionDecl>(
        std::move(name), std::move(params), std::move(retType),
        std::move(block), std::move(loc));
    decl->templateParams = std::move(templateParams);
    decl->attributes = std::move(attrs);
    return decl;
}

ast::DeclPtr Parser::parseStructDecl(std::vector<ast::Attribute> attrs) {
    auto loc = current().location;
    expect(TokenKind::KwStruct, "expected 'struct'");
    auto name = expect(TokenKind::Identifier, "expected struct name").value;

    // Optional template parameters: struct Pair<K, V> { ... }
    auto templateParams = parseTemplateParams();

    expect(TokenKind::LBrace, "expected '{'");

    std::vector<ast::StructField> fields;
    while (!check(TokenKind::RBrace) && !isAtEnd()) {
        ast::StructField field;
        field.attributes = parseAttributes();
        field.location = current().location;
        field.name = expect(TokenKind::Identifier, "expected field name").value;
        expect(TokenKind::Colon, "expected ':'");
        field.type = parseTypeRef();
        match(TokenKind::Semicolon); // optional semicolon
        fields.push_back(std::move(field));
    }

    expect(TokenKind::RBrace, "expected '}'");

    auto decl = std::make_unique<ast::StructDecl>(
        std::move(name), std::move(fields), std::move(loc));
    decl->templateParams = std::move(templateParams);
    decl->attributes = std::move(attrs);
    return decl;
}

ast::DeclPtr Parser::parseModuleDecl() {
    auto loc = current().location;
    expect(TokenKind::KwModule, "expected 'module'");
    auto name = expect(TokenKind::Identifier, "expected module name").value;

    expect(TokenKind::LBrace, "expected '{'");

    std::vector<ast::DeclPtr> decls;
    while (!check(TokenKind::RBrace) && !isAtEnd()) {
        auto d = parseDeclaration();
        if (d) decls.push_back(std::move(d));
    }

    expect(TokenKind::RBrace, "expected '}'");

    return std::make_unique<ast::ModuleDecl>(
        std::move(name), std::move(decls), std::move(loc));
}

ast::DeclPtr Parser::parseImportDecl() {
    auto loc = current().location;
    expect(TokenKind::KwImport, "expected 'import'");
    auto path = expect(TokenKind::StringLiteral, "expected module path string").value;
    match(TokenKind::Semicolon);
    return std::make_unique<ast::ImportDecl>(std::move(path), std::move(loc));
}

ast::DeclPtr Parser::parseGlobalVarDecl(std::vector<ast::Attribute> attrs, bool isConst) {
    auto loc = current().location;
    if (isConst) {
        if (!match(TokenKind::KwLet) && !match(TokenKind::KwConst)) {
            expect(TokenKind::KwLet, "expected 'let' or 'const'");
        }
    } else {
        expect(TokenKind::KwVar, "expected 'var'");
    }

    auto name = expect(TokenKind::Identifier, "expected variable name").value;

    ast::TypeRef type;
    if (match(TokenKind::Colon)) {
        type = parseTypeRef();
    }

    ast::ExprPtr init;
    if (match(TokenKind::Equal)) {
        init = parseExpression();
    }

    match(TokenKind::Semicolon);

    auto decl = std::make_unique<ast::GlobalVarDecl>(
        std::move(name), std::move(type), std::move(init), isConst, std::move(loc));
    decl->attributes = std::move(attrs);
    return decl;
}

// ─── Class / Typedef / Method Declarations ──────────────────────────

ast::DeclPtr Parser::parseClassDecl(std::vector<ast::Attribute> attrs) {
    auto loc = current().location;
    expect(TokenKind::KwClass, "expected 'class'");
    auto name = expect(TokenKind::Identifier, "expected class name").value;

    // Optional template parameters: class Stack<T> { ... }
    auto templateParams = parseTemplateParams();

    // Parse optional base classes: class Dog : public Animal, protected Named { ... }
    std::vector<ast::BaseClass> bases;
    if (match(TokenKind::Colon)) {
        do {
            ast::BaseClass base;
            base.location = current().location;
            // Access specifier (default: public)
            if (match(TokenKind::KwPublic))         base.access = ast::AccessSpecifier::Public;
            else if (match(TokenKind::KwProtected))  base.access = ast::AccessSpecifier::Protected;
            else if (match(TokenKind::KwPrivate))    base.access = ast::AccessSpecifier::Private;
            else                                      base.access = ast::AccessSpecifier::Public;
            base.name = expect(TokenKind::Identifier, "expected base class name").value;
            bases.push_back(std::move(base));
        } while (match(TokenKind::Comma));
    }

    expect(TokenKind::LBrace, "expected '{'");

    // Parse class body: access sections with members
    std::vector<ast::ClassMember> members;
    auto currentAccess = ast::AccessSpecifier::Private; // default

    while (!check(TokenKind::RBrace) && !isAtEnd()) {
        // Check for access specifier label:  public: / protected: / private:
        if ((check(TokenKind::KwPublic) || check(TokenKind::KwProtected) ||
             check(TokenKind::KwPrivate)) && peek().kind == TokenKind::Colon) {
            if (check(TokenKind::KwPublic))         currentAccess = ast::AccessSpecifier::Public;
            else if (check(TokenKind::KwProtected))  currentAccess = ast::AccessSpecifier::Protected;
            else                                      currentAccess = ast::AccessSpecifier::Private;
            advance(); // consume the keyword
            advance(); // consume the colon
            continue;
        }

        auto memberAttrs = parseAttributes();

        // Constructor: init(...) { ... }
        if (check(TokenKind::KwInit)) {
            auto ctorLoc = current().location;
            advance(); // consume 'init'
            auto params = parseParameterList();
            auto body = parseBlockStmt();
            auto block = std::unique_ptr<ast::BlockStmt>(
                static_cast<ast::BlockStmt*>(body.release()));
            auto ctor = std::make_unique<ast::FunctionDecl>(
                "init", std::move(params), ast::TypeRef{"void"}, std::move(block), std::move(ctorLoc));
            ctor->attributes = std::move(memberAttrs);

            ast::ClassMember member;
            member.access = currentAccess;
            member.constructor = std::move(ctor);
            members.push_back(std::move(member));
            continue;
        }

        // Destructor: deinit() { ... }
        if (check(TokenKind::KwDeinit)) {
            auto dtorLoc = current().location;
            advance(); // consume 'deinit'
            expect(TokenKind::LParen, "expected '(' after 'deinit'");
            expect(TokenKind::RParen, "expected ')' after 'deinit('");
            auto body = parseBlockStmt();
            auto block = std::unique_ptr<ast::BlockStmt>(
                static_cast<ast::BlockStmt*>(body.release()));
            auto dtor = std::make_unique<ast::FunctionDecl>(
                "deinit", std::vector<ast::Parameter>{}, ast::TypeRef{"void"}, std::move(block), std::move(dtorLoc));
            dtor->attributes = std::move(memberAttrs);

            ast::ClassMember member;
            member.access = currentAccess;
            member.destructor = std::move(dtor);
            members.push_back(std::move(member));
            continue;
        }

        // virtual / override modifiers
        bool isVirtual = false, isOverride = false;
        if (check(TokenKind::KwVirtual)) { isVirtual = true; advance(); }
        if (check(TokenKind::KwOverride)) { isOverride = true; advance(); }

        // Method: [virtual|override] func name(...) -> Type { ... }
        if (check(TokenKind::KwFunc)) {
            auto methodDecl = parseMethodDecl(std::move(memberAttrs), isVirtual, isOverride);
            ast::ClassMember member;
            member.access = currentAccess;
            member.method = std::unique_ptr<ast::FunctionDecl>(
                static_cast<ast::FunctionDecl*>(methodDecl.release()));
            members.push_back(std::move(member));
            continue;
        }

        // Field: name: Type;
        auto fieldLoc = current().location;
        auto fieldName = expect(TokenKind::Identifier, "expected field name").value;
        expect(TokenKind::Colon, "expected ':' after field name");
        auto fieldType = parseTypeRef();
        match(TokenKind::Semicolon);

        auto field = std::make_unique<ast::StructField>();
        field->name = std::move(fieldName);
        field->type = std::move(fieldType);
        field->location = std::move(fieldLoc);
        field->attributes = std::move(memberAttrs);

        ast::ClassMember member;
        member.access = currentAccess;
        member.field = std::move(field);
        members.push_back(std::move(member));
    }

    expect(TokenKind::RBrace, "expected '}'");

    auto decl = std::make_unique<ast::ClassDecl>(
        std::move(name), std::move(bases), std::move(members), std::move(loc));
    decl->templateParams = std::move(templateParams);
    decl->attributes = std::move(attrs);
    return decl;
}

ast::DeclPtr Parser::parseMethodDecl(std::vector<ast::Attribute> attrs,
                                     bool isVirtual, bool isOverride) {
    auto loc = current().location;
    expect(TokenKind::KwFunc, "expected 'func'");
    auto name = expect(TokenKind::Identifier, "expected method name").value;
    auto params = parseParameterList();

    ast::TypeRef retType;
    if (match(TokenKind::Arrow)) {
        retType = parseTypeRef();
    } else {
        retType.name = "void";
    }

    auto body = parseBlockStmt();
    auto block = std::unique_ptr<ast::BlockStmt>(
        static_cast<ast::BlockStmt*>(body.release()));

    auto decl = std::make_unique<ast::FunctionDecl>(
        std::move(name), std::move(params), std::move(retType),
        std::move(block), std::move(loc));
    decl->attributes = std::move(attrs);
    decl->isVirtual = isVirtual;
    decl->isOverride = isOverride;
    return decl;
}

ast::DeclPtr Parser::parseTypedefDecl() {
    auto loc = current().location;
    expect(TokenKind::KwTypedef, "expected 'typedef'");
    auto newName = expect(TokenKind::Identifier, "expected typedef name").value;

    // Optional template parameters: typedef Callback<T> = func(T) -> void;
    auto templateParams = parseTemplateParams();

    expect(TokenKind::Equal, "expected '=' after typedef name");
    auto aliased = parseTypeRef();
    match(TokenKind::Semicolon);
    auto decl = std::make_unique<ast::TypedefDecl>(std::move(newName), std::move(aliased), std::move(loc));
    decl->templateParams = std::move(templateParams);
    return decl;
}

ast::DeclPtr Parser::parseExternDecl() {
    auto loc = current().location;
    expect(TokenKind::KwExtern, "expected 'extern'");

    // Language string: extern "C"
    auto language = expect(TokenKind::StringLiteral, "expected language string (e.g. \"C\")").value;

    // Optional library string: extern "C" "libm"
    std::string library;
    if (check(TokenKind::StringLiteral)) {
        library = current().value;
        advance();
    }

    // Function signature: func name(params) -> retType;
    expect(TokenKind::KwFunc, "expected 'func' after extern language");
    auto name = expect(TokenKind::Identifier, "expected function name").value;
    auto params = parseParameterList();

    ast::TypeRef retType;
    if (match(TokenKind::Arrow)) {
        retType = parseTypeRef();
    }

    match(TokenKind::Semicolon);

    return std::make_unique<ast::ExternDecl>(
        std::move(language), std::move(library), std::move(name),
        std::move(params), std::move(retType), std::move(loc));
}

// ─── Statements ─────────────────────────────────────────────────────

ast::StmtPtr Parser::parseStatement() {
    if (check(TokenKind::LBrace))    return parseBlockStmt();
    if (check(TokenKind::KwIf))      return parseIfStmt();
    if (check(TokenKind::KwFor))     return parseForStmt();
    if (check(TokenKind::KwWhile))   return parseWhileStmt();
    if (check(TokenKind::KwReturn))  return parseReturnStmt();
    if (check(TokenKind::KwVar))     return parseVarDeclStmt(false);
    if (check(TokenKind::KwLet) || check(TokenKind::KwConst))
        return parseVarDeclStmt(true);

    // Expression statement
    auto loc = current().location;
    auto expr = parseExpression();
    match(TokenKind::Semicolon);
    return std::make_unique<ast::ExprStmt>(std::move(expr), std::move(loc));
}

ast::StmtPtr Parser::parseBlockStmt() {
    auto loc = current().location;
    expect(TokenKind::LBrace, "expected '{'");

    std::vector<ast::StmtPtr> stmts;
    while (!check(TokenKind::RBrace) && !isAtEnd()) {
        stmts.push_back(parseStatement());
    }

    expect(TokenKind::RBrace, "expected '}'");
    return std::make_unique<ast::BlockStmt>(std::move(stmts), std::move(loc));
}

ast::StmtPtr Parser::parseIfStmt() {
    auto loc = current().location;
    expect(TokenKind::KwIf, "expected 'if'");
    expect(TokenKind::LParen, "expected '('");
    auto cond = parseExpression();
    expect(TokenKind::RParen, "expected ')'");

    auto then = parseStatement();

    ast::StmtPtr else_ = nullptr;
    if (match(TokenKind::KwElse)) {
        else_ = parseStatement();
    }

    return std::make_unique<ast::IfStmt>(
        std::move(cond), std::move(then), std::move(else_), std::move(loc));
}

ast::StmtPtr Parser::parseForStmt() {
    auto loc = current().location;
    expect(TokenKind::KwFor, "expected 'for'");
    expect(TokenKind::LParen, "expected '('");

    ast::StmtPtr init = nullptr;
    if (!check(TokenKind::Semicolon)) {
        if (check(TokenKind::KwVar)) init = parseVarDeclStmt(false);
        else if (check(TokenKind::KwLet)) init = parseVarDeclStmt(true);
        else {
            auto eloc = current().location;
            auto expr = parseExpression();
            match(TokenKind::Semicolon);
            init = std::make_unique<ast::ExprStmt>(std::move(expr), std::move(eloc));
        }
    } else {
        match(TokenKind::Semicolon);
    }

    ast::ExprPtr cond = nullptr;
    if (!check(TokenKind::Semicolon)) cond = parseExpression();
    match(TokenKind::Semicolon);

    ast::ExprPtr inc = nullptr;
    if (!check(TokenKind::RParen)) inc = parseExpression();
    expect(TokenKind::RParen, "expected ')'");

    auto body = parseStatement();
    return std::make_unique<ast::ForStmt>(
        std::move(init), std::move(cond), std::move(inc),
        std::move(body), std::move(loc));
}

ast::StmtPtr Parser::parseWhileStmt() {
    auto loc = current().location;
    expect(TokenKind::KwWhile, "expected 'while'");
    expect(TokenKind::LParen, "expected '('");
    auto cond = parseExpression();
    expect(TokenKind::RParen, "expected ')'");
    auto body = parseStatement();
    return std::make_unique<ast::WhileStmt>(
        std::move(cond), std::move(body), std::move(loc));
}

ast::StmtPtr Parser::parseReturnStmt() {
    auto loc = current().location;
    expect(TokenKind::KwReturn, "expected 'return'");

    ast::ExprPtr val = nullptr;
    if (!check(TokenKind::Semicolon)) {
        val = parseExpression();
    }
    match(TokenKind::Semicolon);
    return std::make_unique<ast::ReturnStmt>(std::move(val), std::move(loc));
}

ast::StmtPtr Parser::parseVarDeclStmt(bool isConst) {
    auto loc = current().location;
    if (isConst) {
        if (!match(TokenKind::KwLet) && !match(TokenKind::KwConst)) {
            expect(TokenKind::KwLet, "expected 'let' or 'const'");
        }
    } else {
        expect(TokenKind::KwVar, "expected 'var'");
    }

    auto name = expect(TokenKind::Identifier, "expected variable name").value;

    ast::TypeRef type;
    if (match(TokenKind::Colon)) {
        type = parseTypeRef();
    }

    ast::ExprPtr init = nullptr;
    if (match(TokenKind::Equal)) {
        init = parseExpression();
    }
    match(TokenKind::Semicolon);

    return std::make_unique<ast::VarDeclStmt>(
        std::move(name), std::move(type), std::move(init), isConst, std::move(loc));
}

// ─── Expressions (Pratt-style precedence climbing) ──────────────────

ast::ExprPtr Parser::parseExpression() {
    return parseAssignment();
}

ast::ExprPtr Parser::parseAssignment() {
    auto expr = parseLogicalOr();

    if (check(TokenKind::Equal)) {
        auto loc = current().location;
        advance();
        auto rhs = parseAssignment();
        return std::make_unique<ast::BinaryOpExpr>(
            TokenKind::Equal, std::move(expr), std::move(rhs), std::move(loc));
    }

    return expr;
}

ast::ExprPtr Parser::parseLogicalOr() {
    auto left = parseLogicalAnd();

    while (check(TokenKind::PipePipe)) {
        auto loc = current().location;
        advance();
        auto right = parseLogicalAnd();
        left = std::make_unique<ast::BinaryOpExpr>(
            TokenKind::PipePipe, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseLogicalAnd() {
    auto left = parseEquality();

    while (check(TokenKind::AmpAmp)) {
        auto loc = current().location;
        advance();
        auto right = parseEquality();
        left = std::make_unique<ast::BinaryOpExpr>(
            TokenKind::AmpAmp, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseEquality() {
    auto left = parseComparison();

    while (check(TokenKind::EqualEqual) || check(TokenKind::BangEqual)) {
        auto op = current().kind;
        auto loc = current().location;
        advance();
        auto right = parseComparison();
        left = std::make_unique<ast::BinaryOpExpr>(
            op, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseComparison() {
    auto left = parseAddition();

    while (check(TokenKind::Less) || check(TokenKind::LessEqual) ||
           check(TokenKind::Greater) || check(TokenKind::GreaterEqual)) {
        auto op = current().kind;
        auto loc = current().location;
        advance();
        auto right = parseAddition();
        left = std::make_unique<ast::BinaryOpExpr>(
            op, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseAddition() {
    auto left = parseMultiplication();

    while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
        auto op = current().kind;
        auto loc = current().location;
        advance();
        auto right = parseMultiplication();
        left = std::make_unique<ast::BinaryOpExpr>(
            op, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseMultiplication() {
    auto left = parseUnary();

    while (check(TokenKind::Star) || check(TokenKind::Slash) || check(TokenKind::Percent)) {
        auto op = current().kind;
        auto loc = current().location;
        advance();
        auto right = parseUnary();
        left = std::make_unique<ast::BinaryOpExpr>(
            op, std::move(left), std::move(right), std::move(loc));
    }

    return left;
}

ast::ExprPtr Parser::parseUnary() {
    if (check(TokenKind::Minus) || check(TokenKind::Bang) || check(TokenKind::Tilde)) {
        auto op = current().kind;
        auto loc = current().location;
        advance();
        auto operand = parseUnary();
        return std::make_unique<ast::UnaryOpExpr>(
            op, std::move(operand), true, std::move(loc));
    }
    return parsePostfix();
}

ast::ExprPtr Parser::parsePostfix() {
    auto expr = parsePrimary();

    while (true) {
        if (check(TokenKind::Less) && expr->kind == ast::ExprKind::Identifier) {
            // Try to parse template arguments: Name<int, string>(...)
            auto targs = tryParseTemplateArgs();
            if (!targs.empty() && check(TokenKind::LParen)) {
                // This is a generic call: Name<T>(args)
                auto loc = current().location;
                advance(); // (
                std::vector<ast::ExprPtr> args;
                if (!check(TokenKind::RParen)) {
                    args.push_back(parseExpression());
                    while (match(TokenKind::Comma)) {
                        args.push_back(parseExpression());
                    }
                }
                expect(TokenKind::RParen, "expected ')'");
                auto call = std::make_unique<ast::CallExpr>(
                    std::move(expr), std::move(args), std::move(loc));
                call->templateArgs = std::move(targs);
                expr = std::move(call);
                continue;
            }
            // If tryParseTemplateArgs returned empty or no '(' follows,
            // it already backtracked — fall through to other postfix ops
        }
        if (check(TokenKind::LParen)) {
            // Function call
            auto loc = current().location;
            advance(); // (
            std::vector<ast::ExprPtr> args;
            if (!check(TokenKind::RParen)) {
                args.push_back(parseExpression());
                while (match(TokenKind::Comma)) {
                    args.push_back(parseExpression());
                }
            }
            expect(TokenKind::RParen, "expected ')'");
            expr = std::make_unique<ast::CallExpr>(
                std::move(expr), std::move(args), std::move(loc));
        } else if (check(TokenKind::Dot)) {
            auto loc = current().location;
            advance(); // .
            // Allow init/deinit as member names (e.g. Base.init(args))
            std::string member;
            if (check(TokenKind::KwInit)) {
                member = "init";
                advance();
            } else if (check(TokenKind::KwDeinit)) {
                member = "deinit";
                advance();
            } else {
                member = expect(TokenKind::Identifier, "expected member name").value;
            }
            expr = std::make_unique<ast::MemberAccessExpr>(
                std::move(expr), std::move(member), std::move(loc));
        } else if (check(TokenKind::LBracket)) {
            auto loc = current().location;
            advance(); // [
            auto index = parseExpression();
            expect(TokenKind::RBracket, "expected ']'");
            expr = std::make_unique<ast::IndexExpr>(
                std::move(expr), std::move(index), std::move(loc));
        } else {
            break;
        }
    }

    return expr;
}

ast::ExprPtr Parser::parsePrimary() {
    auto loc = current().location;

    if (check(TokenKind::IntLiteral)) {
        auto val = std::stoll(current().value);
        advance();
        return std::make_unique<ast::IntLiteralExpr>(val, std::move(loc));
    }

    if (check(TokenKind::FloatLiteral)) {
        auto val = std::stod(current().value);
        advance();
        return std::make_unique<ast::FloatLiteralExpr>(val, std::move(loc));
    }

    if (check(TokenKind::BoolLiteral)) {
        bool val = current().value == "true";
        advance();
        return std::make_unique<ast::BoolLiteralExpr>(val, std::move(loc));
    }

    if (check(TokenKind::StringLiteral)) {
        auto val = current().value;
        advance();
        return std::make_unique<ast::StringLiteralExpr>(std::move(val), std::move(loc));
    }

    if (check(TokenKind::Identifier)) {
        auto name = current().value;
        advance();
        return std::make_unique<ast::IdentifierExpr>(std::move(name), std::move(loc));
    }

    // Type keywords can be used as constructors (e.g. vec4(...), mat4(...))
    if (check(TokenKind::KwVec2) || check(TokenKind::KwVec3) || check(TokenKind::KwVec4) ||
        check(TokenKind::KwMat2) || check(TokenKind::KwMat3) || check(TokenKind::KwMat4) ||
        check(TokenKind::KwInt) || check(TokenKind::KwFloat) || check(TokenKind::KwBool)) {
        auto name = current().value;
        advance();
        return std::make_unique<ast::IdentifierExpr>(std::move(name), std::move(loc));
    }

    // this
    if (check(TokenKind::KwThis)) {
        advance();
        return std::make_unique<ast::ThisExpr>(std::move(loc));
    }

    // super — treated as an identifier so super.init(...) works via MemberAccess
    if (check(TokenKind::KwSuper)) {
        advance();
        return std::make_unique<ast::IdentifierExpr>("super", std::move(loc));
    }

    if (match(TokenKind::LParen)) {
        auto expr = parseExpression();
        expect(TokenKind::RParen, "expected ')'");
        return expr;
    }

    m_diag.error(loc, "unexpected token in expression: " + current().value);
    advance();
    return std::make_unique<ast::IntLiteralExpr>(0, std::move(loc)); // error recovery
}

// ─── Types ──────────────────────────────────────────────────────────

ast::TypeRef Parser::parseTypeRef() {
    ast::TypeRef type;
    type.location = current().location;

    if (match(TokenKind::KwConst)) {
        type.isConst = true;
    }

    type.name = current().value;
    advance();

    // Parse optional template arguments: MyType<int, string>
    if (check(TokenKind::Less)) {
        // Save position for backtracking if this isn't a template arg list
        size_t saved = m_pos;
        advance(); // consume '<'

        // Try to parse as template arguments
        std::vector<ast::TypeRef> targs;
        bool valid = true;

        if (!check(TokenKind::Greater)) {
            targs.push_back(parseTypeRef());
            while (match(TokenKind::Comma)) {
                targs.push_back(parseTypeRef());
            }
        }

        if (check(TokenKind::Greater)) {
            advance(); // consume '>'
            type.templateArgs = std::move(targs);
        } else {
            // Not a valid template arg list — backtrack
            m_pos = saved;
        }
    }

    return type;
}

// ─── Template Parameters ────────────────────────────────────────────

std::vector<std::string> Parser::parseTemplateParams() {
    std::vector<std::string> params;
    if (!check(TokenKind::Less)) return params;

    advance(); // consume '<'

    if (!check(TokenKind::Greater)) {
        params.push_back(expect(TokenKind::Identifier, "expected template parameter name").value);
        while (match(TokenKind::Comma)) {
            params.push_back(expect(TokenKind::Identifier, "expected template parameter name").value);
        }
    }

    expect(TokenKind::Greater, "expected '>' after template parameters");
    return params;
}

std::vector<ast::TypeRef> Parser::tryParseTemplateArgs() {
    std::vector<ast::TypeRef> args;
    if (!check(TokenKind::Less)) return args;

    // Save position for backtracking
    size_t saved = m_pos;
    advance(); // consume '<'

    if (!check(TokenKind::Greater)) {
        args.push_back(parseTypeRef());
        while (match(TokenKind::Comma)) {
            args.push_back(parseTypeRef());
        }
    }

    if (check(TokenKind::Greater)) {
        advance(); // consume '>'
        return args;
    }

    // Not a valid template arg list — backtrack
    m_pos = saved;
    return {};
}

// ─── Attributes ─────────────────────────────────────────────────────

std::vector<ast::Attribute> Parser::parseAttributes() {
    std::vector<ast::Attribute> attrs;
    while (check(TokenKind::At)) {
        attrs.push_back(parseAttribute());
    }
    return attrs;
}

ast::Attribute Parser::parseAttribute() {
    auto loc = current().location;
    expect(TokenKind::At, "expected '@'");

    ast::Attribute attr;
    attr.location = std::move(loc);
    // Accept both identifiers and keywords as attribute names
    // (e.g. @vertex, @fragment, @compute are keywords used as attributes)
    if (check(TokenKind::Identifier) ||
        check(TokenKind::KwVertex) || check(TokenKind::KwFragment) ||
        check(TokenKind::KwCompute) || check(TokenKind::KwKernel) ||
        check(TokenKind::KwUniform) || check(TokenKind::KwBuffer)) {
        attr.name = current().value;
        advance();
    } else {
        attr.name = expect(TokenKind::Identifier, "expected attribute name").value;
    }

    if (match(TokenKind::LParen)) {
        if (!check(TokenKind::RParen)) {
            attr.arguments.push_back(parseExpression());
            while (match(TokenKind::Comma)) {
                attr.arguments.push_back(parseExpression());
            }
        }
        expect(TokenKind::RParen, "expected ')'");
    }

    return attr;
}

// ─── Parameters ─────────────────────────────────────────────────────

std::vector<ast::Parameter> Parser::parseParameterList() {
    expect(TokenKind::LParen, "expected '('");

    std::vector<ast::Parameter> params;
    if (!check(TokenKind::RParen)) {
        params.push_back(parseParameter());
        while (match(TokenKind::Comma)) {
            params.push_back(parseParameter());
        }
    }

    expect(TokenKind::RParen, "expected ')'");
    return params;
}

ast::Parameter Parser::parseParameter() {
    ast::Parameter param;
    param.location = current().location;

    // Check for qualifier (keyword tokens in shader mode, identifiers otherwise)
    if (match(TokenKind::KwIn))       param.qualifier = ast::ParamQualifier::In;
    else if (match(TokenKind::KwOut)) param.qualifier = ast::ParamQualifier::Out;
    else if (match(TokenKind::KwInOut)) param.qualifier = ast::ParamQualifier::InOut;
    else if (match(TokenKind::KwUniform)) param.qualifier = ast::ParamQualifier::Uniform;
    else if (check(TokenKind::Identifier)) {
        // Contextual shader qualifiers when shader keywords are disabled
        const auto& val = current().value;
        if (val == "in")      { advance(); param.qualifier = ast::ParamQualifier::In; }
        else if (val == "out")    { advance(); param.qualifier = ast::ParamQualifier::Out; }
        else if (val == "inout")  { advance(); param.qualifier = ast::ParamQualifier::InOut; }
        else if (val == "uniform"){ advance(); param.qualifier = ast::ParamQualifier::Uniform; }
    }

    param.name = expect(TokenKind::Identifier, "expected parameter name").value;
    expect(TokenKind::Colon, "expected ':'");
    param.type = parseTypeRef();

    return param;
}

// ─── Utilities ──────────────────────────────────────────────────────

const Token& Parser::current() const {
    if (m_pos < m_tokens.size()) return m_tokens[m_pos];
    static Token eof{TokenKind::EndOfFile, "", {"", 0, 0}};
    return eof;
}

const Token& Parser::advance() {
    const Token& tok = current();
    if (m_pos < m_tokens.size()) m_pos++;
    return tok;
}

const Token& Parser::peek(int offset) const {
    size_t idx = m_pos + offset;
    if (idx < m_tokens.size()) return m_tokens[idx];
    static Token eof{TokenKind::EndOfFile, "", {"", 0, 0}};
    return eof;
}

bool Parser::check(TokenKind kind) const {
    return current().kind == kind;
}

bool Parser::match(TokenKind kind) {
    if (check(kind)) {
        advance();
        return true;
    }
    return false;
}

const Token& Parser::expect(TokenKind kind, const std::string& message) {
    if (check(kind)) {
        return advance();
    }
    m_diag.error(current().location, message + ", got '" + current().value + "'");
    static Token err{TokenKind::Unknown, "", {"", 0, 0}};
    return err;
}

bool Parser::isAtEnd() const {
    return current().kind == TokenKind::EndOfFile;
}

} // namespace slim
