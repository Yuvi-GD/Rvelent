#include "Kernel/IO/VFS.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Platform/OSProcess.h"

#include <algorithm>
#include <cctype>

namespace Rvelent {

    namespace {
        std::filesystem::path s_EngineRoot;
        std::filesystem::path s_EngineContentRoot;
        std::filesystem::path s_TemplatesRoot;
        std::filesystem::path s_ProjectsRoot;
        std::filesystem::path s_ProjectContentRoot;
        std::string s_ProjectDisplayName = "Project Content";
        std::vector<VFSMount> s_PluginMounts;

        std::string NormalizeScheme(std::string_view name) {
            std::string out(name);
            std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return out;
        }

        // Security guard: block '..', absolute paths, or symlink/canonical escape outside mounted VFS roots
        std::filesystem::path SafeJoinUnder(const std::filesystem::path& root, std::string_view relStr, std::string_view fullVirtual) {
            if (root.empty()) {
                return {};
            }
            const std::filesystem::path rel(relStr);
            if (rel.is_absolute() || rel.has_root_name() || rel.has_root_directory()) {
                RV_CORE_ERROR("VFS blocked absolute path escape: {}", fullVirtual);
                return {};
            }
            const std::filesystem::path normalized = rel.lexically_normal();
            for (const auto& part : normalized) {
                if (part == "..") {
                    RV_CORE_ERROR("VFS blocked directory traversal escape: {}", fullVirtual);
                    return {};
                }
            }
            std::error_code ec;
            const auto canonRoot = std::filesystem::weakly_canonical(root, ec);
            const auto joined = root / normalized;
            const auto canonJoined = std::filesystem::weakly_canonical(joined, ec);
            if (!canonRoot.empty() && !canonJoined.empty()) {
                const auto checkRel = canonJoined.lexically_relative(canonRoot);
                const std::string checkStr = checkRel.generic_string();
                if (checkRel.empty() || checkStr.starts_with("..")) {
                    RV_CORE_ERROR("VFS blocked canonical root escape: {}", fullVirtual);
                    return {};
                }
            }
            return joined;
        }
    }

    void VFS::Initialize() {
        auto dir = std::filesystem::current_path();
        for (int i = 0; i < 6; ++i) {
            if (std::filesystem::exists(dir / "CMakeLists.txt") || std::filesystem::exists(dir / "Templates")) {
                s_EngineRoot = dir;
                break;
            }
            if (!dir.has_parent_path() || dir.parent_path() == dir) {
                break;
            }
            dir = dir.parent_path();
        }

        if (s_EngineRoot.empty()) {
            s_EngineRoot = std::filesystem::current_path();
        }

        s_EngineContentRoot = s_EngineRoot / "Content";
        s_TemplatesRoot = s_EngineRoot / "Templates";
        const auto docsDir = OSProcess::GetUserDocumentsDir();
        s_ProjectsRoot = !docsDir.empty() ? (docsDir / "Rvelent Projects") : (s_EngineRoot / "Projects");

        std::error_code ec;
        std::filesystem::create_directories(s_EngineContentRoot, ec);
        std::filesystem::create_directories(s_TemplatesRoot, ec);

        // Auto-mount package Content directories when they exist.
        s_PluginMounts.clear();
        const std::filesystem::path packageRoots[] = {
            s_EngineRoot / "Modules",
            s_EngineRoot / "Plugins",
            s_EngineRoot / "Extensions",
        };
        for (const auto& packageRoot : packageRoots) {
            if (!std::filesystem::exists(packageRoot)) continue;
            for (const auto& entry : std::filesystem::directory_iterator(packageRoot, ec)) {
                if (!entry.is_directory()) continue;
                const auto pluginContent = entry.path() / "Content";
                if (std::filesystem::exists(pluginContent)) {
                    RegisterPluginMount(entry.path().filename().string(), pluginContent);
                }
            }
        }

        RV_CORE_INFO("VFS mounted engine:// -> {}", s_EngineContentRoot.string());
    }

    const std::filesystem::path& VFS::GetEngineRoot() { return s_EngineRoot; }
    const std::filesystem::path& VFS::GetEngineContentRoot() { return s_EngineContentRoot; }
    const std::filesystem::path& VFS::GetTemplatesRoot() { return s_TemplatesRoot; }
    const std::filesystem::path& VFS::GetProjectsRoot() { return s_ProjectsRoot; }

    void VFS::SetProjectContentRoot(const std::filesystem::path& dir, std::string_view displayName) {
        s_ProjectContentRoot = dir;
        s_ProjectDisplayName = std::string(displayName);
        std::error_code ec;
        std::filesystem::create_directories(s_ProjectContentRoot, ec);
        RV_CORE_INFO("VFS mounted project:// -> {}", s_ProjectContentRoot.string());
    }

