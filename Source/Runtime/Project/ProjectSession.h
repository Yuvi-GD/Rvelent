#pragma once

#include <filesystem>
#include <string>

#include "Interfaces/Framework/IProjectSession.h"
#include "Kernel/Export.h"
#include "Kernel/Services/EventBus.h"

namespace Rvelent {

    class RvelentEngine;

    /**
     * @brief Reads and parses a .rproj file into a passive ProjectDescriptor.
     */
    RV_RUNTIME_API Result<ProjectDescriptor> LoadProjectDescriptor(const std::filesystem::path& rprojPath);

    /**
     * @brief Detached runtime coordinator managing project loading, level lifecycle,
     *        simulation stepping, and render-view extraction for Headless Tools, Game, and Editor.
     */
    class ProjectSession final : public IProjectSession {
    public:
        RV_RUNTIME_API ProjectSession() = default;
        RV_RUNTIME_API ~ProjectSession() override;

        RV_RUNTIME_API void BindKernel(RvelentEngine& kernel);
        RV_RUNTIME_API void AttachToInitializedKernel();
        RV_RUNTIME_API void DetachFromKernel();

        RV_RUNTIME_API Result<void> OpenProject(const std::filesystem::path& rprojPath, bool editorMode = false) override;
        RV_RUNTIME_API bool HasActiveProject() const override { return m_HasActiveProject; }
        RV_RUNTIME_API const ProjectDescriptor& GetActiveProject() const override { return m_ActiveProject; }
        RV_RUNTIME_API ProjectDescriptor& GetActiveProjectMutable() override { return m_ActiveProject; }
        RV_RUNTIME_API Result<void> LoadLevel(const std::filesystem::path& levelPath) override;
        RV_RUNTIME_API Result<std::filesystem::path> CreateLevelFromTemplate(
            const std::string& levelName,
            LevelTemplateKind kind,
            const std::filesystem::path& targetDir = {}) override;
        RV_RUNTIME_API Result<void> SaveLevel(const std::filesystem::path& levelPath = {}) override;

        RV_RUNTIME_API void StartSimulation(bool isPIE, bool captureSnapshot) override;
        RV_RUNTIME_API void StopSimulation(bool restoreSnapshot) override;
        RV_RUNTIME_API void StepSimulation(float deltaTime) override;
        bool IsSimulating() const override { return m_Simulating; }
        bool IsPIE() const override { return m_IsPIE; }

        const std::filesystem::path& GetCurrentLevelPath() const override { return m_CurrentLevelPath; }
        void SetCurrentLevelPath(const std::filesystem::path& path) override { m_CurrentLevelPath = path; }
        RV_RUNTIME_API IWorldService* GetWorld() const override;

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
