#include "slim/core/Lexer.h"

#include <cctype>
#include <unordered_map>

namespace slim {

// Core keywords — always reserved.
static const std::unordered_map<std::string, TokenKind> coreKeywords = {
    {"func",     TokenKind::KwFunc},
    {"var",      TokenKind::KwVar},
    {"let",      TokenKind::KwLet},
    {"return",   TokenKind::KwReturn},
    {"if",       TokenKind::KwIf},
    {"else",     TokenKind::KwElse},
    {"for",      TokenKind::KwFor},
    {"while",    TokenKind::KwWhile},
    {"struct",   TokenKind::KwStruct},
    {"module",   TokenKind::KwModule},
    {"import",   TokenKind::KwImport},
    {"export",   TokenKind::KwExport},
    {"true",     TokenKind::KwTrue},
    {"false",    TokenKind::KwFalse},
    {"void",     TokenKind::KwVoid},
    {"const",    TokenKind::KwConst},
    {"class",    TokenKind::KwClass},
    {"public",   TokenKind::KwPublic},
    {"protected",TokenKind::KwProtected},
    {"private",  TokenKind::KwPrivate},
    {"virtual",  TokenKind::KwVirtual},
    {"override", TokenKind::KwOverride},
    {"init",     TokenKind::KwInit},
    {"deinit",   TokenKind::KwDeinit},
    {"typedef",  TokenKind::KwTypedef},
    {"this",     TokenKind::KwThis},
    {"super",    TokenKind::KwSuper},
    {"extern",   TokenKind::KwExtern},
    {"int",      TokenKind::KwInt},
    {"float",    TokenKind::KwFloat},
    {"bool",     TokenKind::KwBool},
    {"string",   TokenKind::KwString},
    {"vec2",     TokenKind::KwVec2},
    {"vec3",     TokenKind::KwVec3},
    {"vec4",     TokenKind::KwVec4},
    {"mat2",     TokenKind::KwMat2},
    {"mat3",     TokenKind::KwMat3},
    {"mat4",     TokenKind::KwMat4},
};

// Shader-specific keywords — only active when enableShaderKeywords() is set.
// In normal Slim code these are treated as ordinary identifiers.
static const std::unordered_map<std::string, TokenKind> shaderKeywords = {
    {"in",       TokenKind::KwIn},
    {"out",      TokenKind::KwOut},
    {"inout",    TokenKind::KwInOut},
    {"uniform",  TokenKind::KwUniform},
    {"buffer",   TokenKind::KwBuffer},
    {"vertex",   TokenKind::KwVertex},
    {"fragment", TokenKind::KwFragment},
    {"compute",  TokenKind::KwCompute},
    {"kernel",   TokenKind::KwKernel},
};

Lexer::Lexer(std::string source, std::string filename)
    : m_source(std::move(source)), m_filename(std::move(filename)) {}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token tok = nextToken();
        tokens.push_back(tok);
        if (tok.kind == TokenKind::EndOfFile) break;
    }
    return tokens;
}

Token Lexer::nextToken() {
    skipWhitespaceAndComments();

    if (isAtEnd()) {
        return makeToken(TokenKind::EndOfFile, "");
    }

    char c = current();

    // Numbers
    if (std::isdigit(c)) {
        return readNumber();
    }

    // Strings
    if (c == '"') {
        return readString();
    }

    // Identifiers and keywords
    if (std::isalpha(c) || c == '_') {
        return readIdentifierOrKeyword();
    }

    // Two-character operators
    if (c == '=' && peek() == '=') { advance(); advance(); return makeToken(TokenKind::EqualEqual, "=="); }
    if (c == '!' && peek() == '=') { advance(); advance(); return makeToken(TokenKind::BangEqual, "!="); }
    if (c == '<' && peek() == '=') { advance(); advance(); return makeToken(TokenKind::LessEqual, "<="); }
    if (c == '>' && peek() == '=') { advance(); advance(); return makeToken(TokenKind::GreaterEqual, ">="); }
    if (c == '&' && peek() == '&') { advance(); advance(); return makeToken(TokenKind::AmpAmp, "&&"); }
    if (c == '|' && peek() == '|') { advance(); advance(); return makeToken(TokenKind::PipePipe, "||"); }
    if (c == '-' && peek() == '>') { advance(); advance(); return makeToken(TokenKind::Arrow, "->"); }

    // Single-character tokens
    advance();
    switch (c) {
        case '+': return makeToken(TokenKind::Plus, "+");
        case '-': return makeToken(TokenKind::Minus, "-");
        case '*': return makeToken(TokenKind::Star, "*");
        case '/': return makeToken(TokenKind::Slash, "/");
        case '%': return makeToken(TokenKind::Percent, "%");
        case '&': return makeToken(TokenKind::Ampersand, "&");
        case '|': return makeToken(TokenKind::Pipe, "|");
        case '^': return makeToken(TokenKind::Caret, "^");
        case '~': return makeToken(TokenKind::Tilde, "~");
        case '!': return makeToken(TokenKind::Bang, "!");
        case '=': return makeToken(TokenKind::Equal, "=");
        case '<': return makeToken(TokenKind::Less, "<");
        case '>': return makeToken(TokenKind::Greater, ">");
        case '.': return makeToken(TokenKind::Dot, ".");
        case '(': return makeToken(TokenKind::LParen, "(");
        case ')': return makeToken(TokenKind::RParen, ")");
        case '{': return makeToken(TokenKind::LBrace, "{");
        case '}': return makeToken(TokenKind::RBrace, "}");
        case '[': return makeToken(TokenKind::LBracket, "[");
        case ']': return makeToken(TokenKind::RBracket, "]");
        case ';': return makeToken(TokenKind::Semicolon, ";");
        case ':': return makeToken(TokenKind::Colon, ":");
        case ',': return makeToken(TokenKind::Comma, ",");
        case '@': return makeToken(TokenKind::At, "@");
        default:
            return makeToken(TokenKind::Unknown, std::string(1, c));
    }
}

