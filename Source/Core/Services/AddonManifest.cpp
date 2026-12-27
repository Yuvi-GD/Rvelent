#include "Core/Services/AddonManifest.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Core/Diagnostics/Log.h"
#include "Core/IO/VFS.h"

namespace Rvelent {

    namespace {
        std::string LowerExt(const std::filesystem::path& p) {
            std::string ext = p.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return ext;
        }

        std::string ToLowerCopy(std::string_view s) {
            std::string out(s);
            std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return out;
        }

        AddonKind ParseKind(std::string_view s) {
            const std::string lower = ToLowerCopy(s);
            if (lower == "framework") return AddonKind::Framework;
            if (lower == "plugin") return AddonKind::Plugin;
            if (lower == "extension") return AddonKind::Extension;
            return AddonKind::Module;
        }

        ModuleScope ParseScope(std::string_view s, AddonKind kind, bool editorOnly) {
            if (editorOnly || kind == AddonKind::Extension || s == "EditorOnly") {
                return ModuleScope::EditorOnly;
            }
            if (s == "GameRuntime") return ModuleScope::GameRuntime;
            if (s == "DeveloperOnly") return ModuleScope::DeveloperOnly;
            if (s == "EngineRuntime") return ModuleScope::EngineRuntime;
            if (kind == AddonKind::Plugin || kind == AddonKind::Framework) {
                return ModuleScope::GameRuntime;
            }
            return ModuleScope::EngineRuntime;
        }

        std::string DefaultCategory(const AddonManifest& m) {
            if (m.kind == AddonKind::Framework) return "Frameworks";
            if (m.kind == AddonKind::Extension) return "Editor Tooling";
            if (m.kind == AddonKind::Plugin) return "Features";
            for (const auto& p : m.provides) {
                if (p == "IRenderer") return "Rendering";
                if (p == "PlatformWindow" || p == "PlatformInput") return "Platform";
                if (p == "IJobSystem") return "Threading";
                if (p == "IAssetImporter") return "Assets";
                if (p == "IUISystem") return "UI";
                if (p == "IPhysicsWorld") return "Physics";
                if (p == "IAudioService") return "Audio";
            }
            return "Core";
        }

        void ReadStringArray(const nlohmann::json& j, const char* key, std::vector<std::string>& out) {
            if (!j.contains(key) || !j[key].is_array()) {
                return;
            }
            for (const auto& item : j[key]) {
                if (item.is_string()) {
                    const std::string val = item.get<std::string>();
                    if (std::find(out.begin(), out.end(), val) == out.end()) {
                        out.push_back(val);
                    }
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
        m.kind = ParseKind(root.value("kind", "Module"));
        m.abiVersion = root.value("abiVersion", kModuleAbiVersion);
        m.id = root.value("id", filePath.stem().string());
        m.displayName = root.value("name", m.id);
        m.version = root.value("version", "0.1.0");
        m.author = root.value("author", "Rvelent");
        m.description = root.value("description", "");
        m.targetAddon = root.value("target", root.value("targetAddon", std::string{}));
        m.binaryStem = root.value("binary", "");
        m.backend = root.value("backend", "");
        ReadStringArray(root, "availableBackends", m.availableBackends);
        m.editorOnly = root.value("editorOnly", m.kind == AddonKind::Extension || root.value("scope", "") == "EditorOnly");
        m.scope = ParseScope(root.value("scope", ""), m.kind, m.editorOnly);
        m.requiresRestart = root.value("requiresRestart", true);
        ReadStringArray(root, "tags", m.tags);
        ReadStringArray(root, "provides", m.provides);
        ReadStringArray(root, "dependsOn", m.dependsOn);
        ReadStringArray(root, "requiresAddons", m.dependsOn);
        ReadStringArray(root, "requiresModules", m.dependsOn);
        ReadStringArray(root, "capabilities", m.capabilities);
        m.category = root.value("category", DefaultCategory(m));
        m.manifestPath = filePath;
        m.rootDir = filePath.parent_path();
        return m;
    }

    std::vector<AddonManifest> AddonManifestIO::DiscoverInDirectory(
        const std::filesystem::path& rootDir,
        AddonOrigin origin) {

        std::vector<AddonManifest> out;
        std::error_code ec;
        if (!std::filesystem::exists(rootDir, ec)) {
            return out;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(rootDir, ec)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            if (LowerExt(entry.path()) != ".raddon") {
                continue;
            }
            if (auto res = ParseFile(entry.path())) {
                res->origin = origin;
                if (res->binaryStem.empty() && std::filesystem::exists(res->rootDir / "Source")) {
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
