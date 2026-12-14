#include "Runtime/Engine/Core/ModuleRegistry.h"

#include <unordered_map>
#include <unordered_set>

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"

namespace Rvelent {

    void ModuleRegistry::RegisterModule(Scope<IModule> module) {
        if (module) {
            m_Pending.push_back(std::move(module));
        }
    }

    void ModuleRegistry::RegisterFactory(std::string /*id*/, ModuleFactory factory) {
        if (factory) {
            m_Factories.push_back(std::move(factory));
        }
    }

    bool ModuleRegistry::HasRegisteredModules() const {
        return !m_Pending.empty() || !m_Factories.empty() || !m_ActiveOrder.empty();
    }

    bool ModuleRegistry::HasModuleId(std::string_view id) const {
        for (const auto& mod : m_Pending) {
            if (mod->GetDescriptor().id == id) return true;
        }
        for (const auto& mod : m_ActiveOrder) {
            if (mod->GetDescriptor().id == id) return true;
        }
        return false;
    }

    bool ModuleRegistry::HasProvider(std::string_view interfaceName) const {
        auto check = [&](const ModuleDescriptor& desc) {
            for (auto p : desc.provides) {
                if (p == interfaceName) return true;
            }
            return false;
        };
        for (const auto& mod : m_Pending) {
            if (check(mod->GetDescriptor())) return true;
        }
        for (const auto& mod : m_ActiveOrder) {
            if (check(mod->GetDescriptor())) return true;
        }
        return false;
    }

    Result<void> ModuleRegistry::StartupAll(IModuleHost& host) {
        for (auto& factory : m_Factories) {
            if (auto mod = factory()) {
                m_Pending.push_back(std::move(mod));
            }
        }
        m_Factories.clear();

        // Enforce ABI compatibility and shipping scope rules before sorting
        std::vector<Scope<IModule>> eligible;
        eligible.reserve(m_Pending.size());
        const bool shipping = host.IsShippingBuild();

        for (auto& mod : m_Pending) {
            const auto& desc = mod->GetDescriptor();
            if (desc.abiVersion != kModuleAbiVersion) {
                RV_CORE_ERROR("Rejected module '{}' due to ABI mismatch (expected {}, got {})",
                              desc.id, kModuleAbiVersion, desc.abiVersion);
                continue;
            }
            if (shipping && (desc.scope == ModuleScope::EditorOnly || desc.scope == ModuleScope::DeveloperOnly)) {
                RV_CORE_INFO("Skipping non-shipping module '{}' in shipping build", desc.id);
                continue;
            }
            eligible.push_back(std::move(mod));
        }
        m_Pending.clear();

        // Map interfaces provided by registered modules so interface dependencies also dictate boot order
        std::unordered_map<std::string_view, std::string_view> interfaceProviders;
        std::unordered_set<std::string_view> registeredModuleIds;
        for (const auto& mod : eligible) {
            const auto& desc = mod->GetDescriptor();
            registeredModuleIds.insert(desc.id);
            for (auto iface : desc.provides) {
                interfaceProviders[iface] = desc.id;
            }
        }

        // Validate declared dependencies exist (either as registered module or already-registered service)
        const auto& services = host.GetServices();
        for (const auto& mod : eligible) {
            const auto& desc = mod->GetDescriptor();
            for (auto reqMod : desc.requiresModules) {
                if (!registeredModuleIds.contains(reqMod)) {
                    return std::unexpected(Error{
                        std::string("Module '") + std::string(desc.id) + "' missing required module '" + std::string(reqMod) + "'"
                    });
                }
            }
            for (auto reqIface : desc.requiresInterfaces) {
                if (!services.HasByName(reqIface) && !interfaceProviders.contains(reqIface)) {
                    return std::unexpected(Error{
                        std::string("Module '") + std::string(desc.id) + "' missing required interface '" + std::string(reqIface) + "'"
                    });
                }
            }
        }

        // Topological sort (Kahn-style iterative pass preserving registration order where unconstrained)
        std::vector<bool> started(eligible.size(), false);
        std::unordered_set<std::string_view> readyModules;
        std::vector<Scope<IModule>> ordered;
        ordered.reserve(eligible.size());

        while (ordered.size() < eligible.size()) {
            bool madeProgress = false;
            for (size_t i = 0; i < eligible.size(); ++i) {
                if (started[i]) {
                    continue;
                }
                const auto& desc = eligible[i]->GetDescriptor();
                bool depsReady = true;
                for (auto reqMod : desc.requiresModules) {
                    if (!readyModules.contains(reqMod)) {
                        depsReady = false;
                        break;
                    }
                }
                if (depsReady) {
                    for (auto reqIface : desc.requiresInterfaces) {
                        if (services.HasByName(reqIface)) {
                            continue;
                        }
                        const auto it = interfaceProviders.find(reqIface);
                        if (it == interfaceProviders.end() || !readyModules.contains(it->second)) {
                            depsReady = false;
                            break;
                        }
                    }
                }

                if (depsReady) {
                    started[i] = true;
                    readyModules.insert(desc.id);
                    ordered.push_back(std::move(eligible[i]));
                    madeProgress = true;
                }
            }
            if (!madeProgress) {
                return std::unexpected(Error{"Circular module dependency detected during StartupAll()"});
            }
        }

        for (auto& mod : ordered) {
            const auto& desc = mod->GetDescriptor();
            if (auto res = mod->Startup(host); !res) {
                return std::unexpected(Error{
                    std::string("Module '") + std::string(desc.id) + "' failed Startup(): " + res.error().message
                });
            }
            RV_CORE_INFO("Started module '{}' ({})", desc.id, desc.version);
            m_ActiveOrder.push_back(std::move(mod));
        }

        return {};
    }

    void ModuleRegistry::ShutdownAll(IModuleHost& host) {
        while (!m_ActiveOrder.empty()) {
            auto mod = std::move(m_ActiveOrder.back());
            m_ActiveOrder.pop_back();
            const auto& desc = mod->GetDescriptor();
            mod->Shutdown(host);
            RV_CORE_INFO("Shutdown module '{}'", desc.id);
        }
        m_Pending.clear();
        m_Factories.clear();
    }

    std::vector<const ModuleDescriptor*> ModuleRegistry::GetLoadedDescriptors() const {
        std::vector<const ModuleDescriptor*> out;
        out.reserve(m_ActiveOrder.size());
        for (const auto& mod : m_ActiveOrder) {
            out.push_back(&mod->GetDescriptor());
        }
        return out;
    }

}
