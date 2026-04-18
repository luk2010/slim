#include "slim/core/Diagnostics.h"

#include <iostream>

namespace slim {

void DiagnosticEngine::note(const SourceLocation& loc, const std::string& msg) {
    emit(DiagLevel::Note, loc, msg);
}

void DiagnosticEngine::warning(const SourceLocation& loc, const std::string& msg) {
    m_warningCount++;
    emit(DiagLevel::Warning, loc, msg);
}

void DiagnosticEngine::error(const SourceLocation& loc, const std::string& msg) {
    m_errorCount++;
    emit(DiagLevel::Error, loc, msg);
}

void DiagnosticEngine::emit(DiagLevel level, const SourceLocation& loc, const std::string& msg) {
    Diagnostic diag{level, msg, loc};
    m_diagnostics.push_back(diag);
    if (m_handler) {
        m_handler(diag);
    }
}

void defaultDiagnosticHandler(const Diagnostic& diag) {
    const char* levelStr = "note";
    switch (diag.level) {
        case DiagLevel::Note:    levelStr = "note"; break;
        case DiagLevel::Warning: levelStr = "warning"; break;
        case DiagLevel::Error:   levelStr = "error"; break;
    }
    std::cerr << diag.location.file << ":" << diag.location.line
              << ":" << diag.location.column << ": " << levelStr
              << ": " << diag.message << "\n";
}

} // namespace slim
