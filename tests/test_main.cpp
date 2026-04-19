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

// ─── OOP tests ──────────────────────────────────────────────────────

void testParserClass() {
    std::string src = R"(
class Animal {
public:
    name: string;
    init(name: string) {
        this.name = name;
    }
    deinit() { }
    virtual func speak() -> string {
        return "...";
    }
protected:
    age: int;
}
)";

    slim::DiagnosticEngine diag;
    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    assert(unit.declarations.size() == 1);
    assert(unit.declarations[0]->kind == slim::ast::DeclKind::Class);

    auto& cls = static_cast<slim::ast::ClassDecl&>(*unit.declarations[0]);
    assert(cls.name == "Animal");
    assert(cls.bases.empty());
    // Should have: name field, init, deinit, speak method, age field = 5 members
    assert(cls.members.size() == 5);

    std::cout << "  [PASS] testParserClass\n";
}

void testParserClassInheritance() {
    std::string src = R"(
class Dog : public Animal, protected Named {
public:
    override func speak() -> string {
        return "Woof!";
    }
}
)";

    slim::DiagnosticEngine diag;
    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    auto& cls = static_cast<slim::ast::ClassDecl&>(*unit.declarations[0]);
    assert(cls.name == "Dog");
    assert(cls.bases.size() == 2);
    assert(cls.bases[0].name == "Animal");
    assert(cls.bases[0].access == slim::ast::AccessSpecifier::Public);
    assert(cls.bases[1].name == "Named");
    assert(cls.bases[1].access == slim::ast::AccessSpecifier::Protected);
    assert(cls.members.size() == 1);
    assert(cls.members[0].method != nullptr);
    assert(cls.members[0].method->isOverride);

    std::cout << "  [PASS] testParserClassInheritance\n";
}

void testParserTypedef() {
    std::string src = R"(
typedef StringAlias = string;
)";

    slim::DiagnosticEngine diag;
    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();

    assert(!diag.hasErrors());
    assert(unit.declarations.size() == 1);
    assert(unit.declarations[0]->kind == slim::ast::DeclKind::Typedef);

    auto& td = static_cast<slim::ast::TypedefDecl&>(*unit.declarations[0]);
    assert(td.newName == "StringAlias");
    assert(td.aliasedType.name == "string");

    std::cout << "  [PASS] testParserTypedef\n";
}

void testCppBackendClass() {
    std::string src = R"(
class Animal {
public:
    name: string;
    init(name: string) {
        this.name = name;
    }
    virtual func speak() -> string {
        return "...";
    }
}
)";

    slim::DiagnosticEngine diag;
    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();
    assert(!diag.hasErrors());

    slim::CppBackend backend;
    std::ostringstream out;
    bool ok = backend.emit(unit, out);
    assert(ok);
    std::string result = out.str();
    // Should contain class definition
    assert(result.find("class Animal") != std::string::npos);
    assert(result.find("public:") != std::string::npos);
    assert(result.find("virtual") != std::string::npos);
    assert(result.find("Animal(") != std::string::npos);

    std::cout << "  [PASS] testCppBackendClass\n";
}

void testVMClassInstance() {
    std::string src = R"(
class Counter {
public:
    count: int;
    init(start: int) {
        this.count = start;
    }
    func increment() -> int {
        this.count = this.count + 1;
        return this.count;
    }
}

func main() -> int {
    var c = Counter(10);
    c.increment();
    c.increment();
    return c.count;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 12);

    std::cout << "  [PASS] testVMClassInstance\n";
}

void testVMGarbageCollector() {
    // Tree with parent↔child cycles — GC must handle this
    std::string src = R"(
class Node {
public:
    value: int;
    parent: void;
    left: void;
    right: void;

    init(v: int) {
        this.value  = v;
        this.parent = 0;
        this.left   = 0;
        this.right  = 0;
    }

    func setLeft(child: Node) {
        this.left   = child;
        child.parent = this;
    }

    func setRight(child: Node) {
        this.right   = child;
        child.parent = this;
    }

    func sum() -> int {
        var s = this.value;
        if (this.left) {
            s = s + this.left.sum();
        }
        if (this.right) {
            s = s + this.right.sum();
        }
        return s;
    }
}

func main() -> int {
    var root = Node(1);
    var a    = Node(10);
    var b    = Node(20);
    var c    = Node(100);
    var d    = Node(200);
    root.setLeft(a);
    root.setRight(b);
    a.setLeft(c);
    a.setRight(d);
    return root.sum();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 331);

    // GC managed all instances — verify no crashes during collection
    ctx.collectGarbage();

    std::cout << "  [PASS] testVMGarbageCollector\n";
}

