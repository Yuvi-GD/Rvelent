#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Runtime/Core/Types.h"

namespace Rvelent {

    struct ProjectDescriptor {
        std::string name;
        std::string description;
        std::string engineVersion = "0.1";
        std::string startupLevel = "project://Levels/Main.rlevel";
        std::string gameManagerClass = "GameManager";
        std::vector<std::string> enabledPlugins;
        std::filesystem::path projectDir;
        std::filesystem::path projectFilePath;
    };

    struct ProjectTemplateInfo {
        std::string name;
        std::string description;
        std::filesystem::path templateDir;
    };

    class ProjectManager {
    public:
        static Result<ProjectDescriptor> LoadProject(const std::filesystem::path& rprojPath);
        static Result<ProjectDescriptor> CreateProjectFromTemplate(
            const std::filesystem::path& templateDir,
            const std::string& projectName,
            const std::filesystem::path& destParentDir = {});
        static Result<void> SaveActiveProject();
        static void ClearActiveProject();

        static bool HasActiveProject();
        static const ProjectDescriptor& GetActiveProject();
        static ProjectDescriptor& GetActiveProjectMutable();

        static std::vector<ProjectTemplateInfo> DiscoverTemplates();
        static std::vector<ProjectDescriptor> DiscoverLocalProjects();
    };

}
