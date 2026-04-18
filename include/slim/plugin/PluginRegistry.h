#pragma once

#include "slim/plugin/Backend.h"

#include <string>
#include <memory>
#include <unordered_map>
#include <vector>

namespace slim {

/// Central registry for backend plugins.
/// Backends register themselves here and can be looked up by name.
class PluginRegistry {
public:
    static PluginRegistry& instance();

    /// Register a backend factory under the given name.
    void registerBackend(const std::string& name, BackendFactory factory);

    /// Create a backend instance by name. Returns nullptr if not found.
    std::unique_ptr<Backend> createBackend(const std::string& name) const;

    /// Get all registered backend names.
    std::vector<std::string> availableBackends() const;

    /// Check if a backend is registered.
    bool hasBackend(const std::string& name) const;

private:
    PluginRegistry() = default;
    std::unordered_map<std::string, BackendFactory> m_factories;
};

/// Helper macro for self-registering backends in static init.
/// Usage: SLIM_REGISTER_BACKEND("glsl", GLSLBackend)
#define SLIM_REGISTER_BACKEND(name, BackendClass)                           \
    static bool _slim_register_##BackendClass = [] {                        \
        slim::PluginRegistry::instance().registerBackend(                   \
            name, [] { return std::make_unique<BackendClass>(); });         \
        return true;                                                        \
    }()

} // namespace slim