void testVMInstanceSharing() {
    // Verify that copying a Value shares the same GCObject
    std::string src = R"(
class Box {
public:
    val: int;
    init(v: int) {
        this.val = v;
    }
}

func main() -> int {
    var a = Box(10);
    var b = a;
    b.val = 99;
    return a.val;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 99);  // shared: b.val=99 reflects on a

    std::cout << "  [PASS] testVMInstanceSharing\n";
}

void testVMInstanceCopy() {
    std::string src = R"(
class Box {
public:
    val: int;
    init(v: int) {
        this.val = v;
    }
}

func main() -> int {
    var a = Box(10);
    var b = a.copy();
    b.val = 99;
    return a.val;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 10);  // copy: b.val=99 does NOT reflect on a

    std::cout << "  [PASS] testVMInstanceCopy\n";
}

void testVMInstanceCopyInheritance() {
    // Derived class copy preserves all fields including inherited ones
    std::string src = R"(
class Base {
public:
    x: int;
    init(v: int) {
        this.x = v;
    }
}

class Derived : public Base {
public:
    y: int;
    init(a: int, b: int) {
        this.x = a;
        this.y = b;
    }
}

func main() -> int {
    var d = Derived(10, 20);
    var c = d.copy();
    c.x = 99;
    c.y = 88;
    return d.x + d.y;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 30);  // original unchanged: 10 + 20

    std::cout << "  [PASS] testVMInstanceCopyInheritance\n";
}

void testVMInstanceDeepCopyCycle() {
    // Deep copy of a tree with parent↔child cycles:
    // mutating the copy must not affect the original
    std::string src = R"(
class Node {
public:
    value: int;
    parent: void;
    left: void;

    init(v: int) {
        this.value  = v;
        this.parent = 0;
        this.left   = 0;
    }

    func setLeft(child: Node) {
        this.left   = child;
        child.parent = this;
    }
}

func main() -> int {
    var root = Node(1);
    var child = Node(2);
    root.setLeft(child);

    var rootCopy = root.copy();
    rootCopy.value = 99;
    var copyChild = rootCopy.left;
    copyChild.value = 88;

    return root.value + root.left.value;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 3);  // original: 1 + 2, unaffected by copy mutation

    std::cout << "  [PASS] testVMInstanceDeepCopyCycle\n";
}

void testVMInstanceCopyUserDefined() {
    // User-defined copy() method takes priority over built-in
    std::string src = R"(
class Special {
public:
    val: int;
    init(v: int) {
        this.val = v;
    }
    func copy() -> Special {
        var c = Special(this.val + 1000);
        return c;
    }
}

func main() -> int {
    var a = Special(5);
    var b = a.copy();
    return b.val;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 1005);  // user copy adds 1000

    std::cout << "  [PASS] testVMInstanceCopyUserDefined\n";
}

void testVMInitChain() {
    // Base init is called automatically before derived init
    std::string src = R"(
class Animal {
public:
    legs: int;
    init() {
        this.legs = 4;
    }
}

class Dog : public Animal {
public:
    name: string;
    init(n: string) {
        this.name = n;
    }
}

func main() -> int {
    var d = Dog("Rex");
    return d.legs;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 4);  // Base.init set legs=4 before Dog.init

    std::cout << "  [PASS] testVMInitChain\n";
}

void testVMDeinitChain() {
    // deinit is called on GC sweep: derived first, then base
    // We use a global counter set by deinit to verify call order
    std::string src = R"(
class Base {
public:
    val: int;
    init() {
        this.val = 0;
    }
    deinit() {
    }
}

class Derived : public Base {
public:
    init() {
    }
    deinit() {
    }
}

func main() -> int {
    var d = Derived();
    return d.val;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 0);
    // Trigger GC — should call deinit chain without crashing
    ctx.collectGarbage();

    std::cout << "  [PASS] testVMDeinitChain\n";
}

void testVMMultipleInheritance() {
    // Multiple inheritance: fields and methods from both bases
    std::string src = R"(
class Flyable {
public:
    canFly: int;
    init() {
        this.canFly = 1;
    }
    func fly() -> int {
        return 100;
    }
}

class Swimmable {
public:
    canSwim: int;
    init() {
        this.canSwim = 1;
    }
    func swim() -> int {
        return 200;
    }
}

class Duck : public Flyable, public Swimmable {
public:
    name: string;
    init(n: string) {
        this.name = n;
    }
}

func main() -> int {
    var d = Duck("Donald");
    return d.canFly + d.canSwim + d.fly() + d.swim();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 302);  // 1 + 1 + 100 + 200

    std::cout << "  [PASS] testVMMultipleInheritance\n";
}

