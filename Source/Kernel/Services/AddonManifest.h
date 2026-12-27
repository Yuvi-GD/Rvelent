#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Kernel/Export.h"
#include "Kernel/Types.h"
#include "Interfaces/Core/IModule.h"

namespace Rvelent {

    enum class AddonKind : uint8_t {
        Module = 0, // Layer 2 capability driver (e.g. Renderer, Physics, Audio, Assets, GameUI)
        Framework,  // Layer 3 domain/game rules built on Modules (e.g. Scene)
        Plugin,     // Layer 3+ game/project feature or integration
        Extension   // Layer 3+ Editor-only tool or workflow extension
    };

    inline constexpr uint8_t AddonKindRank(AddonKind kind) {
        switch (kind) {
            case AddonKind::Module:    return 1;
            case AddonKind::Framework: return 2;
            case AddonKind::Plugin:    return 3;
            case AddonKind::Extension: return 3;
        }
        return 1;
    }

    inline constexpr const char* AddonKindToString(AddonKind kind) {
        switch (kind) {
            case AddonKind::Module:    return "Module";
            case AddonKind::Framework: return "Framework";
            case AddonKind::Plugin:    return "Plugin";
            case AddonKind::Extension: return "Extension";
        }
        return "Module";
    }

    enum class AddonOrigin : uint8_t {
        Engine = 0,
        Project
    };

    enum class AddonStatus : uint8_t {
        Discovered = 0,
        Active,
        Disabled,
        MissingDependency,
        Untrusted,
        IncompatibleABI,
        LoadFailed
    };

    struct AddonManifest {
        AddonKind kind = AddonKind::Module;
        AddonOrigin origin = AddonOrigin::Engine;
        uint32_t abiVersion = kModuleAbiVersion;
        std::string id;
        std::string displayName;
        std::string version = "0.1.0";
        std::string author = "Rvelent";
        std::string category = "General";
        std::string description;
        std::string targetAddon; // Optional target add-on / subsystem ID (used by Extensions)
        std::string binaryStem;  // Cross-platform shared library stem (resolved without OS extension)
        std::string backend;     // Active backend implementation inside this add-on (e.g. "Diligent", "Jolt")
        std::vector<std::string> availableBackends;
        ModuleScope scope = ModuleScope::EngineRuntime;
        bool editorOnly = false;
        bool requiresRestart = true;
        std::vector<std::string> tags;
        std::vector<std::string> provides;
        std::vector<std::string> dependsOn;
        std::vector<std::string> capabilities;
        std::filesystem::path manifestPath;
        std::filesystem::path rootDir;
    };

    struct AddonRecord {
        AddonManifest manifest;
        AddonStatus status = AddonStatus::Discovered;
        std::string statusMessage;
        bool isBuiltin = false;
        bool isTrusted = false;
    };

    class AddonManifestIO {
    public:
        static RV_API Result<AddonManifest> ParseFile(const std::filesystem::path& filePath);
        static RV_API std::vector<AddonManifest> DiscoverInDirectory(
            const std::filesystem::path& rootDir,
            AddonOrigin origin = AddonOrigin::Engine);
        static RV_API std::filesystem::path ResolveSharedLibraryPath(
            const AddonManifest& manifest,
            const std::filesystem::path& exeDir);
    };

    class AddonTrustStore {
    public:
        RV_API void Load();
        RV_API void Save() const;

        RV_API bool IsTrusted(std::string_view addonId) const;
        RV_API void SetTrusted(std::string_view addonId, bool trusted);
        const std::vector<std::string>& GetTrustedIds() const { return m_TrustedIds; }

    private:
        std::vector<std::string> m_TrustedIds;
    };

}
