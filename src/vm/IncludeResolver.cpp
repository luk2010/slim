#include "slim/vm/IncludeResolver.h"
#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"

#include <fstream>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

namespace slim {
namespace vm {

IncludeResolver::IncludeResolver(VMContext& ctx) : m_ctx(ctx) {}

std::vector<std::unique_ptr<ast::TranslationUnit>> IncludeResolver::resolveImports(
    const ast::TranslationUnit& unit)
{
    std::vector<std::unique_ptr<ast::TranslationUnit>> loaded;

    // First, mark this file as included
    if (!unit.filename.empty()) {
        std::string absPath;
        if (fs::exists(unit.filename)) {
            absPath = fs::canonical(unit.filename).string();
        } else {
            absPath = unit.filename;
        }
        m_ctx.markIncluded(absPath);
    }

    // Register declarations from this unit
    registerDeclarations(unit);

    // Process imports
    for (auto& decl : unit.declarations) {
        if (decl->kind == ast::DeclKind::Import) {
            auto& imp = static_cast<const ast::ImportDecl&>(*decl);

            // Built-in modules (e.g. "std") are already registered — just skip.
            if (m_ctx.isBuiltinModule(imp.modulePath)) {
                continue;
            }

            std::string resolved = m_ctx.resolveInclude(imp.modulePath, unit.filename);

            if (resolved.empty()) {
                m_ctx.diagnostics().error(imp.location,
                    "cannot resolve import '" + imp.modulePath + "'");
                continue;
            }

            // Include guard: skip if already included
            if (m_ctx.isIncluded(resolved)) {
                continue;
            }

            auto importedUnit = loadFile(resolved);
            if (importedUnit) {
                // Recursively resolve imports in the loaded file
                auto nested = resolveImports(*importedUnit);
                for (auto& n : nested) {
                    loaded.push_back(std::move(n));
                }
                loaded.push_back(std::move(importedUnit));
            }
        }
    }

    return loaded;
}

std::unique_ptr<ast::TranslationUnit> IncludeResolver::loadFile(const std::string& absolutePath) {
    // Read file
    std::ifstream ifs(absolutePath);
    if (!ifs) {
        SourceLocation loc;
        loc.file = absolutePath;
        m_ctx.diagnostics().error(loc, "cannot open file '" + absolutePath + "'");
        return nullptr;
    }

    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string source = ss.str();

    // Lex
    Lexer lexer(source, absolutePath);
    auto tokens = lexer.tokenize();

    // Parse
    Parser parser(std::move(tokens), m_ctx.diagnostics());
    auto unit = std::make_unique<ast::TranslationUnit>(parser.parse());
    unit->filename = absolutePath;

    // Mark as included
    m_ctx.markIncluded(absolutePath);

    return unit;
}

void IncludeResolver::registerDeclarations(const ast::TranslationUnit& unit) {
    for (auto& decl : unit.declarations) {
        switch (decl->kind) {
            case ast::DeclKind::Function: {
                auto& fn = static_cast<const ast::FunctionDecl&>(*decl);
                m_ctx.registerFunction(fn.name, &fn);
                break;
            }
            case ast::DeclKind::Struct: {
                auto& s = static_cast<const ast::StructDecl&>(*decl);
                m_ctx.registerStruct(s.name, &s);
                break;
            }
            case ast::DeclKind::Module: {
                auto& mod = static_cast<const ast::ModuleDecl&>(*decl);
                m_ctx.registerModule(mod.name, &mod);
                break;
            }
            case ast::DeclKind::Class: {
                auto& cls = static_cast<const ast::ClassDecl&>(*decl);
                m_ctx.registerClass(cls.name, &cls);
                // Register class methods as ClassName.methodName
                for (auto& member : cls.members) {
                    if (member.method)
                        m_ctx.registerFunction(cls.name + "." + member.method->name, member.method.get());
                    if (member.constructor)
                        m_ctx.registerFunction(cls.name + ".init", member.constructor.get());
                    if (member.destructor)
                        m_ctx.registerFunction(cls.name + ".deinit", member.destructor.get());
                }
                break;
            }
            case ast::DeclKind::Extern:
                // Extern declarations are handled at runtime by the VM
                break;
            default:
                break;
        }
    }
}

} // namespace vm
} // namespace slim
