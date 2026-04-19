#pragma once

#include <string>
#include <cstdint>
#include <ostream>

namespace slim {

/// All token types recognized by the Slim lexer.
enum class TokenKind : uint16_t {
    // Literals
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    BoolLiteral,

    // Identifier
    Identifier,

    // Keywords
    KwFunc,       // func
    KwVar,        // var
    KwLet,        // let
    KwReturn,     // return
    KwIf,         // if
    KwElse,       // else
    KwFor,        // for
    KwWhile,      // while
    KwStruct,     // struct
    KwModule,     // module
    KwImport,     // import
    KwExport,     // export
    KwTrue,       // true
    KwFalse,      // false
    KwVoid,       // void
    KwIn,         // in
    KwOut,        // out
    KwInOut,      // inout
    KwUniform,    // uniform
    KwBuffer,     // buffer
    KwConst,      // const
    KwVertex,     // vertex
    KwFragment,   // fragment
    KwCompute,    // compute
    KwKernel,     // kernel
    KwClass,      // class
    KwPublic,     // public
    KwProtected,  // protected
    KwPrivate,    // private
    KwVirtual,    // virtual
    KwOverride,   // override
    KwInit,       // init
    KwDeinit,     // deinit
    KwTypedef,    // typedef
    KwThis,       // this
    KwSuper,      // super
    KwExtern,     // extern

    // Type keywords
    KwInt,        // int
    KwFloat,      // float
    KwBool,       // bool
    KwString,     // string
    KwVec2,       // vec2
    KwVec3,       // vec3
    KwVec4,       // vec4
    KwMat2,       // mat2
    KwMat3,       // mat3
    KwMat4,       // mat4

    // Operators
    Plus,         // +
    Minus,        // -
    Star,         // *
    Slash,        // /
    Percent,      // %
    Ampersand,    // &
    Pipe,         // |
    Caret,        // ^
    Tilde,        // ~
    Bang,         // !
    Equal,        // =
    EqualEqual,   // ==
    BangEqual,    // !=
    Less,         // <
    LessEqual,    // <=
    Greater,      // >
    GreaterEqual, // >=
    AmpAmp,      // &&
    PipePipe,    // ||
    Arrow,        // ->
    Dot,          // .

    // Delimiters
    LParen,       // (
    RParen,       // )
    LBrace,       // {
    RBrace,       // }
    LBracket,     // [
    RBracket,     // ]
    Semicolon,    // ;
    Colon,        // :
    Comma,        // ,
    At,           // @

    // Special
    EndOfFile,
    Unknown
};

/// Source location information.
struct SourceLocation {
    std::string file;
    uint32_t line = 1;
    uint32_t column = 1;
};

/// A single token produced by the lexer.
struct Token {
    TokenKind kind = TokenKind::Unknown;
    std::string value;
    SourceLocation location;
};

/// Returns a human-readable name for a token kind.
const char* tokenKindToString(TokenKind kind);

} // namespace slim
