#include "Runtime/Engine/Core/ModuleRegistry.h"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <SDL3/SDL_loadso.h>

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"

namespace Rvelent {

    void ModuleRegistry::RegisterModule(Scope<IModule> module) {
        if (module) {
            m_Pending.push_back(std::move(module));
        }
    }

    void ModuleRegistry::RegisterFactory(std::string id, ModuleFactory factory) {
        if (factory) {
            m_Factories.push_back(FactoryEntry{std::move(id), std::move(factory)});
        }
    }

    void ModuleRegistry::SetExecutableDir(std::filesystem::path exeDir) {
        m_ExeDir = std::move(exeDir);
    }

    bool ModuleRegistry::HasRegisteredModules() const {
        return !m_Pending.empty() || !m_Factories.empty() || !m_ActiveOrder.empty() || !m_SharedObjects.empty();
    }

    bool ModuleRegistry::HasModuleId(std::string_view id) const {
        for (const auto& mod : m_Pending) {
            if (mod->GetDescriptor().id == id) return true;
        }
        for (const auto& mod : m_ActiveOrder) {
            if (mod->GetDescriptor().id == id) return true;
        }
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.moduleId == id) return true;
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
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.instance && check(dyn.instance->GetDescriptor())) return true;
        }
        return false;
    }

    void ModuleRegistry::LoadActiveModuleOverrides() {
        m_ActiveModuleOverrides.clear();
        const auto cfgPath = VFS::GetEngineRoot() / "Config" / "EngineConfig.json";
        std::ifstream in(cfgPath, std::ios::binary);
        if (!in) {
            return;
        }
        try {
            std::ostringstream ss;
            ss << in.rdbuf();
            const auto root = nlohmann::json::parse(ss.str());
            if (root.contains("activeModules") && root["activeModules"].is_object()) {
                for (auto it = root["activeModules"].begin(); it != root["activeModules"].end(); ++it) {
                    if (it.value().is_string()) {
                        m_ActiveModuleOverrides[it.key()] = it.value().get<std::string>();
                    }
                }
            }
        } catch (...) {}
    }

    bool ModuleRegistry::IsModuleSelectedByConfig(const PackageManifest& manifest, std::string& outDeselectedBy) const {
        if (manifest.kind != PackageKind::Module) {
            return true;
        }
        for (const auto& iface : manifest.provides) {
            const auto it = m_ActiveModuleOverrides.find(iface);
            if (it != m_ActiveModuleOverrides.end() && it->second != manifest.id) {
                outDeselectedBy = it->second;
                return false;
            }
        }
        return true;
    }

    void ModuleRegistry::MaterializeFactories() {
        for (auto& factory : m_Factories) {
            if (!factory.fn) {
                continue;
            }
            if (auto mod = factory.fn()) {
                const auto& desc = mod->GetDescriptor();
                bool replacedByLoadedProvider = false;
                for (auto iface : desc.provides) {
                    if (HasProvider(iface)) {
                        replacedByLoadedProvider = true;
                        break;
                    }
                }
                if (!replacedByLoadedProvider) {
                    m_Pending.push_back(std::move(mod));
                }
            }
        }
        m_Factories.clear();
    }

    void ModuleRegistry::UpsertPackageRecord(
        const PackageManifest& manifest,
        PackageStatus status,
        std::string msg,
        bool builtin,
        bool trusted) {

        for (auto& existing : m_Packages) {
            if (existing.manifest.id == manifest.id && existing.manifest.kind == manifest.kind) {
                existing.manifest = manifest;
                existing.status = status;
                existing.statusMessage = std::move(msg);
                existing.isBuiltin = builtin;
                existing.isTrusted = trusted;
                return;
            }
        }
        m_Packages.push_back(PackageRecord{
            .manifest = manifest,
            .status = status,
            .statusMessage = std::move(msg),
            .isBuiltin = builtin,
            .isTrusted = trusted
        });
    }

    void ModuleRegistry::LoadManifestList(
        IModuleHost& host,
        std::vector<PackageManifest> manifests,
        const std::vector<std::string>* allowFilter,
        bool activateImmediately) {

        if (host.IsShippingBuild()) {
            return;
        }

        const auto& services = host.GetServices();
        bool mountedContent = false;

        for (const auto& manifest : manifests) {
            // Skip extensions unless running an Editor host
            if (manifest.scope == ModuleScope::EditorOnly && manifest.kind != PackageKind::Extension) {
                // Keep discoverable; module StartupAll checks shipping scope
            }

            if (HasModuleId(manifest.id)) {
                UpsertPackageRecord(manifest, PackageStatus::Active, "Active module", manifest.binaryStem.empty(), true);
                continue;
            }

            std::string selectedBy;
            if (!IsModuleSelectedByConfig(manifest, selectedBy)) {
                UpsertPackageRecord(manifest, PackageStatus::Disabled, "Deselected in EngineConfig.json (active: " + selectedBy + ")", manifest.binaryStem.empty(), m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            if (allowFilter && !allowFilter->empty()) {
                const bool enabled = std::find(allowFilter->begin(), allowFilter->end(), manifest.id) != allowFilter->end();
                if (!enabled) {
                    UpsertPackageRecord(manifest, PackageStatus::Disabled, "Disabled in project settings", false, m_TrustStore.IsTrusted(manifest.id));
                    continue;
                }
            }

            // Validate dependency constraints against already-loaded modules & services
            std::string missingDep;
            for (const auto& reqMod : manifest.requiresModules) {
                if (!HasModuleId(reqMod)) {
                    missingDep = "Missing required module '" + reqMod + "'";
                    break;
                }
            }
            if (missingDep.empty()) {
                for (const auto& reqIface : manifest.requiresInterfaces) {
                    if (!services.HasByName(reqIface) && !HasProvider(reqIface)) {
                        missingDep = "Missing required interface '" + reqIface + "'";
                        break;
                    }
                }
            }
            if (!missingDep.empty()) {
                RV_CORE_WARN("Package '{}' disabled: {}", manifest.id, missingDep);
                UpsertPackageRecord(manifest, PackageStatus::MissingDependency, missingDep, false, m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            // Content-only plugin or descriptor without shared binary
            if (manifest.binaryStem.empty()) {
                const auto contentDir = manifest.rootDir / "Content";
                if (std::filesystem::exists(contentDir)) {
                    VFS::RegisterPluginMount(manifest.id, contentDir);
                    mountedContent = true;
                }
                UpsertPackageRecord(manifest, PackageStatus::Active, "Active (Content / Manifest)", false, true);
                continue;
            }

            // Native dynamic binary packages require explicit user trust in Config/TrustedPackages.json
            if (!m_TrustStore.IsTrusted(manifest.id)) {
                RV_CORE_WARN("Blocked untrusted binary package '{}' (approve in Config/TrustedPackages.json)", manifest.id);
                UpsertPackageRecord(manifest, PackageStatus::Untrusted, "Untrusted native binary (approval required)", false, false);
                continue;
            }

            const auto binPath = PackageManifestIO::ResolveSharedLibraryPath(manifest, m_ExeDir);
            if (binPath.empty()) {
                RV_CORE_WARN("Shared binary '{}' not found for package '{}'", manifest.binaryStem, manifest.id);
                UpsertPackageRecord(manifest, PackageStatus::LoadFailed, "Binary file not found: " + manifest.binaryStem, false, true);
                continue;
            }

            SDL_SharedObject* so = SDL_LoadObject(binPath.string().c_str());
            if (!so) {
                RV_CORE_ERROR("Failed loading '{}' ({}): {}", manifest.id, binPath.filename().string(), SDL_GetError());
                UpsertPackageRecord(manifest, PackageStatus::LoadFailed, SDL_GetError(), false, true);
                continue;
            }

            using ExportFn = const ModuleBinaryExport* (*)();
            auto exportFn = reinterpret_cast<ExportFn>(SDL_LoadFunction(so, "RvelentExportModule"));
            if (!exportFn) {
                RV_CORE_ERROR("Binary '{}' does not export RvelentExportModule", binPath.filename().string());
                SDL_UnloadObject(so);
                UpsertPackageRecord(manifest, PackageStatus::IncompatibleABI, "Missing RvelentExportModule entry point", false, true);
                continue;
            }

            const ModuleBinaryExport* exp = exportFn();
            if (!exp || exp->magic != kModuleMagic || exp->abiVersion != kModuleAbiVersion ||
                exp->isDebugBuild != kModuleIsDebugBuild || !exp->createModuleFn || !exp->destroyModuleFn) {
                RV_CORE_ERROR("ABI or build configuration mismatch in package '{}'", manifest.id);
                SDL_UnloadObject(so);
                UpsertPackageRecord(manifest, PackageStatus::IncompatibleABI, "ABI or Debug/Release build mismatch", false, true);
                continue;
            }

            IModule* modPtr = exp->createModuleFn();
            if (!modPtr) {
                SDL_UnloadObject(so);
                UpsertPackageRecord(manifest, PackageStatus::LoadFailed, "Module constructor returned null", false, true);
                continue;
            }

            const auto contentDir = manifest.rootDir / "Content";
            if (std::filesystem::exists(contentDir)) {
                VFS::RegisterPluginMount(manifest.id, contentDir);
                mountedContent = true;
            }

            bool startedFlag = false;
            if (activateImmediately) {
                if (auto startRes = modPtr->Startup(host); !startRes) {
                    RV_CORE_ERROR("Failed starting dynamic package '{}': {}", manifest.id, startRes.error().message);
                    exp->destroyModuleFn(modPtr);
                    SDL_UnloadObject(so);
                    UpsertPackageRecord(manifest, PackageStatus::LoadFailed, startRes.error().message, false, true);
                    continue;
                }
                startedFlag = true;
                RV_CORE_INFO("Loaded & started dynamic package '{}' ({})", manifest.id, binPath.filename().string());
            }

            m_SharedObjects.push_back(LoadedSharedObject{
                .handle = so,
                .moduleId = manifest.id,
                .kind = manifest.kind,
                .instance = modPtr,
                .destroyFn = exp->destroyModuleFn,
                .started = startedFlag
            });
            UpsertPackageRecord(manifest, PackageStatus::Active, "Loaded dynamic module", false, true);
        }

        if (mountedContent) {
            AssetManager::Refresh();
        }
    }

    void ModuleRegistry::DiscoverAndPrepareEngineModules(IModuleHost& host) {
        LoadActiveModuleOverrides();
        if (host.IsShippingBuild()) {
            MaterializeFactories();
            RV_CORE_INFO("Shipping mode active: external module/plugin discovery disabled");
            return;
        }
        m_TrustStore.Load();
        auto modules = PackageManifestIO::DiscoverInDirectory(VFS::GetEngineRoot() / "Modules", PackageKind::Module);

        // Repository source modules are engine-owned build targets. Trust them in-memory
        // only when their source directory is present; dropped external binaries still require approval.
        for (const auto& manifest : modules) {
            if (std::filesystem::exists(manifest.rootDir / "Source")) {
                m_TrustStore.SetTrusted(manifest.id, true);
            }
        }

        // Identify built-in factories superseded by a trusted external .rmodule in EngineConfig.json activeModules
        std::unordered_set<std::string> supersededBuiltins;
        for (const auto& [iface, preferredId] : m_ActiveModuleOverrides) {
            for (const auto& m : modules) {
                if (m.id == preferredId && !m.binaryStem.empty() && m_TrustStore.IsTrusted(m.id)) {
                    for (const auto& p : m.provides) {
                        if (p == iface) {
                            for (const auto& f : m_Factories) {
                                if (f.id != preferredId) {
                                    // Peek factory descriptor to check if it provides the superseded interface
                                    if (auto probe = f.fn ? f.fn() : nullptr) {
                                        for (auto fp : probe->GetDescriptor().provides) {
                                            if (fp == iface) {
                                                supersededBuiltins.insert(f.id);
                                                break;
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        }
                    }
                }
            }
        }

        // Materialize active built-in factories first so external modules (e.g. Sample_Profiler) resolve IJobSystem/IWindow
        std::vector<FactoryEntry> deferredFallbacks;
        std::vector<FactoryEntry> activeBuiltins;
        for (auto& f : m_Factories) {
            if (supersededBuiltins.contains(f.id)) {
                deferredFallbacks.push_back(std::move(f));
            } else {
                activeBuiltins.push_back(std::move(f));
            }
        }
        m_Factories = std::move(activeBuiltins);
        MaterializeFactories();

        LoadManifestList(host, std::move(modules), nullptr, false);

        // Safety fallback: restore deferred built-ins if a configured override failed to load
        if (!deferredFallbacks.empty()) {
            m_Factories = std::move(deferredFallbacks);
            MaterializeFactories();
        }
    }

    void ModuleRegistry::DiscoverAndLoadEnginePlugins(IModuleHost& host, bool includeEditorExtensions) {
        if (host.IsShippingBuild()) {
            return;
        }
        const auto& engineRoot = VFS::GetEngineRoot();

        auto plugins = PackageManifestIO::DiscoverInDirectory(engineRoot / "Plugins", PackageKind::Plugin);
        LoadManifestList(host, std::move(plugins), nullptr, true);

        if (includeEditorExtensions) {
            auto extensions = PackageManifestIO::DiscoverInDirectory(engineRoot / "Extensions", PackageKind::Extension);
            LoadManifestList(host, std::move(extensions), nullptr, true);
        }
    }

    void ModuleRegistry::DiscoverAndLoadProjectPackages(
        IModuleHost& host,
        const std::filesystem::path& projectDir,
        const std::vector<std::string>& enabledPlugins,
        bool includeEditorExtensions) {

        if (host.IsShippingBuild() || projectDir.empty()) {
            return;
        }

        auto plugins = PackageManifestIO::DiscoverInDirectory(projectDir / "Plugins", PackageKind::Plugin);
        const std::vector<std::string>* filter = enabledPlugins.empty() ? nullptr : &enabledPlugins;
        LoadManifestList(host, std::move(plugins), filter, true);

        if (includeEditorExtensions) {
            auto extensions = PackageManifestIO::DiscoverInDirectory(projectDir / "Extensions", PackageKind::Extension);
            LoadManifestList(host, std::move(extensions), nullptr, true);
        }
    }

    Result<void> ModuleRegistry::StartupAll(IModuleHost& host) {
        MaterializeFactories();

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

        std::unordered_map<std::string_view, std::string_view> interfaceProviders;
        std::unordered_set<std::string_view> registeredModuleIds;
        for (const auto& mod : eligible) {
            const auto& desc = mod->GetDescriptor();
            registeredModuleIds.insert(desc.id);
            for (auto iface : desc.provides) {
                interfaceProviders[iface] = desc.id;
            }
        }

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

        for (auto& dyn : m_SharedObjects) {
            if (dyn.instance && !dyn.started) {
                if (auto res = dyn.instance->Startup(host); !res) {
                    RV_CORE_ERROR("Dynamic module '{}' Startup failed: {}", dyn.moduleId, res.error().message);
                } else {
                    dyn.started = true;
                }
            }
        }

        return {};
    }

    void ModuleRegistry::ShutdownAll(IModuleHost& host) {
        // 1. Shut down and unload external shared libraries cleanly in reverse order
        while (!m_SharedObjects.empty()) {
            auto dyn = m_SharedObjects.back();
            m_SharedObjects.pop_back();
            if (dyn.instance) {
                if (dyn.started) {
                    dyn.instance->Shutdown(host);
                }
                if (dyn.destroyFn) {
                    dyn.destroyFn(dyn.instance);
                }
            }
            if (dyn.handle) {
                SDL_UnloadObject(dyn.handle);
            }
            RV_CORE_INFO("Unloaded dynamic package '{}'", dyn.moduleId);
        }

        // 2. Shut down built-in/static modules in reverse topological order
        while (!m_ActiveOrder.empty()) {
            auto mod = std::move(m_ActiveOrder.back());
            m_ActiveOrder.pop_back();
            const auto& desc = mod->GetDescriptor();
            mod->Shutdown(host);
            RV_CORE_INFO("Shutdown module '{}'", desc.id);
        }

        m_Pending.clear();
        m_Factories.clear();
        m_Packages.clear();
    }

    std::vector<const ModuleDescriptor*> ModuleRegistry::GetLoadedDescriptors() const {
        std::vector<const ModuleDescriptor*> out;
        out.reserve(m_ActiveOrder.size());
        for (const auto& mod : m_ActiveOrder) {
            out.push_back(&mod->GetDescriptor());
        }
        return out;
    }

    std::vector<ModuleRegistry::LoadedSharedObjectInfo> ModuleRegistry::GetLoadedSharedObjects() const {
        std::vector<LoadedSharedObjectInfo> out;
        out.reserve(m_SharedObjects.size());
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.handle) {
                out.push_back(LoadedSharedObjectInfo{
                    .moduleId = dyn.moduleId,
                    .kind = dyn.kind,
                    .handle = dyn.handle
                });
            }
        }
        return out;
    }

}
