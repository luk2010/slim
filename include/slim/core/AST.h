#pragma once

#include "slim/core/Token.h"

#include <memory>
#include <string>
#include <vector>
#include <variant>

namespace slim {
namespace ast {

// Forward declarations
struct Expression;
struct Statement;
struct Declaration;

using ExprPtr = std::unique_ptr<Expression>;
using StmtPtr = std::unique_ptr<Statement>;
using DeclPtr = std::unique_ptr<Declaration>;

// ─── Type Representation ────────────────────────────────────────────

struct TypeRef {
    std::string name;                           // e.g. "int", "vec3", "MyStruct"
    std::vector<TypeRef> templateArgs;          // for generics later
    bool isConst = false;
    SourceLocation location;
};

// ─── Expressions ────────────────────────────────────────────────────

enum class ExprKind {
    IntLiteral,
    FloatLiteral,
    BoolLiteral,
    StringLiteral,
    Identifier,
    BinaryOp,
    UnaryOp,
    Call,
    MemberAccess,
    Index,
    Cast,
    This,
};

struct Expression {
    ExprKind kind;
    SourceLocation location;

    virtual ~Expression() = default;

protected:
    explicit Expression(ExprKind k, SourceLocation loc)
        : kind(k), location(std::move(loc)) {}
};

struct IntLiteralExpr : Expression {
    int64_t value;
    IntLiteralExpr(int64_t v, SourceLocation loc)
        : Expression(ExprKind::IntLiteral, std::move(loc)), value(v) {}
};

struct FloatLiteralExpr : Expression {
    double value;
    FloatLiteralExpr(double v, SourceLocation loc)
        : Expression(ExprKind::FloatLiteral, std::move(loc)), value(v) {}
};

struct BoolLiteralExpr : Expression {
    bool value;
    BoolLiteralExpr(bool v, SourceLocation loc)
        : Expression(ExprKind::BoolLiteral, std::move(loc)), value(v) {}
};

struct StringLiteralExpr : Expression {
    std::string value;
    StringLiteralExpr(std::string v, SourceLocation loc)
        : Expression(ExprKind::StringLiteral, std::move(loc)), value(std::move(v)) {}
};

struct IdentifierExpr : Expression {
    std::string name;
    IdentifierExpr(std::string n, SourceLocation loc)
        : Expression(ExprKind::Identifier, std::move(loc)), name(std::move(n)) {}
};

struct BinaryOpExpr : Expression {
    TokenKind op;
    ExprPtr lhs;
    ExprPtr rhs;
    BinaryOpExpr(TokenKind op, ExprPtr lhs, ExprPtr rhs, SourceLocation loc)
        : Expression(ExprKind::BinaryOp, std::move(loc)),
          op(op), lhs(std::move(lhs)), rhs(std::move(rhs)) {}
};

struct UnaryOpExpr : Expression {
    TokenKind op;
    ExprPtr operand;
    bool prefix;
    UnaryOpExpr(TokenKind op, ExprPtr operand, bool prefix, SourceLocation loc)
        : Expression(ExprKind::UnaryOp, std::move(loc)),
          op(op), operand(std::move(operand)), prefix(prefix) {}
};

struct CallExpr : Expression {
    ExprPtr callee;
    std::vector<TypeRef> templateArgs;     // e.g. Stack<int, string>(...)
    std::vector<ExprPtr> arguments;
    CallExpr(ExprPtr callee, std::vector<ExprPtr> args, SourceLocation loc)
        : Expression(ExprKind::Call, std::move(loc)),
          callee(std::move(callee)), arguments(std::move(args)) {}
};

struct MemberAccessExpr : Expression {
    ExprPtr object;
    std::string member;
    MemberAccessExpr(ExprPtr obj, std::string member, SourceLocation loc)
        : Expression(ExprKind::MemberAccess, std::move(loc)),
          object(std::move(obj)), member(std::move(member)) {}
};

struct IndexExpr : Expression {
    ExprPtr object;
    ExprPtr index;
    IndexExpr(ExprPtr obj, ExprPtr idx, SourceLocation loc)
        : Expression(ExprKind::Index, std::move(loc)),
          object(std::move(obj)), index(std::move(idx)) {}
};

struct CastExpr : Expression {
    TypeRef targetType;
    ExprPtr operand;
    CastExpr(TypeRef type, ExprPtr operand, SourceLocation loc)
        : Expression(ExprKind::Cast, std::move(loc)),
          targetType(std::move(type)), operand(std::move(operand)) {}
};

struct ThisExpr : Expression {
    ThisExpr(SourceLocation loc)
        : Expression(ExprKind::This, std::move(loc)) {}
};

// ─── Statements ─────────────────────────────────────────────────────

enum class StmtKind {
    ExprStmt,
    Return,
    VarDecl,
    Block,
    If,
    For,
    While,
};

struct Statement {
    StmtKind kind;
    SourceLocation location;

