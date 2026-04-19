#pragma once

#include "slim/vm/Value.h"
#include "slim/core/AST.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace slim {
namespace vm {

class VMContext;

/// Foreign Function Interface for calling C functions from Slim.
///
/// Uses dlopen/dlsym to load symbols from shared libraries, and
/// libffi to perform the actual calls with proper ABI marshalling.
///
/// Supported Slim ↔ C type mappings:
///   int     ↔  long (int64_t)
///   float   ↔  double
///   bool    ↔  int (0/1)
///   string  ↔  const char*
///   void    ↔  void
class FFI {
public:
    FFI();
    ~FFI();

    // Non-copyable
    FFI(const FFI&) = delete;
    FFI& operator=(const FFI&) = delete;

    /// Register an extern "C" declaration. Resolves the symbol eagerly.
    /// Returns true on success.
    bool registerExtern(VMContext& ctx, const ast::ExternDecl& decl);

    /// Call a previously registered extern function by name.
    Value call(VMContext& ctx, const std::string& name,
               const std::vector<Value>& args);

private:
    struct ExternEntry {
        void* symbol = nullptr;
        void* libHandle = nullptr;
        std::vector<ast::Parameter> params;
        ast::TypeRef returnType;
    };

    /// Open a shared library; caches handles.
    void* openLibrary(const std::string& name);

    std::unordered_map<std::string, ExternEntry> m_externs;
    std::unordered_map<std::string, void*> m_libraries;  // lib name → dlopen handle
};

} // namespace vm
} // namespace slim
