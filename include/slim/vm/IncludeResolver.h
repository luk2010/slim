#pragma once

#include "slim/vm/VMContext.h"
#include "slim/vm/Value.h"
#include "slim/core/AST.h"

#include <string>
#include <unordered_set>

namespace slim {
namespace vm {

/// Resolves `import` declarations by loading, lexing, and parsing
/// included files, with automatic include guards to prevent double-inclusion.
class IncludeResolver {
public:
    explicit IncludeResolver(VMContext& ctx);

    /// Process all imports in a translation unit.
    /// Recursively resolves nested imports.
    /// Parsed declarations are registered into the VMContext.
    /// Returns the list of additionally-parsed translation units
    /// (ownership transferred to caller to keep ASTs alive).
    std::vector<std::unique_ptr<ast::TranslationUnit>> resolveImports(
        const ast::TranslationUnit& unit);

private:
    /// Load, parse, and register a single file.
    std::unique_ptr<ast::TranslationUnit> loadFile(const std::string& absolutePath);

    /// Register all declarations from a translation unit into the context.
    void registerDeclarations(const ast::TranslationUnit& unit);

    VMContext& m_ctx;
};

} // namespace vm
} // namespace slim
