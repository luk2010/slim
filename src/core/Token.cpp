#include "slim/core/Token.h"

namespace slim {

const char* tokenKindToString(TokenKind kind) {
    switch (kind) {
        case TokenKind::IntLiteral:     return "IntLiteral";
        case TokenKind::FloatLiteral:   return "FloatLiteral";
        case TokenKind::StringLiteral:  return "StringLiteral";
        case TokenKind::BoolLiteral:    return "BoolLiteral";
        case TokenKind::Identifier:     return "Identifier";
        case TokenKind::KwFunc:         return "func";
        case TokenKind::KwVar:          return "var";
        case TokenKind::KwLet:          return "let";
        case TokenKind::KwReturn:       return "return";
        case TokenKind::KwIf:           return "if";
        case TokenKind::KwElse:         return "else";
        case TokenKind::KwFor:          return "for";
        case TokenKind::KwWhile:        return "while";
        case TokenKind::KwStruct:       return "struct";
        case TokenKind::KwModule:       return "module";
        case TokenKind::KwImport:       return "import";
        case TokenKind::KwExport:       return "export";
        case TokenKind::KwTrue:         return "true";
        case TokenKind::KwFalse:        return "false";
        case TokenKind::KwVoid:         return "void";
        case TokenKind::KwIn:           return "in";
        case TokenKind::KwOut:          return "out";
        case TokenKind::KwInOut:        return "inout";
        case TokenKind::KwUniform:      return "uniform";
        case TokenKind::KwBuffer:       return "buffer";
        case TokenKind::KwConst:        return "const";
        case TokenKind::KwVertex:       return "vertex";
        case TokenKind::KwFragment:     return "fragment";
        case TokenKind::KwCompute:      return "compute";
        case TokenKind::KwKernel:       return "kernel";
        case TokenKind::KwClass:        return "class";
        case TokenKind::KwPublic:       return "public";
        case TokenKind::KwProtected:    return "protected";
        case TokenKind::KwPrivate:      return "private";
        case TokenKind::KwVirtual:      return "virtual";
        case TokenKind::KwOverride:     return "override";
        case TokenKind::KwInit:         return "init";
        case TokenKind::KwDeinit:       return "deinit";
        case TokenKind::KwTypedef:      return "typedef";
        case TokenKind::KwThis:         return "this";
        case TokenKind::KwSuper:        return "super";
        case TokenKind::KwInt:          return "int";
        case TokenKind::KwFloat:        return "float";
        case TokenKind::KwBool:         return "bool";
        case TokenKind::KwString:       return "string";
        case TokenKind::KwVec2:         return "vec2";
        case TokenKind::KwVec3:         return "vec3";
        case TokenKind::KwVec4:         return "vec4";
        case TokenKind::KwMat2:         return "mat2";
        case TokenKind::KwMat3:         return "mat3";
        case TokenKind::KwMat4:         return "mat4";
        case TokenKind::Plus:           return "+";
        case TokenKind::Minus:          return "-";
        case TokenKind::Star:           return "*";
        case TokenKind::Slash:          return "/";
        case TokenKind::Percent:        return "%";
        case TokenKind::Ampersand:      return "&";
        case TokenKind::Pipe:           return "|";
        case TokenKind::Caret:          return "^";
        case TokenKind::Tilde:          return "~";
        case TokenKind::Bang:           return "!";
        case TokenKind::Equal:          return "=";
        case TokenKind::EqualEqual:     return "==";
        case TokenKind::BangEqual:      return "!=";
        case TokenKind::Less:           return "<";
        case TokenKind::LessEqual:      return "<=";
        case TokenKind::Greater:        return ">";
        case TokenKind::GreaterEqual:   return ">=";
        case TokenKind::AmpAmp:        return "&&";
        case TokenKind::PipePipe:      return "||";
        case TokenKind::Arrow:          return "->";
        case TokenKind::Dot:            return ".";
        case TokenKind::LParen:         return "(";
        case TokenKind::RParen:         return ")";
        case TokenKind::LBrace:         return "{";
        case TokenKind::RBrace:         return "}";
        case TokenKind::LBracket:       return "[";
        case TokenKind::RBracket:       return "]";
        case TokenKind::Semicolon:      return ";";
        case TokenKind::Colon:          return ":";
        case TokenKind::Comma:          return ",";
        case TokenKind::At:             return "@";
        case TokenKind::EndOfFile:      return "EOF";
        case TokenKind::Unknown:        return "Unknown";
    }
    return "Unknown";
}

} // namespace slim
