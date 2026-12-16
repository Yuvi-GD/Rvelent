#include "Kernel/Services/AddonManifest.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"

namespace Rvelent {

    namespace {
        std::string LowerExt(const std::filesystem::path& p) {
            std::string ext = p.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return ext;
        }

        AddonKind KindFromExtension(const std::filesystem::path& p) {
            const auto ext = LowerExt(p);
            if (ext == ".rinterface") return AddonKind::Interface;
            if (ext == ".rframework") return AddonKind::Framework;
            if (ext == ".rplugin") return AddonKind::Plugin;
            if (ext == ".rextension") return AddonKind::Extension;
            return AddonKind::Module;
        }

        ModuleScope ParseScope(std::string_view s, AddonKind kind) {
            if (s == "GameRuntime") return ModuleScope::GameRuntime;
            if (s == "EditorOnly") return ModuleScope::EditorOnly;
            if (s == "DeveloperOnly") return ModuleScope::DeveloperOnly;
            if (s == "EngineRuntime") return ModuleScope::EngineRuntime;
            if (kind == AddonKind::Interface) return ModuleScope::EngineRuntime;
            if (kind == AddonKind::Extension) return ModuleScope::EditorOnly;
            if (kind == AddonKind::Plugin || kind == AddonKind::Framework) return ModuleScope::GameRuntime;
            return ModuleScope::EngineRuntime;
        }

        std::string DefaultCategory(const AddonManifest& m) {
            if (m.kind == AddonKind::Interface) return "Interfaces";
            if (m.kind == AddonKind::Framework) return "Frameworks";
            if (m.kind == AddonKind::Extension) return "Editor Tooling";
            if (m.kind == AddonKind::Plugin) return "Features";
            for (const auto& p : m.provides) {
                if (p == "IRenderer") return "Rendering";
                if (p == "IWindow" || p == "IInputSystem") return "Platform";
                if (p == "IJobSystem") return "Threading";
                if (p == "IAssetImporter" || p == "IMeshOptimizer") return "Assets";
                if (p == "IUISystem") return "UI";
                if (p == "IProfiler") return "Profiling";
                if (p == "IPhysicsSystem") return "Physics";
                if (p == "IAudioSystem") return "Audio";
            }
            return "Core";
        }

        void ReadStringArray(const nlohmann::json& j, const char* key, std::vector<std::string>& out) {
            if (!j.contains(key) || !j[key].is_array()) {
                return;
            }
            for (const auto& item : j[key]) {
                if (item.is_string()) {
                    out.push_back(item.get<std::string>());
                }
            }
        }
    }

    Result<AddonManifest> AddonManifestIO::ParseFile(const std::filesystem::path& filePath) {
        std::ifstream in(filePath, std::ios::binary);
        if (!in) {
            return std::unexpected(Error{"Cannot open manifest: " + filePath.string()});
        }
        std::ostringstream ss;
        ss << in.rdbuf();

        nlohmann::json root;
        try {
            root = nlohmann::json::parse(ss.str());
        } catch (const std::exception& ex) {
            return std::unexpected(Error{"Invalid manifest JSON (" + filePath.filename().string() + "): " + ex.what()});
        }

        AddonManifest m;
        m.kind = KindFromExtension(filePath);
        m.abiVersion = root.value("abiVersion", kModuleAbiVersion);
        m.id = root.value("id", filePath.stem().string());
        m.displayName = root.value("name", m.id);
        m.version = root.value("version", "0.1.0");
        m.author = root.value("author", "Rvelent");
        m.description = root.value("description", "");
        m.targetAddon = root.value("target", root.value("targetAddon", std::string{}));
        m.binaryStem = root.value("binary", "");
        m.scope = ParseScope(root.value("scope", ""), m.kind);
        m.requiresRestart = root.value("requiresRestart", true);
        ReadStringArray(root, "tags", m.tags);
        ReadStringArray(root, "provides", m.provides);
        ReadStringArray(root, "requiresAddons", m.requiresAddons);
        ReadStringArray(root, "requiresModules", m.requiresAddons);
        ReadStringArray(root, "requiresInterfaces", m.requiresInterfaces);
        ReadStringArray(root, "capabilities", m.capabilities);
        ReadStringArray(root, "headers", m.exportedHeaders);
        if (m.exportedHeaders.empty()) {
            ReadStringArray(root, "exportedHeaders", m.exportedHeaders);
        }
        m.category = root.value("category", DefaultCategory(m));
        m.manifestPath = filePath;
        m.rootDir = filePath.parent_path();
        return m;
    }