    void VFS::ClearProjectContentRoot() {
        s_ProjectContentRoot.clear();
        s_ProjectDisplayName = "Project Content";
    }

    bool VFS::HasProjectContentRoot() {
        return !s_ProjectContentRoot.empty() && std::filesystem::exists(s_ProjectContentRoot);
    }

    const std::filesystem::path& VFS::GetProjectContentRoot() {
        return s_ProjectContentRoot;
    }

    const std::filesystem::path& VFS::GetContentRoot() {
        return HasProjectContentRoot() ? s_ProjectContentRoot : s_EngineContentRoot;
    }

    void VFS::RegisterPluginMount(std::string_view pluginName, const std::filesystem::path& contentDir) {
        const std::string scheme = NormalizeScheme(pluginName);
        for (auto& existing : s_PluginMounts) {
            if (existing.scheme == scheme) {
                existing.physicalRoot = contentDir;
                existing.displayName = std::string(pluginName) + " Content";
                return;
            }
        }
        s_PluginMounts.push_back(VFSMount{
            .scheme = scheme,
            .displayName = std::string(pluginName) + " Content",
            .physicalRoot = contentDir,
            .isEngine = false,
            .isPlugin = true,
        });
        RV_CORE_INFO("VFS mounted {}:// -> {}", scheme, contentDir.string());
    }

    std::vector<VFSMount> VFS::GetMounts() {
        std::vector<VFSMount> mounts;
        if (HasProjectContentRoot()) {
            mounts.push_back(VFSMount{
                .scheme = "project",
                .displayName = s_ProjectDisplayName,
                .physicalRoot = s_ProjectContentRoot,
                .isEngine = false,
                .isPlugin = false,
            });
        }
        mounts.push_back(VFSMount{
            .scheme = "engine",
            .displayName = "Engine Content",
            .physicalRoot = s_EngineContentRoot,
            .isEngine = true,
            .isPlugin = false,
        });
        for (const auto& pm : s_PluginMounts) {
            mounts.push_back(pm);
        }
        return mounts;
    }

    std::filesystem::path VFS::Resolve(std::string_view virtualPath) {
        const size_t sep = virtualPath.find("://");
        if (sep == std::string_view::npos) {
            return std::filesystem::path(virtualPath);
        }

        const std::string scheme = NormalizeScheme(virtualPath.substr(0, sep));
        const std::string_view relStr = virtualPath.substr(sep + 3);

        if (scheme == "engine") {
            return SafeJoinUnder(s_EngineContentRoot, relStr, virtualPath);
        }
        if (scheme == "project") {
            return SafeJoinUnder(GetContentRoot(), relStr, virtualPath);
        }
        if (scheme == "content") {
            // Prefer project:// when active, falling back to engine:// if the file only exists there
            if (HasProjectContentRoot()) {
                const auto candidate = SafeJoinUnder(s_ProjectContentRoot, relStr, virtualPath);
                if (!candidate.empty() && std::filesystem::exists(candidate)) {
                    return candidate;
                }
            }
            const auto engCandidate = SafeJoinUnder(s_EngineContentRoot, relStr, virtualPath);
            if (!engCandidate.empty() && std::filesystem::exists(engCandidate)) {
                return engCandidate;
            }
            return SafeJoinUnder(GetContentRoot(), relStr, virtualPath);
        }
        for (const auto& pm : s_PluginMounts) {
            if (pm.scheme == scheme) {
                return SafeJoinUnder(pm.physicalRoot, relStr, virtualPath);
            }
        }
        return std::filesystem::path(virtualPath);
    }

    std::string VFS::ToVirtual(const std::filesystem::path& physicalPath) {
        std::error_code ec;
        auto tryPrefix = [&](const std::filesystem::path& root, std::string_view scheme) -> std::string {
            if (root.empty()) return {};
            const auto rel = std::filesystem::relative(physicalPath, root, ec);
            if (!ec && !rel.empty()) {
                const std::string relStr = rel.generic_string();
                if (!relStr.starts_with("..")) {
                    if (relStr == ".") return std::string(scheme) + "://";
                    return std::string(scheme) + "://" + relStr;
                }
            }
            return {};
        };

        if (auto p = tryPrefix(s_ProjectContentRoot, "project"); !p.empty()) return p;
        if (auto e = tryPrefix(s_EngineContentRoot, "engine"); !e.empty()) return e;
        for (const auto& pm : s_PluginMounts) {
            if (auto pl = tryPrefix(pm.physicalRoot, pm.scheme); !pl.empty()) return pl;
        }
        return physicalPath.generic_string();
    }

}