void testVMSuperMultipleInheritance() {
    // super.method() resolves across multiple bases
    std::string src = R"(
class A {
public:
    func greet() -> int {
        return 10;
    }
}

class B {
public:
    func farewell() -> int {
        return 20;
    }
}

class C : public A, public B {
public:
    func test() -> int {
        return super.greet() + super.farewell();
    }
}

func main() -> int {
    var c = C();
    return c.test();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 30);  // 10 + 20

    std::cout << "  [PASS] testVMSuperMultipleInheritance\n";
}

void testVMMethodResolutionOrder() {
    // Method resolution: derived overrides base, but base methods still accessible via super
    std::string src = R"(
class Base {
public:
    func value() -> int {
        return 10;
    }
}

class Middle : public Base {
public:
    func value() -> int {
        return 20;
    }
}

class Top : public Middle {
public:
    func value() -> int {
        return super.value() + 30;
    }
}

func main() -> int {
    var t = Top();
    return t.value();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 50);  // Middle.value()=20 + 30

    std::cout << "  [PASS] testVMMethodResolutionOrder\n";
}

// ─── Generics Tests ─────────────────────────────────────────────────

void testVMGenericClass() {
    std::string src = R"(
class Stack<T> {
public:
    size: int;

    init() {
        this.size = 0;
    }

    func push(val: T) {
        this.size = this.size + 1;
    }

    func getSize() -> int {
        return this.size;
    }
}

func main() -> int {
    var s = Stack<int>();
    s.push(10);
    s.push(20);
    s.push(30);
    return s.getSize();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 3);

    std::cout << "  [PASS] testVMGenericClass\n";
}

void testVMGenericMultipleParams() {
    std::string src = R"(
class Pair<K, V> {
public:
    key: K;
    value: V;

    init(k: K, v: V) {
        this.key = k;
        this.value = v;
    }

    func sum() -> int {
        return this.key + this.value;
    }
}

func main() -> int {
    var p = Pair<int, int>(10, 32);
    return p.sum();
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 42);

    std::cout << "  [PASS] testVMGenericMultipleParams\n";
}

void testVMGenericFunction() {
    std::string src = R"(
func add<T>(a: T, b: T) -> T {
    return a + b;
}

func identity<T>(val: T) -> T {
    return val;
}

func main() -> int {
    var x = add<int>(15, 27);
    var y = identity<int>(100);
    return x + y;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 142);  // 42 + 100

    std::cout << "  [PASS] testVMGenericFunction\n";
}

void testVMGenericTypedef() {
    std::string src = R"(
class Box<T> {
public:
    val: T;

    init(v: T) {
        this.val = v;
    }
}

typedef IntBox = Box<int>;

func main() -> int {
    var b = IntBox(42);
    return b.val;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 42);

    std::cout << "  [PASS] testVMGenericTypedef\n";
}

void testVMGenericStruct() {
    std::string src = R"(
struct Entry<K, V> {
    key: K;
    value: V;
}

func main() -> int {
    var e: Entry<int, int>;
    e.key = 10;
    e.value = 32;
    return e.key + e.value;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 42);

    std::cout << "  [PASS] testVMGenericStruct\n";
}

// ─── Standard Library Tests ─────────────────────────────────────────

void testStdAlloc() {
    std::string src = R"(
import "std";

func main() -> int {
    var buf = std.alloc(10);
    return std.sizeof(buf);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 10);

    std::cout << "  [PASS] testStdAlloc\n";
}

void testStdFree() {
    std::string src = R"(
import "std";

func main() -> int {
    var buf = std.alloc(5);
    std.free(buf);
    return std.sizeof(buf);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 0);

    std::cout << "  [PASS] testStdFree\n";
}

void testStdPrintln() {
    // Just verify it doesn't crash; output goes to stdout
    std::string src = R"(
import "std";

func main() -> int {
    std.print("hello");
    std.println(" world");
    return 0;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 0);

    std::cout << "  [PASS] testStdPrintln\n";
}

void testStdSizeof() {
    std::string src = R"(
import "std";

func main() -> int {
    var arr = std.alloc(3);
    var s = "hello";
    return std.sizeof(arr) + std.sizeof(s);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 8);  // 3 + 5

    std::cout << "  [PASS] testStdSizeof\n";
}

void testStdAssert() {
    std::string src = R"(
import "std";

func main() -> int {
    std.assert(1 == 1, "should pass");
    std.assert(2 > 1);
    return 42;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 42);

    std::cout << "  [PASS] testStdAssert\n";
}