    virtual ~Statement() = default;

protected:
    explicit Statement(StmtKind k, SourceLocation loc)
        : kind(k), location(std::move(loc)) {}
};

struct ExprStmt : Statement {
    ExprPtr expr;
    ExprStmt(ExprPtr expr, SourceLocation loc)
        : Statement(StmtKind::ExprStmt, std::move(loc)), expr(std::move(expr)) {}
};

struct ReturnStmt : Statement {
    ExprPtr value; // may be null
    ReturnStmt(ExprPtr val, SourceLocation loc)
        : Statement(StmtKind::Return, std::move(loc)), value(std::move(val)) {}
};

struct VarDeclStmt : Statement {
    std::string name;
    TypeRef type;          // may be empty (type inferred)
    ExprPtr initializer;   // may be null
    bool isConst;
    VarDeclStmt(std::string name, TypeRef type, ExprPtr init, bool isConst, SourceLocation loc)
        : Statement(StmtKind::VarDecl, std::move(loc)),
          name(std::move(name)), type(std::move(type)),
          initializer(std::move(init)), isConst(isConst) {}
};

struct BlockStmt : Statement {
    std::vector<StmtPtr> statements;
    BlockStmt(std::vector<StmtPtr> stmts, SourceLocation loc)
        : Statement(StmtKind::Block, std::move(loc)), statements(std::move(stmts)) {}
};

struct IfStmt : Statement {
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch; // may be null
    IfStmt(ExprPtr cond, StmtPtr then_, StmtPtr else_, SourceLocation loc)
        : Statement(StmtKind::If, std::move(loc)),
          condition(std::move(cond)), thenBranch(std::move(then_)),
          elseBranch(std::move(else_)) {}
};

struct ForStmt : Statement {
    StmtPtr init;      // may be null
    ExprPtr condition;  // may be null
    ExprPtr increment;  // may be null
    StmtPtr body;
    ForStmt(StmtPtr init, ExprPtr cond, ExprPtr inc, StmtPtr body, SourceLocation loc)
        : Statement(StmtKind::For, std::move(loc)),
          init(std::move(init)), condition(std::move(cond)),
          increment(std::move(inc)), body(std::move(body)) {}
};

struct WhileStmt : Statement {
    ExprPtr condition;
    StmtPtr body;
    WhileStmt(ExprPtr cond, StmtPtr body, SourceLocation loc)
        : Statement(StmtKind::While, std::move(loc)),
          condition(std::move(cond)), body(std::move(body)) {}
};

// ─── Declarations (top-level) ───────────────────────────────────────

/// Parameter qualifier for shader-specific semantics.
enum class ParamQualifier {
    None,
    In,
    Out,
    InOut,
    Uniform,
};

struct Parameter {
    std::string name;
    TypeRef type;
    ParamQualifier qualifier = ParamQualifier::None;
    SourceLocation location;
};

/// Attribute annotation (e.g. @vertex, @binding(0))
struct Attribute {
    std::string name;
    std::vector<ExprPtr> arguments;
    SourceLocation location;
};

enum class DeclKind {
    Function,
    Struct,
    Module,
    Import,
    GlobalVar,
    Class,
    Typedef,
    Extern,
};

struct Declaration {
    DeclKind kind;
    std::vector<Attribute> attributes;
    SourceLocation location;

    virtual ~Declaration() = default;

protected:
    explicit Declaration(DeclKind k, SourceLocation loc)
        : kind(k), location(std::move(loc)) {}
};

struct FunctionDecl : Declaration {
    std::string name;
    std::vector<std::string> templateParams;  // e.g. <T, U>
    std::vector<Parameter> params;
    TypeRef returnType;
    std::unique_ptr<BlockStmt> body;
    bool isExport = false;
    bool isVirtual = false;
    bool isOverride = false;

    FunctionDecl(std::string name, std::vector<Parameter> params,
                 TypeRef ret, std::unique_ptr<BlockStmt> body, SourceLocation loc)
        : Declaration(DeclKind::Function, std::move(loc)),
          name(std::move(name)), params(std::move(params)),
          returnType(std::move(ret)), body(std::move(body)) {}
};

struct StructField {
    std::string name;
    TypeRef type;
    std::vector<Attribute> attributes;
    SourceLocation location;
};

struct StructDecl : Declaration {
    std::string name;
    std::vector<std::string> templateParams;  // e.g. <K, V>
    std::vector<StructField> fields;
    bool isExport = false;

