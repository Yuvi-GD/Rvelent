#include "Runtime/Project/Project.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Runtime/Assets/AssetManager.h"

#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

namespace Rvelent {

    namespace {
        bool s_HasProject = false;
        ProjectDescriptor s_ActiveProject;

        Result<ProjectDescriptor> ParseProjectFile(const std::filesystem::path& rprojPath) {
            std::ifstream in(rprojPath, std::ios::binary);
            if (!in) {
                return std::unexpected(Error{"Could not open project file: " + rprojPath.string()});
            }
            std::ostringstream ss;
            ss << in.rdbuf();

            nlohmann::json root;
            try {
                root = nlohmann::json::parse(ss.str());
            } catch (const std::exception& ex) {
                return std::unexpected(Error{"Invalid .rproj JSON: " + std::string(ex.what())});
            }

            ProjectDescriptor desc;
            desc.name = root.value("name", rprojPath.stem().string());
            desc.description = root.value("description", "");
            desc.engineVersion = root.value("engineVersion", "0.1");
            desc.startupLevel = root.value("startupLevel", "project://Levels/Main.rlevel");
            desc.gameManagerClass = root.value("gameManagerClass", "GameManager");
            if (root.contains("enabledPlugins") && root["enabledPlugins"].is_array()) {
                for (const auto& p : root["enabledPlugins"]) {
                    if (p.is_string()) {
                        desc.enabledPlugins.push_back(p.get<std::string>());
                    }
                }
            }
            desc.projectDir = rprojPath.parent_path();
            desc.projectFilePath = std::filesystem::weakly_canonical(rprojPath);
            return desc;
        }
    }

    Result<ProjectDescriptor> ProjectManager::InspectProjectFile(const std::filesystem::path& rprojPath) {
        return ParseProjectFile(rprojPath);
    }

    Result<ProjectDescriptor> ProjectManager::LoadProject(const std::filesystem::path& rprojPath) {
        auto parsed = ParseProjectFile(rprojPath);
        if (!parsed) {
            return std::unexpected(parsed.error());
        }

        s_ActiveProject = *parsed;
        s_HasProject = true;

        VFS::SetProjectContentRoot(s_ActiveProject.projectDir / "Content", s_ActiveProject.name + " Content");
        AssetManager::Refresh();

        RV_CORE_INFO("Loaded project '{}' ({})", s_ActiveProject.name, s_ActiveProject.projectFilePath.string());
        return s_ActiveProject;
    }

    void ProjectManager::ClearActiveProject() {
        s_HasProject = false;
        s_ActiveProject = {};
        VFS::ClearProjectContentRoot();
        AssetManager::Refresh();
    }

    bool ProjectManager::HasActiveProject() {
        return s_HasProject;
    }

    const ProjectDescriptor& ProjectManager::GetActiveProject() {
        return s_ActiveProject;
    }

    ProjectDescriptor& ProjectManager::GetActiveProjectMutable() {
        return s_ActiveProject;
    }

}
