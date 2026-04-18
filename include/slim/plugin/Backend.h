#pragma once

#include "slim/core/AST.h"

#include <string>
#include <memory>
#include <functional>
#include <ostream>

namespace slim {

/// Abstract base class for all Slim backends.
/// A backend takes a parsed AST and emits output in a target language.
class Backend {
public:
    virtual ~Backend() = default;

    /// Human-readable name of the backend (e.g. "GLSL", "C++").
    virtual const char* name() const = 0;

    /// File extension for the generated output (e.g. ".glsl", ".cpp").
    virtual const char* fileExtension() const = 0;

    /// Emit the translation unit to the given output stream.
    /// Returns true on success.
    virtual bool emit(const ast::TranslationUnit& unit, std::ostream& out) = 0;
};

/// Factory function type for creating backend instances.
using BackendFactory = std::function<std::unique_ptr<Backend>()>;

} // namespace slim
