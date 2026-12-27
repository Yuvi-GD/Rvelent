#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Core/Export.h"
#include "Core/InterfaceId.h"
#include "Core/Services/EventBus.h"
#include "Core/Types.h"
#include "Scene/WorldService.h"

namespace Rvelent {

    class RvelentEngine;

    /**
     * @brief Passive metadata parsed from a project's .rproj file.
     */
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

    /**
     * @brief Reads and parses a .rproj file into a passive ProjectDescriptor.
     */
    RV_API Result<ProjectDescriptor> LoadProjectDescriptor(const std::filesystem::path& rprojPath);

    /**
     * @brief Detached core session managing project loading, level lifecycle,
     *        simulation stepping, and render-view extraction for Headless Tools, Game, and Editor.
     */
    class ProjectSession {
    public:
        RV_INTERFACE_NAME(ProjectSession)
        RV_API ProjectSession() = default;
        RV_API virtual ~ProjectSession();

        RV_API void BindKernel(RvelentEngine& kernel);
        RV_API void AttachToInitializedKernel();
        RV_API void DetachFromKernel();

        RV_API Result<void> OpenProject(const std::filesystem::path& rprojPath, bool editorMode = false);
        RV_API bool HasActiveProject() const { return m_HasActiveProject; }
        RV_API const ProjectDescriptor& GetActiveProject() const { return m_ActiveProject; }
        RV_API ProjectDescriptor& GetActiveProjectMutable() { return m_ActiveProject; }
        RV_API Result<void> LoadLevel(const std::filesystem::path& levelPath);
        RV_API Result<std::filesystem::path> CreateLevelFromTemplate(
            const std::string& levelName,
            LevelTemplateKind kind,
            const std::filesystem::path& targetDir = {});
        RV_API Result<void> SaveLevel(const std::filesystem::path& levelPath = {});

        RV_API void StartSimulation(bool isPIE, bool captureSnapshot);
        RV_API void StopSimulation(bool restoreSnapshot);
        RV_API void StepSimulation(float deltaTime);
        bool IsSimulating() const { return m_Simulating; }
        bool IsPIE() const { return m_IsPIE; }

        const std::filesystem::path& GetCurrentLevelPath() const { return m_CurrentLevelPath; }
        void SetCurrentLevelPath(const std::filesystem::path& path) { m_CurrentLevelPath = path; }
        RV_API IWorldService* GetWorld() const;

    private:
        WorldPlayContext MakePlayContext() const;
        void OnVfsMountsChanged(const VfsMountsChangedEvent&);

        RvelentEngine* m_Kernel = nullptr;
        ProjectDescriptor m_ActiveProject;
        bool m_HasActiveProject = false;
        std::filesystem::path m_CurrentLevelPath;
        std::string m_SnapshotJson;
        bool m_Simulating = false;
        bool m_IsPIE = false;
        bool m_Attached = false;
    };

}
