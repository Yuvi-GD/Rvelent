#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Core/Export.h"
#include "Core/Platform/OSProcess.h"
#include "Core/Types.h"
#include "Core/Services/AddonManifest.h"
#include "Core/IModule.h"

namespace Rvelent {

    /**
     * @brief Manages static & cross-platform dynamic .raddon packages across
     *        Modules, Frameworks, Plugins, and Extensions through one pipeline.
     *
     * Dependency rule: Higher layers may depend on lower layers, and same-layer
     * DAG dependencies are allowed. Lower-to-higher dependencies and cycles are rejected.
     *
     * Security model:
     * - External binary loading via DynamicLibrary requires Trust approval in dev/Editor builds.
     * - Shipping builds (IsShippingBuild() == true) disable directory discovery completely.
     */
    class AddonRegistry {
    public:
        using ModuleFactory = std::function<Scope<IModule>()>;

        struct LoadedSharedObjectInfo {
            std::string addonId;
            AddonKind kind = AddonKind::Module;
            DynamicLibrary library;
        };

        RV_API void RegisterModule(Scope<IModule> module);
        RV_API void RegisterFactory(std::string id, ModuleFactory factory);

        RV_API void SetExecutableDir(std::filesystem::path exeDir);
        RV_API void SetQuarantinedAddon(std::string addonId);

        /** @brief Restricts discovered engine add-ons to a stack allowlist (empty = no restriction). */
        RV_API void SetStackAllowlist(std::vector<std::string> allowedIds);

        RV_API void DiscoverAndPrepareEngineModules(IModuleHost& host);
        RV_API void DiscoverAndLoadEngineAddons(IModuleHost& host, bool includeEditorExtensions);
        RV_API void DiscoverAndLoadProjectAddons(
            IModuleHost& host,
            const std::filesystem::path& projectDir,
            const std::vector<std::string>& enabledPlugins,
            bool includeEditorExtensions);

        RV_API bool HasRegisteredAddons() const;
        RV_API bool HasAddonId(std::string_view id) const;
        RV_API bool HasProvider(std::string_view interfaceName) const;

        RV_API Result<void> StartupAll(IModuleHost& host);
        RV_API void ShutdownAll(IModuleHost& host);

        RV_API std::vector<const ModuleDescriptor*> GetLoadedDescriptors() const;
        RV_API std::vector<LoadedSharedObjectInfo> GetLoadedSharedObjects() const;
        const std::vector<AddonRecord>& GetAddonRecords() const { return m_Addons; }
        AddonTrustStore& GetTrustStore() { return m_TrustStore; }

        /** @brief Marks a loaded add-on record as ABI-compatible failure (e.g. SDK/toolchain mismatch during Editor binding). */
        RV_API void MarkAddonIncompatibleABI(std::string_view addonId, std::string_view reason);

    private:
        struct FactoryEntry {
            std::string id;
            ModuleFactory fn;
        };

        struct LoadedSharedObject {
            DynamicLibrary library;
            std::string addonId;
            AddonKind kind = AddonKind::Module;
            IModule* instance = nullptr;
            void (*destroyFn)(IModule*) = nullptr;
            bool started = false;
        };

        struct LifecycleEntry {
            bool isShared = false;
            size_t index = 0;
        };

        void LoadActiveModuleOverrides();
        bool IsModuleSelectedByConfig(const AddonManifest& manifest, std::string& outDeselectedBy) const;
        bool IsExcludedByStack(const AddonManifest& manifest) const;
        void MaterializeFactories();
        void LoadManifestList(
            IModuleHost& host,
            std::vector<AddonManifest> manifests,
            const std::vector<std::string>* allowFilter,
            bool activateImmediately,
            bool includeEditorExtensions = true);

        void UpsertAddonRecord(const AddonManifest& manifest, AddonStatus status, std::string msg, bool builtin, bool trusted);

        std::filesystem::path m_ExeDir;
        std::string m_QuarantinedAddon;
        std::vector<std::string> m_StackAllowlist;
        std::vector<Scope<IModule>> m_Pending;
        std::vector<FactoryEntry> m_Factories;
        std::unordered_map<std::string, std::string> m_ActiveModuleOverrides;
        std::unordered_map<std::string, std::string> m_BackendOverrides;
        std::unordered_map<std::string, AddonKind> m_DiscoveredKinds;
        std::unordered_set<std::string> m_DisabledAddons;
        std::vector<Scope<IModule>> m_ActiveOrder;
        std::vector<LoadedSharedObject> m_SharedObjects;
        std::vector<LifecycleEntry> m_StartupSequence;
        std::vector<AddonRecord> m_Addons;
        AddonTrustStore m_TrustStore;
    };

}
