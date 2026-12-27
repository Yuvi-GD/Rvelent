#include "Editor/Project/ProjectManager.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Runtime/Project/ProjectSession.h"

namespace Rvelent {

    namespace {
        struct ProjectsRegistry {
            std::vector<TrackedProjectEntry> tracked;
            std::vector<std::filesystem::path> recent;
        };

        std::filesystem::path GetRegistryPath() {
            return VFS::GetEngineRoot() / "Config" / "Projects.json";
        }

        std::string NormalizePathKey(const std::filesystem::path& path) {
            std::error_code ec;
            auto canonical = std::filesystem::weakly_canonical(path, ec);
            if (ec || canonical.empty()) {
                canonical = path.lexically_normal();
            }
            std::string key = canonical.generic_string();
#if defined(_WIN32)
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
#endif
            return key;
        }

        std::filesystem::path CanonicalizePath(const std::filesystem::path& path) {
            std::error_code ec;
            auto canonical = std::filesystem::weakly_canonical(path, ec);
            if (ec || canonical.empty()) {
                canonical = path.lexically_normal();
            }
            return canonical;
        }

        bool IsUnderTemplatesRoot(const std::filesystem::path& path) {
            const auto& templatesRoot = VFS::GetTemplatesRoot();
            if (path.empty() || templatesRoot.empty()) {
                return false;
            }
            std::string rootKey = NormalizePathKey(templatesRoot);
            if (!rootKey.empty() && rootKey.back() != '/') {
                rootKey.push_back('/');
            }
            const std::string targetKey = NormalizePathKey(path);
            return targetKey == rootKey.substr(0, rootKey.size() - 1) ||
                   targetKey.rfind(rootKey, 0) == 0;
        }

        int64_t CurrentEpochSeconds() {
            return std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }

        size_t GetRecentProjectLimit() {
            int limit = 10;
            const auto prefsPath = VFS::GetEngineRoot() / "Config" / "EditorPreferences.json";
            if (std::ifstream in(prefsPath, std::ios::binary); in) {
                try {
                    std::ostringstream ss;
                    ss << in.rdbuf();
                    const auto j = nlohmann::json::parse(ss.str());
                    limit = j.value("maxRecentProjects", limit);
                } catch (...) {}
            }
            return static_cast<size_t>(std::clamp(limit, 1, 50));
        }

        ProjectsRegistry LoadRegistry() {
            ProjectsRegistry reg;
            const auto path = GetRegistryPath();
            if (!std::filesystem::exists(path)) {
                return reg;
            }
            std::ifstream in(path, std::ios::binary);
            if (!in) {
                return reg;
            }
            try {
                std::ostringstream ss;
                ss << in.rdbuf();
                const auto j = nlohmann::json::parse(ss.str());

                if (j.contains("trackedProjects") && j["trackedProjects"].is_array()) {
                    for (const auto& item : j["trackedProjects"]) {
                        if (!item.is_object()) continue;
                        TrackedProjectEntry entry;
                        entry.name = item.value("name", "");
                        entry.description = item.value("description", "");
                        const std::string rproj = item.value("rprojPath", "");
                        if (rproj.empty()) continue;
                        entry.rprojPath = std::filesystem::path(rproj);
                        if (IsUnderTemplatesRoot(entry.rprojPath)) continue;
                        entry.projectDir = entry.rprojPath.parent_path();
                        entry.lastOpenedEpochSec = item.value("lastOpenedEpochSec", int64_t{0});
                        reg.tracked.push_back(std::move(entry));
                    }
                }
                if (j.contains("recentProjects") && j["recentProjects"].is_array()) {
                    for (const auto& item : j["recentProjects"]) {
                        std::string rproj;
                        if (item.is_string()) {
                            rproj = item.get<std::string>();
                        } else if (item.is_object()) {
                            rproj = item.value("rprojPath", "");
                        }
                        if (!rproj.empty()) {
                            std::filesystem::path p(rproj);
                            if (!IsUnderTemplatesRoot(p)) {
                                reg.recent.push_back(std::move(p));
                            }
                        }
                    }
                }
            } catch (const std::exception& ex) {
                RV_WARN("Failed to parse '{}': {}", path.string(), ex.what());
            }
            return reg;
        }

