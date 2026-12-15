#include "Runtime/Engine/Core/PackageManifest.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"

namespace Rvelent {

    namespace {
        std::string LowerExt(const std::filesystem::path& p) {
            std::string ext = p.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return ext;
        }

        PackageKind KindFromExtension(const std::filesystem::path& p) {
            const auto ext = LowerExt(p);
            if (ext == ".rplugin") return PackageKind::Plugin;
            if (ext == ".rextension") return PackageKind::Extension;
            return PackageKind::Module;
        }

        ModuleScope ParseScope(std::string_view s, PackageKind kind) {
            if (s == "GameRuntime") return ModuleScope::GameRuntime;
            if (s == "EditorOnly") return ModuleScope::EditorOnly;
            if (s == "DeveloperOnly") return ModuleScope::DeveloperOnly;
            if (s == "EngineRuntime") return ModuleScope::EngineRuntime;
            if (kind == PackageKind::Extension) return ModuleScope::EditorOnly;
            if (kind == PackageKind::Plugin) return ModuleScope::GameRuntime;
            return ModuleScope::EngineRuntime;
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

    Result<PackageManifest> PackageManifestIO::ParseFile(const std::filesystem::path& filePath) {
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

        PackageManifest m;
        m.kind = KindFromExtension(filePath);
        m.abiVersion = root.value("abiVersion", kModuleAbiVersion);
        m.id = root.value("id", filePath.stem().string());
        m.displayName = root.value("name", m.id);
        m.version = root.value("version", "0.1.0");
        m.description = root.value("description", "");
        m.binaryStem = root.value("binary", "");
        m.scope = ParseScope(root.value("scope", ""), m.kind);
        ReadStringArray(root, "provides", m.provides);
        ReadStringArray(root, "requiresModules", m.requiresModules);
        ReadStringArray(root, "requiresInterfaces", m.requiresInterfaces);
        ReadStringArray(root, "capabilities", m.capabilities);
        m.manifestPath = filePath;
        m.rootDir = filePath.parent_path();
        return m;
    }

    std::vector<PackageManifest> PackageManifestIO::DiscoverInDirectory(const std::filesystem::path& rootDir, PackageKind expectedKind) {
        std::vector<PackageManifest> out;
        std::error_code ec;
        if (!std::filesystem::exists(rootDir, ec)) {
            return out;
        }

        const char* expectedExt = ".rmodule";
        if (expectedKind == PackageKind::Plugin) expectedExt = ".rplugin";
        else if (expectedKind == PackageKind::Extension) expectedExt = ".rextension";

        for (const auto& entry : std::filesystem::recursive_directory_iterator(rootDir, ec)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            if (LowerExt(entry.path()) != expectedExt) {
                continue;
            }
            if (auto res = ParseFile(entry.path())) {
                res->kind = expectedKind;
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

    std::filesystem::path PackageManifestIO::ResolveSharedLibraryPath(
        const PackageManifest& manifest,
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

    void PackageTrustStore::Load() {
        m_TrustedIds.clear();
        const auto trustFile = VFS::GetEngineRoot() / "Config" / "TrustedPackages.json";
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

    void PackageTrustStore::Save() const {
        std::error_code ec;
        const auto trustFile = VFS::GetEngineRoot() / "Config" / "TrustedPackages.json";
        std::filesystem::create_directories(trustFile.parent_path(), ec);
        nlohmann::json root{{"trusted", m_TrustedIds}};
        if (std::ofstream out(trustFile, std::ios::binary | std::ios::trunc); out) {
            out << root.dump(2);
        }
    }

    bool PackageTrustStore::IsTrusted(std::string_view packageId) const {
        return std::find(m_TrustedIds.begin(), m_TrustedIds.end(), packageId) != m_TrustedIds.end();
    }

    void PackageTrustStore::SetTrusted(std::string_view packageId, bool trusted) {
        auto it = std::find(m_TrustedIds.begin(), m_TrustedIds.end(), packageId);
        if (trusted) {
            if (it == m_TrustedIds.end()) {
                m_TrustedIds.emplace_back(packageId);
            }
        } else if (it != m_TrustedIds.end()) {
            m_TrustedIds.erase(it);
        }
    }

}
