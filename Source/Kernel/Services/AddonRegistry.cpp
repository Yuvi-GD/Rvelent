#include "Kernel/Services/AddonRegistry.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include "Kernel/Diagnostics/CrashGuard.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/Services/ServiceRegistry.h"

namespace Rvelent {

    void AddonRegistry::RegisterModule(Scope<IModule> module) {
        if (module) {
            m_Pending.push_back(std::move(module));
        }
    }

    void AddonRegistry::RegisterFactory(std::string id, ModuleFactory factory) {
        if (factory) {
            m_Factories.push_back(FactoryEntry{std::move(id), std::move(factory)});
        }
    }

    void AddonRegistry::SetExecutableDir(std::filesystem::path exeDir) {
        m_ExeDir = std::move(exeDir);
    }

    void AddonRegistry::SetQuarantinedAddon(std::string addonId) {
        m_QuarantinedAddon = std::move(addonId);
    }

    void AddonRegistry::SetStackAllowlist(std::vector<std::string> allowedIds) {
        m_StackAllowlist = std::move(allowedIds);
    }

    bool AddonRegistry::HasRegisteredAddons() const {
        return !m_Pending.empty() || !m_Factories.empty() || !m_ActiveOrder.empty() || !m_SharedObjects.empty();
    }

    bool AddonRegistry::HasAddonId(std::string_view id) const {
        for (const auto& mod : m_Pending) {
            if (mod->GetDescriptor().id == id) return true;
        }
        for (const auto& mod : m_ActiveOrder) {
            if (mod->GetDescriptor().id == id) return true;
        }
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.addonId == id) return true;
        }
        for (const auto& rec : m_Addons) {
            if (rec.manifest.id == id && rec.status == AddonStatus::Active) return true;
        }
        return false;
    }

    bool AddonRegistry::HasProvider(std::string_view interfaceName) const {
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

    void AddonRegistry::LoadActiveModuleOverrides() {
        m_ActiveModuleOverrides.clear();
        m_DisabledAddons.clear();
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
            if (root.contains("disabledAddons") && root["disabledAddons"].is_array()) {
                for (const auto& item : root["disabledAddons"]) {
                    if (item.is_string()) {
                        m_DisabledAddons.insert(item.get<std::string>());
                    }
                }
            }
        } catch (...) {}
    }

    bool AddonRegistry::IsModuleSelectedByConfig(const AddonManifest& manifest, std::string& outDeselectedBy) const {
        if (m_DisabledAddons.contains(manifest.id)) {
            outDeselectedBy = "disabledAddons";
            return false;
        }
        if (manifest.kind != AddonKind::Module && manifest.kind != AddonKind::Framework) {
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

    bool AddonRegistry::IsExcludedByStack(const AddonManifest& manifest) const {
        if (m_StackAllowlist.empty()) {
            return false;
        }
        // Interface contracts and project-local add-ons are never stack-filtered.
        if (manifest.origin != AddonOrigin::Engine || manifest.kind == AddonKind::Interface) {
            return false;
        }
        return std::find(m_StackAllowlist.begin(), m_StackAllowlist.end(), manifest.id) == m_StackAllowlist.end();
    }

    void AddonRegistry::MaterializeFactories() {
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

    void AddonRegistry::MarkAddonIncompatibleABI(std::string_view addonId, std::string_view reason) {
        for (auto& record : m_Addons) {
            if (record.manifest.id == addonId) {
                record.status = AddonStatus::IncompatibleABI;
                record.statusMessage = std::string(reason);
                return;
            }
        }
    }

    void AddonRegistry::UpsertAddonRecord(
        const AddonManifest& manifest,
        AddonStatus status,
        std::string msg,
        bool builtin,
        bool trusted) {

        for (auto& existing : m_Addons) {
            if (existing.manifest.id == manifest.id && existing.manifest.kind == manifest.kind) {
                existing.manifest = manifest;
                existing.status = status;
                existing.statusMessage = std::move(msg);
                existing.isBuiltin = builtin;
                existing.isTrusted = trusted;
                return;
            }
        }
        m_Addons.push_back(AddonRecord{
            .manifest = manifest,
            .status = status,
            .statusMessage = std::move(msg),
            .isBuiltin = builtin,
            .isTrusted = trusted
        });
    }

    void AddonRegistry::LoadManifestList(
        IModuleHost& host,
        std::vector<AddonManifest> manifests,
        const std::vector<std::string>* allowFilter,
        bool activateImmediately,
        bool includeEditorExtensions) {

        if (host.IsShippingBuild()) {
            return;
        }

        // Topologically order manifests by provides/requiresAddons/requiresInterfaces/targetAddon
        if (manifests.size() > 1) {
            auto isSelectable = [&](const AddonManifest& candidate) {
                std::string deselectedBy;
                return IsModuleSelectedByConfig(candidate, deselectedBy) && !IsExcludedByStack(candidate);
            };

            std::unordered_map<std::string, std::string> providerOf;
            for (const auto& m : manifests) {
                if (!isSelectable(m)) {
                    continue;
                }
                for (const auto& p : m.provides) {
                    providerOf[p] = m.id;
                }
            }

            std::vector<AddonManifest> ordered;
            ordered.reserve(manifests.size());
            std::vector<bool> placed(manifests.size(), false);
            std::unordered_set<std::string> readyIds;

            auto idPending = [&](const std::string& id) {
                return std::any_of(manifests.begin(), manifests.end(), [&](const AddonManifest& candidate) {
                    return candidate.id == id && isSelectable(candidate);
                });
            };

            while (ordered.size() < manifests.size()) {
                bool progressed = false;
                for (size_t i = 0; i < manifests.size(); ++i) {
                    if (placed[i]) continue;
                    const auto& m = manifests[i];

                    auto idAvailable = [&](const std::string& id) {
                        if (id.empty() || id == "Core" || id == "Kernel" || id == "Scene") return true;
                        if (HasAddonId(id) || readyIds.contains(id)) return true;
                        // A dependency without a pending manifest is validated after loading
                        // (static/builtin modules register directly with the registry).
                        return !idPending(id);
                    };

                    bool depsOk = idAvailable(m.targetAddon);
                    if (depsOk) {
                        for (const auto& req : m.requiresAddons) {
                            if (!idAvailable(req)) { depsOk = false; break; }
                        }
                    }
                    if (depsOk) {
                        for (const auto& iface : m.requiresInterfaces) {
                            if (host.GetServices().HasByName(iface) || HasProvider(iface)) continue;
                            auto it = providerOf.find(iface);
                            if (it != providerOf.end() && it->second != m.id && !readyIds.contains(it->second)) {
                                depsOk = false;
                                break;
                            }
                        }
                    }
                    if (depsOk) {
                        placed[i] = true;
                        readyIds.insert(m.id);
                        ordered.push_back(std::move(manifests[i]));
                        progressed = true;
                    }
                }
                if (!progressed) {
                    // Reject the unresolved remainder instead of loading cyclic manifests anyway.
                    std::vector<AddonManifest> cyclic;
                    for (size_t i = 0; i < manifests.size(); ++i) {
                        if (!placed[i]) {
                            cyclic.push_back(std::move(manifests[i]));
                        }
                    }
                    for (const auto& m : cyclic) {
                        RV_CORE_ERROR("Circular add-on dependency detected involving '{}'", m.id);
                        UpsertAddonRecord(m, AddonStatus::MissingDependency,
                                          "Circular add-on dependency detected",
                                          false, m_TrustStore.IsTrusted(m.id));
                    }
                    break;
                }
            }
            manifests = std::move(ordered);
        }

        const auto& services = host.GetServices();
        bool mountedContent = false;

        for (const auto& manifest : manifests) {
            if (HasAddonId(manifest.id)) {
                UpsertAddonRecord(manifest, AddonStatus::Active, "Active", manifest.binaryStem.empty(), true);
                continue;
            }

            if (IsExcludedByStack(manifest)) {
                UpsertAddonRecord(manifest, AddonStatus::Disabled, "Excluded by active stack profile",
                                  manifest.binaryStem.empty(), m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            std::string selectedBy;
            if (!IsModuleSelectedByConfig(manifest, selectedBy)) {
                const std::string msg = selectedBy == "disabledAddons"
                    ? "Disabled in EngineConfig.json"
                    : ("Deselected in EngineConfig.json (active: " + selectedBy + ")");
                UpsertAddonRecord(manifest, AddonStatus::Disabled, msg, manifest.binaryStem.empty(), m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            if (!includeEditorExtensions && manifest.scope == ModuleScope::EditorOnly) {
                UpsertAddonRecord(manifest, AddonStatus::Disabled, "Editor-only add-on (inactive outside Editor)", false, m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            if (host.IsHeadlessBoot()) {
                bool needsVisualHost = false;
                for (const auto& p : manifest.provides) {
                    if (p == "IWindow" || p == "IInputSystem" || p == "IRenderer" || p == "IUISystem") {
                        needsVisualHost = true;
                        break;
                    }
                }
                if (needsVisualHost) {
                    UpsertAddonRecord(manifest, AddonStatus::Disabled, "Visual host add-on skipped in headless boot", false, m_TrustStore.IsTrusted(manifest.id));
                    continue;
                }
            }

            if (allowFilter) {
                const bool enabled = std::find(allowFilter->begin(), allowFilter->end(), manifest.id) != allowFilter->end();
                if (!enabled) {
                    UpsertAddonRecord(manifest, AddonStatus::Disabled, "Disabled in project settings", false, m_TrustStore.IsTrusted(manifest.id));
                    continue;
                }
            }

            // Unified dependency validation across Modules, Extensions, and Plugins
            std::string missingDep;
            if (!manifest.targetAddon.empty() &&
                manifest.targetAddon != "Core" &&
                manifest.targetAddon != "Kernel" &&
                manifest.targetAddon != "Scene" &&
                !HasAddonId(manifest.targetAddon)) {
                missingDep = "Missing target add-on '" + manifest.targetAddon + "'";
            }
            if (missingDep.empty()) {
                for (const auto& reqAddon : manifest.requiresAddons) {
                    if (!HasAddonId(reqAddon)) {
                        missingDep = "Missing required add-on '" + reqAddon + "'";
                        break;
                    }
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
                RV_CORE_WARN("Add-on '{}' disabled: {}", manifest.id, missingDep);
                UpsertAddonRecord(manifest, AddonStatus::MissingDependency, missingDep, false, m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            if (manifest.binaryStem.empty()) {
                const auto contentDir = manifest.rootDir / "Content";
                if (std::filesystem::exists(contentDir)) {
                    VFS::RegisterPluginMount(manifest.id, contentDir);
                    mountedContent = true;
                }
                if (manifest.kind == AddonKind::Interface) {
                    RV_CORE_INFO("Active interface contract '{}' (category '{}', {} headers)",
                                 manifest.id, manifest.category, manifest.exportedHeaders.size());
                }
                const char* statusMsg = manifest.kind == AddonKind::Interface
                    ? "Active (Interface Contract)"
                    : "Active (Content / Manifest)";
                UpsertAddonRecord(manifest, AddonStatus::Active, statusMsg, false, true);
                continue;
            }

            if (!m_QuarantinedAddon.empty() && manifest.id == m_QuarantinedAddon) {
                RV_CORE_ERROR("Quarantined add-on '{}' after crash during previous boot", manifest.id);
                UpsertAddonRecord(manifest, AddonStatus::LoadFailed, "Quarantined after previous boot crash", false, m_TrustStore.IsTrusted(manifest.id));
                continue;
            }

            if (!m_TrustStore.IsTrusted(manifest.id)) {
                RV_CORE_WARN("Blocked untrusted binary add-on '{}' (approve in Config/TrustedAddons.json)", manifest.id);
                UpsertAddonRecord(manifest, AddonStatus::Untrusted, "Untrusted native binary (approval required)", false, false);
                continue;
            }

            const auto binPath = AddonManifestIO::ResolveSharedLibraryPath(manifest, m_ExeDir);
            if (binPath.empty()) {
                RV_CORE_WARN("Shared binary '{}' not found for add-on '{}'", manifest.binaryStem, manifest.id);
                UpsertAddonRecord(manifest, AddonStatus::LoadFailed, "Binary file not found: " + manifest.binaryStem, false, true);
                continue;
            }

            struct ScopedAddonGuard {
                explicit ScopedAddonGuard(std::string_view id) { CrashGuard::SetActiveAddon(id); }
                ~ScopedAddonGuard() { CrashGuard::SetActiveAddon(""); }
            } activeGuard(manifest.id);

            DynamicLibrary lib;
            std::string loadErr;
            if (!lib.Load(binPath, loadErr)) {
                RV_CORE_ERROR("Failed loading '{}' ({}): {}", manifest.id, binPath.filename().string(), loadErr);
                UpsertAddonRecord(manifest, AddonStatus::LoadFailed, loadErr, false, true);
                continue;
            }

            using ExportFn = const ModuleBinaryExport* (*)();
            auto exportFn = reinterpret_cast<ExportFn>(lib.GetSymbol("RvelentExportModule"));
            if (!exportFn) {
                RV_CORE_ERROR("Binary '{}' does not export RvelentExportModule", binPath.filename().string());
                lib.Unload();
                UpsertAddonRecord(manifest, AddonStatus::IncompatibleABI, "Missing RvelentExportModule entry point", false, true);
                continue;
            }

            const ModuleBinaryExport* exp = exportFn();
            if (!exp || exp->magic != kModuleMagic || exp->abiVersion != kModuleAbiVersion ||
                !exp->createModuleFn || !exp->destroyModuleFn) {
                RV_CORE_ERROR("ABI version mismatch in add-on '{}' - rebuild add-on", manifest.id);
                lib.Unload();
                UpsertAddonRecord(manifest, AddonStatus::IncompatibleABI, "ABI version mismatch - rebuild add-on", false, true);
                continue;
            }
            if (exp->sdkVersion != kEngineSdkVersion || exp->toolchainFingerprint != kToolchainFingerprint ||
                exp->isDebugBuild != kModuleIsDebugBuild) {
                RV_CORE_ERROR("SDK/toolchain mismatch in add-on '{}' - rebuild add-on", manifest.id);
                lib.Unload();
                UpsertAddonRecord(manifest, AddonStatus::IncompatibleABI, "SDK/Toolchain mismatch - rebuild add-on", false, true);
                continue;
            }

            IModule* modPtr = exp->createModuleFn();
            if (!modPtr) {
                lib.Unload();
                UpsertAddonRecord(manifest, AddonStatus::LoadFailed, "Add-on constructor returned null", false, true);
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
                    RV_CORE_ERROR("Failed starting dynamic add-on '{}': {}", manifest.id, startRes.error().message);
                    exp->destroyModuleFn(modPtr);
                    lib.Unload();
                    UpsertAddonRecord(manifest, AddonStatus::LoadFailed, startRes.error().message, false, true);
                    continue;
                }
                startedFlag = true;
                RV_CORE_INFO("Loaded & started dynamic add-on '{}' ({})", manifest.id, binPath.filename().string());
            }

            const size_t sharedIndex = m_SharedObjects.size();
            m_SharedObjects.push_back(LoadedSharedObject{
                .library = lib,
                .addonId = manifest.id,
                .kind = manifest.kind,
                .instance = modPtr,
                .destroyFn = exp->destroyModuleFn,
                .started = startedFlag
            });
            if (startedFlag) {
                m_StartupSequence.push_back(LifecycleEntry{.isShared = true, .index = sharedIndex});
            }
            UpsertAddonRecord(manifest, AddonStatus::Active, "Loaded dynamic add-on", false, true);
        }

        if (mountedContent) {
            host.GetEventBus().Trigger(VfsMountsChangedEvent{});
        }
    }

    void AddonRegistry::DiscoverAndLoadInterfaces(IModuleHost& host) {
        if (host.IsShippingBuild()) {
            return;
        }
        LoadActiveModuleOverrides();
        m_TrustStore.Load();
        auto interfaces = AddonManifestIO::DiscoverInDirectory(
            VFS::GetEngineRoot() / "Addons" / "Interfaces",
            AddonKind::Interface,
            AddonOrigin::Engine);
        LoadManifestList(host, std::move(interfaces), nullptr, true, true);
    }

    void AddonRegistry::DiscoverAndPrepareEngineModules(IModuleHost& host) {
        LoadActiveModuleOverrides();
        if (host.IsShippingBuild()) {
            MaterializeFactories();
            RV_CORE_INFO("Shipping mode active: external add-on discovery disabled");
            return;
        }
        m_TrustStore.Load();
        auto modules = AddonManifestIO::DiscoverInDirectory(VFS::GetEngineRoot() / "Addons" / "Modules", AddonKind::Module, AddonOrigin::Engine);

        // Repository source modules are engine-owned build targets; external binaries still require trust approval.
        for (const auto& manifest : modules) {
            if (std::filesystem::exists(manifest.rootDir / "Source")) {
                m_TrustStore.SetTrusted(manifest.id, true);
            }
        }

        std::unordered_set<std::string> supersededBuiltins;
        for (const auto& [iface, preferredId] : m_ActiveModuleOverrides) {
            for (const auto& m : modules) {
                if (m.id == preferredId && !m.binaryStem.empty() && m_TrustStore.IsTrusted(m.id)) {
                    for (const auto& p : m.provides) {
                        if (p == iface) {
                            for (const auto& f : m_Factories) {
                                if (f.id != preferredId) {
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

        if (!deferredFallbacks.empty()) {
            m_Factories = std::move(deferredFallbacks);
            MaterializeFactories();
        }
    }

    void AddonRegistry::DiscoverAndLoadEngineAddons(IModuleHost& host, bool includeEditorExtensions) {
        if (host.IsShippingBuild()) {
            return;
        }
        const auto& addonsRoot = VFS::GetEngineRoot() / "Addons";

        // One unified batch so Frameworks, Plugins, and Extensions resolve their
        // cross-kind dependencies deterministically in a single topological sort.
        std::vector<AddonManifest> combined;
        auto collect = [&](const std::filesystem::path& root, AddonKind kind) {
            auto manifests = AddonManifestIO::DiscoverInDirectory(root, kind, AddonOrigin::Engine);
            combined.insert(combined.end(),
                            std::make_move_iterator(manifests.begin()),
                            std::make_move_iterator(manifests.end()));
        };
        collect(addonsRoot / "Frameworks", AddonKind::Framework);
        collect(addonsRoot / "Plugins", AddonKind::Plugin);
        collect(addonsRoot / "Extensions", AddonKind::Extension);

        // Repository source add-ons are engine-owned build targets; external binaries still require trust approval.
        for (const auto& manifest : combined) {
            if (std::filesystem::exists(manifest.rootDir / "Source")) {
                m_TrustStore.SetTrusted(manifest.id, true);
            }
        }
        LoadManifestList(host, std::move(combined), nullptr, true, includeEditorExtensions);
    }

    void AddonRegistry::DiscoverAndLoadProjectAddons(
        IModuleHost& host,
        const std::filesystem::path& projectDir,
        const std::vector<std::string>& enabledPlugins,
        bool includeEditorExtensions) {

        if (host.IsShippingBuild() || projectDir.empty()) {
            return;
        }

        auto interfaces = AddonManifestIO::DiscoverInDirectory(projectDir / "Interfaces", AddonKind::Interface, AddonOrigin::Project);
        LoadManifestList(host, std::move(interfaces), nullptr, true, includeEditorExtensions);

        auto plugins = AddonManifestIO::DiscoverInDirectory(projectDir / "Plugins", AddonKind::Plugin, AddonOrigin::Project);
        LoadManifestList(host, std::move(plugins), &enabledPlugins, true, includeEditorExtensions);

        auto extensions = AddonManifestIO::DiscoverInDirectory(projectDir / "Extensions", AddonKind::Extension, AddonOrigin::Project);
        LoadManifestList(host, std::move(extensions), nullptr, true, includeEditorExtensions);
    }

    Result<void> AddonRegistry::StartupAll(IModuleHost& host) {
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
            m_StartupSequence.push_back(LifecycleEntry{.isShared = false, .index = m_ActiveOrder.size() - 1});
        }

        // Topologically start deferred dynamic modules against active statics and each other.
        std::unordered_set<std::string_view> activeModuleIds;
        for (const auto& mod : m_ActiveOrder) {
            if (mod) {
                activeModuleIds.insert(mod->GetDescriptor().id);
            }
        }

        std::unordered_map<std::string_view, std::string_view> pendingDynamicProviders;
        std::vector<bool> dynamicResolved(m_SharedObjects.size(), false);
        size_t pendingDynamic = 0;
        for (size_t i = 0; i < m_SharedObjects.size(); ++i) {
            auto& dyn = m_SharedObjects[i];
            if (!dyn.instance) {
                dynamicResolved[i] = true;
                continue;
            }
            const auto& desc = dyn.instance->GetDescriptor();
            if (dyn.started) {
                activeModuleIds.insert(desc.id);
                dynamicResolved[i] = true;
                continue;
            }
            ++pendingDynamic;
            for (auto iface : desc.provides) {
                pendingDynamicProviders[iface] = desc.id;
            }
        }

        while (pendingDynamic > 0) {
            bool madeProgress = false;
            for (size_t i = 0; i < m_SharedObjects.size(); ++i) {
                auto& dyn = m_SharedObjects[i];
                if (dynamicResolved[i] || !dyn.instance) {
                    continue;
                }
                const auto& desc = dyn.instance->GetDescriptor();

                std::string missing;
                bool depsReady = true;
                for (auto reqMod : desc.requiresModules) {
                    if (activeModuleIds.contains(reqMod)) {
                        continue;
                    }
                    const bool stillPending = std::any_of(
                        m_SharedObjects.begin(), m_SharedObjects.end(),
                        [&](const LoadedSharedObject& other) {
                            return other.instance && !other.started &&
                                   other.instance->GetDescriptor().id == reqMod;
                        });
                    if (!stillPending) {
                        missing = "missing required module '" + std::string(reqMod) + "'";
                    }
                    depsReady = false;
                    break;
                }
                if (depsReady) {
                    for (auto reqIface : desc.requiresInterfaces) {
                        if (services.HasByName(reqIface)) {
                            continue;
                        }
                        const auto it = pendingDynamicProviders.find(reqIface);
                        if (it == pendingDynamicProviders.end()) {
                            missing = "missing required interface '" + std::string(reqIface) + "'";
                            depsReady = false;
                            break;
                        }
                        if (!activeModuleIds.contains(it->second)) {
                            depsReady = false;
                            break;
                        }
                    }
                }

                if (!depsReady) {
                    if (!missing.empty()) {
                        return std::unexpected(Error{
                            std::string("Dynamic add-on '") + dyn.addonId + "' " + missing
                        });
                    }
                    continue;
                }

                CrashGuard::SetActiveAddon(dyn.addonId);
                auto startRes = dyn.instance->Startup(host);
                CrashGuard::SetActiveAddon("");
                dynamicResolved[i] = true;
                --pendingDynamic;
                madeProgress = true;
                if (!startRes) {
                    RV_CORE_ERROR("Dynamic add-on '{}' Startup failed: {}", dyn.addonId, startRes.error().message);
                    continue;
                }
                dyn.started = true;
                activeModuleIds.insert(desc.id);
                m_StartupSequence.push_back(LifecycleEntry{.isShared = true, .index = i});
            }
            if (!madeProgress) {
                return std::unexpected(Error{"Circular dynamic add-on dependency detected during StartupAll()"});
            }
        }

        return {};
    }

    void AddonRegistry::ShutdownAll(IModuleHost& host) {
        // One chronological stack: dependents always shut down and unload before dependencies.
        for (auto it = m_StartupSequence.rbegin(); it != m_StartupSequence.rend(); ++it) {
            if (it->isShared) {
                if (it->index >= m_SharedObjects.size()) {
                    continue;
                }
                auto& dyn = m_SharedObjects[it->index];
                if (!dyn.instance) {
                    continue;
                }
                if (dyn.started) {
                    dyn.instance->Shutdown(host);
                }
                if (dyn.destroyFn) {
                    dyn.destroyFn(dyn.instance);
                }
                dyn.instance = nullptr;
                dyn.started = false;
                dyn.library.Unload();
                RV_CORE_INFO("Unloaded dynamic add-on '{}'", dyn.addonId);
                continue;
            }

            if (it->index >= m_ActiveOrder.size() || !m_ActiveOrder[it->index]) {
                continue;
            }
            auto& slot = m_ActiveOrder[it->index];
            const std::string id(slot->GetDescriptor().id);
            slot->Shutdown(host);
            slot.reset();
            RV_CORE_INFO("Shutdown module '{}'", id);
        }
        m_StartupSequence.clear();

        for (auto& dyn : m_SharedObjects) {
            if (!dyn.instance) {
                continue;
            }
            if (dyn.destroyFn) {
                dyn.destroyFn(dyn.instance);
            }
            dyn.instance = nullptr;
            dyn.library.Unload();
            RV_CORE_INFO("Unloaded inactive dynamic add-on '{}'", dyn.addonId);
        }

        m_SharedObjects.clear();
        m_ActiveOrder.clear();
        m_Pending.clear();
        m_Factories.clear();
        m_Addons.clear();
    }

    std::vector<const ModuleDescriptor*> AddonRegistry::GetLoadedDescriptors() const {
        std::vector<const ModuleDescriptor*> out;
        out.reserve(m_ActiveOrder.size() + m_SharedObjects.size());
        for (const auto& mod : m_ActiveOrder) {
            if (mod) {
                out.push_back(&mod->GetDescriptor());
            }
        }
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.instance && dyn.started) {
                out.push_back(&dyn.instance->GetDescriptor());
            }
        }
        return out;
    }

    std::vector<AddonRegistry::LoadedSharedObjectInfo> AddonRegistry::GetLoadedSharedObjects() const {
        std::vector<LoadedSharedObjectInfo> out;
        out.reserve(m_SharedObjects.size());
        for (const auto& dyn : m_SharedObjects) {
            if (dyn.library.IsLoaded()) {
                out.push_back(LoadedSharedObjectInfo{
                    .addonId = dyn.addonId,
                    .kind = dyn.kind,
                    .library = dyn.library
                });
            }
        }
        return out;
    }

}
