#include "Runtime/Engine/Project/Project.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"

#include <algorithm>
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

        Result<void> WriteProjectFile(const ProjectDescriptor& desc) {
            std::error_code ec;
            std::filesystem::create_directories(desc.projectDir, ec);

            nlohmann::json root{
                {"name", desc.name},
                {"description", desc.description},
                {"engineVersion", desc.engineVersion},
                {"startupLevel", desc.startupLevel},
                {"gameManagerClass", desc.gameManagerClass},
                {"enabledPlugins", desc.enabledPlugins},
            };

            std::ofstream out(desc.projectFilePath, std::ios::binary | std::ios::trunc);
            if (!out) {
                return std::unexpected(Error{"Failed to write .rproj file: " + desc.projectFilePath.string()});
            }
            out << root.dump(2);
            return {};
        }

        std::filesystem::path FindRprojInDir(const std::filesystem::path& dir) {
            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
                if (entry.is_regular_file() && entry.path().extension() == ".rproj") {
                    return entry.path();
                }
            }
            return {};
        }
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

    Result<ProjectDescriptor> ProjectManager::CreateProjectFromTemplate(
        const std::filesystem::path& templateDir,
        const std::string& projectName,
        const std::filesystem::path& destParentDir) {
        if (projectName.empty()) {
            return std::unexpected(Error{"Project name cannot be empty"});
        }
        if (!std::filesystem::exists(templateDir)) {
            return std::unexpected(Error{"Template directory does not exist: " + templateDir.string()});
        }

        const auto parent = destParentDir.empty() ? VFS::GetProjectsRoot() : destParentDir;
        const auto targetDir = parent / projectName;

        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (std::filesystem::exists(targetDir)) {
            return std::unexpected(Error{"Target project directory already exists: " + targetDir.string()});
        }

        std::filesystem::copy(templateDir, targetDir,
                              std::filesystem::copy_options::recursive, ec);
        if (ec) {
            return std::unexpected(Error{"Failed to copy template: " + ec.message()});
        }

        const auto copiedRproj = FindRprojInDir(targetDir);
        ProjectDescriptor desc;
        if (!copiedRproj.empty()) {
            if (auto parsed = ParseProjectFile(copiedRproj)) {
                desc = *parsed;
            }
            std::filesystem::remove(copiedRproj, ec);
        }

        desc.name = projectName;
        desc.projectDir = std::filesystem::weakly_canonical(targetDir);
        desc.projectFilePath = desc.projectDir / (projectName + ".rproj");

        std::filesystem::create_directories(desc.projectDir / "Content" / "Levels", ec);

        if (auto saveRes = WriteProjectFile(desc); !saveRes) {
            return std::unexpected(saveRes.error());
        }

        return LoadProject(desc.projectFilePath);
    }

    Result<void> ProjectManager::SaveActiveProject() {
        if (!s_HasProject) {
            return std::unexpected(Error{"No active project loaded"});
        }
        return WriteProjectFile(s_ActiveProject);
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

    std::vector<ProjectTemplateInfo> ProjectManager::DiscoverTemplates() {
        std::vector<ProjectTemplateInfo> result;
        const auto& templatesRoot = VFS::GetTemplatesRoot();
        if (!std::filesystem::exists(templatesRoot)) {
            return result;
        }

        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(templatesRoot, ec)) {
            if (!entry.is_directory()) continue;
            const auto rproj = FindRprojInDir(entry.path());
            if (rproj.empty()) continue;

            ProjectTemplateInfo info;
            info.name = entry.path().filename().string();
            info.templateDir = entry.path();
            if (auto parsed = ParseProjectFile(rproj)) {
                info.name = parsed->name;
                info.description = parsed->description;
            }
            result.push_back(std::move(info));
        }

        std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            return a.name < b.name;
        });
        return result;
    }

    std::vector<ProjectDescriptor> ProjectManager::DiscoverLocalProjects() {
        std::vector<ProjectDescriptor> result;
        const auto& projectsRoot = VFS::GetProjectsRoot();
        if (!std::filesystem::exists(projectsRoot)) {
            return result;
        }

        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(projectsRoot, ec)) {
            if (!entry.is_directory()) continue;
            const auto rproj = FindRprojInDir(entry.path());
            if (rproj.empty()) continue;
            if (auto parsed = ParseProjectFile(rproj)) {
                result.push_back(std::move(*parsed));
            }
        }
        return result;
    }

}