    StructDecl(std::string name, std::vector<StructField> fields, SourceLocation loc)
        : Declaration(DeclKind::Struct, std::move(loc)),
          name(std::move(name)), fields(std::move(fields)) {}
};

struct ModuleDecl : Declaration {
    std::string name;
    std::vector<DeclPtr> declarations;

    ModuleDecl(std::string name, std::vector<DeclPtr> decls, SourceLocation loc)
        : Declaration(DeclKind::Module, std::move(loc)),
          name(std::move(name)), declarations(std::move(decls)) {}
};

struct ImportDecl : Declaration {
    std::string modulePath;

    ImportDecl(std::string path, SourceLocation loc)
        : Declaration(DeclKind::Import, std::move(loc)),
          modulePath(std::move(path)) {}
};

struct GlobalVarDecl : Declaration {
    std::string name;
    TypeRef type;
    ExprPtr initializer; // may be null
    bool isConst = false;
    bool isExport = false;

    GlobalVarDecl(std::string name, TypeRef type, ExprPtr init, bool isConst, SourceLocation loc)
        : Declaration(DeclKind::GlobalVar, std::move(loc)),
          name(std::move(name)), type(std::move(type)),
          initializer(std::move(init)), isConst(isConst) {}
};

// ─── OOP Declarations ──────────────────────────────────────────────

enum class AccessSpecifier {
    Public,
    Protected,
    Private,
};

/// A base class reference with access specifier for inheritance.
struct BaseClass {
    std::string name;
    AccessSpecifier access = AccessSpecifier::Public;
    SourceLocation location;
};

/// A member within a class (field, method, constructor, or destructor).
struct ClassMember {
    AccessSpecifier access = AccessSpecifier::Private;

    // Exactly one of these is set:
    std::unique_ptr<FunctionDecl> method;     // regular method
    std::unique_ptr<FunctionDecl> constructor; // init(...)
    std::unique_ptr<FunctionDecl> destructor;  // deinit()
    std::unique_ptr<StructField>  field;      // data member
};

/// Class declaration with inheritance and access control.
///
/// Syntax:
///   class Dog : public Animal, public Named {
///   public:
///       breed: string;
///       init(name: string) { ... }
///       deinit() { ... }
///       virtual func speak() -> string { ... }
///       override func speak() -> string { ... }
///   protected:
///       age: int;
///   }
struct ClassDecl : Declaration {
    std::string name;
    std::vector<std::string> templateParams;  // e.g. <T>
    std::vector<BaseClass> bases;
    std::vector<ClassMember> members;
    bool isExport = false;

    ClassDecl(std::string name, std::vector<BaseClass> bases,
              std::vector<ClassMember> members, SourceLocation loc)
        : Declaration(DeclKind::Class, std::move(loc)),
          name(std::move(name)), bases(std::move(bases)),
          members(std::move(members)) {}
};

/// Typedef declaration: typedef NewName = ExistingType;
struct TypedefDecl : Declaration {
    std::string newName;
    std::vector<std::string> templateParams;  // e.g. <T>
    TypeRef aliasedType;

    TypedefDecl(std::string newName, TypeRef aliased, SourceLocation loc)
        : Declaration(DeclKind::Typedef, std::move(loc)),
          newName(std::move(newName)), aliasedType(std::move(aliased)) {}
};

/// External C function declaration for FFI.
///
/// Syntax:
///   extern "C" func puts(s: string) -> int;
///   extern "C" "libm" func sqrt(x: float) -> float;
struct ExternDecl : Declaration {
    std::string language;          // "C"
    std::string library;           // optional: "libm", "libc", etc.
    std::string name;              // C function name
    std::vector<Parameter> params; // parameter types
    TypeRef returnType;            // return type

    ExternDecl(std::string lang, std::string lib, std::string name,
               std::vector<Parameter> params, TypeRef retType, SourceLocation loc)
        : Declaration(DeclKind::Extern, std::move(loc)),
          language(std::move(lang)), library(std::move(lib)),
          name(std::move(name)), params(std::move(params)),
          returnType(std::move(retType)) {}
};

// ─── Translation Unit (root) ───────────────────────────────────────

struct TranslationUnit {
    std::string filename;
    std::vector<DeclPtr> declarations;
};

} // namespace ast
} // namespace slim