    std::vector<AddonManifest> AddonManifestIO::DiscoverInDirectory(
        const std::filesystem::path& rootDir,
        AddonKind expectedKind,
        AddonOrigin origin) {

        std::vector<AddonManifest> out;
        std::error_code ec;
        if (!std::filesystem::exists(rootDir, ec)) {
            return out;
        }

        const char* expectedExt = ".rmodule";
        if (expectedKind == AddonKind::Interface) expectedExt = ".rinterface";
        else if (expectedKind == AddonKind::Framework) expectedExt = ".rframework";
        else if (expectedKind == AddonKind::Plugin) expectedExt = ".rplugin";
        else if (expectedKind == AddonKind::Extension) expectedExt = ".rextension";

        for (const auto& entry : std::filesystem::recursive_directory_iterator(rootDir, ec)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            if (LowerExt(entry.path()) != expectedExt) {
                continue;
            }
            if (auto res = ParseFile(entry.path())) {
                res->kind = expectedKind;
                res->origin = origin;
                if (res->binaryStem.empty() && res->kind != AddonKind::Interface &&
                    std::filesystem::exists(res->rootDir / "Source")) {
                    res->binaryStem = res->id;
                }
                out.push_back(std::move(*res));
            } else {
                RV_CORE_WARN("{}", res.error().message);
            }
        }
        return out;
    }

    std::filesystem::path AddonManifestIO::ResolveSharedLibraryPath(
        const AddonManifest& manifest,
        const std::filesystem::path& exeDir) {

        if (manifest.binaryStem.empty()) {
            return {};
        }

#if defined(_WIN32)
        constexpr const char* kSuffix = ".dll";
        const std::vector<std::string> prefixes{"", "Rvelent_"};
#elif defined(__APPLE__)
        constexpr const char* kSuffix = ".dylib";
        const std::vector<std::string> prefixes{"lib", "", "libRvelent_", "Rvelent_"};
#else
        constexpr const char* kSuffix = ".so";
        const std::vector<std::string> prefixes{"lib", "", "libRvelent_", "Rvelent_"};
#endif

        std::vector<std::filesystem::path> searchDirs{
            manifest.rootDir,
            manifest.rootDir / "Bin",
        };
        if (!exeDir.empty()) {
            searchDirs.push_back(exeDir);
        }

        std::error_code ec;
        for (const auto& dir : searchDirs) {
            if (dir.empty()) continue;
            for (const auto& prefix : prefixes) {
                const auto candidate = dir / (prefix + manifest.binaryStem + kSuffix);
                if (std::filesystem::exists(candidate, ec)) {
                    return candidate;
                }
            }
        }
        return {};
    }

    void AddonTrustStore::Load() {
        m_TrustedIds.clear();
        auto trustFile = VFS::GetEngineRoot() / "Config" / "TrustedAddons.json";
        if (!std::filesystem::exists(trustFile)) {
            const auto legacyFile = VFS::GetEngineRoot() / "Config" / "TrustedPackages.json";
            if (std::filesystem::exists(legacyFile)) {
                trustFile = legacyFile;
            }
        }
        std::ifstream in(trustFile, std::ios::binary);
        if (!in) {
            return;
        }
        try {
            std::ostringstream ss;
            ss << in.rdbuf();
            const auto root = nlohmann::json::parse(ss.str());
            if (root.contains("trusted") && root["trusted"].is_array()) {
                for (const auto& item : root["trusted"]) {
                    if (item.is_string()) {
                        m_TrustedIds.push_back(item.get<std::string>());
                    }
                }
            }
        } catch (...) {}
    }

    void AddonTrustStore::Save() const {
        std::error_code ec;
        const auto trustFile = VFS::GetEngineRoot() / "Config" / "TrustedAddons.json";
        std::filesystem::create_directories(trustFile.parent_path(), ec);
        nlohmann::json root{{"trusted", m_TrustedIds}};
        if (std::ofstream out(trustFile, std::ios::binary | std::ios::trunc); out) {
            out << root.dump(2);
        }
    }

    bool AddonTrustStore::IsTrusted(std::string_view addonId) const {
        return std::find(m_TrustedIds.begin(), m_TrustedIds.end(), addonId) != m_TrustedIds.end();
    }

    void AddonTrustStore::SetTrusted(std::string_view addonId, bool trusted) {
        auto it = std::find(m_TrustedIds.begin(), m_TrustedIds.end(), addonId);
        if (trusted) {
            if (it == m_TrustedIds.end()) {
                m_TrustedIds.emplace_back(addonId);
            }
        } else if (it != m_TrustedIds.end()) {
            m_TrustedIds.erase(it);
        }
    }

}
