#include "slim/vm/FFI.h"
#include "slim/vm/VMContext.h"

#include <dlfcn.h>
#include <ffi/ffi.h>
#include <iostream>
#include <cstring>

namespace slim {
namespace vm {

FFI::FFI() = default;

FFI::~FFI() {
    for (auto& [name, handle] : m_libraries) {
        if (handle) dlclose(handle);
    }
}

void* FFI::openLibrary(const std::string& name) {
    // Check cache
    auto it = m_libraries.find(name);
    if (it != m_libraries.end()) return it->second;

    // Build platform-specific library path
    std::string path;
    if (name.empty()) {
        // Default: search in current process (libc, etc.)
        void* handle = dlopen(nullptr, RTLD_LAZY);
        m_libraries[""] = handle;
        return handle;
    }

#if defined(__APPLE__)
    // Try name.dylib, lib<name>.dylib, then plain name
    std::vector<std::string> candidates = {
        name + ".dylib",
        "lib" + name + ".dylib",
        name,
    };
#elif defined(__linux__)
    std::vector<std::string> candidates = {
        name + ".so",
        "lib" + name + ".so",
        name,
    };
#else
    std::vector<std::string> candidates = { name };
#endif

    void* handle = nullptr;
    for (auto& candidate : candidates) {
        handle = dlopen(candidate.c_str(), RTLD_LAZY);
        if (handle) break;
    }

    m_libraries[name] = handle;
    return handle;
}

bool FFI::registerExtern(VMContext& ctx, const ast::ExternDecl& decl) {
    if (decl.language != "C") {
        ctx.diagnostics().error(decl.location,
            "unsupported extern language '" + decl.language + "' (only \"C\" is supported)");
        return false;
    }

    // Open library (empty string = current process / default)
    void* lib = openLibrary(decl.library);
    if (!lib) {
        ctx.diagnostics().error(decl.location,
            "cannot load library '" + decl.library + "': " + dlerror());
        return false;
    }

    // Resolve symbol
    dlerror(); // clear
    void* sym = dlsym(lib, decl.name.c_str());
    const char* err = dlerror();
    if (err) {
        ctx.diagnostics().error(decl.location,
            "cannot find symbol '" + decl.name + "': " + err);
        return false;
    }

    ExternEntry entry;
    entry.symbol = sym;
    entry.libHandle = lib;
    entry.params = decl.params;
    entry.returnType = decl.returnType;
    m_externs[decl.name] = std::move(entry);

    return true;
}

// Map a Slim type name to a libffi type
static ffi_type* toFFIType(const std::string& typeName) {
    if (typeName == "int")    return &ffi_type_sint64;
    if (typeName == "float")  return &ffi_type_double;
    if (typeName == "bool")   return &ffi_type_sint32;
    if (typeName == "string") return &ffi_type_pointer;
    if (typeName == "void" || typeName.empty()) return &ffi_type_void;
    return &ffi_type_pointer; // fallback: treat as opaque pointer
}

Value FFI::call(VMContext& ctx, const std::string& name,
                const std::vector<Value>& args)
{
    auto it = m_externs.find(name);
    if (it == m_externs.end()) {
        ctx.diagnostics().error({}, "unknown extern function '" + name + "'");
        return Value::makeVoid();
    }

    auto& entry = it->second;
    size_t nargs = entry.params.size();

    // Build libffi argument types
    std::vector<ffi_type*> argTypes(nargs);
    for (size_t i = 0; i < nargs; ++i) {
        argTypes[i] = toFFIType(entry.params[i].type.name);
    }

    ffi_type* retType = toFFIType(entry.returnType.name);

    // Prepare CIF
    ffi_cif cif;
    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, static_cast<unsigned>(nargs),
                     retType, nargs > 0 ? argTypes.data() : nullptr) != FFI_OK)
    {
        ctx.diagnostics().error({}, "FFI: failed to prepare call for '" + name + "'");
        return Value::makeVoid();
    }

    // Marshal arguments: Slim Values → C values
    // Storage for the actual C values
    std::vector<int64_t>     intStore(nargs);
    std::vector<double>      floatStore(nargs);
    std::vector<int32_t>     boolStore(nargs);
    std::vector<const char*> strStore(nargs);

    std::vector<void*> argPtrs(nargs);
    for (size_t i = 0; i < nargs; ++i) {
        const Value& arg = (i < args.size()) ? args[i] : Value::makeVoid();
        const std::string& ptype = entry.params[i].type.name;

        if (ptype == "int") {
            intStore[i] = arg.intVal;
            argPtrs[i] = &intStore[i];
        } else if (ptype == "float") {
            floatStore[i] = (arg.type == ValueType::Float) ? arg.floatVal
                            : static_cast<double>(arg.intVal);
            argPtrs[i] = &floatStore[i];
        } else if (ptype == "bool") {
            boolStore[i] = arg.toBool() ? 1 : 0;
            argPtrs[i] = &boolStore[i];
        } else if (ptype == "string") {
            strStore[i] = arg.stringVal.c_str();
            argPtrs[i] = &strStore[i];
        } else {
            // Unsupported type — pass null pointer
            strStore[i] = nullptr;
            argPtrs[i] = &strStore[i];
        }
    }

    // Invoke
    const std::string& rtype = entry.returnType.name;
    if (rtype == "int") {
        int64_t result = 0;
        ffi_call(&cif, FFI_FN(entry.symbol), &result,
                 nargs > 0 ? argPtrs.data() : nullptr);
        return Value::makeInt(result);
    } else if (rtype == "float") {
        double result = 0.0;
        ffi_call(&cif, FFI_FN(entry.symbol), &result,
                 nargs > 0 ? argPtrs.data() : nullptr);
        return Value::makeFloat(result);
    } else if (rtype == "bool") {
        int32_t result = 0;
        ffi_call(&cif, FFI_FN(entry.symbol), &result,
                 nargs > 0 ? argPtrs.data() : nullptr);
        return Value::makeBool(result != 0);
    } else if (rtype == "string") {
        const char* result = nullptr;
        ffi_call(&cif, FFI_FN(entry.symbol), &result,
                 nargs > 0 ? argPtrs.data() : nullptr);
        return Value::makeString(result ? result : "");
    } else {
        // void or unknown
        ffi_call(&cif, FFI_FN(entry.symbol), nullptr,
                 nargs > 0 ? argPtrs.data() : nullptr);
        return Value::makeVoid();
    }
}

} // namespace vm
} // namespace slim
