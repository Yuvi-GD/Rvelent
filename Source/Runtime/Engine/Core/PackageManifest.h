#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Runtime/Core/Export.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

    enum class PackageKind : uint8_t {
        Module = 0, // .rmodule (Engine tech backend)
        Plugin,     // .rplugin (Game/Project runtime feature package)
        Extension   // .rextension (Editor-only tool/UI/bridge)
    };

    enum class PackageStatus : uint8_t {
        Discovered = 0,
        Active,
        Disabled,
        MissingDependency,
        Untrusted,
        IncompatibleABI,
        LoadFailed
    };

    struct PackageManifest {
        PackageKind kind = PackageKind::Module;
        uint32_t abiVersion = kModuleAbiVersion;
        std::string id;
        std::string displayName;
        std::string version = "0.1.0";
        std::string description;
        std::string binaryStem; // Cross-platform shared library stem (resolved without OS extension)
        ModuleScope scope = ModuleScope::EngineRuntime;
        std::vector<std::string> provides;
        std::vector<std::string> requiresModules;
        std::vector<std::string> requiresInterfaces;
        std::vector<std::string> capabilities;
        std::filesystem::path manifestPath;
        std::filesystem::path rootDir;
    };

    struct PackageRecord {
        PackageManifest manifest;
        PackageStatus status = PackageStatus::Discovered;
        std::string statusMessage;
        bool isBuiltin = false;
        bool isTrusted = false;
    };

    class PackageManifestIO {
    public:
        static RV_API Result<PackageManifest> ParseFile(const std::filesystem::path& filePath);
        static RV_API std::vector<PackageManifest> DiscoverInDirectory(const std::filesystem::path& rootDir, PackageKind expectedKind);
        static RV_API std::filesystem::path ResolveSharedLibraryPath(const PackageManifest& manifest, const std::filesystem::path& exeDir);
    };

    class PackageTrustStore {
    public:
        RV_API void Load();
        RV_API void Save() const;

        RV_API bool IsTrusted(std::string_view packageId) const;
        RV_API void SetTrusted(std::string_view packageId, bool trusted);
        const std::vector<std::string>& GetTrustedIds() const { return m_TrustedIds; }

    private:
        std::vector<std::string> m_TrustedIds;
    };

}
