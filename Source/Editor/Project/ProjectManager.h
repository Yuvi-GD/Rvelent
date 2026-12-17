#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Interfaces/Framework/IProjectSession.h"
#include "Kernel/Types.h"

namespace Rvelent {

    struct ProjectTemplateInfo {
        std::string name;
        std::string description;
        std::filesystem::path templateDir;
    };

    struct TrackedProjectEntry {
        std::string name;
        std::string description;
        std::filesystem::path projectDir;
        std::filesystem::path rprojPath;
        int64_t lastOpenedEpochSec = 0;
        bool existsOnDisk = true;
    };

    /**
     * @brief Editor-only project authoring, template discovery, and tracked/recent project registry.
     *
     * Active project state lives in the runtime project session (IProjectSession).
     */
    class ProjectManager {
    public:
        static Result<void> SaveProject(const ProjectDescriptor& desc);

        static Result<ProjectDescriptor> CreateProjectFromTemplate(
            const std::filesystem::path& templateDir,
            const std::string& projectName,
            const std::filesystem::path& destParentDir = {});

        static std::vector<ProjectTemplateInfo> DiscoverTemplates();

        static void RecordProjectOpened(const std::filesystem::path& rprojPath);
        static void RemoveTrackedProject(const std::filesystem::path& rprojPath);

        static std::vector<TrackedProjectEntry> GetAllTrackedProjects();
        static std::vector<TrackedProjectEntry> GetRecentProjects(size_t maxCount);
    };

}