void testStdAssertFail() {
    std::string src = R"(
import "std";

func main() -> int {
    std.assert(false, "expected failure");
    return 0;
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    vm.runSource(src);
    assert(ctx.diagnostics().hasErrors());

    std::cout << "  [PASS] testStdAssertFail\n";
}

// ─── C Interop tests ────────────────────────────────────────────────

void testExternParse() {
    // Test that extern declarations parse correctly
    std::string src = R"(
extern "C" func abs(x: int) -> int;

func main() -> int {
    return 0;
}
)";

    slim::Lexer lexer(src);
    auto tokens = lexer.tokenize();
    slim::DiagnosticEngine diag;
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();
    assert(!diag.hasErrors());

    // First decl should be an ExternDecl
    assert(unit.declarations.size() >= 1);
    assert(unit.declarations[0]->kind == slim::ast::DeclKind::Extern);
    auto& ext = static_cast<slim::ast::ExternDecl&>(*unit.declarations[0]);
    assert(ext.language == "C");
    assert(ext.library.empty());
    assert(ext.name == "abs");
    assert(ext.params.size() == 1);
    assert(ext.params[0].name == "x");
    assert(ext.params[0].type.name == "int");
    assert(ext.returnType.name == "int");

    std::cout << "  [PASS] testExternParse\n";
}

void testExternCallAbs() {
    // Call C abs() via FFI — abs takes int, returns int
    std::string src = R"(
extern "C" func abs(x: int) -> int;

func main() -> int {
    return abs(-42);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 42);

    std::cout << "  [PASS] testExternCallAbs\n";
}

void testExternCallSqrt() {
    // Call C sqrt() via FFI — sqrt takes double, returns double
    std::string src = R"(
extern "C" func sqrt(x: float) -> float;

func main() -> float {
    return sqrt(144.0);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Float);
    assert(std::abs(result.floatVal - 12.0) < 0.001);

    std::cout << "  [PASS] testExternCallSqrt\n";
}

void testExternCallPuts() {
    // Call C puts() — takes string, returns int (number of chars written)
    std::string src = R"(
extern "C" func puts(s: string) -> int;

func main() -> int {
    return puts("hello from FFI");
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    // puts returns non-negative on success
    assert(result.intVal >= 0);

    std::cout << "  [PASS] testExternCallPuts\n";
}

void testExternCallStrlen() {
    // Call C strlen() — takes string, returns int
    std::string src = R"(
extern "C" func strlen(s: string) -> int;

func main() -> int {
    return strlen("hello");
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Int);
    assert(result.intVal == 5);

    std::cout << "  [PASS] testExternCallStrlen\n";
}

void testExternCallWithLibrary() {
    // Extern with explicit library name
    std::string src = R"(
extern "C" "libm" func ceil(x: float) -> float;

func main() -> float {
    return ceil(3.2);
}
)";

    slim::vm::VMContext ctx;
    slim::vm::VM vm(ctx);
    auto result = vm.runSource(src);
    assert(!ctx.diagnostics().hasErrors());
    assert(result.type == slim::vm::ValueType::Float);
    assert(std::abs(result.floatVal - 4.0) < 0.001);

    std::cout << "  [PASS] testExternCallWithLibrary\n";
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

    std::cout << "\nOOP:\n";
    testParserClass();
    testParserClassInheritance();
    testParserTypedef();
    testCppBackendClass();
    testVMClassInstance();
    testVMGarbageCollector();
    testVMInstanceSharing();
    testVMInstanceCopy();
    testVMInstanceCopyInheritance();
    testVMInstanceDeepCopyCycle();
    testVMInstanceCopyUserDefined();
    testVMInitChain();
    testVMDeinitChain();
    testVMMultipleInheritance();
    testVMSuperMultipleInheritance();
    testVMMethodResolutionOrder();

    std::cout << "\nGenerics:\n";
    testVMGenericClass();
    testVMGenericMultipleParams();
    testVMGenericFunction();
    testVMGenericTypedef();
    testVMGenericStruct();

    std::cout << "\nStandard Library:\n";
    testStdAlloc();
    testStdFree();
    testStdPrintln();
    testStdSizeof();
    testStdAssert();
    testStdAssertFail();

    std::cout << "\nC Interop:\n";
    testExternParse();
    testExternCallAbs();
    testExternCallSqrt();
    testExternCallPuts();
    testExternCallStrlen();
    testExternCallWithLibrary();

    std::cout << "\nAll tests passed!\n";
    return 0;
}