        void SaveRegistry(const ProjectsRegistry& reg) {
            std::error_code ec;
            const auto path = GetRegistryPath();
            std::filesystem::create_directories(path.parent_path(), ec);

            nlohmann::json root;
            root["trackedProjects"] = nlohmann::json::array();
            for (const auto& entry : reg.tracked) {
                nlohmann::json item;
                item["name"] = entry.name;
                item["description"] = entry.description;
                item["rprojPath"] = entry.rprojPath.generic_string();
                item["lastOpenedEpochSec"] = entry.lastOpenedEpochSec;
                root["trackedProjects"].push_back(std::move(item));
            }
            root["recentProjects"] = nlohmann::json::array();
            for (const auto& recentPath : reg.recent) {
                root["recentProjects"].push_back(recentPath.generic_string());
            }

            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) {
                RV_ERROR("Failed to write project registry: {}", path.string());
                return;
            }
            out << root.dump(2);
        }

        std::filesystem::path FindRprojInDir(const std::filesystem::path& dir) {
            std::error_code ec;
            std::vector<std::filesystem::path> found;
            for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
                if (entry.is_regular_file() && entry.path().extension() == ".rproj") {
                    found.push_back(entry.path());
                }
            }
            if (found.empty()) {
                return {};
            }
            std::sort(found.begin(), found.end());
            return found.front();
        }

        Result<void> WriteProjectFile(const ProjectDescriptor& desc) {
            if (desc.projectFilePath.empty()) {
                return std::unexpected(Error{"Project file path is empty"});
            }
            std::error_code ec;
            const auto dir = desc.projectDir.empty() ? desc.projectFilePath.parent_path() : desc.projectDir;
            std::filesystem::create_directories(dir, ec);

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
    }

    Result<void> ProjectManager::SaveProject(const ProjectDescriptor& desc) {
        return WriteProjectFile(desc);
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
            if (auto parsed = LoadProjectDescriptor(copiedRproj)) {
                desc = *parsed;
            }
            std::filesystem::remove(copiedRproj, ec);
        }

        desc.name = projectName;
        desc.projectDir = CanonicalizePath(targetDir);
        desc.projectFilePath = desc.projectDir / (projectName + ".rproj");

        std::filesystem::create_directories(desc.projectDir / "Content" / "Levels", ec);

        if (auto saveRes = WriteProjectFile(desc); !saveRes) {
            return std::unexpected(saveRes.error());
        }

        auto loaded = LoadProjectDescriptor(desc.projectFilePath);
        if (!loaded) {
            return std::unexpected(loaded.error());
        }
        RecordProjectOpened(loaded->projectFilePath);
        return loaded;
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
            if (auto parsed = LoadProjectDescriptor(rproj)) {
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

    void ProjectManager::RecordProjectOpened(const std::filesystem::path& rprojPath) {
        if (rprojPath.empty()) {
            return;
        }
        const auto canonical = CanonicalizePath(rprojPath);
        if (IsUnderTemplatesRoot(canonical)) {
            return;
        }
        const std::string key = NormalizePathKey(canonical);

        ProjectsRegistry reg = LoadRegistry();
        std::string name = canonical.stem().string();
        std::string description;
        if (auto inspected = LoadProjectDescriptor(canonical)) {
            name = inspected->name;
            description = inspected->description;
        }
        const int64_t now = CurrentEpochSeconds();

        auto existing = std::find_if(reg.tracked.begin(), reg.tracked.end(), [&](const auto& e) {
            return NormalizePathKey(e.rprojPath) == key;
        });
        if (existing != reg.tracked.end()) {
            existing->name = name;
            existing->description = description;
            existing->rprojPath = canonical;
            existing->projectDir = canonical.parent_path();
            existing->lastOpenedEpochSec = now;
        } else {
            TrackedProjectEntry entry;
            entry.name = name;
            entry.description = description;
            entry.projectDir = canonical.parent_path();
            entry.rprojPath = canonical;
            entry.lastOpenedEpochSec = now;
            reg.tracked.push_back(std::move(entry));
        }

        reg.recent.erase(std::remove_if(reg.recent.begin(), reg.recent.end(), [&](const auto& p) {
            return NormalizePathKey(p) == key;
        }), reg.recent.end());
        reg.recent.insert(reg.recent.begin(), canonical);

        const size_t limit = GetRecentProjectLimit();
        if (reg.recent.size() > limit) {
            reg.recent.resize(limit);
        }

        SaveRegistry(reg);
    }

    void ProjectManager::RemoveTrackedProject(const std::filesystem::path& rprojPath) {
        if (rprojPath.empty()) {
            return;
        }
        const std::string key = NormalizePathKey(CanonicalizePath(rprojPath));
        ProjectsRegistry reg = LoadRegistry();
        reg.tracked.erase(std::remove_if(reg.tracked.begin(), reg.tracked.end(), [&](const auto& e) {
            return NormalizePathKey(e.rprojPath) == key;
        }), reg.tracked.end());
        reg.recent.erase(std::remove_if(reg.recent.begin(), reg.recent.end(), [&](const auto& p) {
            return NormalizePathKey(p) == key;
        }), reg.recent.end());
        SaveRegistry(reg);
    }

    std::vector<TrackedProjectEntry> ProjectManager::GetAllTrackedProjects() {
        ProjectsRegistry reg = LoadRegistry();
        std::vector<TrackedProjectEntry> result;
        result.reserve(reg.tracked.size());

        std::error_code ec;
        for (const auto& saved : reg.tracked) {
            TrackedProjectEntry entry = saved;
            entry.rprojPath = CanonicalizePath(saved.rprojPath);
            entry.projectDir = entry.rprojPath.parent_path();
            entry.existsOnDisk = std::filesystem::exists(entry.rprojPath, ec) &&
                                 std::filesystem::is_regular_file(entry.rprojPath, ec);
            if (entry.existsOnDisk) {
                if (auto inspected = LoadProjectDescriptor(entry.rprojPath)) {
                    entry.name = inspected->name;
                    entry.description = inspected->description;
                    entry.projectDir = inspected->projectDir;
                }
            } else if (entry.name.empty()) {
                entry.name = entry.rprojPath.stem().string();
            }
            result.push_back(std::move(entry));
        }

        // Auto-discover subdirectories inside <UserDocuments>/Rvelent Projects.
        const auto& projectsRoot = VFS::GetProjectsRoot();
        if (!projectsRoot.empty() && std::filesystem::exists(projectsRoot, ec)) {
            for (const auto& dirEntry : std::filesystem::directory_iterator(projectsRoot, ec)) {
                if (!dirEntry.is_directory(ec)) continue;
                const auto rproj = FindRprojInDir(dirEntry.path());
                if (rproj.empty()) continue;
                const std::string key = NormalizePathKey(rproj);
                const bool alreadyTracked = std::any_of(result.begin(), result.end(), [&](const auto& e) {
                    return NormalizePathKey(e.rprojPath) == key;
                });
                if (alreadyTracked) continue;
                auto inspected = LoadProjectDescriptor(rproj);
                if (!inspected) continue;
                TrackedProjectEntry entry;
                entry.name = inspected->name;
                entry.description = inspected->description;
                entry.projectDir = inspected->projectDir;
                entry.rprojPath = inspected->projectFilePath;
                entry.lastOpenedEpochSec = 0;
                entry.existsOnDisk = true;
                result.push_back(std::move(entry));
            }
        }

        std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            if (a.existsOnDisk != b.existsOnDisk) return a.existsOnDisk > b.existsOnDisk;
            if (a.lastOpenedEpochSec != b.lastOpenedEpochSec) return a.lastOpenedEpochSec > b.lastOpenedEpochSec;
            return a.name < b.name;
        });
        return result;
    }

    std::vector<TrackedProjectEntry> ProjectManager::GetRecentProjects(size_t maxCount) {
        if (maxCount == 0) {
            return {};
        }
        ProjectsRegistry reg = LoadRegistry();
        std::vector<TrackedProjectEntry> result;
        result.reserve(std::min(maxCount, reg.recent.size()));

        std::error_code ec;
        for (const auto& stored : reg.recent) {
            if (result.size() >= maxCount) {
                break;
            }
            if (stored.empty()) {
                continue;
            }
            const std::string key = NormalizePathKey(stored);
            const bool duplicate = std::any_of(result.begin(), result.end(), [&](const auto& e) {
                return NormalizePathKey(e.rprojPath) == key;
            });
            if (duplicate) {
                continue;
            }

            TrackedProjectEntry entry;
            entry.rprojPath = CanonicalizePath(stored);
            entry.projectDir = entry.rprojPath.parent_path();
            entry.existsOnDisk = std::filesystem::exists(entry.rprojPath, ec) &&
                                 std::filesystem::is_regular_file(entry.rprojPath, ec);
            entry.name = entry.rprojPath.stem().string();

            const auto trackedIt = std::find_if(reg.tracked.begin(), reg.tracked.end(), [&](const auto& t) {
                return NormalizePathKey(t.rprojPath) == key;
            });
            if (trackedIt != reg.tracked.end()) {
                entry.lastOpenedEpochSec = trackedIt->lastOpenedEpochSec;
                if (!trackedIt->name.empty()) {
                    entry.name = trackedIt->name;
                }
                entry.description = trackedIt->description;
            }

            if (entry.existsOnDisk) {
                if (auto inspected = LoadProjectDescriptor(entry.rprojPath)) {
                    entry.name = inspected->name;
                    entry.description = inspected->description;
                    entry.projectDir = inspected->projectDir;
                }
            }
            result.push_back(std::move(entry));
        }
        return result;
    }

}
