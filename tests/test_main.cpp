#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"
#include "slim/core/Diagnostics.h"
#include "slim/plugin/PluginRegistry.h"
#include "slim/backends/GLSLBackend.h"
#include "slim/backends/CppBackend.h"

#include <cassert>
#include <iostream>
#include <sstream>

// ─── Lexer tests ────────────────────────────────────────────────────

void testLexerBasic() {
    slim::Lexer lexer("func main() { return 42; }");
    auto tokens = lexer.tokenize();

    assert(tokens[0].kind == slim::TokenKind::KwFunc);
    assert(tokens[1].kind == slim::TokenKind::Identifier);
    assert(tokens[1].value == "main");
    assert(tokens[2].kind == slim::TokenKind::LParen);
    assert(tokens[3].kind == slim::TokenKind::RParen);
    assert(tokens[4].kind == slim::TokenKind::LBrace);
    assert(tokens[5].kind == slim::TokenKind::KwReturn);
    assert(tokens[6].kind == slim::TokenKind::IntLiteral);
    assert(tokens[6].value == "42");
    assert(tokens[7].kind == slim::TokenKind::Semicolon);
    assert(tokens[8].kind == slim::TokenKind::RBrace);
    assert(tokens[9].kind == slim::TokenKind::EndOfFile);

    std::cout << "  [PASS] testLexerBasic\n";
}

void testLexerOperators() {
    slim::Lexer lexer("a == b && c != d || e >= f");
    auto tokens = lexer.tokenize();

    assert(tokens[1].kind == slim::TokenKind::EqualEqual);
    assert(tokens[3].kind == slim::TokenKind::AmpAmp);
    assert(tokens[5].kind == slim::TokenKind::BangEqual);
    assert(tokens[7].kind == slim::TokenKind::PipePipe);
    assert(tokens[9].kind == slim::TokenKind::GreaterEqual);

    std::cout << "  [PASS] testLexerOperators\n";
}

void testLexerStrings() {
    slim::Lexer lexer("\"hello world\" \"escape\\n\"");
    auto tokens = lexer.tokenize();

    assert(tokens[0].kind == slim::TokenKind::StringLiteral);
    assert(tokens[0].value == "hello world");
    assert(tokens[1].kind == slim::TokenKind::StringLiteral);
    assert(tokens[1].value == "escape\n");

    std::cout << "  [PASS] testLexerStrings\n";
}

void testLexerComments() {
    slim::Lexer lexer("a // comment\nb /* block */ c");
    auto tokens = lexer.tokenize();

    assert(tokens[0].value == "a");
    assert(tokens[1].value == "b");
    assert(tokens[2].value == "c");

    std::cout << "  [PASS] testLexerComments\n";
}

// ─── Parser tests ───────────────────────────────────────────────────

void testParserFunction() {
    slim::Lexer lexer("func add(a: int, b: int) -> int { return a + b; }");
    auto tokens = lexer.tokenize();

    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    assert(unit.declarations.size() == 1);
    assert(unit.declarations[0]->kind == slim::ast::DeclKind::Function);

    auto& fn = static_cast<slim::ast::FunctionDecl&>(*unit.declarations[0]);
    assert(fn.name == "add");
    assert(fn.params.size() == 2);
    assert(fn.returnType.name == "int");

    std::cout << "  [PASS] testParserFunction\n";
}

void testParserStruct() {
    slim::Lexer lexer("struct Vertex { position: vec3; color: vec4; }");
    auto tokens = lexer.tokenize();

    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    assert(unit.declarations.size() == 1);

    auto& s = static_cast<slim::ast::StructDecl&>(*unit.declarations[0]);
    assert(s.name == "Vertex");
    assert(s.fields.size() == 2);
    assert(s.fields[0].name == "position");
    assert(s.fields[0].type.name == "vec3");

    std::cout << "  [PASS] testParserStruct\n";
}

void testParserAttributes() {
    slim::Lexer lexer("@vertex func main() { }");
    auto tokens = lexer.tokenize();

    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    auto& fn = static_cast<slim::ast::FunctionDecl&>(*unit.declarations[0]);
    assert(fn.attributes.size() == 1);
    assert(fn.attributes[0].name == "vertex");

    std::cout << "  [PASS] testParserAttributes\n";
}

// ─── Backend tests ──────────────────────────────────────────────────

void testGLSLBackend() {
    std::string src = R"(
        struct Vertex {
            position: vec3;
            color: vec4;
        }

        func main() {
            var x: float = 1.0;
            return;
        }
    )";

    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();
    assert(!diag.hasErrors());

    auto backend = slim::PluginRegistry::instance().createBackend("glsl");
    assert(backend != nullptr);

    std::ostringstream out;
    assert(backend->emit(unit, out));
    assert(!out.str().empty());
    assert(out.str().find("#version 450") != std::string::npos);
    assert(out.str().find("struct Vertex") != std::string::npos);

    std::cout << "  [PASS] testGLSLBackend\n";
}

void testCppBackend() {
    std::string src = "func add(a: int, b: int) -> int { return a + b; }";

    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();
    assert(!diag.hasErrors());

    auto backend = slim::PluginRegistry::instance().createBackend("cpp");
    assert(backend != nullptr);

    std::ostringstream out;
    assert(backend->emit(unit, out));
    assert(out.str().find("int32_t add(") != std::string::npos);

    std::cout << "  [PASS] testCppBackend\n";
}

void testPluginRegistry() {
    auto& reg = slim::PluginRegistry::instance();
    auto backends = reg.availableBackends();

    assert(reg.hasBackend("glsl"));
    assert(reg.hasBackend("cpp"));
    assert(!reg.hasBackend("nonexistent"));

    std::cout << "  [PASS] testPluginRegistry\n";
}

// ─── Main ───────────────────────────────────────────────────────────

int main() {
    std::cout << "=== Slim Test Suite ===\n\n";

    std::cout << "Lexer:\n";
    testLexerBasic();
    testLexerOperators();
    testLexerStrings();
    testLexerComments();

    std::cout << "\nParser:\n";
    testParserFunction();
    testParserStruct();
    testParserAttributes();

    std::cout << "\nBackends:\n";
    testGLSLBackend();
    testCppBackend();
    testPluginRegistry();

    std::cout << "\nAll tests passed!\n";
    return 0;
}
