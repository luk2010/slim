#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"
#include "slim/core/Diagnostics.h"
#include "slim/plugin/PluginRegistry.h"
#include "slim/backends/GLSLBackend.h"
#include "slim/backends/CppBackend.h"
#include "slim/vm/VM.h"
#include "slim/vm/VMContext.h"
#include "slim/vm/Value.h"

#include <cassert>
#include <iostream>
#include <sstream>
#include <cmath>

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

// ─── VM tests ───────────────────────────────────────────────────────

void testVMArithmetic() {
    std::string src = R"(
        func main() -> int {
            var a: int = 10;
            var b: int = 3;
            return a + b * 2;
        }
    )";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 16);

    std::cout << "  [PASS] testVMArithmetic\n";
}

void testVMNativeFunction() {
    std::string src = R"(
        func main() -> float {
            return square(5.0);
        }
    )";

    slim::vm::VMContext ctx;
    ctx.bindFunction("square", [](slim::vm::VMContext&, const std::vector<slim::vm::Value>& args) -> slim::vm::Value {
        double v = args[0].toNumber();
        return slim::vm::Value::makeFloat(v * v);
    });

    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Float);
    assert(std::abs(result.floatVal - 25.0) < 0.001);

    std::cout << "  [PASS] testVMNativeFunction\n";
}

void testVMContextBinding() {
    std::string src = R"(
        func main() -> float {
            return screenWidth + 1.0;
        }
    )";

    slim::vm::VMContext ctx;
    ctx.bindValue("screenWidth", slim::vm::Value::makeFloat(1920.0));

    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Float);
    assert(std::abs(result.floatVal - 1921.0) < 0.001);

    std::cout << "  [PASS] testVMContextBinding\n";
}

void testVMVectorOps() {
    std::string src = R"(
        func main() -> float {
            var v: vec3 = vec3(1.0, 2.0, 3.0);
            return v.y;
        }
    )";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Float);
    assert(std::abs(result.floatVal - 2.0) < 0.001);

    std::cout << "  [PASS] testVMVectorOps\n";
}

void testVMControlFlow() {
    std::string src = R"(
        func main() -> int {
            var sum: int = 0;
            for (var i: int = 0; i < 5; i = i + 1) {
                sum = sum + i;
            }
            return sum;
        }
    )";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 10);

    std::cout << "  [PASS] testVMControlFlow\n";
}

void testVMFunctionCalls() {
    std::string src = R"(
        func add(a: int, b: int) -> int {
            return a + b;
        }
        func main() -> int {
            return add(3, 4);
        }
    )";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 7);

    std::cout << "  [PASS] testVMFunctionCalls\n";
}

void testVMIfElse() {
    std::string src = R"(
        func main() -> int {
            var x: int = 10;
            if (x > 5) {
                return 1;
            } else {
                return 0;
            }
        }
    )";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.intVal == 1);

    std::cout << "  [PASS] testVMIfElse\n";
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

    std::cout << "\nVM:\n";
    testVMArithmetic();
    testVMNativeFunction();
    testVMContextBinding();
    testVMVectorOps();
    testVMControlFlow();
    testVMFunctionCalls();
    testVMIfElse();

    std::cout << "\nAll tests passed!\n";
    return 0;
}