Token Lexer::peekToken() {
    size_t savedPos = m_pos;
    uint32_t savedLine = m_line;
    uint32_t savedCol = m_column;
    Token tok = nextToken();
    m_pos = savedPos;
    m_line = savedLine;
    m_column = savedCol;
    return tok;
}

char Lexer::current() const {
    return m_pos < m_source.size() ? m_source[m_pos] : '\0';
}

char Lexer::advance() {
    char c = current();
    if (c == '\n') {
        m_line++;
        m_column = 1;
    } else {
        m_column++;
    }
    m_pos++;
    return c;
}

char Lexer::peek() const {
    return (m_pos + 1) < m_source.size() ? m_source[m_pos + 1] : '\0';
}

bool Lexer::isAtEnd() const {
    return m_pos >= m_source.size();
}

void Lexer::skipWhitespaceAndComments() {
    while (!isAtEnd()) {
        char c = current();

        // Whitespace
        if (std::isspace(c)) {
            advance();
            continue;
        }

        // Line comment: //
        if (c == '/' && peek() == '/') {
            while (!isAtEnd() && current() != '\n') {
                advance();
            }
            continue;
        }

        // Block comment: /* ... */
        if (c == '/' && peek() == '*') {
            advance(); // /
            advance(); // *
            while (!isAtEnd()) {
                if (current() == '*' && peek() == '/') {
                    advance(); // *
                    advance(); // /
                    break;
                }
                advance();
            }
            continue;
        }

        break;
    }
}

Token Lexer::makeToken(TokenKind kind, const std::string& value) {
    return Token{kind, value, {m_filename, m_line, m_column}};
}

Token Lexer::readNumber() {
    std::string num;
    bool isFloat = false;

    while (!isAtEnd() && (std::isdigit(current()) || current() == '.')) {
        if (current() == '.') {
            if (isFloat) break; // second dot means something else
            isFloat = true;
        }
        num += advance();
    }

    // Scientific notation
    if (!isAtEnd() && (current() == 'e' || current() == 'E')) {
        isFloat = true;
        num += advance();
        if (!isAtEnd() && (current() == '+' || current() == '-')) {
            num += advance();
        }
        while (!isAtEnd() && std::isdigit(current())) {
            num += advance();
        }
    }

    return makeToken(isFloat ? TokenKind::FloatLiteral : TokenKind::IntLiteral, num);
}

Token Lexer::readString() {
    advance(); // skip opening "
    std::string str;

    while (!isAtEnd() && current() != '"') {
        if (current() == '\\') {
            advance();
            switch (current()) {
                case 'n':  str += '\n'; break;
                case 't':  str += '\t'; break;
                case '\\': str += '\\'; break;
                case '"':  str += '"';  break;
                default:   str += current(); break;
            }
        } else {
            str += current();
        }
        advance();
    }

    if (!isAtEnd()) advance(); // skip closing "
    return makeToken(TokenKind::StringLiteral, str);
}

Token Lexer::readIdentifierOrKeyword() {
    std::string ident;
    while (!isAtEnd() && (std::isalnum(current()) || current() == '_')) {
        ident += advance();
    }

    auto it = coreKeywords.find(ident);
    if (it != coreKeywords.end()) {
        // true/false are bool literals
        if (it->second == TokenKind::KwTrue || it->second == TokenKind::KwFalse) {
            return makeToken(TokenKind::BoolLiteral, ident);
        }
        return makeToken(it->second, ident);
    }

    if (m_shaderKeywords) {
        auto sit = shaderKeywords.find(ident);
        if (sit != shaderKeywords.end()) {
            return makeToken(sit->second, ident);
        }
    }

    return makeToken(TokenKind::Identifier, ident);
}

} // namespace slim
