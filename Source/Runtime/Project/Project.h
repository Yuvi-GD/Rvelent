#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Kernel/Types.h"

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

    class ProjectManager {
    public:
        static Result<ProjectDescriptor> InspectProjectFile(const std::filesystem::path& rprojPath);
        static Result<ProjectDescriptor> LoadProject(const std::filesystem::path& rprojPath);
        static void ClearActiveProject();

        static bool HasActiveProject();
        static const ProjectDescriptor& GetActiveProject();
        static ProjectDescriptor& GetActiveProjectMutable();
    };

}
