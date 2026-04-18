#include "slim/plugin/PluginRegistry.h"

namespace slim {

PluginRegistry& PluginRegistry::instance() {
    static PluginRegistry reg;
    return reg;
}

void PluginRegistry::registerBackend(const std::string& name, BackendFactory factory) {
    m_factories[name] = std::move(factory);
}

std::unique_ptr<Backend> PluginRegistry::createBackend(const std::string& name) const {
    auto it = m_factories.find(name);
    if (it != m_factories.end()) {
        return it->second();
    }
    return nullptr;
}

std::vector<std::string> PluginRegistry::availableBackends() const {
    std::vector<std::string> names;
    names.reserve(m_factories.size());
    for (auto& [name, _] : m_factories) {
        names.push_back(name);
    }
    return names;
}

bool PluginRegistry::hasBackend(const std::string& name) const {
    return m_factories.count(name) > 0;
}

} // namespace slim
