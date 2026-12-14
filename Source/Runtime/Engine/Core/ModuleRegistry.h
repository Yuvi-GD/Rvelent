#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Runtime/Core/Export.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Engine/Core/PackageManifest.h"
#include "Runtime/Interfaces/Core/IModule.h"

struct SDL_SharedObject;

namespace Rvelent {

    /**
     * @brief Manages static & cross-platform dynamic Engine Modules (.rmodule),
     *        Runtime Plugins (.rplugin), and Editor Extensions (.rextension).
     *
     * Security model:
     * - External binary loading via SDL_LoadObject requires Trust approval in dev/Editor builds.
     * - Shipping builds (IsShippingBuild() == true) disable directory discovery completely.
     */
    class ModuleRegistry {
    public:
        using ModuleFactory = std::function<Scope<IModule>()>;

        RV_API void RegisterModule(Scope<IModule> module);
        RV_API void RegisterFactory(std::string id, ModuleFactory factory);

        RV_API void SetExecutableDir(std::filesystem::path exeDir);

        RV_API void DiscoverAndPrepareEngineModules(IModuleHost& host);
        RV_API void DiscoverAndLoadEnginePlugins(IModuleHost& host, bool includeEditorExtensions);
        RV_API void DiscoverAndLoadProjectPackages(
            IModuleHost& host,
            const std::filesystem::path& projectDir,
            const std::vector<std::string>& enabledPlugins,
            bool includeEditorExtensions);

        RV_API bool HasRegisteredModules() const;
        RV_API bool HasModuleId(std::string_view id) const;
        RV_API bool HasProvider(std::string_view interfaceName) const;

        RV_API Result<void> StartupAll(IModuleHost& host);
        RV_API void ShutdownAll(IModuleHost& host);

        struct LoadedSharedObjectInfo {
            std::string moduleId;
            PackageKind kind = PackageKind::Module;
            SDL_SharedObject* handle = nullptr;
        };

        RV_API std::vector<const ModuleDescriptor*> GetLoadedDescriptors() const;
        RV_API std::vector<LoadedSharedObjectInfo> GetLoadedSharedObjects() const;
        const std::vector<PackageRecord>& GetPackageRecords() const { return m_Packages; }
        PackageTrustStore& GetTrustStore() { return m_TrustStore; }

    private:
        struct FactoryEntry {
            std::string id;
            ModuleFactory fn;
        };

        struct LoadedSharedObject {
            SDL_SharedObject* handle = nullptr;
            std::string moduleId;
            PackageKind kind = PackageKind::Module;
            IModule* instance = nullptr;
            void (*destroyFn)(IModule*) = nullptr;
            bool started = false;
        };

        void LoadActiveModuleOverrides();
        bool IsModuleSelectedByConfig(const PackageManifest& manifest, std::string& outDeselectedBy) const;
        void MaterializeFactories();
        void LoadManifestList(
            IModuleHost& host,
            std::vector<PackageManifest> manifests,
            const std::vector<std::string>* allowFilter,
            bool activateImmediately);

        void UpsertPackageRecord(const PackageManifest& manifest, PackageStatus status, std::string msg, bool builtin, bool trusted);

        std::filesystem::path m_ExeDir;
        std::vector<Scope<IModule>> m_Pending;
        std::vector<FactoryEntry> m_Factories;
        std::unordered_map<std::string, std::string> m_ActiveModuleOverrides;
        std::vector<Scope<IModule>> m_ActiveOrder;
        std::vector<LoadedSharedObject> m_SharedObjects;
        std::vector<PackageRecord> m_Packages;
        PackageTrustStore m_TrustStore;
    };

}
