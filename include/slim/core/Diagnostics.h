#pragma once

#include "slim/core/Token.h"

#include <string>
#include <vector>
#include <functional>

namespace slim {

enum class DiagLevel {
    Note,
    Warning,
    Error,
};

struct Diagnostic {
    DiagLevel level;
    std::string message;
    SourceLocation location;
};

/// Collects and reports diagnostics during compilation.
class DiagnosticEngine {
public:
    using Handler = std::function<void(const Diagnostic&)>;

    void setHandler(Handler handler) { m_handler = std::move(handler); }

    void note(const SourceLocation& loc, const std::string& msg);
    void warning(const SourceLocation& loc, const std::string& msg);
    void error(const SourceLocation& loc, const std::string& msg);

    bool hasErrors() const { return m_errorCount > 0; }
    uint32_t errorCount() const { return m_errorCount; }
    uint32_t warningCount() const { return m_warningCount; }

    const std::vector<Diagnostic>& diagnostics() const { return m_diagnostics; }

private:
    void emit(DiagLevel level, const SourceLocation& loc, const std::string& msg);

    Handler m_handler;
    std::vector<Diagnostic> m_diagnostics;
    uint32_t m_errorCount = 0;
    uint32_t m_warningCount = 0;
};

/// Default handler that prints diagnostics to stderr.
void defaultDiagnosticHandler(const Diagnostic& diag);

} // namespace slim
