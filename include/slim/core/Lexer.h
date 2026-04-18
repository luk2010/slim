#pragma once

#include "slim/core/Token.h"

#include <string>
#include <string_view>
#include <vector>

namespace slim {

/// Tokenizes Slim source code into a stream of tokens.
class Lexer {
public:
    explicit Lexer(std::string source, std::string filename = "<input>");

    /// Enable shader-specific keywords (buffer, uniform, vertex, fragment,
    /// compute, kernel, in, out, inout). When disabled (default), these
    /// words are treated as ordinary identifiers.
    void enableShaderKeywords(bool enable = true) { m_shaderKeywords = enable; }

    /// Tokenize the entire source and return all tokens.
    std::vector<Token> tokenize();

    /// Get the next token from the source.
    Token nextToken();

    /// Peek at the next token without consuming it.
    Token peekToken();

private:
    char current() const;
    char advance();
    char peek() const;
    bool isAtEnd() const;
    void skipWhitespaceAndComments();
    Token makeToken(TokenKind kind, const std::string& value);

    Token readNumber();
    Token readString();
    Token readIdentifierOrKeyword();

    std::string m_source;
    std::string m_filename;
    size_t m_pos = 0;
    uint32_t m_line = 1;
    uint32_t m_column = 1;
    bool m_shaderKeywords = false;
};

} // namespace slim
