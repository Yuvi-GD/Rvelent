#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Rvelent {

    struct VFSMount {
        std::string scheme; // e.g. "project", "engine", "render_diligent"
        std::string displayName;
        std::filesystem::path physicalRoot;
        bool isEngine = false;
        bool isPlugin = false;
    };

    class VFS {
    public:
        static void Initialize();

        static const std::filesystem::path& GetEngineRoot();
        static const std::filesystem::path& GetEngineContentRoot();
        static const std::filesystem::path& GetTemplatesRoot();
        static const std::filesystem::path& GetProjectsRoot();

        // Active project content root (falls back to Engine Content if no project is open)
        static void SetProjectContentRoot(const std::filesystem::path& dir, std::string_view displayName = "Project Content");
        static void ClearProjectContentRoot();
        static bool HasProjectContentRoot();
        static const std::filesystem::path& GetProjectContentRoot();
        static const std::filesystem::path& GetContentRoot();

        static void RegisterPluginMount(std::string_view pluginName, const std::filesystem::path& contentDir);
        static std::vector<VFSMount> GetMounts();

        static std::filesystem::path Resolve(std::string_view virtualPath);
        static std::string ToVirtual(const std::filesystem::path& physicalPath);
    };

}
